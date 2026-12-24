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

#include "drum_synth_device.hpp"
#include "../../../domain/devices/drum_voice_parameter_display.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/constants/song_keys.hpp"
#include "../../../common/utils.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"

#include "../../../domain/dsp/drum/clap_engine.hpp"

#include <cmath>
#include <numbers>

namespace noteahead {

using namespace DrumSynth;

void DrumSynthDevice::Voice::updateEffects()
{
    volumeEffect->setVolume(level);
    panningEffect->setPan(pan);
    lpf->setCutoff(lpfCutoff);
    hpf->setCutoff(hpfCutoff);
    // Parked at the end of its range a filter passes the signal through, so this is what turns the
    // second stage off rather than taking it out of the chain.
    lpfStage2->setCutoff(steepLpf ? lpfCutoff : 1.0f);
    hpfStage2->setCutoff(steepHpf ? hpfCutoff : 0.0f);
}

DrumSynthDevice::DrumSynthDevice(std::string name)
  : m_name { std::move(name) }
{
    initializeVoices();

    // 12 dB/oct, which is what the drum synth's voice filters have always been. One pair for the
    // kit rather than one per drum: a kit is mixed as a whole, and eleven of these would be eleven
    // more controls to explain for a choice nobody makes per instrument.
    //
    // One slope was shared by both filters when this was added. That name is kept as a legacy name
    // on the low pass, which is the filter it was really being used for.
    addParameter(Parameter { Constants::NahdXml::xmlKeyLpfSlope().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete, { Constants::NahdXml::xmlKeyFilterSlope().toStdString() } });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHpfSlope().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });

    for (int i { 0 }; i < NumVoices; i++) {
        addVoiceParameters(i);
    }

    DrumSynthDevice::syncParameters();
}

std::string DrumSynthDevice::name() const
{
    return m_name;
}

std::string DrumSynthDevice::category() const
{
    return Constants::NahdXml::xmlValueDrums().toStdString();
}

std::string DrumSynthDevice::typeName() const
{
    return Constants::drumSynthDeviceName().toStdString();
}

std::string DrumSynthDevice::typeIdString()
{
    return "a7f5a47e-4786-11f1-92b0-0b3f3bef9f74";
}

std::string DrumSynthDevice::typeId() const
{
    return typeIdString();
}

Device::AutomatableParameterList DrumSynthDevice::automatableParameters() const
{
    // Grouped by drum, so that each one is a target of its own instead of every drum in one list,
    // and in the order of the kit rather than of the keys
    const auto voiceOf = [](const std::string & key) {
        for (int voice = 0; voice < DrumSynth::NumVoices; voice++) {
            if (key.starts_with(DrumSynth::voiceId(voice) + "_")) {
                return voice;
            }
        }
        return DrumSynth::NumVoices;
    };
    auto list = Device::automatableParameters();
    for (auto && entry : list) {
        if (const auto voice = voiceOf(entry.key); voice < DrumSynth::NumVoices) {
            entry.groupName = DrumSynth::voiceName(voice).toStdString();
        }
    }
    std::ranges::stable_sort(list, {}, [&voiceOf](auto && entry) { return voiceOf(entry.key); });
    return list;
}

std::vector<MidiCcController> DrumSynthDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    std::vector<MidiCcController> list;

    list.push_back(faderMidiCcController());
    list.push_back({ static_cast<uint8_t>(Controller::PanMSB), "Pan" });

    using namespace DrumSynth;

    // Range 1: Voices 0-5
    for (int voice { 0 }; voice < NumVoicesRange1; voice++) {
        const uint8_t baseCc = CcStartRange1 + (voice * 3);
        const std::string voiceName = DrumSynth::voiceName(voice).toStdString();
        list.push_back({ baseCc, voiceName + " Pan" });
        list.push_back({ static_cast<uint8_t>(baseCc + 1), voiceName + " LPF" });
        list.push_back({ static_cast<uint8_t>(baseCc + 2), voiceName + " HPF" });
    }

    // Range 2: Voices 6-10
    for (int voice { 0 }; voice < NumVoicesRange2; voice++) {
        const uint8_t baseCc = CcStartRange2 + (voice * 3);
        const std::string voiceName = DrumSynth::voiceName(static_cast<int>(NumVoicesRange1) + voice).toStdString();
        list.push_back({ baseCc, voiceName + " Pan" });
        list.push_back({ static_cast<uint8_t>(baseCc + 1), voiceName + " LPF" });
        list.push_back({ static_cast<uint8_t>(baseCc + 2), voiceName + " HPF" });
    }

    return list;
}

bool DrumSynthDevice::supportsOctave() const
{
    return false;
}

std::optional<std::string> DrumSynthDevice::noteSoundName(uint8_t note) const
{
    for (int voice = 0; voice < DrumSynth::NumVoices; voice++) {
        if (m_voices.at(static_cast<size_t>(voice)).midiNote == note) {
            return DrumSynth::voiceName(voice).toStdString();
        }
    }
    return {};
}

void DrumSynthDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    using enum DrumSynth::MidiNote;

    // Hi-hat choking logic: Closed Hat or Pedal Hat chokes Open Hat
    if (note == static_cast<uint8_t>(ClosedHiHat) || note == static_cast<uint8_t>(PedalHiHat)) {
        m_voices[static_cast<int>(VoiceIndex::OpenHiHat)].engine->stop();
    }

    for (auto && voice : m_voices) {
        if (voice.midiNote == note) {
            const float vel { static_cast<float>(velocity) / 127.0f };
            voice.engine->trigger(vel);
            break;
        }
    }
}

void DrumSynthDevice::processDeviceMidiNoteOff(uint8_t /*note*/)
{
    // A drum is struck rather than held, so a note-off has nothing to end. And no hi-hat choke here: the closed and pedal hats choke the open one when they are struck, in
    // processDeviceMidiNoteOn(). A note-off can arrive after a new open hat has been struck, from
    // another column or a later line, and would cut that one short.
}

void DrumSynthDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t /*channel*/)
{
    using namespace MidiCcMapping;

    // Nothing here may emit while the lock is held: dataChanged() receivers read back from the
    // audio engine, whose callback takes the engine mutex before this one. parametersChanged() is
    // emitted below, once the lock is gone, and is what the dialog follows anyway.
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float val { static_cast<float>(value) / 127.0f };

            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            } else if (controller >= CcStartRange1 && controller < CcStartRange1 + (NumVoicesRange1 * 3)) {
                const int voiceIndex { (controller - CcStartRange1) / 3 };
                const int paramType { (controller - CcStartRange1) % 3 };
                if (paramType == 0)
                    changed |= automateVoiceParameter(voiceIndex, Constants::NahdXml::xmlKeyPan().toStdString(), val);
                else if (paramType == 1)
                    changed |= automateVoiceParameter(voiceIndex, Constants::NahdXml::xmlKeyCutoff().toStdString(), val);
                else if (paramType == 2)
                    changed |= automateVoiceParameter(voiceIndex, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), val);
            } else if (controller >= CcStartRange2 && controller < CcStartRange2 + (NumVoicesRange2 * 3)) {
                const int voiceIndex { NumVoicesRange1 + (controller - CcStartRange2) / 3 };
                const int paramType { (controller - CcStartRange2) % 3 };
                if (paramType == 0)
                    changed |= automateVoiceParameter(voiceIndex, Constants::NahdXml::xmlKeyPan().toStdString(), val);
                else if (paramType == 1)
                    changed |= automateVoiceParameter(voiceIndex, Constants::NahdXml::xmlKeyCutoff().toStdString(), val);
                else if (paramType == 2)
                    changed |= automateVoiceParameter(voiceIndex, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), val);
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void DrumSynthDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        voice.engine->stop();
    }
}

void DrumSynthDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const uint8_t oversampleFactor = clampOversampleFactor(context.oversampleFactor);
    const uint32_t oversampledRate = context.sampleRate * oversampleFactor;
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    for (auto && voice : m_voices) {
        voice.engine->setSampleRate(oversampledRate);
        voice.engine->setOversampleFactor(oversampleFactor);
        voice.lpf->setSampleRate(oversampledRate);
        voice.hpf->setSampleRate(oversampledRate);
        voice.lpfStage2->setSampleRate(oversampledRate);
        voice.hpfStage2->setSampleRate(oversampledRate);
    }

    const float blockBpm = static_cast<float>(context.bpm);
    const bool bpmChanged = std::abs(blockBpm - m_lastBpm) > 0.001f;
    m_lastBpm = blockBpm;

    for (int v = 0; v < NumVoices; v++) {
        auto & voice = m_voices.at(v);
        const uint64_t version = voice.effectRack.version();
        const bool rackChanged = version != voice.lastRackVersion;
        if (rackChanged) {
            voice.hasRack = voice.effectRack.hasEffects();
            voice.lastRackVersion = version;
        }
        if ((rackChanged || bpmChanged) && voice.hasRack) {
            voice.effectRack.setBpm(blockBpm);
        }
    }

    const size_t baseBufferSize = static_cast<size_t>(context.frameCount) * 2;
    const size_t oversampledSize = static_cast<size_t>(context.frameCount) * oversampleFactor * 2;
    if (m_oversampledBuffer.size() < oversampledSize) {
        m_oversampledBuffer.resize(oversampledSize);
    }
    std::fill(m_oversampledBuffer.begin(), m_oversampledBuffer.begin() + oversampledSize, 0.0f);

    // One scratch buffer per bus, but only while something is routed there from a direct
    // non-rack voice: rack voices run at base rate and feed send buses directly post-rack.
    const size_t sendBusCount = hasSendSources() ? context.sendBuses.size() : 0;
    if (m_sendOversampledBuffers.size() != sendBusCount) {
        m_sendOversampledBuffers.resize(sendBusCount);
        m_sendDecimators.resize(sendBusCount);
        m_sendBusRouted.assign(sendBusCount, 0);
    }
    for (size_t bus = 0; bus < sendBusCount; bus++) {
        bool routed = false;
        for (int v = 0; v < NumVoices; v++) {
            const auto & voice = m_voices.at(v);
            if (!voice.hasRack && bus < voice.sends.size() && voice.sends.at(bus) > 0.0f) {
                routed = true;
                break;
            }
        }
        if (!routed) {
            if (m_sendBusRouted[bus]) {
                m_sendDecimators[bus].first.reset();
                m_sendDecimators[bus].second.reset();
                m_sendBusRouted[bus] = 0;
            }
            continue;
        }
        m_sendBusRouted[bus] = 1;
        auto & sendBuffer = m_sendOversampledBuffers.at(bus);
        if (sendBuffer.size() < oversampledSize) {
            sendBuffer.resize(oversampledSize);
        }
        std::fill(sendBuffer.begin(), sendBuffer.begin() + oversampledSize, 0.0f);
    }
    auto & oversampledBuffer = m_oversampledBuffer;
    const float globalGain = linearGainInternal();
    const double panAngle = static_cast<double>(panInternal()) * std::numbers::pi * 0.5;
    const float panL = static_cast<float>(std::cos(panAngle));
    const float panR = static_cast<float>(std::sin(panAngle));
    const double tapGain = sendTap() == SendTap::PostFader ? faderGain() : 1.0;

    constexpr uint32_t ChunkFrames { 64 };
    std::array<float, ChunkFrames * 4> highBufL {};
    std::array<float, ChunkFrames * 4> highBufR {};
    std::array<float, ChunkFrames> outBufL {};
    std::array<float, ChunkFrames> outBufR {};
    bool hasAnyRackVoice = false;

    for (int v = 0; v < NumVoices; v++) {
        auto & voice = m_voices.at(v);
        const bool voiceActive = voice.engine->isActive();

        if (!voice.hasRack) {
            if (!voiceActive) {
                continue;
            }
            renderVoiceOversampled(voice, oversampledBuffer, &m_sendOversampledBuffers, context.frameCount, oversampleFactor);
            continue;
        }

        // Voices with insert racks still run when silent so sidechains, spectrum taps, tails, and
        // dynamic releases keep advancing. Racks run block-wise at base rate so sidechain buffers match.
        if (m_voiceOversampledBuffer.size() < oversampledSize) {
            m_voiceOversampledBuffer.resize(oversampledSize);
        }
        std::fill(m_voiceOversampledBuffer.begin(), m_voiceOversampledBuffer.begin() + oversampledSize, 0.0f);
        if (voiceActive) {
            renderVoiceOversampled(voice, m_voiceOversampledBuffer, nullptr, context.frameCount, oversampleFactor);
        }

        if (m_voiceBaseBuffer.size() < baseBufferSize) {
            m_voiceBaseBuffer.resize(baseBufferSize);
        }
        if (oversampleFactor == 1) {
            for (size_t k = 0; k < baseBufferSize; k++) {
                m_voiceBaseBuffer[k] = static_cast<double>(m_voiceOversampledBuffer[k]);
            }
        } else {
            uint32_t frameOffset = 0;
            while (frameOffset < context.frameCount) {
                const uint32_t chunk = std::min(ChunkFrames, context.frameCount - frameOffset);
                const uint32_t osCount = chunk * oversampleFactor;
                const float * __restrict src = m_voiceOversampledBuffer.data() + static_cast<size_t>(frameOffset) * oversampleFactor * 2;
                for (uint32_t j = 0; j < osCount; j++) {
                    highBufL[j] = src[j * 2];
                    highBufR[j] = src[j * 2 + 1];
                }
                voice.decimatorL.processBlock(highBufL.data(), outBufL.data(), chunk, oversampleFactor);
                voice.decimatorR.processBlock(highBufR.data(), outBufR.data(), chunk, oversampleFactor);
                double * __restrict dst = m_voiceBaseBuffer.data() + static_cast<size_t>(frameOffset) * 2;
                for (uint32_t j = 0; j < chunk; j++) {
                    dst[j * 2] = static_cast<double>(outBufL[j]);
                    dst[j * 2 + 1] = static_cast<double>(outBufR[j]);
                }
                frameOffset += chunk;
            }
        }

        AudioContext voiceContext {
            std::span<double>(m_voiceBaseBuffer.data(), baseBufferSize),
            context.frameCount,
            context.sampleRate,
            context.bpm,
            context.deviceOutputBuffers,
            oversampleFactor,
            context.offline,
            context.startFrame
        };
        voice.effectRack.processInPlace(voiceContext);

        for (size_t bus = 0; bus < sendBusCount && bus < voice.sends.size(); bus++) {
            const double level = static_cast<double>(voice.sends.at(bus));
            if (level <= 0.0) {
                continue;
            }
            const auto target = context.sendBuses[bus];
            if (context.sendBusOffset >= target.size()) {
                continue;
            }
            const size_t maxFrames = std::min<size_t>(context.frameCount, (target.size() - context.sendBusOffset) / 2);
            double * __restrict dst = target.data() + context.sendBusOffset;
            for (size_t j = 0; j < maxFrames; j++) {
                dst[j * 2] += m_voiceBaseBuffer[j * 2] * level * panL * tapGain;
                dst[j * 2 + 1] += m_voiceBaseBuffer[j * 2 + 1] * level * panR * tapGain;
            }
        }

        if (oversampleFactor == 1) {
            for (size_t k = 0; k < baseBufferSize; k++) {
                oversampledBuffer[k] += static_cast<float>(m_voiceBaseBuffer[k]);
            }
        } else {
            if (!hasAnyRackVoice) {
                if (m_rackVoicesMixBuffer.size() < baseBufferSize) {
                    m_rackVoicesMixBuffer.resize(baseBufferSize);
                }
                std::fill(m_rackVoicesMixBuffer.begin(), m_rackVoicesMixBuffer.begin() + baseBufferSize, 0.0f);
                hasAnyRackVoice = true;
            }
            for (size_t k = 0; k < baseBufferSize; k++) {
                m_rackVoicesMixBuffer[k] += static_cast<float>(m_voiceBaseBuffer[k]);
            }
        }
    }

    Utils::Dsp::fastTanhBlock(oversampledBuffer.data(), oversampledSize, globalGain);

    uint32_t frameOffset = 0;
    while (frameOffset < context.frameCount) {
        const uint32_t chunk = std::min(ChunkFrames, context.frameCount - frameOffset);
        const uint32_t osCount = chunk * oversampleFactor;
        const float * __restrict src = oversampledBuffer.data() + static_cast<size_t>(frameOffset) * oversampleFactor * 2;
        for (uint32_t j = 0; j < osCount; j++) {
            highBufL[j] = src[j * 2];
            highBufR[j] = src[j * 2 + 1];
        }
        m_downsamplerL.processBlock(highBufL.data(), outBufL.data(), chunk, oversampleFactor);
        m_downsamplerR.processBlock(highBufR.data(), outBufR.data(), chunk, oversampleFactor);
        double * __restrict dst = context.buffer.data() + static_cast<size_t>(frameOffset) * 2;
        for (uint32_t j = 0; j < chunk; j++) {
            dst[j * 2] += outBufL[j] * panL;
            dst[j * 2 + 1] += outBufR[j] * panR;
        }
        frameOffset += chunk;
    }

    if (oversampleFactor > 1 && hasAnyRackVoice) {
        Utils::Dsp::fastTanhBlock(m_rackVoicesMixBuffer.data(), baseBufferSize, globalGain);
        double * __restrict dst = context.buffer.data();
        for (uint32_t j = 0; j < context.frameCount; j++) {
            dst[j * 2] += static_cast<double>(m_rackVoicesMixBuffer[j * 2]) * panL;
            dst[j * 2 + 1] += static_cast<double>(m_rackVoicesMixBuffer[j * 2 + 1]) * panR;
        }
    }

    addSendContributions(context, oversampleFactor, panL, panR);
}

void DrumSynthDevice::renderVoiceOversampled(Voice & voice, std::vector<float> & targetBuffer, std::vector<std::vector<float>> * sendBuffers, uint32_t frameCount, uint8_t oversampleFactor)
{
    const size_t maxBus = sendBuffers ? std::min(sendBuffers->size(), voice.sends.size()) : 0;
    bool hasAnySend = false;
    for (size_t bus = 0; bus < maxBus; bus++) {
        if (voice.sends.at(bus) > 0.0f) {
            hasAnySend = true;
            break;
        }
    }

    for (uint32_t i = 0; i < frameCount; i++) {
        for (uint8_t os = 0; os < oversampleFactor; os++) {
            if (!voice.engine->isActive()) {
                continue;
            }

            float sample = voice.engine->nextSample();
            double l = sample;
            double r = sample;

            voice.lpf->process(l, r);
            voice.lpfStage2->process(l, r);
            voice.hpf->process(l, r);
            voice.hpfStage2->process(l, r);
            voice.volumeEffect->process(l, r);
            voice.panningEffect->process(l, r);

            const size_t outIdx = (static_cast<size_t>(i) * oversampleFactor + os) * 2;
            if (hasAnySend) {
                for (size_t bus = 0; bus < maxBus; bus++) {
                    const double level = static_cast<double>(voice.sends.at(bus));
                    if (level > 0.0) {
                        auto & sendBuffer = sendBuffers->at(bus);
                        sendBuffer[outIdx] += static_cast<float>(l * level);
                        sendBuffer[outIdx + 1] += static_cast<float>(r * level);
                    }
                }
            }

            targetBuffer[outIdx] += static_cast<float>(l);
            targetBuffer[outIdx + 1] += static_cast<float>(r);
        }
    }
}

void DrumSynthDevice::addSendContributions(AudioContext & context, uint8_t oversampleFactor, double panL, double panR)
{
    if (m_sendOversampledBuffers.empty()) {
        return;
    }

    // Post-fader sends follow the fader the engine is about to apply, as a device's own send does.
    const double tapGain = sendTap() == SendTap::PostFader ? faderGain() : 1.0;

    constexpr uint32_t ChunkFrames { 64 };
    std::array<float, ChunkFrames * 4> highBufL {};
    std::array<float, ChunkFrames * 4> highBufR {};
    std::array<float, ChunkFrames> outBufL {};
    std::array<float, ChunkFrames> outBufR {};

    for (size_t bus = 0; bus < m_sendOversampledBuffers.size() && bus < context.sendBuses.size(); bus++) {
        if (bus >= m_sendBusRouted.size() || !m_sendBusRouted[bus]) {
            continue;
        }
        const auto & sendBuffer = m_sendOversampledBuffers.at(bus);
        auto & [decimatorL, decimatorR] = m_sendDecimators.at(bus);
        const auto target = context.sendBuses[bus];
        if (context.sendBusOffset >= target.size()) {
            continue;
        }
        const size_t maxFrames = std::min<size_t>(context.frameCount, (target.size() - context.sendBusOffset) / 2);
        size_t frameOffset = 0;
        while (frameOffset < maxFrames) {
            const uint32_t chunk = std::min<uint32_t>(ChunkFrames, static_cast<uint32_t>(maxFrames - frameOffset));
            const uint32_t osCount = chunk * oversampleFactor;
            const float * __restrict src = sendBuffer.data() + frameOffset * oversampleFactor * 2;
            for (uint32_t j = 0; j < osCount; j++) {
                highBufL[j] = src[j * 2];
                highBufR[j] = src[j * 2 + 1];
            }
            decimatorL.processBlock(highBufL.data(), outBufL.data(), chunk, oversampleFactor);
            decimatorR.processBlock(highBufR.data(), outBufR.data(), chunk, oversampleFactor);
            double * __restrict dst = target.data() + context.sendBusOffset + frameOffset * 2;
            for (uint32_t j = 0; j < chunk; j++) {
                // Panned like the device's own output, so a voice sits in the same place in the bus as
                // it does in the mix.
                dst[j * 2] += static_cast<double>(outBufL[j]) * panL * tapGain;
                dst[j * 2 + 1] += static_cast<double>(outBufR[j]) * panR * tapGain;
            }
            frameOffset += chunk;
        }
    }
}

bool DrumSynthDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (const auto & voice : m_voices) {
        if (voice.engine->isActive()) {
            return true;
        }
    }
    return false;
}

bool DrumSynthDevice::insertEffectsSettled() const
{
    if (!Device::insertEffectsSettled()) {
        return false;
    }
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (const auto & voice : m_voices) {
        if (voice.effectRack.hasEffects() && !voice.effectRack.isSettled()) {
            return false;
        }
    }
    return true;
}

void DrumSynthDevice::sidechainDependencies(std::vector<size_t> & out) const
{
    Device::sidechainDependencies(out);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (const auto & voice : m_voices) {
        if (voice.effectRack.hasEffects()) {
            voice.effectRack.appendSidechainDependencies(out);
        }
    }
}

void DrumSynthDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
}

void DrumSynthDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        voice.engine->reset();
        voice.effectRack.reset();
        voice.decimatorL.reset();
        voice.decimatorR.reset();
        for (auto && filter : { voice.lpf.get(), voice.lpfStage2.get() }) {
            if (filter) {
                filter->reset();
            }
        }
        for (auto && filter : { voice.hpf.get(), voice.hpfStage2.get() }) {
            if (filter) {
                filter->reset();
            }
        }
    }
    m_downsamplerL.reset();
    m_downsamplerR.reset();
    for (auto && [left, right] : m_sendDecimators) {
        left.reset();
        right.reset();
    }
}

void DrumSynthDevice::primeAudio(AudioContext & context)
{
    Device::primeAudio(context);
    const uint8_t oversampleFactor = clampOversampleFactor(context.oversampleFactor);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        if (voice.effectRack.hasEffects()) {
            std::fill(context.buffer.begin(), context.buffer.end(), 0.0);
            voice.effectRack.setBpm(static_cast<float>(context.bpm));
            AudioContext voiceContext { context.buffer, context.frameCount, context.sampleRate, context.bpm, context.deviceOutputBuffers, oversampleFactor, context.offline, context.startFrame };
            voiceContext.priming = context.priming;
            voice.effectRack.processInPlace(voiceContext);
        }
    }
}

void DrumSynthDevice::serializeToXml(ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyVoices());
    for (int v = 0; v < NumVoices; v++) {
        if (m_voices.at(v).effectRack.hasEffects()) {
            writer.writeStartElement(Constants::NahdXml::xmlKeyVoice());
            writer.writeAttribute(Constants::NahdXml::xmlKeyIndex(), QString::number(v));
            writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
            m_voices.at(v).effectRack.serializeEffectsToXml(writer);
            writer.writeEndElement(); // InsertEffects
            writer.writeEndElement(); // Voice
        }
    }
    writer.writeEndElement(); // Voices

    writer.writeEndElement();
}

void DrumSynthDevice::deserializeFromXml(ProjectReader & reader)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        deserializeAttributesFromXml(reader);
        // A voice without effects is not written, so whatever a voice held before has to go first,
        // or loading settings into a device would keep the old voice's effects.
        for (auto && voice : m_voices) {
            voice.effectRack.clear();
        }

        while (!reader.atEnd() && !reader.hasError()) {
            const auto token = reader.readNext();
            if (token == ProjectReader::TokenType::EndElement && reader.name() == Constants::NahdXml::xmlKeyDevice()) {
                break;
            }

            if (token == ProjectReader::TokenType::StartElement) {
                if (reader.name() == Constants::NahdXml::xmlKeyParameters()) {
                    deserializeParametersFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyMidiMappings()) {
                    deserializeMidiMappingsFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects()) {
                    insertEffectRack().deserializeEffectsFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyParameter()) {
                    deserializeParameter(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyVoices()) {
                    while (reader.readNextStartElement()) {
                        if (reader.name() == Constants::NahdXml::xmlKeyVoice()) {
                            const auto index = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyIndex(), false);
                            while (reader.readNextStartElement()) {
                                if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects() && index.has_value() && index.value() >= 0 && index.value() < NumVoices) {
                                    m_voices.at(index.value()).effectRack.deserializeEffectsFromXml(reader);
                                } else {
                                    reader.skipCurrentElement();
                                }
                            }
                        } else {
                            reader.skipCurrentElement();
                        }
                    }
                } else {
                    reader.skipCurrentElement();
                }
            }
        }

        syncParameters();
    }
    emit dataChanged();
}

int DrumSynthDevice::selectedVoice() const
{
    return m_selectedVoice;
}

void DrumSynthDevice::setSelectedVoice(int index)
{
    m_selectedVoice = std::clamp(index, 0, NumVoices - 1);
}

uint8_t DrumSynthDevice::voiceNote(int index) const
{
    if (index >= 0 && index < NumVoices) {
        return m_voices.at(index).midiNote;
    }
    return 0;
}

size_t DrumSynthDevice::sendSourceCount() const
{
    return DrumSynth::NumVoices;
}

std::string DrumSynthDevice::sendSourceName(size_t sourceIndex) const
{
    if (sourceIndex < DrumSynth::NumVoices) {
        return DrumSynth::voiceName(static_cast<int>(sourceIndex)).toStdString();
    }
    return {};
}

float DrumSynthDevice::sendSourceLevel(size_t sourceIndex, size_t busIndex) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (sourceIndex < m_voices.size() && busIndex < m_voices.at(sourceIndex).sends.size()) {
        return m_voices.at(sourceIndex).sends.at(busIndex);
    }
    return 0.0f;
}

void DrumSynthDevice::setSendSourceLevel(size_t sourceIndex, size_t busIndex, float level)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (sourceIndex >= m_voices.size()) {
            return;
        }
        auto & sends = m_voices.at(sourceIndex).sends;
        if (busIndex >= sends.size()) {
            return;
        }
        if (qFuzzyCompare(sends.at(busIndex), level)) {
            return;
        }
        sends.at(busIndex) = level;
    }
    emit dataChanged();
}

EffectRack & DrumSynthDevice::voiceEffectRack(int index)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_voices.at(std::clamp(index, 0, NumVoices - 1)).effectRack;
}

Device::EffectRackOpt DrumSynthDevice::partEffectRack(size_t partIndex)
{
    if (partIndex >= static_cast<size_t>(NumVoices)) {
        return std::nullopt;
    }
    return std::ref(voiceEffectRack(static_cast<int>(partIndex)));
}

Device::EffectRackList DrumSynthDevice::effectRacks()
{
    auto racks = Device::effectRacks();
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        racks.push_back(voice.effectRack);
    }
    return racks;
}

void DrumSynthDevice::initializeVoices()
{
    using enum DrumSynth::MidiNote;

    // Define GM mapping
    const std::array<uint8_t, NumVoices> notes {
        static_cast<uint8_t>(Kick),
        static_cast<uint8_t>(Snare),
        static_cast<uint8_t>(ClosedHiHat),
        static_cast<uint8_t>(Clap),
        static_cast<uint8_t>(OpenHiHat),
        static_cast<uint8_t>(LowTom),
        static_cast<uint8_t>(MidTom),
        static_cast<uint8_t>(HiTom),
        static_cast<uint8_t>(Crash),
        static_cast<uint8_t>(Ride),
        static_cast<uint8_t>(ReverseCrash)
    };

    for (int i { 0 }; i < NumVoices; i++) {
        m_voices.at(i).midiNote = notes.at(i);
        m_voices.at(i).sends.assign(Constants::effectRackSize(), 0.0f);
        m_voices.at(i).lpf = std::make_shared<LowPassFilter>();
        m_voices.at(i).hpf = std::make_shared<HighPassFilter>();
        m_voices.at(i).lpfStage2 = std::make_shared<LowPassFilter>();
        m_voices.at(i).hpfStage2 = std::make_shared<HighPassFilter>();
        m_voices.at(i).volumeEffect = std::make_shared<Volume>();
        m_voices.at(i).panningEffect = std::make_shared<Panning>();

        const auto voiceIdx { static_cast<VoiceIndex>(i) };
        if (voiceIdx == VoiceIndex::Kick)
            m_voices.at(i).engine = std::make_unique<KickEngine>();
        else if (voiceIdx == VoiceIndex::Snare)
            m_voices.at(i).engine = std::make_unique<SnareEngine>();
        else if (voiceIdx == VoiceIndex::Clap)
            m_voices.at(i).engine = std::make_unique<ClapEngine>();
        else if (voiceIdx == VoiceIndex::ClosedHiHat || voiceIdx == VoiceIndex::OpenHiHat)
            m_voices.at(i).engine = std::make_unique<HiHatEngine>();
        else if (voiceIdx >= VoiceIndex::LowTom && voiceIdx <= VoiceIndex::HighTom)
            m_voices.at(i).engine = std::make_unique<TomEngine>();
        else if (voiceIdx == VoiceIndex::Crash) {
            m_voices.at(i).engine = std::make_unique<CrashEngine>();
        } else if (voiceIdx == VoiceIndex::Ride) {
            m_voices.at(i).engine = std::make_unique<RideEngine>();
        } else if (voiceIdx == VoiceIndex::ReverseCrash) {
            auto crash = std::make_unique<CrashEngine>();
            crash->setMode(CrashEngine::Mode::Reverse);
            m_voices.at(i).engine = std::move(crash);
        }
    }
}

void DrumSynthDevice::addVoiceParameters(int index)
{
    const std::string prefix { voiceId(index) + "_" };

    float defTune = 0.5f;
    float defDecay = 0.5f;

    const auto voiceIdx { static_cast<VoiceIndex>(index) };
    if (voiceIdx == VoiceIndex::ClosedHiHat) {
        defTune = 0.7f;
        defDecay = 0.1f;
    } else if (voiceIdx == VoiceIndex::OpenHiHat) {
        defTune = 0.6f;
        defDecay = 0.8f;
    } else if (voiceIdx == VoiceIndex::LowTom) {
        defTune = 0.2f;
    } else if (voiceIdx == VoiceIndex::MidTom) {
        defTune = 0.5f;
    } else if (voiceIdx == VoiceIndex::HighTom) {
        defTune = 0.8f;
    }

    // Standard voice parameters
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyLevel().toStdString(), 0.8f, 0, 10000, 8000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyPan().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyCutoff().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100 });

    // Common engine parameters
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyTune().toStdString(), defTune, 0, 10000, static_cast<int>(defTune * 10000), 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyDecay().toStdString(), defDecay, 0, 10000, static_cast<int>(defDecay * 10000), 100 });

    if (voiceIdx == VoiceIndex::Kick)
        addKickParameters(prefix);
    else if (voiceIdx == VoiceIndex::Snare)
        addSnareParameters(prefix);
    else if (voiceIdx == VoiceIndex::Clap) {
    } else if (voiceIdx == VoiceIndex::ClosedHiHat || voiceIdx == VoiceIndex::OpenHiHat)
        addHiHatParameters(prefix);
    else if (voiceIdx >= VoiceIndex::LowTom && voiceIdx <= VoiceIndex::HighTom)
        addTomParameters(prefix);
    else if (voiceIdx >= VoiceIndex::Crash && voiceIdx <= VoiceIndex::ReverseCrash)
        addCymbalParameters(prefix);

    describeDrumVoiceParameters(*this, prefix);
}

void DrumSynthDevice::addKickParameters(const std::string & prefix)
{
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyAttack().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyClickTune().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyPitchDepth().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyPitchDecay().toStdString(), 0.5f, 0, 10000, 5000, 100 });
}

void DrumSynthDevice::addSnareParameters(const std::string & prefix)
{
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeySnappy().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyTone().toStdString(), 0.5f, 0, 10000, 5000, 100 });
}

void DrumSynthDevice::addTomParameters(const std::string & prefix)
{
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyPitchDepth().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyPitchDecay().toStdString(), 0.5f, 0, 10000, 5000, 100 });
}

void DrumSynthDevice::addHiHatParameters(const std::string & prefix)
{
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyResonance().toStdString(), 0.3f, 0, 10000, 3000, 100 });
}

void DrumSynthDevice::addCymbalParameters(const std::string & prefix)
{
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyResonance().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { prefix + Constants::NahdXml::xmlKeyAttack().toStdString(), 0.0f, 0, 10000, 0, 100 });
}

int DrumSynthDevice::lpfSlope() const
{
    return static_cast<int>(m_lpfSlope);
}

void DrumSynthDevice::setLpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLpfSlope().toStdString(), slope);
}

int DrumSynthDevice::hpfSlope() const
{
    return static_cast<int>(m_hpfSlope);
}

void DrumSynthDevice::setHpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyHpfSlope().toStdString(), slope);
}

void DrumSynthDevice::syncParameters()
{
    Device::syncParameters();

    if (auto p = parameter(Constants::NahdXml::xmlKeyLpfSlope().toStdString()); p) {
        m_lpfSlope = p->get().value();
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyHpfSlope().toStdString()); p) {
        m_hpfSlope = p->get().value();
    }
    for (auto && voice : m_voices) {
        voice.steepLpf = static_cast<int>(m_lpfSlope) == 1;
        voice.steepHpf = static_cast<int>(m_hpfSlope) == 1;
    }

    for (int i { 0 }; i < NumVoices; i++) {
        syncVoiceParameters(i);
    }
}

void DrumSynthDevice::syncVoiceParameters(int index)
{
    const std::string prefix { voiceId(index) + "_" };

    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyLevel().toStdString()); p)
        m_voices.at(index).level = p->get().value();
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyPan().toStdString()); p)
        m_voices.at(index).pan = p->get().value();
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyCutoff().toStdString()); p)
        m_voices.at(index).lpfCutoff = p->get().value();
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p)
        m_voices.at(index).hpfCutoff = p->get().value();

    m_voices.at(index).updateEffects();

    syncCommonEngineParameters(index, prefix);

    const auto voiceIdx { static_cast<VoiceIndex>(index) };
    if (voiceIdx == VoiceIndex::Kick)
        syncKickParameters(prefix);
    else if (voiceIdx == VoiceIndex::Snare)
        syncSnareParameters(prefix);
    else if (voiceIdx == VoiceIndex::Clap)
        syncClapParameters(prefix);
    else if (voiceIdx == VoiceIndex::ClosedHiHat || voiceIdx == VoiceIndex::OpenHiHat)
        syncHiHatParameters(index, prefix);
    else if (voiceIdx >= VoiceIndex::LowTom && voiceIdx <= VoiceIndex::HighTom)
        syncTomParameters(index, prefix);
    else if (voiceIdx >= VoiceIndex::Crash && voiceIdx <= VoiceIndex::ReverseCrash)
        syncCymbalParameters(index, prefix);
}

void DrumSynthDevice::syncCommonEngineParameters(int index, const std::string & prefix)
{
    DrumEngine & engine { *m_voices.at(index).engine };

    const auto voiceIdx { static_cast<VoiceIndex>(index) };
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyTune().toStdString()); p) {
        const float val { p->get().value() };
        if (voiceIdx == VoiceIndex::Kick)
            static_cast<KickEngine &>(engine).setTune(val);
        else if (voiceIdx == VoiceIndex::Snare)
            static_cast<SnareEngine &>(engine).setTune(val);
        else if (voiceIdx == VoiceIndex::Clap)
            static_cast<ClapEngine &>(engine).setTune(val);
        else if (voiceIdx == VoiceIndex::ClosedHiHat || voiceIdx == VoiceIndex::OpenHiHat)
            static_cast<HiHatEngine &>(engine).setTune(val);
        else if (voiceIdx >= VoiceIndex::LowTom && voiceIdx <= VoiceIndex::HighTom)
            static_cast<TomEngine &>(engine).setTune(val);
        else if (voiceIdx >= VoiceIndex::Crash && voiceIdx <= VoiceIndex::ReverseCrash) {
            if (voiceIdx == VoiceIndex::Ride)
                static_cast<RideEngine &>(engine).setTune(val);
            else
                static_cast<CrashEngine &>(engine).setTune(val);
        }
    }

    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyDecay().toStdString()); p) {
        const float val { p->get().value() };
        if (voiceIdx == VoiceIndex::Kick)
            static_cast<KickEngine &>(engine).setDecay(val);
        else if (voiceIdx == VoiceIndex::Snare)
            static_cast<SnareEngine &>(engine).setDecay(val);
        else if (voiceIdx == VoiceIndex::Clap)
            static_cast<ClapEngine &>(engine).setDecay(val);
        else if (voiceIdx == VoiceIndex::ClosedHiHat || voiceIdx == VoiceIndex::OpenHiHat)
            static_cast<HiHatEngine &>(engine).setDecay(val);
        else if (voiceIdx >= VoiceIndex::LowTom && voiceIdx <= VoiceIndex::HighTom)
            static_cast<TomEngine &>(engine).setDecay(val);
        else if (voiceIdx >= VoiceIndex::Crash && voiceIdx <= VoiceIndex::ReverseCrash) {
            if (voiceIdx == VoiceIndex::Ride)
                static_cast<RideEngine &>(engine).setDecay(val);
            else
                static_cast<CrashEngine &>(engine).setDecay(val);
        }
    }
}

void DrumSynthDevice::syncKickParameters(const std::string & prefix)
{
    auto & engine { static_cast<KickEngine &>(*m_voices.at(static_cast<int>(VoiceIndex::Kick)).engine) };
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyAttack().toStdString()); p)
        engine.setAttack(p->get().value());
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyClickTune().toStdString()); p)
        engine.setClickTune(p->get().value());
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyPitchDepth().toStdString()); p)
        engine.setPitchDepth(p->get().value());
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyPitchDecay().toStdString()); p)
        engine.setPitchDecay(p->get().value());
}

void DrumSynthDevice::syncSnareParameters(const std::string & prefix)
{
    auto & engine { static_cast<SnareEngine &>(*m_voices.at(static_cast<int>(VoiceIndex::Snare)).engine) };
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeySnappy().toStdString()); p)
        engine.setSnappy(p->get().value());
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyTone().toStdString()); p)
        engine.setTone(p->get().value());
}

void DrumSynthDevice::syncClapParameters(const std::string & /*prefix*/)
{
    // Clap currently has no specific parameters beyond Tune and Decay
}

void DrumSynthDevice::syncTomParameters(int index, const std::string & prefix)
{
    auto & engine { static_cast<TomEngine &>(*m_voices.at(index).engine) };
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyPitchDepth().toStdString()); p)
        engine.setPitchDepth(p->get().value());
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyPitchDecay().toStdString()); p)
        engine.setPitchDecay(p->get().value());
}

void DrumSynthDevice::syncHiHatParameters(int index, const std::string & prefix)
{
    auto & engine { static_cast<HiHatEngine &>(*m_voices.at(index).engine) };
    if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyResonance().toStdString()); p)
        engine.setResonance(p->get().value());
}

void DrumSynthDevice::syncCymbalParameters(int index, const std::string & prefix)
{
    const auto voiceIdx { static_cast<VoiceIndex>(index) };
    if (voiceIdx == VoiceIndex::Crash || voiceIdx == VoiceIndex::ReverseCrash) {
        auto & engine { static_cast<CrashEngine &>(*m_voices.at(index).engine) };
        if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyResonance().toStdString()); p)
            engine.setResonance(p->get().value());
        if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyAttack().toStdString()); p)
            engine.setAttack(p->get().value());
    } else if (voiceIdx == VoiceIndex::Ride) {
        auto & engine { static_cast<RideEngine &>(*m_voices.at(index).engine) };
        if (auto p = parameter(prefix + Constants::NahdXml::xmlKeyResonance().toStdString()); p)
            engine.setResonance(p->get().value());
    }
}

bool DrumSynthDevice::writeVoiceParameter(int voiceIndex, const std::string & paramName, float value, bool authored)
{
    const std::string prefix { voiceId(voiceIndex) + "_" };
    if (auto p = parameter(prefix + paramName); p) {
        if (authored) {
            p->get().setValue(value);
        } else {
            p->get().setAutomationValue(value);
        }
        syncVoiceParameters(voiceIndex);
        return true;
    }
    return false;
}

bool DrumSynthDevice::automateVoiceParameter(int voiceIndex, const std::string & paramName, float value)
{
    return writeVoiceParameter(voiceIndex, paramName, value, false);
}

bool DrumSynthDevice::updateVoiceParameter(int voiceIndex, const std::string & paramName, float value)
{
    if (writeVoiceParameter(voiceIndex, paramName, value, true)) {
        emit dataChanged();
        return true;
    }
    return false;
}

std::vector<std::string> DrumSynthDevice::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyCutoff().toStdString(),
        NahdXml::xmlKeyDecay().toStdString(),
        NahdXml::xmlKeyTune().toStdString(),
        NahdXml::xmlKeyResonance().toStdString(),
        NahdXml::xmlKeySnappy().toStdString(),
        NahdXml::xmlKeyTone().toStdString(),
        NahdXml::xmlKeyPitchDepth().toStdString(),
        NahdXml::xmlKeyPitchDecay().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString()
    };
}

std::vector<std::string> DrumSynthDevice::modulationWheelTargets() const
{
    // Every drum's filter, so the wheel opens up the whole kit
    std::vector<std::string> targets;
    for (int voice = 0; voice < DrumSynth::NumVoices; voice++) {
        targets.push_back(DrumSynth::voiceId(voice) + "_" + Constants::NahdXml::xmlKeyCutoff().toStdString());
    }
    return targets;
}

} // namespace noteahead
