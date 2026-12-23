// This file is part of Noteahead.
// Copyright (C) 2026 Jussi Lind <jussi.lind@iki.fi>
//
// Noteahead is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// Noteahead is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Noteahead. If not, see <http://www.gnu.org/licenses/>.

#include "audio_engine.hpp"

#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/denormal_protection.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/tracker/parameter_automation_target.hpp"
#include "../../plugins/effects/reverb/reverb.hpp"
#include "real_time_worker_pool.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <pthread.h>
#include <ranges>

namespace noteahead {

namespace {

constexpr auto TAG = "AudioEngine";

//! Modest real-time priority for the playback workers: above ordinary threads, below the audio
//! callback itself, which must always be able to preempt them.

constexpr size_t InvalidDagNode { std::numeric_limits<size_t>::max() };

void spinPause()
{
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    asm volatile("yield" ::: "memory");
#endif
}

struct alignas(64) DagSchedulerState
{
    std::atomic<size_t> pushCursor { 0 };
    std::atomic<size_t> popCursor { 0 };
    std::atomic<size_t> remainingNodes { 0 };
    const std::vector<std::vector<size_t>> * dependents {};
    std::atomic<int> * remainingDeps {};
    std::atomic<size_t> * readyQueue {};
    std::vector<double> * deviceCostNs {};
    bool measureCost { false };
};

struct DeviceProcessContext
{
    std::vector<AudioEngine::DeviceS> * devices {};
    std::vector<AudioEngineWorkBuffer> * workBuffers {};
    std::vector<uint8_t> * deviceActiveFlags {};
    std::vector<uint8_t> * deviceRanFlags {};
    std::vector<double> * deviceSends {};
    //! Per snapshot index: 0 when a SubMixer claims this device, so it must not also reach
    //! the master or the global sends. Its output buffer is still written for the SubMixer.
    std::vector<uint8_t> * deviceDirectOut {};
    std::vector<size_t> * slotSnapshot {};
    std::vector<std::vector<double>> * deviceOutputBuffersMutable {};
    std::span<const std::span<const double>> deviceOutputBuffers {};
    std::vector<std::vector<std::vector<double>>> * deviceDirectSendBuffers {};
    std::vector<std::vector<std::span<double>>> * deviceDirectSendSpans {};
    std::vector<uint8_t> * deviceDirectSendActiveFlags {};
    DagSchedulerState * dag {};
    size_t sendCount {};
    uint32_t frameCount {};
    uint32_t sampleRate {};
    uint32_t bufferSize {};
    double bpm {};
    uint8_t oversampleFactor {};
    bool offline {};
    bool measureDeviceOutputsOffline {};
    //! Where this block starts on the engine's timeline. Last, like AudioContext's own, because the
    //! context is built positionally.
    uint64_t startFrame {};
};

struct EffectProcessContext
{
    std::vector<EffectRack::EffectS> * effects {};
    //! Per bus, the effects to run after that bus's own effect. Empty for a bus with no chain, which
    //! is every bus in a project that predates them.
    std::vector<std::vector<EffectRack::EffectS>> * sendChains {};
    std::vector<std::vector<double>> * sendBusBuffers {};
    std::vector<std::vector<double>> * effectWetBuffers {};
    std::vector<uint8_t> * effectActiveFlags {};
    std::vector<uint8_t> * sendBusHasSignal {};
    //! The same device outputs a device's own insert rack is given. A send bus runs after every
    //! device has been rendered, so an effect out here can read a side chain exactly as an insert
    //! can -- and ducking a delay or a reverb return with the kick is the reason most people reach
    //! for a side chain at all.
    std::span<const std::span<const double>> deviceOutputBuffers {};
    uint32_t frameCount {};
    uint32_t sampleRate {};
    double bpm {};
    uint8_t oversampleFactor {};
    bool offline {};
};

//! Stands in for the chain of a bus that has none. A send rack grows a slot for whatever index a
//! project names, so it can outrun the fixed set of chains and leave a bus with no chain to point at.
const std::vector<EffectRack::EffectS> noSendChain;

bool bufferContainsSignal(std::span<const double> buffer, uint32_t bufferSize)
{
    constexpr double threshold = 1.0e-12;
    const auto count = std::min<uint32_t>(bufferSize, static_cast<uint32_t>(buffer.size()));
    for (uint32_t i = 0; i < count; i++) {
        if (std::abs(buffer[i]) > threshold) {
            return true;
        }
    }
    return false;
}

//! Whether the effect is following another device that has something in it this block.
//!
//! A side-chained effect is driven by somebody else's signal, so its own state cannot say whether
//! it still has work to do: an idle ducker sits at unity and reports itself settled, and stopping
//! there would keep it from ever seeing the side chain at all -- it could then only engage on a
//! block where whatever carries it happened to be making sound, which is backwards. While the
//! source is quiet the two questions agree and the effect can be left alone as before.
bool sideChainIsFeeding(const EffectRack::EffectS & effect, std::span<const std::span<const double>> deviceOutputBuffers, uint32_t bufferSize)
{
    if (const auto sourceIndex = effect->sidechainSourceDeviceIndex(); sourceIndex && *sourceIndex < deviceOutputBuffers.size()) {
        return bufferContainsSignal(deviceOutputBuffers[*sourceIndex], bufferSize);
    }
    return false;
}

void processDeviceTask(void * context, size_t deviceSnapshotIndex, size_t workerIndex)
{
    auto & deviceContext = *static_cast<DeviceProcessContext *>(context);
    auto & device = deviceContext.devices->at(deviceSnapshotIndex);
    auto & workBuffer = deviceContext.workBuffers->at(workerIndex);
    const size_t sendCount = deviceContext.sendCount;

    const double bufferSeconds = static_cast<double>(deviceContext.frameCount) / deviceContext.sampleRate;

    std::fill(workBuffer.deviceBuffer.begin(), workBuffer.deviceBuffer.begin() + deviceContext.bufferSize, 0.0);

    // Going silent is not on its own enough to stop processing a device: an insert whose gain
    // envelope follows a detector -- a ducker, a side-chained compressor -- would then freeze
    // wherever the last block left it, and the device's next note would start on that stale amount
    // of gain reduction instead of on what the detector says. How far off it lands depends on where
    // the freeze fell on the detector's decay, which depends on the block size, which is why a
    // render (one tick per block) and real-time playback (a whole audio buffer per block) disagree
    // about it. Such an insert reports itself unsettled until it has released, and the device keeps
    // running until then; everything else settles immediately and is skipped exactly as before.
    // A device holding a scheduled event is not idle even while it is silent: the note has not been
    // applied yet, so hasActiveAudio() cannot know about it, and skipping the block would drop the
    // note rather than save the work.
    // A side chain is the other way an insert can have work to do while its own device is silent,
    // and unlike a release it is not something the insert can report on its own: see
    // sideChainIsFeeding(). Asked of the sources' output buffers, which the DAG/layering has
    // already filled for this block.
    const auto sideChainFeedingInserts = [&] {
        device->sidechainDependencies(workBuffer.sidechainSources);
        return std::ranges::any_of(workBuffer.sidechainSources, [&](size_t slotIndex) {
            return slotIndex < deviceContext.deviceOutputBuffers.size() && bufferContainsSignal(deviceContext.deviceOutputBuffers[slotIndex], deviceContext.bufferSize);
        });
    };

    if (!device->hasActiveAudio() && !device->hasActiveAudioClips() && !device->hasScheduledEvents() && !deviceContext.deviceActiveFlags->at(deviceSnapshotIndex) && device->insertEffectsSettled() && !sideChainFeedingInserts()) {
        deviceContext.deviceRanFlags->at(deviceSnapshotIndex) = 0;
        if (deviceContext.deviceOutputBuffersMutable) {
            const auto slotIndex = deviceContext.slotSnapshot->at(deviceSnapshotIndex);
            auto & outputBuffer = deviceContext.deviceOutputBuffersMutable->at(slotIndex);
            std::fill(outputBuffer.begin(), outputBuffer.begin() + deviceContext.bufferSize, 0.0);
        }
        if (!deviceContext.offline) {
            // A skipped device produces nothing and costs nothing, and has to say so: without these
            // its meters would keep reading whatever they last showed, for as long as it stays silent.
            // The device buffer was just cleared, so it is the silence to report.
            device->meter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
            // Silence is measured rather than skipped: the loudness blocks have to keep advancing for
            // the short-term reading to fall away, and BS.1770 gating drops them from the integrated one
            // anyway, so a device that stops playing does not drag its own average down. The output
            // level tap needs the same treatment for its peak to fall back instead of freezing.
            device->outputMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
            device->outputStereoMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
            device->outputLoudnessMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
            // The same for the spectrum, whose bars would otherwise hang where the last hit left them
            device->outputSpectrum().processPost({}, deviceContext.frameCount, deviceContext.sampleRate);
        } else if (deviceContext.measureDeviceOutputsOffline) {
            device->outputMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
        }
        if (device->loadMeter().active()) {
            device->loadMeter().addBlock(std::chrono::nanoseconds::zero(), bufferSeconds);
        }
        // The mute's ramp keeps time too, so that a switch thrown during a silence has finished
        // ramping by the next note instead of fading its attack in
        device->advanceMute(deviceContext.frameCount, deviceContext.sampleRate);
        // What keeps time while silent, like a free-running LFO, has to hear about the block anyway
        const AudioContext idleContext { std::span(workBuffer.deviceBuffer.data(), deviceContext.bufferSize), deviceContext.frameCount, deviceContext.sampleRate, deviceContext.bpm, deviceContext.deviceOutputBuffers, deviceContext.oversampleFactor, deviceContext.offline, deviceContext.startFrame };
        device->advanceIdle(idleContext);
        return;
    }

    deviceContext.deviceRanFlags->at(deviceSnapshotIndex) = 1;

    std::span<const std::span<double>> sendSpans {};
    if (sendCount > 0 && deviceContext.deviceDirectSendBuffers && deviceContext.deviceDirectSendSpans) {
        auto & devSends = deviceContext.deviceDirectSendBuffers->at(deviceSnapshotIndex);
        for (size_t s = 0; s < sendCount; s++) {
            std::fill(devSends[s].begin(), devSends[s].begin() + deviceContext.bufferSize, 0.0);
        }
        sendSpans = deviceContext.deviceDirectSendSpans->at(deviceSnapshotIndex);
    }

    AudioContext audioContext { std::span(workBuffer.deviceBuffer.data(), deviceContext.bufferSize), deviceContext.frameCount, deviceContext.sampleRate, deviceContext.bpm, deviceContext.deviceOutputBuffers, deviceContext.oversampleFactor, deviceContext.offline, deviceContext.startFrame, sendSpans };

    const bool measureLoad = device->loadMeter().active();
    const auto processingStarted = measureLoad ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point {};

    device->renderBlock(audioContext);

    // Next to where the devices apply pan, so the inserts and both send taps hear the same image
    device->applyWidth(audioContext);

    // Level tap for gain staging: post-gain and pre-insert, the level the Gain knob is set against.
    // Given the gain as well, so that the staging latches can refer the level to before it.
    if (!deviceContext.offline) {
        device->meter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate, device->linearGain());
        device->outputSpectrum().processPost(audioContext);
    }

    // Where the fader sits relative to the insert rack is per-device. Pre-inserts is how devices
    // behaved before the setting existed; post-inserts is the gain-staging arrangement, where riding
    // the fader can no longer change how hard the inserts are driven. A pre-fader send always puts
    // the fader after the inserts, so that what it taps has been through them.
    const bool preFaderSend = device->sendTap() == Device::SendTap::PreFader && sendCount > 0;
    if (device->effectiveFaderPosition() == Device::FaderPosition::PreInserts) {
        device->applyFader(audioContext);
        device->processInsertEffects(audioContext);
    } else {
        device->processInsertEffects(audioContext);
        if (preFaderSend) {
            std::copy(workBuffer.deviceBuffer.begin(), workBuffer.deviceBuffer.begin() + deviceContext.bufferSize, workBuffer.preFaderBuffer.begin());
        }
        device->applyFader(audioContext);
    }

    // The automatable volume, and the last thing that touches the signal. After the inserts either
    // way, so riding it cannot change how hard they are driven -- which is the whole reason it is a
    // separate control from the fader rather than a second way to move the same one.
    device->applyExpression(audioContext);

    if (measureLoad) {
        device->loadMeter().addBlock(std::chrono::steady_clock::now() - processingStarted, bufferSeconds);
    }

    if (!deviceContext.offline) {
        // Feed this device's final output to its oscilloscope tap (no-op unless a scope is active).
        device->scope().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);

        // Clipping is judged on what the device finally hands over, so it accounts for the fader, any
        // boost past unity and whatever the insert rack did.
        device->clipDetector().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount);

        // The same signal, in the other unit: the level tap answers headroom and unweighted energy, the
        // loudness tap answers how loud this device is against another one. Both are the device's actual
        // contribution, and both are a no-op unless the mixer is on screen.
        device->outputMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
        device->outputStereoMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
        device->outputLoudnessMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
    } else if (deviceContext.measureDeviceOutputsOffline) {
        device->clipDetector().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount);
        device->outputMeter().write(workBuffer.deviceBuffer.data(), deviceContext.frameCount, deviceContext.sampleRate);
    }

    // The mute, after the taps above so that a muted row still shows what the device would
    // contribute, and before anything leaves the device: the master, the sends, a Sub Mixer and a
    // side chain all read what follows. The device's own taps into the send buses get the same
    // ramp, which is what makes it silence a device that feeds a bus directly as well.
    if (const auto muteRamp = device->advanceMute(deviceContext.frameCount, deviceContext.sampleRate); !muteRamp.isUnity()) {
        muteRamp.apply(std::span(workBuffer.deviceBuffer.data(), deviceContext.bufferSize), deviceContext.frameCount);
        if (preFaderSend) {
            muteRamp.apply(std::span(workBuffer.preFaderBuffer.data(), deviceContext.bufferSize), deviceContext.frameCount);
        }
        if (sendCount > 0 && deviceContext.deviceDirectSendBuffers) {
            auto & devSends = deviceContext.deviceDirectSendBuffers->at(deviceSnapshotIndex);
            for (size_t sendIndex = 0; sendIndex < sendCount; sendIndex++) {
                muteRamp.apply(std::span(devSends[sendIndex].data(), deviceContext.bufferSize), deviceContext.frameCount);
            }
        }
    }

    if (deviceContext.deviceOutputBuffersMutable) {
        const auto slotIndex = deviceContext.slotSnapshot->at(deviceSnapshotIndex);
        auto & outputBuffer = deviceContext.deviceOutputBuffersMutable->at(slotIndex);
        std::copy(workBuffer.deviceBuffer.begin(), workBuffer.deviceBuffer.begin() + deviceContext.bufferSize, outputBuffer.begin());
    }

    const bool hasOutputSignal = bufferContainsSignal(workBuffer.deviceBuffer, deviceContext.bufferSize);
    deviceContext.deviceActiveFlags->at(deviceSnapshotIndex) = hasOutputSignal ? 1 : 0;

    if (sendCount > 0 && deviceContext.deviceDirectSendBuffers && deviceContext.deviceDirectSendActiveFlags) {
        auto & devSends = deviceContext.deviceDirectSendBuffers->at(deviceSnapshotIndex);
        const double * __restrict src = preFaderSend ? workBuffer.preFaderBuffer.data() : workBuffer.deviceBuffer.data();
        const uint32_t bufferSize = deviceContext.bufferSize;
        for (size_t sendIndex = 0; sendIndex < sendCount; sendIndex++) {
            const double send = deviceContext.deviceSends->at(deviceSnapshotIndex * sendCount + sendIndex);
            double * __restrict dst = devSends[sendIndex].data();
            if (send != 0.0) {
                for (uint32_t i = 0; i < bufferSize; i++) {
                    dst[i] += src[i] * send;
                }
                deviceContext.deviceDirectSendActiveFlags->at(deviceSnapshotIndex * sendCount + sendIndex) =
                  (hasOutputSignal || preFaderSend || bufferContainsSignal(devSends[sendIndex], bufferSize)) ? 1 : 0;
            } else {
                deviceContext.deviceDirectSendActiveFlags->at(deviceSnapshotIndex * sendCount + sendIndex) =
                  bufferContainsSignal(devSends[sendIndex], bufferSize) ? 1 : 0;
            }
        }
    }
}

void processDeviceDagWorker(void * context, size_t /*taskIndex*/, size_t workerIndex)
{
    auto & deviceContext = *static_cast<DeviceProcessContext *>(context);
    auto & dag = *deviceContext.dag;

    while (dag.remainingNodes.load(std::memory_order_acquire) > 0) {
        size_t popIdx = dag.popCursor.load(std::memory_order_acquire);
        const size_t pushIdx = dag.pushCursor.load(std::memory_order_acquire);
        if (popIdx < pushIdx) {
            if (!dag.popCursor.compare_exchange_weak(popIdx, popIdx + 1, std::memory_order_acq_rel, std::memory_order_relaxed)) {
                continue;
            }
            size_t nodeIndex = dag.readyQueue[popIdx].load(std::memory_order_acquire);
            while (nodeIndex == InvalidDagNode) {
                spinPause();
                nodeIndex = dag.readyQueue[popIdx].load(std::memory_order_acquire);
            }

            const auto started = dag.measureCost ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point {};
            processDeviceTask(&deviceContext, nodeIndex, workerIndex);
            if (dag.measureCost && dag.deviceCostNs) {
                const auto elapsedNs = static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started).count());
                double & ema = (*dag.deviceCostNs)[nodeIndex];
                ema = ema > 0.0 ? (0.875 * ema + 0.125 * elapsedNs) : elapsedNs;
            }

            for (const size_t dep : (*dag.dependents)[nodeIndex]) {
                if (dag.remainingDeps[dep].fetch_sub(1, std::memory_order_acq_rel) == 1) {
                    const size_t pushSlot = dag.pushCursor.fetch_add(1, std::memory_order_acq_rel);
                    dag.readyQueue[pushSlot].store(dep, std::memory_order_release);
                }
            }

            dag.remainingNodes.fetch_sub(1, std::memory_order_release);
        } else {
            spinPause();
        }
    }
}

//! Runs one send bus: its own effect, then the chain of effects that shape what it returns.
//!
//! A bus's effect list is its effect in the send rack followed by its chain. The first *enabled*
//! effect of that list runs in send mode, so that only what it adds reaches the master and the dry
//! keeps its own path; everything after it is an insert on that return. Stating it that way rather
//! than "the send rack's effect is the send-mode one" is what keeps a chain hanging off an empty --
//! or bypassed -- send slot from returning a second copy of the dry: whatever runs first is the one
//! whose contribution is taken as the difference, wherever it sits.
//!
//! With an empty chain this is exactly what it has always been: copy the bus, run the effect in send
//! mode, subtract the bus.
void processEffectTask(void * context, size_t taskIndex, size_t /*workerIndex*/)
{
    auto & effectContext = *static_cast<EffectProcessContext *>(context);
    auto & effect = effectContext.effects->at(taskIndex);
    const auto & chain = (effectContext.sendChains && taskIndex < effectContext.sendChains->size()) ? effectContext.sendChains->at(taskIndex) : noSendChain;
    const auto & sendBus = effectContext.sendBusBuffers->at(taskIndex);
    auto & wetBuffer = effectContext.effectWetBuffers->at(taskIndex);
    const auto bufferSize = effectContext.frameCount * 2;

    const auto isRunnable = [](const EffectRack::EffectS & candidate) {
        return candidate && candidate->enabled();
    };

    if (!isRunnable(effect) && std::ranges::none_of(chain, isRunnable)) {
        std::fill(wetBuffer.begin(), wetBuffer.begin() + bufferSize, 0.0);
        effectContext.effectActiveFlags->at(taskIndex) = 0;
        return;
    }

    // A quiet bus and a quiet return are not enough to stop running the chain. A delay is silent
    // between its taps, so stopping there freezes the line with the echo still in it and the echo
    // never arrives -- the same trap a device's insert rack avoids by asking insertEffectsSettled().
    const auto isUnsettled = [&](const EffectRack::EffectS & candidate) {
        return isRunnable(candidate) && (!candidate->isSettled() || sideChainIsFeeding(candidate, effectContext.deviceOutputBuffers, bufferSize));
    };
    if (!effectContext.sendBusHasSignal->at(taskIndex) && !effectContext.effectActiveFlags->at(taskIndex)
        && !isUnsettled(effect) && std::ranges::none_of(chain, isUnsettled)) {
        std::fill(wetBuffer.begin(), wetBuffer.begin() + bufferSize, 0.0);
        return;
    }

    // Copy dry signal to wet buffer for in-place processing
    std::copy(sendBus.begin(), sendBus.begin() + bufferSize, wetBuffer.begin());

    AudioContext context_obj { std::span(wetBuffer.data(), bufferSize), effectContext.frameCount, effectContext.sampleRate, effectContext.bpm, effectContext.deviceOutputBuffers, effectContext.oversampleFactor, effectContext.offline };

    bool dryStillIn = true;
    const auto runEffect = [&](const EffectRack::EffectS & current) {
        if (!isRunnable(current)) {
            return;
        }
        current->ensureSampleRate(effectContext.sampleRate);
        // Only the first one keeps the dry whole for the difference to be taken against; by the time
        // the rest run there is no dry left in the buffer for them to preserve.
        current->setSendMode(dryStillIn);
        current->process(context_obj);
        if (dryStillIn) {
            for (uint32_t i = 0; i < bufferSize; i++) {
                wetBuffer[i] -= sendBus[i];
            }
            dryStillIn = false;
        }
    };

    runEffect(effect);
    for (const auto & chained : chain) {
        runEffect(chained);
    }

    effectContext.effectActiveFlags->at(taskIndex) = bufferContainsSignal(wetBuffer, bufferSize) ? 1 : 0;
}

} // namespace

void AudioEngine::ensureDeviceOutputBuffers(uint32_t bufferSize)
{
    const auto deviceCount = Constants::deviceRackSize();
    if (m_deviceOutputBuffers.size() != deviceCount) {
        m_deviceOutputBuffers.resize(deviceCount);
        m_deviceOutputBufferSpans.resize(deviceCount);
    }

    // Grown to a high-water mark and never shrunk, like every other buffer here. Sizing exactly to
    // the block would reallocate -- on the audio thread -- every time the frame count moved, which
    // an offline render does on every single block: the fractional tick makes it alternate between
    // two values. Backends that hand out a varying block size do the same to real-time playback.
    // Nothing reads past the span, and a device either overwrites its buffer or has it zero-filled
    // by the skip path, so no consumer can see what is left beyond the current block.
    for (size_t i = 0; i < deviceCount; i++) {
        if (m_deviceOutputBuffers[i].size() < bufferSize) {
            m_deviceOutputBuffers[i].resize(bufferSize, 0.0);
        }
        m_deviceOutputBufferSpans[i] = std::span<const double> { m_deviceOutputBuffers[i].data(), bufferSize };
    }
}

bool AudioEngine::processingGraphChanged()
{
    // Flatten the graph inputs into a signature: [deviceCount, (slot, depCount, deps...) per device].
    // Built into reusable buffers so no allocation happens once they have grown to size.
    m_graphSignature.clear();
    m_graphSignature.push_back(m_deviceSnapshot.size());
    for (size_t i = 0; i < m_deviceSnapshot.size(); i++) {
        m_graphSignature.push_back(m_deviceSlotSnapshot[i]);
        m_deviceSnapshot[i]->sidechainDependencies(m_scratchDeps);
        m_graphSignature.push_back(m_scratchDeps.size());
        for (const auto dep : m_scratchDeps) {
            m_graphSignature.push_back(dep);
        }
    }

    if (m_graphSignature == m_prevGraphSignature) {
        return false;
    }
    std::swap(m_prevGraphSignature, m_graphSignature);
    return true;
}

void AudioEngine::rebuildProcessingGraph()
{
    // The topology only changes when devices are added/removed or their sidechain routing changes,
    // which is rare. Skip the (allocating) rebuild and reuse the cached layers otherwise, so the
    // audio callback does no heap allocation in steady state.
    if (!processingGraphChanged()) {
        return;
    }

    // Membership shows up in the graph signature (members are sidechain dependencies), so the
    // claimed-slot map only has to be recomputed when we already know the topology moved.
    updateDirectOutSnapshot();

    m_processingLayers.clear();
    m_dagDependents.clear();
    m_dagInitialInDegree.clear();
    m_dagInitialReady.clear();
    m_dagCycleNodes.clear();
    if (m_deviceSnapshot.empty()) {
        m_deviceCostNs.clear();
        m_dagCriticalCost.clear();
        return;
    }

    const auto deviceCount = m_deviceSnapshot.size();
    m_dagDependents.assign(deviceCount, {});
    m_dagInitialInDegree.assign(deviceCount, 0);
    m_deviceCostNs.assign(deviceCount, 0.0);
    m_dagCriticalCost.assign(deviceCount, 0.0);
    if (deviceCount > m_dagCapacity) {
        m_dagRemainingDeps = std::make_unique<std::atomic<int>[]>(deviceCount);
        m_dagReadyQueue = std::make_unique<std::atomic<size_t>[]>(deviceCount);
        m_dagCapacity = deviceCount;
    }

    for (size_t i = 0; i < deviceCount; i++) {
        m_deviceSnapshot[i]->sidechainDependencies(m_scratchDeps);
        for (const auto slotIndex : m_scratchDeps) {
            for (size_t j = 0; j < deviceCount; j++) {
                if (m_deviceSlotSnapshot[j] == slotIndex) {
                    if (j != i && std::ranges::find(m_dagDependents[j], i) == m_dagDependents[j].end()) {
                        m_dagDependents[j].push_back(i);
                        m_dagInitialInDegree[i]++;
                    }
                    break;
                }
            }
        }
    }

    std::vector<int> inDegree = m_dagInitialInDegree;
    std::vector<size_t> currentLayer;
    std::vector<bool> processed(deviceCount, false);
    for (size_t i = 0; i < deviceCount; i++) {
        if (inDegree[i] == 0) {
            currentLayer.push_back(i);
            m_dagInitialReady.push_back(i);
            processed[i] = true;
        }
    }

    while (!currentLayer.empty()) {
        m_processingLayers.push_back(currentLayer);
        std::vector<size_t> nextLayer;
        for (const auto u : currentLayer) {
            for (const auto v : m_dagDependents[u]) {
                if (--inDegree[v] == 0) {
                    nextLayer.push_back(v);
                    processed[v] = true;
                }
            }
        }
        currentLayer = std::move(nextLayer);
    }

    // Handle circular dependencies by adding remaining unprocessed devices to a final layer
    for (size_t i = 0; i < deviceCount; i++) {
        if (!processed[i]) {
            m_dagCycleNodes.push_back(i);
        }
    }
    if (!m_dagCycleNodes.empty()) {
        m_processingLayers.push_back(m_dagCycleNodes);
    }
}

void AudioEngine::updateDirectOutSnapshot()
{
    m_deviceDirectOutSnapshot.assign(m_deviceSnapshot.size(), 1);
    m_claimedEdges.clear();

    for (size_t parentIdx = 0; parentIdx < m_deviceSnapshot.size(); parentIdx++) {
        for (const auto claimedSlot : m_deviceSnapshot[parentIdx]->claimedOutputSlots()) {
            for (size_t i = 0; i < m_deviceSlotSnapshot.size(); i++) {
                if (m_deviceSlotSnapshot[i] == claimedSlot) {
                    m_deviceDirectOutSnapshot[i] = 0;
                    m_claimedEdges.emplace_back(parentIdx, i);
                    break;
                }
            }
        }
    }
}

void AudioEngine::updateSoloSilencedState()
{
    const size_t count = m_deviceSnapshot.size();
    m_soloProducesAudio.resize(count);
    m_soloFlags.resize(count);
    for (size_t i = 0; i < count; i++) {
        const auto & device = m_deviceSnapshot[i];
        m_soloProducesAudio[i] = (device && device->producesAudio()) ? 1 : 0;
        m_soloFlags[i] = (device && device->soloed()) ? 1 : 0;
    }

    Device::computeSoloSilenced(count,
                                m_soloProducesAudio,
                                m_soloFlags,
                                m_claimedEdges,
                                m_soloUpward,
                                m_soloDownward,
                                m_soloSilenced);

    for (size_t i = 0; i < count; i++) {
        if (m_deviceSnapshot[i]) {
            m_deviceSnapshot[i]->setSoloSilenced(m_soloSilenced[i] != 0);
        }
    }
}

AudioEngine::AudioEngine()
  : m_sendEffectRack { std::make_unique<EffectRack>() }
  , m_insertEffectRack { std::make_unique<EffectRack>() }
  , m_workerPool { std::make_unique<RealTimeWorkerPool>() }
{
    // One chain per send bus, built up front so that every bus has a chain to address whether or not
    // anything is ever put in it. An empty rack costs a vector of null pointers.
    m_sendChainRacks.reserve(m_sendEffectRack->effectCount());
    m_sendOutputMeters.reserve(m_sendEffectRack->effectCount());
    for (size_t i = 0; i < m_sendEffectRack->effectCount(); i++) {
        m_sendChainRacks.push_back(std::make_unique<EffectRack>());
        m_sendOutputMeters.push_back(std::make_unique<LevelMeter>());
    }
    m_sendChainSnapshots.resize(m_sendChainRacks.size());
    // So that the audio thread does not allocate to evaluate four LFOs through a render's longest block
    m_modulationSteps.reserve(1024);
    m_modulationSources.reserve(Constants::deviceRackSize());
    m_effectModulationSteps.reserve(64);
    m_activeModulations.reserve(64);
    m_modulationTargetCache.reserve(64);
    m_sendChainVersions.assign(m_sendChainRacks.size(), std::numeric_limits<uint64_t>::max());
    // So that the audio thread does not allocate while a song is getting going.
    m_parameterChanges.reserve(256);
    m_automatedTargets.reserve(64);
    m_sendChainEnabled.assign(m_sendChainRacks.size(), 1);

    enableHardwareDenormalProtection();
}

AudioEngine::~AudioEngine() = default;

EffectRack & AudioEngine::sendEffectRack()
{
    return *m_sendEffectRack;
}

EffectRack & AudioEngine::sendChainRack(size_t busIndex)
{
    return *m_sendChainRacks.at(busIndex);
}

const EffectRack & AudioEngine::sendChainRack(size_t busIndex) const
{
    return *m_sendChainRacks.at(busIndex);
}

size_t AudioEngine::sendChainRackCount() const
{
    return m_sendChainRacks.size();
}

LevelMeter * AudioEngine::sendOutputMeter(size_t busIndex)
{
    return busIndex < m_sendOutputMeters.size() ? m_sendOutputMeters.at(busIndex).get() : nullptr;
}

const LevelMeter * AudioEngine::sendOutputMeter(size_t busIndex) const
{
    return busIndex < m_sendOutputMeters.size() ? m_sendOutputMeters.at(busIndex).get() : nullptr;
}

size_t AudioEngine::sendOutputMeterCount() const
{
    return m_sendOutputMeters.size();
}

LevelMeter & AudioEngine::masterOutputMeter()
{
    return m_masterOutputMeter;
}

const LevelMeter & AudioEngine::masterOutputMeter() const
{
    return m_masterOutputMeter;
}

StereoLevelMeter & AudioEngine::masterStereoMeter()
{
    return m_masterStereoMeter;
}

const StereoLevelMeter & AudioEngine::masterStereoMeter() const
{
    return m_masterStereoMeter;
}

ClipDetector & AudioEngine::masterClipDetector()
{
    return m_masterClipDetector;
}

const ClipDetector & AudioEngine::masterClipDetector() const
{
    return m_masterClipDetector;
}

EffectRack & AudioEngine::insertEffectRack()
{
    return *m_insertEffectRack;
}

void AudioEngine::refreshSendChainSnapshots()
{
    for (size_t i = 0; i < m_sendChainRacks.size(); i++) {
        auto & rack = *m_sendChainRacks[i];
        const auto version = rack.version();
        const auto enabled = rack.enabled();
        // Bypassing a rack does not change its contents and so does not bump its version, which is
        // why the flag is tracked beside it rather than folded into the comparison.
        if (version == m_sendChainVersions[i] && enabled == (m_sendChainEnabled[i] != 0)) {
            continue;
        }
        // A bypassed chain reads as an empty one, which is what leaves the send returning its own
        // effect alone. effects() clears the target and drops the empty slots for us.
        if (enabled) {
            rack.effects(m_sendChainSnapshots[i]);
        } else {
            m_sendChainSnapshots[i].clear();
        }
        m_sendChainVersions[i] = version;
        m_sendChainEnabled[i] = enabled ? 1 : 0;
    }
}

void AudioEngine::rebuildDeviceSnapshot()
{
    m_deviceSnapshot.clear();
    m_deviceSlotSnapshot.clear();
    if (!m_devices.empty()) {
        m_deviceSnapshot.reserve(m_devices.size());
        m_deviceSlotSnapshot.reserve(m_devices.size());
        for (auto const & [index, device] : m_devices) {
            if (device) {
                m_deviceSnapshot.push_back(device);
                m_deviceSlotSnapshot.push_back(index);
            }
        }
    }
    m_deviceSendVersions.assign(m_deviceSnapshot.size(), 0);
}

void AudioEngine::setDevice(size_t slotIndex, DeviceS device)
{
    std::lock_guard<std::mutex> lock { m_mutex };
    if (const auto it = m_devices.find(slotIndex); it != m_devices.end() && it->second && it->second != device) {
        releaseModulationsOf(it->second.get());
    }
    m_devices[slotIndex] = std::move(device);
    rebuildDeviceSnapshot();
}

void AudioEngine::clearDevice(size_t slotIndex)
{
    std::lock_guard<std::mutex> lock { m_mutex };
    if (const auto it = m_devices.find(slotIndex); it != m_devices.end() && it->second) {
        releaseModulationsOf(it->second.get());
    }
    m_devices.erase(slotIndex);
    rebuildDeviceSnapshot();

    // Nothing writes this slot's output buffer once its device is gone, so whatever it last
    // rendered would sit there for good -- and an effect side chained to the slot would go on
    // being driven by a block of audio that stopped playing when the device was removed.
    if (slotIndex < m_deviceOutputBuffers.size()) {
        std::fill(m_deviceOutputBuffers[slotIndex].begin(), m_deviceOutputBuffers[slotIndex].end(), 0.0);
    }
}

AudioEngine::DeviceS AudioEngine::device(size_t slotIndex) const
{
    std::lock_guard<std::mutex> lock { m_mutex };
    if (const auto it = m_devices.find(slotIndex); it != m_devices.end()) {
        return it->second;
    }
    return nullptr;
}

AudioEngine::DeviceS AudioEngine::device(const std::string & name) const
{
    std::lock_guard<std::mutex> lock { m_mutex };
    const auto prefix = Constants::internalDevicePortPrefix().toStdString();
    if (name.starts_with(prefix)) {
        try {
            const auto slotStr = name.substr(prefix.length() + 1);
            const auto slotIndex = std::stoul(slotStr) - 1;
            if (const auto it = m_devices.find(slotIndex); it != m_devices.end()) {
                return it->second;
            }
        } catch (...) {
        }
    }

    for (auto const & [index, device] : m_devices) {
        if (device && device->name() == name) {
            return device;
        }
    }

    return nullptr;
}

AudioEngine::DeviceNames AudioEngine::deviceNames() const
{
    std::lock_guard<std::mutex> lock { m_mutex };
    DeviceNames names;
    for (auto const & [index, device] : m_devices) {
        names.push_back(Constants::internalDevicePortPrefix().toStdString() + " " + std::to_string(index + 1));
    }
    return names;
}

void AudioEngine::setBpm(float bpm)
{
    std::lock_guard<std::mutex> lock { m_mutex };
    m_bpm.store(bpm);
    m_sendEffectRack->setBpm(bpm);
    m_insertEffectRack->setBpm(bpm);
    for (auto & chain : m_sendChainRacks) {
        chain->setBpm(bpm);
    }
    for (auto const & [index, device] : m_devices) {
        if (device) {
            device->setBpm(bpm);
        }
    }
}

void AudioEngine::scheduleParameterChange(ParameterChange change)
{
    const std::lock_guard<std::mutex> lock { m_parameterChangesMutex };
    m_parameterChanges.push_back(std::move(change));
}

void AudioEngine::clearParameterAutomation()
{
    // The engine lock first, so that no block is halfway through the targets being put back.
    const std::lock_guard<std::mutex> engineLock { m_mutex };
    const std::lock_guard<std::mutex> lock { m_parameterChangesMutex };
    m_parameterChanges.clear();
    for (auto && weakTarget : m_automatedTargets) {
        if (const auto target = weakTarget.lock(); target) {
            target->clearParameterAutomation();
        }
    }
    m_automatedTargets.clear();
}

std::shared_ptr<ParameterAutomationTarget> AudioEngine::resolveModulationTarget(const ParameterAutomation::Target & target)
{
    for (auto && cached : m_modulationTargetCache) {
        if (cached.target == target) {
            if (auto resolved = cached.resolved.lock(); resolved) {
                return resolved;
            }
            break;
        }
    }

    std::shared_ptr<ParameterAutomationTarget> resolved;
    if (target.owner == ParameterAutomation::Target::Owner::Device) {
        for (auto && [slot, device] : m_devices) {
            if (device && device->uuid() == target.ownerId) {
                resolved = device;
                break;
            }
        }
    } else {
        const auto search = [&target, &resolved](const EffectRack & rack) {
            for (size_t i = 0; i < rack.effectCount() && !resolved; i++) {
                if (const auto effect = rack.effect(i); effect && effect->id() == target.ownerId) {
                    resolved = effect;
                }
            }
        };
        search(*m_insertEffectRack);
        search(*m_sendEffectRack);
        for (auto && chain : m_sendChainRacks) {
            search(*chain);
        }
        for (auto && [slot, device] : m_devices) {
            if (device && !resolved) {
                for (auto && rack : device->effectRacks()) {
                    search(rack.get());
                }
            }
        }
    }

    if (resolved) {
        const auto cached = std::ranges::find_if(m_modulationTargetCache, [&target](auto && entry) { return entry.target == target; });
        if (cached != m_modulationTargetCache.end()) {
            cached->resolved = resolved;
        } else {
            m_modulationTargetCache.push_back({ target, resolved });
        }
    }
    return resolved;
}

void AudioEngine::applyMidiStep(const Device * sourceDevice, const ModulationSource::Step & step)
{
    const auto sent = std::ranges::find_if(m_sentMidi, [&](auto && entry) { return entry.device == sourceDevice && entry.slot == step.slot && entry.target.isSameDestination(step.target); });
    // Let go of: a controller has no setting to return to, so it stays where it was last sent, but
    // a pitch bend goes back to its centre
    if (!step.mode) {
        if (sent != m_sentMidi.end()) {
            centrePitchBend(sent->target, sent->value, step.frame);
            m_sentMidi.erase(sent);
        }
        return;
    }
    const auto address = step.target.midiAddress();
    if (!address) {
        return;
    }
    // The bottom of the source's swing to its top, whatever the modulation mode: Min and Max
    // say how far it goes, so there is no setting for it to swing around
    const auto value = step.target.midiValue((std::clamp(step.source, -1.0, 1.0) + 1.0) * 0.5);
    if (sent != m_sentMidi.end()) {
        if (sent->value == value && sent->target == step.target) {
            return;
        }
        sent->value = value;
        sent->target = step.target;
    } else {
        m_sentMidi.push_back({ sourceDevice, step.slot, step.target, value });
    }
    sendMidi(step.target, *address, value, step.frame);
}

void AudioEngine::sendMidi(const ParameterAutomation::Target & target, const ParameterAutomation::Target::MidiAddress & address, double value, uint64_t frame)
{
    const auto controller = address.message == ParameterAutomation::Target::MidiMessage::Cc ? std::optional { address.controller } : std::nullopt;
    for (auto && [slot, device] : m_devices) {
        if (device && device->name() == target.ownerId) {
            Device::ScheduledModulation modulation;
            modulation.frame = frame;
            modulation.midi = Device::ScheduledModulation::Midi { controller, value, address.channel };
            device->scheduleModulation(modulation);
            return;
        }
    }
    // External gear is not part of a render
    if (!m_isExclusive.load()) {
        m_midiOutput.push(target.ownerId, address.channel, controller, value);
    }
}

void AudioEngine::centrePitchBend(const ParameterAutomation::Target & target, double lastSent, uint64_t frame)
{
    if (const auto address = target.midiAddress(); address && address->message == ParameterAutomation::Target::MidiMessage::PitchBend) {
        if (lastSent != 0.0) {
            sendMidi(target, *address, 0.0, frame);
        }
    }
}

MidiOutputQueue & AudioEngine::midiOutput()
{
    return m_midiOutput;
}

void AudioEngine::releaseModulationsOf(const Device * device)
{
    std::erase_if(m_sentMidi, [this, device](auto && sent) {
        if (sent.device != device) {
            return false;
        }
        // Not a render's frame: the device is leaving now
        centrePitchBend(sent.target, sent.value, 0);
        return true;
    });
    for (auto && active : m_activeModulations) {
        if (active.device == device) {
            if (const auto target = resolveModulationTarget(active.target); target) {
                target->clearParameterModulation(active.target.parameter, { active.device, active.slot });
            }
        }
    }
    std::erase_if(m_activeModulations, [device](auto && active) { return active.device == device; });
}

void AudioEngine::evaluateModulation(const AudioContext & context)
{
    m_modulationSteps.clear();
    m_modulationSources.clear();
    for (auto && [slot, device] : m_devices) {
        if (const auto source = dynamic_cast<ModulationSource *>(device.get()); source) {
            m_modulationSources.push_back({ device.get(), m_modulationSteps.size() });
            source->evaluate(context.startFrame, context.frameCount, static_cast<double>(context.sampleRate), context.bpm, m_modulationSteps);
        }
    }
    if (m_modulationSteps.empty()) {
        return;
    }

    m_effectModulationSteps.clear();
    for (size_t source = 0; source < m_modulationSources.size(); source++) {
        const auto sourceDevice = m_modulationSources.at(source).first;
        const size_t begin = m_modulationSources.at(source).second;
        const size_t end = source + 1 < m_modulationSources.size() ? m_modulationSources.at(source + 1).second : m_modulationSteps.size();
        for (size_t i = begin; i < end; i++) {
            const auto & step = m_modulationSteps.at(i);
            if (step.target.owner == ParameterAutomation::Target::Owner::Midi) {
                applyMidiStep(sourceDevice, step);
                continue;
            }
            const auto target = resolveModulationTarget(step.target);
            if (!target) {
                continue;
            }
            const auto active = std::ranges::find_if(m_activeModulations, [&](auto && entry) { return entry.device == sourceDevice && entry.slot == step.slot && entry.target == step.target; });
            if (!step.mode) {
                if (active != m_activeModulations.end()) {
                    m_activeModulations.erase(active);
                }
            } else if (active == m_activeModulations.end()) {
                m_activeModulations.push_back({ sourceDevice, step.slot, step.target });
            }
            // A clear goes the same way as a step, in order with them: cleared at once, it would be
            // undone by a step queued earlier in the same block that is applied only as it renders
            if (step.target.owner == ParameterAutomation::Target::Owner::Device) {
                if (const auto device = dynamic_cast<Device *>(target.get()); device) {
                    device->scheduleModulation({ step.frame, &step.target.parameter, { sourceDevice, step.slot }, step.mode, step.source, step.depth, std::nullopt });
                }
            } else {
                // An effect runs once per block, so only the last step of each slot on each target
                // is worth syncing. Per target, so a slot's let-go of its old target is not lost.
                const auto previous = std::ranges::find_if(m_effectModulationSteps, [&](auto && entry) {
                    const auto & other = m_modulationSteps.at(entry.first);
                    return entry.second == sourceDevice && other.slot == step.slot && other.target == step.target;
                });
                if (previous != m_effectModulationSteps.end()) {
                    previous->first = i;
                } else {
                    m_effectModulationSteps.push_back({ i, sourceDevice });
                }
            }
        }
    }
    for (auto && [index, sourceDevice] : m_effectModulationSteps) {
        const auto & step = m_modulationSteps.at(index);
        if (const auto target = resolveModulationTarget(step.target); target) {
            if (step.mode) {
                target->applyParameterModulation(step.target.parameter, { sourceDevice, step.slot }, *step.mode, step.source, step.depth);
            } else {
                target->clearParameterModulation(step.target.parameter, { sourceDevice, step.slot });
            }
        }
    }
}

void AudioEngine::applyParameterChanges(uint64_t blockEndFrame)
{
    const std::lock_guard<std::mutex> lock { m_parameterChangesMutex };
    if (m_parameterChanges.empty()) {
        return;
    }
    // In the order queued, so that of two changes due in one block the later one wins
    for (auto && change : m_parameterChanges) {
        if (change.frame && *change.frame >= blockEndFrame) {
            continue;
        }
        if (const auto target = change.target.lock(); target && target->applyParameterAutomation(change.parameter, change.mode, change.value)) {
            const bool known = std::ranges::any_of(m_automatedTargets, [&target](auto && automated) { return automated.lock() == target; });
            if (!known) {
                m_automatedTargets.push_back(target);
            }
        }
    }
    std::erase_if(m_parameterChanges, [blockEndFrame](auto && change) {
        return !change.frame || *change.frame < blockEndFrame;
    });
}

void AudioEngine::process(AudioContext & context)
{
    std::lock_guard<std::mutex> lock { m_mutex };

    const auto callbackStarted = std::chrono::steady_clock::now();

    const uint32_t bufferSize = context.frameCount * 2;
    if (!bufferSize) {
        return;
    }

    // Stamped before anything renders and advanced once at the end, so every device in this block
    // sees the same start and a scheduled event lands on the frame it names no matter which lane
    // picked the device up.
    context.startFrame = m_framesRendered.load(std::memory_order_relaxed);
    applyParameterChanges(context.startFrame + context.frameCount);
    // Stamped here rather than by each backend: the RtAudio and JACK callbacks and the offline
    // render worker all build their context without one, and every context derived below -- each
    // device's, each send bus's -- copies this field.
    context.bpm = static_cast<double>(m_bpm.load());
    evaluateModulation(context);
    // Refresh the cached send-effects snapshot only when the rack actually changed, so the common
    // case avoids copying the vector (and bumping shared_ptr refcounts) under a lock every callback.
    if (const auto version = m_sendEffectRack->version(); version != m_sendEffectsVersion) {
        m_sendEffectsSnapshot = m_sendEffectRack->effects();
        m_sendEffectsVersion = version;
    }
    if (const auto version = m_insertEffectRack->version(); version != m_masterEffectsVersion) {
        m_masterEffectsSnapshot = m_insertEffectRack->effects();
        m_masterEffectsVersion = version;
        m_masterEffectActiveFlags.assign(m_masterEffectsSnapshot.size(), 1);
    }
    refreshSendChainSnapshots();
    auto & effects = m_sendEffectsSnapshot;
    const size_t sendCount = effects.size();
    const size_t laneCount = m_workerPool->laneCount();

    if (!m_isExclusive.load()) {
        detectCallbackScheduling();
    }

    // Offline rendering fans out its send effects: it has no deadline and only gains from the
    // throughput. Its devices deliberately do not -- see fanOutDevices below.
    // Real-time playback does so only when asked to, when the workers hold real-time scheduling,
    // and when the thread driving playback is itself real-time. That last condition matters as much
    // as the others: real-time workers above an ordinary callback thread preempt the very thread
    // waiting on them, which is heard as stuttering. Some backends — PulseAudio through RtAudio in
    // particular — do not give their callback thread real-time scheduling at all.
    const bool useWorkers = m_isExclusive.load() || (m_playbackThreadingEnabled.load() && callbackIsRealTime() && m_workerPool->hasRealTimeScheduling());

    ensureWorkBuffers(laneCount, bufferSize);
    ensureEffectWetBuffers(sendCount, bufferSize);
    ensureEffectActiveFlags(sendCount);

    if (m_sendBusBuffers.size() != sendCount) {
        m_sendBusBuffers.resize(sendCount);
    }

    for (auto & bus : m_sendBusBuffers) {
        if (bus.size() < bufferSize) {
            bus.resize(bufferSize, 0.0);
        }
        std::fill(bus.begin(), bus.begin() + bufferSize, 0.0);
    }

    // Sized before the device branch rather than inside it: the send buses and the master rack read
    // these spans too, and they run whether or not this project has a single device loaded. Left
    // inside, a span could still be describing an older, shorter block when an effect out there
    // came to read it.
    ensureDeviceOutputBuffers(bufferSize);

    if (!m_deviceSnapshot.empty()) {
        ensureDeviceActiveFlags(m_deviceSnapshot.size());
        ensureDeviceSendBuffers(m_deviceSnapshot.size(), sendCount, bufferSize);
        rebuildProcessingGraph();
        updateSoloSilencedState();

        const size_t requiredSends = m_deviceSnapshot.size() * sendCount;
        if (m_deviceSendSnapshot.size() != requiredSends) {
            m_deviceSendSnapshot.resize(requiredSends, 0.0);
            m_deviceSendVersions.assign(m_deviceSnapshot.size(), 0);
        }
        if (sendCount > 0) {
            for (size_t deviceIndex = 0; deviceIndex < m_deviceSnapshot.size(); deviceIndex++) {
                const uint64_t version = m_deviceSnapshot[deviceIndex]->reverbSendsVersion();
                if (version != m_deviceSendVersions[deviceIndex]) {
                    m_deviceSnapshot[deviceIndex]->copyReverbSends(&m_deviceSendSnapshot[deviceIndex * sendCount], sendCount);
                    m_deviceSendVersions[deviceIndex] = version;
                }
            }
        }

        // Recomputed only when the topology changes; this is just a cheap safety guard so the
        // per-device lookup below can never index out of range on the audio thread.
        if (m_deviceDirectOutSnapshot.size() != m_deviceSnapshot.size()) {
            m_deviceDirectOutSnapshot.assign(m_deviceSnapshot.size(), 1);
        }

        // Fanning out costs the same whether or not the workers find anything to do: they are woken
        // and have to be waited for either way, and the handshake spins on both sides. With at most
        // one device actually producing audio there is nothing to overlap, so the work is cheaper
        // done in place. That is also what keeps the workers off the CPU between songs: a stopped
        // song leaves every device silent, and the callback keeps running to stay ready.
        size_t activeDeviceCount = 0;
        for (size_t i = 0; i < m_deviceSnapshot.size(); i++) {
            if (m_deviceSnapshot[i]->hasActiveAudio() || m_deviceSnapshot[i]->hasActiveAudioClips() || m_deviceActiveFlags[i]) {
                activeDeviceCount++;
            }
        }
        // Per-device output and send buffers eliminate non-associative cross-lane reduction: both
        // serial and threaded execution accumulate every device identically in deterministic slot
        // order, producing 0 ULP identical results offline regardless of thread count.
        const bool fanOutDevices = useWorkers && activeDeviceCount > 1;

        DeviceProcessContext deviceContext {
            &m_deviceSnapshot,
            &m_workBuffers,
            &m_deviceActiveFlags,
            &m_deviceRanFlags,
            &m_deviceSendSnapshot,
            &m_deviceDirectOutSnapshot,
            &m_deviceSlotSnapshot,
            &m_deviceOutputBuffers,
            std::span<const std::span<const double>>(m_deviceOutputBufferSpans),
            &m_deviceDirectSendBuffers,
            &m_deviceDirectSendSpans,
            &m_deviceDirectSendActiveFlags,
            nullptr,
            sendCount,
            context.frameCount,
            context.sampleRate,
            bufferSize,
            context.bpm,
            context.oversampleFactor,
            context.offline,
            m_measureDeviceOutputsOffline.load(std::memory_order_relaxed),
            context.startFrame
        };

        const size_t deviceCount = m_deviceSnapshot.size();
        const size_t dagNodeCount = deviceCount - m_dagCycleNodes.size();
        if (fanOutDevices && dagNodeCount > 0) {
            if (dagNodeCount > 1 && m_dagInitialReady.size() > 1) {
                const size_t acyclicLayerCount = m_processingLayers.size() - (m_dagCycleNodes.empty() ? 0 : 1);
                for (size_t layerOffset = acyclicLayerCount; layerOffset > 0; layerOffset--) {
                    for (const size_t u : m_processingLayers[layerOffset - 1]) {
                        double maxChildCost = 0.0;
                        for (const size_t v : m_dagDependents[u]) {
                            maxChildCost = std::max(maxChildCost, m_dagCriticalCost[v]);
                        }
                        m_dagCriticalCost[u] = m_deviceCostNs[u] + maxChildCost;
                    }
                }
                std::sort(m_dagInitialReady.begin(), m_dagInitialReady.end(), [this](size_t a, size_t b) {
                    if (m_dagCriticalCost[a] != m_dagCriticalCost[b]) {
                        return m_dagCriticalCost[a] > m_dagCriticalCost[b];
                    }
                    return a < b;
                });
            }

            for (size_t i = 0; i < deviceCount; i++) {
                m_dagRemainingDeps[i].store(m_dagInitialInDegree[i], std::memory_order_relaxed);
            }
            const size_t initialReadyCount = m_dagInitialReady.size();
            for (size_t i = 0; i < initialReadyCount; i++) {
                m_dagReadyQueue[i].store(m_dagInitialReady[i], std::memory_order_relaxed);
            }
            for (size_t i = initialReadyCount; i < dagNodeCount; i++) {
                m_dagReadyQueue[i].store(InvalidDagNode, std::memory_order_relaxed);
            }

            DagSchedulerState dagState {};
            dagState.pushCursor.store(initialReadyCount, std::memory_order_relaxed);
            dagState.popCursor.store(0, std::memory_order_relaxed);
            dagState.remainingNodes.store(dagNodeCount, std::memory_order_relaxed);
            dagState.dependents = &m_dagDependents;
            dagState.remainingDeps = m_dagRemainingDeps.get();
            dagState.readyQueue = m_dagReadyQueue.get();
            dagState.deviceCostNs = &m_deviceCostNs;
            dagState.measureCost = true;
            deviceContext.dag = &dagState;

            const size_t participantCount = std::min(laneCount, dagNodeCount);
            m_workerPool->run(participantCount, &deviceContext, processDeviceDagWorker);

            for (const size_t nodeIndex : m_dagCycleNodes) {
                processDeviceTask(&deviceContext, nodeIndex, 0);
            }
        } else {
            for (const auto & layer : m_processingLayers) {
                for (const size_t nodeIndex : layer) {
                    processDeviceTask(&deviceContext, nodeIndex, 0);
                }
            }
        }

        // Deterministic slot-ordered reduction into the main output and global send buses.
        double * __restrict masterOut = context.buffer.data();
        for (size_t d = 0; d < deviceCount; d++) {
            if (!m_deviceRanFlags[d]) {
                continue;
            }
            if (m_deviceDirectOutSnapshot[d] != 0 && m_deviceActiveFlags[d] != 0) {
                const size_t slotIndex = m_deviceSlotSnapshot[d];
                const double * __restrict devOut = m_deviceOutputBuffers[slotIndex].data();
                for (uint32_t i = 0; i < bufferSize; i++) {
                    masterOut[i] += devOut[i];
                }
            }
            for (size_t sendIndex = 0; sendIndex < sendCount; sendIndex++) {
                if (!m_deviceDirectSendActiveFlags[d * sendCount + sendIndex]) {
                    continue;
                }
                const double * __restrict src = m_deviceDirectSendBuffers[d][sendIndex].data();
                double * __restrict sendBus = m_sendBusBuffers[sendIndex].data();
                for (uint32_t i = 0; i < bufferSize; i++) {
                    sendBus[i] += src[i];
                }
            }
        }
    }

    // A bus is worth running when it has an effect of its own or a chain to put the bus through.
    // Bypassing the send rack takes the chains with it: they are the tail of its buses, not racks of
    // their own, so leaving them running would turn the bypass into a way of hearing them alone.
    const auto busHasWork = [this, &effects](size_t busIndex) {
        return effects[busIndex] != nullptr || (busIndex < m_sendChainSnapshots.size() && !m_sendChainSnapshots[busIndex].empty());
    };
    if (m_sendEffectRack->enabled() && std::ranges::any_of(std::views::iota(size_t { 0 }, sendCount), busHasWork)) {
        if (m_sendBusHasSignal.size() != sendCount) {
            m_sendBusHasSignal.assign(sendCount, 0);
        }
        // A send whose bus is quiet and whose tail has run out is skipped, so the dispatch counts
        // only the ones that will really run. A reverb tail keeps its send alive well past the last
        // note, which is exactly when this matters.
        size_t activeSendCount = 0;
        for (size_t i = 0; i < sendCount; i++) {
            m_sendBusHasSignal[i] = bufferContainsSignal(m_sendBusBuffers[i], bufferSize) ? 1 : 0;
            const auto busUnsettled = [this, &effects](size_t index) {
                const auto holding = [](const EffectRack::EffectS & candidate) {
                    return candidate && candidate->enabled() && !candidate->isSettled();
                };
                if (holding(effects[index])) {
                    return true;
                }
                return index < m_sendChainSnapshots.size() && std::ranges::any_of(m_sendChainSnapshots[index], holding);
            };
            if (busHasWork(i) && (m_sendBusHasSignal[i] || m_effectActiveFlags[i] || busUnsettled(i))) {
                activeSendCount++;
            }
        }

        EffectProcessContext effectContext {
            &effects,
            &m_sendChainSnapshots,
            &m_sendBusBuffers,
            &m_effectWetBuffers,
            &m_effectActiveFlags,
            &m_sendBusHasSignal,
            std::span<const std::span<const double>>(m_deviceOutputBufferSpans),
            context.frameCount,
            context.sampleRate,
            context.bpm,
            context.oversampleFactor,
            context.offline
        };
        if (useWorkers && activeSendCount > 1) {
            m_workerPool->run(sendCount, &effectContext, processEffectTask);
        } else {
            for (size_t taskIndex = 0; taskIndex < sendCount; taskIndex++) {
                processEffectTask(&effectContext, taskIndex, 0);
            }
        }

        // Solo on a send effect is the return's, as on a return track: the master plays only the
        // soloed returns, while every device still feeds every send. Not the chain effects': they
        // are inserts on the return, and their Solo passes only what they add to it.
        const auto soloed = [&effects](size_t busIndex) {
            const auto & candidate = effects[busIndex];
            return candidate && candidate->enabled() && candidate->solo();
        };
        const bool anySoloed = std::ranges::any_of(std::views::iota(size_t { 0 }, sendCount), soloed);
        if (anySoloed) {
            std::fill(context.buffer.begin(), context.buffer.begin() + bufferSize, 0.0);
        }
        for (size_t busIndex = 0; busIndex < sendCount && busIndex < m_effectWetBuffers.size(); busIndex++) {
            const bool audible { !anySoloed || soloed(busIndex) };
            if (!context.offline && busIndex < m_sendOutputMeters.size() && m_sendOutputMeters[busIndex]) {
                const bool activeBus { audible && m_effectActiveFlags[busIndex] && m_effectWetBuffers[busIndex].size() >= bufferSize };
                m_sendOutputMeters[busIndex]->write(activeBus ? m_effectWetBuffers[busIndex].data() : nullptr, context.frameCount, context.sampleRate);
            }
            if (!audible) {
                continue;
            }
            const auto & wetBuffer = m_effectWetBuffers[busIndex];
            for (uint32_t i = 0; i < bufferSize; i++) {
                context.buffer[i] += wetBuffer[i];
            }
        }
    } else {
        for (size_t i = 0; i < sendCount; i++) {
            if (m_effectActiveFlags[i]) {
                std::fill(m_effectWetBuffers[i].begin(), m_effectWetBuffers[i].begin() + bufferSize, 0.0);
                m_effectActiveFlags[i] = 0;
            }
            if (!context.offline && i < m_sendOutputMeters.size() && m_sendOutputMeters[i]) {
                m_sendOutputMeters[i]->write(nullptr, context.frameCount, context.sampleRate);
            }
        }
    }

    // The master rack is an insert rack like any other and gets the same side chain sources. The
    // context handed in by the backend carries none, so they are put in place here, after every
    // device and every send bus has been rendered into them.
    context.deviceOutputBuffers = std::span<const std::span<const double>>(m_deviceOutputBufferSpans);
    if (m_insertEffectRack->enabled()) {
        const size_t masterLimit { m_masterRackProcessLimit ? std::min(*m_masterRackProcessLimit, m_masterEffectsSnapshot.size()) : m_masterEffectsSnapshot.size() };
        bool hasSignal { context.offline || bufferContainsSignal(context.buffer, bufferSize) };
        for (size_t i = 0; i < masterLimit; i++) {
            const auto & effect = m_masterEffectsSnapshot[i];
            if (!effect || !effect->enabled()) {
                m_masterEffectActiveFlags[i] = 0;
                continue;
            }

            effect->ensureSampleRate(context.sampleRate);
            const bool inputHadSignal { hasSignal };
            if (!hasSignal && !m_masterEffectActiveFlags[i] && effect->isIdle() && !sideChainIsFeeding(effect, context.deviceOutputBuffers, bufferSize)) {
                continue;
            }

            effect->setSendMode(false);
            effect->process(context);
            if (!context.offline) {
                hasSignal = bufferContainsSignal(context.buffer, bufferSize);
                m_masterEffectActiveFlags[i] = (inputHadSignal || hasSignal) ? 1 : 0;
            }
        }
    } else {
        std::fill(m_masterEffectActiveFlags.begin(), m_masterEffectActiveFlags.end(), 0);
    }

    if (!context.offline) {
        m_masterOutputMeter.write(context.buffer.data(), context.frameCount, context.sampleRate);
        m_masterStereoMeter.write(context.buffer.data(), context.frameCount, context.sampleRate);
        m_masterClipDetector.write(context.buffer.data(), context.sampleRate ? context.frameCount : 0);
    }

    // After the master rack, so nothing shapes the click and no device meters see it, and never
    // while rendering offline: the click is a reference for whoever is playing, not part of the song,
    // and it has no business in an exported file.
    if (!m_isExclusive.load()) {
        m_metronome.setBpm(context.bpm);
        m_metronome.render(context.buffer, context.frameCount, context.sampleRate, context.startFrame);
    }

    // Whole-callback load. Over 100% is what the listener hears as a dropout, so the meter counts
    // those separately.
    m_loadMeter.addBlock(std::chrono::steady_clock::now() - callbackStarted,
                         static_cast<double>(context.frameCount) / context.sampleRate);

    m_framesRendered.store(context.startFrame + context.frameCount, std::memory_order_release);

    // Published last, so that a reader which gets a settled anchor is looking at a block that has
    // been rendered rather than one that is still being written into.
    const auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(callbackStarted.time_since_epoch()).count();
    if (m_previousBlockNanoseconds) {
        // Decayed rather than held forever, so that a backend which stops bursting is believed
        // again within a second or so instead of being punished for what it used to do.
        const auto gap = nanoseconds - m_previousBlockNanoseconds;
        m_maxBlockGapNanoseconds = std::max(gap, m_maxBlockGapNanoseconds - m_maxBlockGapNanoseconds / 64);
    }
    m_previousBlockNanoseconds = nanoseconds;

    m_frameAnchorSequence.fetch_add(1, std::memory_order_release);
    m_frameAnchor.frame = context.startFrame;
    m_frameAnchor.nanoseconds = nanoseconds;
    m_frameAnchor.sampleRate = context.sampleRate;
    m_frameAnchor.blockFrames = context.frameCount;
    m_frameAnchor.maxBlockGapNanoseconds = m_maxBlockGapNanoseconds;
    m_frameAnchor.running = true;
    m_frameAnchorSequence.fetch_add(1, std::memory_order_release);
}

AudioEngine::FrameAnchor AudioEngine::frameAnchor() const
{
    // Two reads around the same even sequence number, so the anchor never comes back half from one
    // block and half from the next. The audio thread is never made to wait for this.
    for (int attempt = 0; attempt < 8; attempt++) {
        const auto before = m_frameAnchorSequence.load(std::memory_order_acquire);
        if (before % 2) {
            continue; // Mid-write
        }
        const FrameAnchor anchor = m_frameAnchor;
        if (m_frameAnchorSequence.load(std::memory_order_acquire) == before) {
            return anchor;
        }
    }
    return {};
}

uint64_t AudioEngine::framesRendered() const
{
    return m_framesRendered.load(std::memory_order_acquire);
}

LoadMeter & AudioEngine::loadMeter()
{
    return m_loadMeter;
}

const LoadMeter & AudioEngine::loadMeter() const
{
    return m_loadMeter;
}

void AudioEngine::prime(uint32_t sampleRate, uint8_t oversampleFactor)
{
    if (sampleRate == 0) {
        return;
    }

    std::lock_guard<std::mutex> lock { m_mutex };

    constexpr uint32_t PrimeFrames { 256 };
    const size_t totalSamples { static_cast<size_t>(PrimeFrames) * 2 };
    std::vector<double> silentBuffer(totalSamples, 0.0);
    std::vector<std::span<const double>> silentDeviceOutputs(Constants::deviceRackSize(), std::span<const double>(silentBuffer));
    const size_t sendCount = m_sendEffectRack->effectCount();
    std::vector<std::vector<double>> silentSendBufs(sendCount, std::vector<double>(totalSamples, 0.0));
    std::vector<std::span<double>> silentSendSpans;
    silentSendSpans.reserve(sendCount);
    for (auto & buf : silentSendBufs) {
        silentSendSpans.emplace_back(buf.data(), buf.size());
    }

    const double currentBpm = static_cast<double>(m_bpm.load());
    for (const auto & [slot, device] : m_devices) {
        if (!device) {
            continue;
        }
        std::fill(silentBuffer.begin(), silentBuffer.end(), 0.0);
        for (auto & buf : silentSendBufs) {
            std::fill(buf.begin(), buf.end(), 0.0);
        }
        AudioContext deviceContext { std::span<double>(silentBuffer), PrimeFrames, sampleRate, currentBpm, silentDeviceOutputs, oversampleFactor, true, 0, silentSendSpans };
        deviceContext.priming = true;
        device->primeAudio(deviceContext);
    }

    const auto sendEffects = m_sendEffectRack->effects();
    for (const auto & effect : sendEffects) {
        if (!effect || !effect->enabled()) {
            continue;
        }
        std::fill(silentBuffer.begin(), silentBuffer.end(), 0.0);
        effect->setSampleRate(sampleRate);
        effect->setBpm(static_cast<float>(currentBpm));
        effect->setSendMode(true);
        AudioContext sendContext { std::span<double>(silentBuffer), PrimeFrames, sampleRate, currentBpm, silentDeviceOutputs, oversampleFactor, true, 0 };
        sendContext.priming = true;
        effect->process(sendContext);
    }

    for (const auto & chain : m_sendChainRacks) {
        if (!chain || !chain->enabled() || !chain->hasEffects()) {
            continue;
        }
        std::fill(silentBuffer.begin(), silentBuffer.end(), 0.0);
        AudioContext chainContext { std::span<double>(silentBuffer), PrimeFrames, sampleRate, currentBpm, silentDeviceOutputs, oversampleFactor, true, 0 };
        chainContext.priming = true;
        chain->processInPlace(chainContext);
    }

    std::fill(silentBuffer.begin(), silentBuffer.end(), 0.0);
    AudioContext masterContext { std::span<double>(silentBuffer), PrimeFrames, sampleRate, currentBpm, silentDeviceOutputs, oversampleFactor, true, 0 };
    masterContext.priming = true;
    if (m_masterRackProcessLimit) {
        m_insertEffectRack->processInPlaceRange(masterContext, 0, *m_masterRackProcessLimit);
    } else {
        m_insertEffectRack->processInPlace(masterContext);
    }
}

void AudioEngine::reset()
{
    std::lock_guard<std::mutex> lock { m_mutex };
    // Compute active solo states first so resetAudio() snaps m_muteGain cleanly before block 0
    rebuildProcessingGraph();
    updateSoloSilencedState();
    for (auto const & [index, device] : m_devices) {
        if (device) {
            device->resetAudio();
        }
    }
    m_sendEffectRack->reset();
    m_insertEffectRack->reset();
    for (auto & chain : m_sendChainRacks) {
        chain->reset();
    }

    std::fill(m_deviceActiveFlags.begin(), m_deviceActiveFlags.end(), 0);
    std::fill(m_deviceRanFlags.begin(), m_deviceRanFlags.end(), 0);
    std::fill(m_deviceDirectSendActiveFlags.begin(), m_deviceDirectSendActiveFlags.end(), 0);
    std::fill(m_effectActiveFlags.begin(), m_effectActiveFlags.end(), 0);
    std::fill(m_masterEffectActiveFlags.begin(), m_masterEffectActiveFlags.end(), 0);
    for (auto & meter : m_sendOutputMeters) {
        if (meter) {
            meter->reset();
        }
    }
    m_masterOutputMeter.reset();
    m_masterStereoMeter.reset();
    m_masterClipDetector.clear();
}

void AudioEngine::clear()
{
    std::lock_guard<std::mutex> lock { m_mutex };
    for (auto const & [index, device] : m_devices) {
        if (device) {
            releaseModulationsOf(device.get());
            device->resetAudio();
        }
    }
    m_modulationTargetCache.clear();
    m_devices.clear();
    rebuildDeviceSnapshot();
    m_sendEffectRack->reset();
    m_insertEffectRack->reset();

    // Also clear the actual effects to ensure a fresh state for "New Project"
    for (size_t i = 0; i < m_sendEffectRack->effectCount(); i++) {
        m_sendEffectRack->setEffect(i, nullptr);
    }
    for (size_t i = 0; i < m_insertEffectRack->effectCount(); i++) {
        m_insertEffectRack->setEffect(i, nullptr);
    }
    for (auto & chain : m_sendChainRacks) {
        chain->reset();
        chain->clear();
        chain->setEnabled(true);
    }

    std::fill(m_deviceActiveFlags.begin(), m_deviceActiveFlags.end(), 0);
    std::fill(m_deviceRanFlags.begin(), m_deviceRanFlags.end(), 0);
    std::fill(m_deviceDirectSendActiveFlags.begin(), m_deviceDirectSendActiveFlags.end(), 0);
    std::fill(m_effectActiveFlags.begin(), m_effectActiveFlags.end(), 0);
    std::fill(m_masterEffectActiveFlags.begin(), m_masterEffectActiveFlags.end(), 0);
    for (auto & meter : m_sendOutputMeters) {
        if (meter) {
            meter->reset();
        }
    }
    m_masterOutputMeter.reset();
    m_masterStereoMeter.reset();
    m_masterClipDetector.clear();
}

float AudioEngine::bpm() const
{
    return m_bpm.load();
}

Metronome & AudioEngine::metronome()
{
    return m_metronome;
}

const Metronome & AudioEngine::metronome() const
{
    return m_metronome;
}

void AudioEngine::setIsExclusive(bool exclusive)
{
    m_isExclusive = exclusive;
}

void AudioEngine::detectCallbackScheduling()
{
    if (m_callbackPolicy.load(std::memory_order_acquire) >= 0) {
        return;
    }
    int policy = 0;
    sched_param parameters {};
    if (pthread_getschedparam(pthread_self(), &policy, &parameters) != 0) {
        return;
    }
    m_callbackPriority.store(parameters.sched_priority, std::memory_order_release);
    m_callbackPolicy.store(policy, std::memory_order_release);
    juzzlin::L(TAG).info() << "Playback thread scheduling: policy " << policy
                           << " (" << (policy == SCHED_FIFO ? "FIFO" : policy == SCHED_RR ? "RR"
                                                                                          : "not real-time")
                           << "), priority " << parameters.sched_priority;
}

bool AudioEngine::callbackIsRealTime() const
{
    const int policy = m_callbackPolicy.load(std::memory_order_acquire);
    return policy == SCHED_FIFO || policy == SCHED_RR;
}

void AudioEngine::prepare(uint32_t frameCount)
{
    const uint32_t bufferSize = frameCount * 2;
    if (!bufferSize) {
        return;
    }

    std::lock_guard<std::mutex> lock { m_mutex };

    const size_t sendCount = m_sendEffectRack->effectCount();
    ensureWorkBuffers(m_workerPool->laneCount(), bufferSize);
    ensureEffectWetBuffers(sendCount, bufferSize);
    ensureEffectActiveFlags(sendCount);
    ensureDeviceOutputBuffers(bufferSize);
    ensureDeviceActiveFlags(m_deviceSnapshot.size());
    ensureDeviceSendBuffers(m_deviceSnapshot.size(), sendCount, bufferSize);

    if (m_sendBusBuffers.size() != sendCount) {
        m_sendBusBuffers.resize(sendCount);
    }
    for (auto & bus : m_sendBusBuffers) {
        if (bus.size() < bufferSize) {
            bus.resize(bufferSize, 0.0);
        }
    }

    juzzlin::L(TAG).info() << "Prepared engine buffers for " << frameCount << " frames";
}

void AudioEngine::setCallbackRealTimePriority(int priority)
{
    if (priority <= 0) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock { m_mutex };
        m_callbackPriority.store(priority, std::memory_order_release);
        m_callbackPolicy.store(SCHED_FIFO, std::memory_order_release);
    }
    juzzlin::L(TAG).info() << "Backend reported callback real-time priority " << priority;
    // Re-size the workers against it: they were started against a guess.
    applyWorkerPriority();
}

void AudioEngine::applyWorkerPriority()
{
    std::lock_guard<std::mutex> lock { m_mutex };
    // Strictly below the thread driving playback, so the workers can never preempt the thread that
    // is waiting for them. Until that thread has been seen, assume the priority we ask the backend
    // for; a worker below the callback is safe either way, one above it stutters.
    const int callbackPriority = callbackIsRealTime() ? m_callbackPriority.load(std::memory_order_acquire)
                                                      : Constants::audioCallbackRealTimePriority();
    m_workerPool->setRealTimePriority(m_playbackThreadingEnabled.load() ? std::max(1, callbackPriority - 1) : 0);
}

void AudioEngine::setPlaybackThreadingEnabled(bool enabled)
{
    m_playbackThreadingEnabled = enabled;
    // Real-time scheduling is only asked for when playback needs it. Export does not: elevating
    // those workers would let a render preempt the UI and make the app unresponsive.
    applyWorkerPriority();
}

bool AudioEngine::playbackThreadingEnabled() const
{
    return m_playbackThreadingEnabled;
}

bool AudioEngine::supportsPlaybackThreading() const
{
    return callbackIsRealTime() && m_workerPool->hasRealTimeScheduling();
}

bool AudioEngine::isExclusive() const
{
    return m_isExclusive;
}

void AudioEngine::setPlaybackOversampleFactor(uint8_t factor)
{
    m_playbackOversampleFactor = factor;
}

uint8_t AudioEngine::playbackOversampleFactor() const
{
    return m_playbackOversampleFactor;
}

void AudioEngine::setFastRender(bool enabled)
{
    m_fastRender = enabled;
}

bool AudioEngine::fastRender() const
{
    return m_fastRender;
}

void AudioEngine::setMeasureDeviceOutputsOffline(bool enabled)
{
    m_measureDeviceOutputsOffline = enabled;
}

void AudioEngine::setMasterRackProcessLimit(std::optional<size_t> maxEffects)
{
    std::lock_guard<std::mutex> lock { m_mutex };
    m_masterRackProcessLimit = maxEffects;
}

bool AudioEngine::hasModulationSources() const
{
    std::lock_guard<std::mutex> lock { m_mutex };
    for (const auto & [slot, device] : m_devices) {
        if (device && dynamic_cast<const ModulationSource *>(device.get()) != nullptr) {
            return true;
        }
    }
    return false;
}

void AudioEngine::ensureWorkBuffers(size_t laneCount, uint32_t bufferSize)
{
    if (m_workBuffers.size() != laneCount) {
        m_workBuffers.resize(laneCount);
    }

    for (auto & workBuffer : m_workBuffers) {
        if (workBuffer.deviceBuffer.size() < bufferSize) {
            workBuffer.deviceBuffer.resize(bufferSize, 0.0);
        }
        if (workBuffer.preFaderBuffer.size() < bufferSize) {
            workBuffer.preFaderBuffer.resize(bufferSize, 0.0);
        }
    }
}

void AudioEngine::ensureDeviceSendBuffers(size_t deviceCount, size_t sendCount, uint32_t bufferSize)
{
    if (m_deviceDirectSendBuffers.size() != deviceCount) {
        m_deviceDirectSendBuffers.resize(deviceCount);
        m_deviceDirectSendSpans.resize(deviceCount);
    }
    const size_t flagCount = deviceCount * sendCount;
    if (m_deviceDirectSendActiveFlags.size() != flagCount) {
        m_deviceDirectSendActiveFlags.assign(flagCount, 0);
    }
    const bool spanSizeChanged = m_deviceSendSpanSize != bufferSize;
    for (size_t d = 0; d < deviceCount; d++) {
        auto & devSends = m_deviceDirectSendBuffers[d];
        auto & devSpans = m_deviceDirectSendSpans[d];
        bool spansStale = spanSizeChanged || devSpans.size() != sendCount;
        if (devSends.size() != sendCount) {
            devSends.resize(sendCount);
            spansStale = true;
        }
        for (size_t s = 0; s < sendCount; s++) {
            if (devSends[s].size() < bufferSize) {
                devSends[s].resize(bufferSize, 0.0);
                spansStale = true;
            }
        }
        if (spansStale) {
            devSpans.clear();
            devSpans.reserve(sendCount);
            for (auto & buf : devSends) {
                devSpans.emplace_back(buf.data(), bufferSize);
            }
        }
    }
    m_deviceSendSpanSize = bufferSize;
}

void AudioEngine::ensureEffectWetBuffers(size_t effectCount, uint32_t bufferSize)
{
    if (m_effectWetBuffers.size() != effectCount) {
        m_effectWetBuffers.resize(effectCount);
    }

    for (auto & buffer : m_effectWetBuffers) {
        if (buffer.size() < bufferSize) {
            buffer.resize(bufferSize, 0.0);
        }
    }
}

void AudioEngine::ensureEffectActiveFlags(size_t effectCount)
{
    if (m_effectActiveFlags.size() != effectCount) {
        m_effectActiveFlags.assign(effectCount, 0);
    }
}

void AudioEngine::ensureDeviceActiveFlags(size_t deviceCount)
{
    if (m_deviceActiveFlags.size() != deviceCount) {
        m_deviceActiveFlags.assign(deviceCount, 0);
    }
    if (m_deviceRanFlags.size() != deviceCount) {
        m_deviceRanFlags.assign(deviceCount, 0);
    }
}

} // namespace noteahead
