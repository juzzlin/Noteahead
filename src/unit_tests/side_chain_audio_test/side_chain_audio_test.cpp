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

#include "side_chain_audio_test.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/dsp/volume.hpp"
#include "../../domain/utility/rta.hpp"
#include "../../domain/utility/stereo_field_meter.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/xml/nahd_xml_reader.hpp"
#include "../../infra/xml/nahd_xml_writer.hpp"
#include "../../plugins/effects/ambience/ambience.hpp"
#include "../../plugins/effects/auto_ducker/auto_ducker.hpp"
#include "../../plugins/effects/compressor/compressor.hpp"
#include "../../plugins/effects/compressor/compressor_keys.hpp"
#include "../../plugins/effects/delay/delay.hpp"
#include "../../plugins/effects/dynamic_eq/dynamic_eq.hpp"
#include "../../plugins/effects/dynamic_eq/dynamic_eq_keys.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QByteArray>
#include <QTest>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

class MockDevice : public Device
{
public:
    MockDevice(const std::string & name)
      : m_name(name)
    {
    }

    std::string name() const override
    {
        return m_name;
    }

    std::string category() const override
    {
        return "Mock";
    }

    std::string typeName() const override
    {
        return "MockDevice";
    }

    std::string typeId() const override
    {
        return "mock-device-id";
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
    }

    void processAudio(AudioContext & context) override
    {
        if (!m_generateSignal) {
            return;
        }
        for (uint32_t i = 0; i < context.frameCount; i++) {
            // DC unless a tone was asked for. Enough for anything that only weighs the signal, but
            // not for a spectrum analyser, which has no band for it.
            const double sample = m_toneHz > 0.0 ? std::sin(m_phase) : 1.0;
            m_phase = std::fmod(m_phase + 2.0 * std::numbers::pi * m_toneHz / context.sampleRate, 2.0 * std::numbers::pi);
            context.buffer[i * 2] = sample;
            context.buffer[i * 2 + 1] = sample;
        }
    }

    void setGenerateSignal(bool generate)
    {
        m_generateSignal = generate;
    }

    void setToneHz(double toneHz)
    {
        m_toneHz = toneHz;
    }

    bool hasActiveAudio() const override
    {
        return m_hasActiveAudio;
    }

    void setHasActiveAudio(bool active)
    {
        m_hasActiveAudio = active;
    }

private:
    std::string m_name;
    bool m_generateSignal { false };
    double m_toneHz { 0.0 };
    double m_phase { 0.0 };
    bool m_hasActiveAudio { true };
};

} // namespace

namespace {

//! Sets one of an effect's parameters and syncs it, which is three lines at every call site
//! otherwise.
void setParameter(const std::shared_ptr<Effect> & effect, const QString & key, float value)
{
    if (const auto p = effect->parameter(key.toStdString()); p) {
        p->get().setValue(value);
        effect->sync();
    }
}

//! A ducker that engages only on a detector above -20 dB, hard, fast and by a useful amount.
std::shared_ptr<AutoDucker> hardDucker()
{
    auto ducker = std::make_shared<AutoDucker>();
    setParameter(ducker, Constants::NahdXml::xmlKeyThreshold(), 0.66667f); // -20 dB
    setParameter(ducker, Constants::NahdXml::xmlKeyKnee(), 0.0f); // A switch at the threshold
    setParameter(ducker, Constants::NahdXml::xmlKeyAttack(), 0.0f); // 0.1 ms, so one block is plenty
    setParameter(ducker, Constants::NahdXml::xmlKeyRelease(), 0.0f); // 1 ms, so letting go is as quick
    setParameter(ducker, Constants::NahdXml::xmlKeyAmount(), 0.25f); // -12 dB
    return ducker;
}

} // namespace

void SideChainAudioTest::test_audioEngine_sendEffect_addedAfterTheTempo_shouldStillFollowIt()
{
    // AudioContext carries a tempo that no backend ever filled in, so it sat at the struct's default
    // of 120 whatever the song ran at, and the only thing that moved an effect off 120 was the push
    // the racks make when the tempo changes. An effect added after that push kept 120 until the
    // tempo next moved -- which a synced delay on a send bus gives away immediately.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Source");
    device->setGenerateSignal(true);
    device->setReverbSend(0, 1.0f);
    engine.setDevice(0, device);

    engine.setBpm(140.0f);

    // Added after the tempo was set, which is what happens whenever an effect is dropped into a
    // rack mid-song.
    const auto delay = std::make_shared<Delay>();
    engine.sendEffectRack().setEffect(0, delay);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };
    engine.process(context);

    QCOMPARE(delay->bpm(), 140.0f);
}

void SideChainAudioTest::test_audioEngine_sendDelay_quietBus_shouldStillReturnItsEchoes()
{
    // A delay is silent between its taps, and the send path stopped a bus whose input and output
    // were both quiet. A percussive hit into a delay send is exactly that: the bus falls quiet
    // immediately and the first echo is still half a beat away, so the line froze and nothing ever
    // came back.
    AudioEngine engine;
    engine.setBpm(120.0f); // A quarter note is 500 ms

    const auto device = std::make_shared<MockDevice>("Source");
    device->setGenerateSignal(true);
    device->setReverbSend(0, 1.0f);
    engine.setDevice(0, device);

    const auto delay = std::make_shared<Delay>();
    setParameter(delay, Constants::NahdXml::xmlKeyDelaySync(), 1.0f);
    setParameter(delay, Constants::NahdXml::xmlKeyDelaySyncDivision(), 0.25f);
    setParameter(delay, Constants::NahdXml::xmlKeyDelayMix(), 1.0f);
    engine.sendEffectRack().setEffect(0, delay);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    // One block of input and then silence, the way a snare hit into a send looks.
    engine.process(context);
    device->setGenerateSignal(false);

    constexpr double blockMs = 64.0 * 1000.0 / 44100.0;
    double firstEchoMs = 0.0;
    for (int block = 1; block < 500 && firstEchoMs == 0.0; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
        for (const double sample : buffer) {
            if (std::abs(sample) > 1.0e-4) {
                firstEchoMs = block * blockMs;
                break;
            }
        }
    }

    QVERIFY2(firstEchoMs > 0.0, "the delay send returned no echo at all");
    QVERIFY2(std::abs(firstEchoMs - 500.0) < 10.0, qPrintable(QString { "the echo landed at %1 ms rather than on the beat" }.arg(firstEchoMs)));
}

void SideChainAudioTest::test_audioEngine_sendEffectSolo_shouldPlayOnlyTheReturn()
{
    // On a send, Solo is the return's, as on a return track: the master plays the return alone and
    // the device keeps feeding it. The effect used to ignore it there, which left a switch that did
    // nothing. Three engines alike but for the send effect: the dry alone, dry and return, and the
    // soloed return, which has to be the second less the first.
    const auto render = [](bool withEffect, bool solo) {
        AudioEngine engine;
        const auto device = std::make_shared<MockDevice>("Source");
        device->setGenerateSignal(true);
        device->setToneHz(440.0);
        device->setReverbSend(0, 0.5f);
        engine.setDevice(0, device);
        if (withEffect) {
            const auto ambience = std::make_shared<Ambience>();
            setParameter(ambience, Constants::NahdXml::xmlKeyMix(), 1.0f);
            setParameter(ambience, Constants::NahdXml::xmlKeySolo(), solo ? 1.0f : 0.0f);
            engine.sendEffectRack().setEffect(0, ambience);
        }
        std::vector<double> output;
        std::vector<double> buffer(1024, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), 512, 48000 };
        for (int block = 0; block < 20; block++) {
            std::fill(buffer.begin(), buffer.end(), 0.0);
            engine.process(context);
            output.insert(output.end(), buffer.begin(), buffer.end());
        }
        return output;
    };
    const auto dry = render(false, false);
    const auto mixed = render(true, false);
    const auto soloed = render(true, true);

    double returnEnergy = 0.0;
    for (size_t i = 0; i < soloed.size(); i++) {
        QVERIFY2(std::abs(soloed[i] - (mixed[i] - dry[i])) < 1.0e-9, qPrintable(QString { "sample %1" }.arg(i)));
        returnEnergy += soloed[i] * soloed[i];
    }
    QVERIFY(returnEnergy > 0.0);
}

void SideChainAudioTest::test_audioEngine_sendEffect_sideChain_shouldFollowTheNamedDevice()
{
    // Ducking a delay or a reverb return with the kick is the reason most people reach for a side
    // chain, and the send buses were handed an empty set of device outputs, so the source was
    // silently ignored and the effect fell back to listening to the bus itself.
    //
    // The bus is deliberately quieter than the threshold and the named device louder than it, so
    // only a side chain that is really being read can engage this ducker.
    AudioEngine engine;

    const auto kick = std::make_shared<MockDevice>("Kick");
    kick->setGenerateSignal(true); // 1.0, i.e. 0 dB
    engine.setDevice(0, kick);

    const auto source = std::make_shared<MockDevice>("Source");
    source->setGenerateSignal(true);
    source->setReverbSend(0, 0.05f); // The bus carries -26 dB, well under the threshold
    engine.setDevice(1, source);

    const auto ducker = hardDucker();
    setParameter(ducker, Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f); // The kick's slot
    engine.sendEffectRack().setEffect(0, ducker);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };
    engine.process(context);

    QVERIFY2(ducker->gainDb() < -3.0f, qPrintable(QString { "the send bus ducker did not engage: %1 dB" }.arg(static_cast<double>(ducker->gainDb()))));
}

void SideChainAudioTest::test_audioEngine_sendEffect_sideChain_noSource_shouldListenToTheBus()
{
    // The other half of the same claim: with no source named the effect listens to its own input,
    // and the bus alone is under the threshold. Without this the test above would pass just as well
    // on an effect that ducked unconditionally.
    AudioEngine engine;

    const auto kick = std::make_shared<MockDevice>("Kick");
    kick->setGenerateSignal(true);
    engine.setDevice(0, kick);

    const auto source = std::make_shared<MockDevice>("Source");
    source->setGenerateSignal(true);
    source->setReverbSend(0, 0.05f);
    engine.setDevice(1, source);

    const auto ducker = hardDucker(); // Source device left at its default of none
    engine.sendEffectRack().setEffect(0, ducker);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };
    engine.process(context);

    QVERIFY2(ducker->gainDb() > -0.5f, qPrintable(QString { "the bus alone engaged the ducker: %1 dB" }.arg(static_cast<double>(ducker->gainDb()))));
}

void SideChainAudioTest::test_audioEngine_masterEffect_sideChain_shouldFollowTheNamedDevice()
{
    // The master rack is handed the context the backend built, which carries no device outputs at
    // all, so a side chain there listened to the master bus no matter which slot it named.
    //
    // Pointed at a silent slot while the master itself is loud: an effect reading the slot stays
    // open, and one that has fallen back to its own input ducks. The master sum always contains the
    // side chain source, so this is the way round that can tell the two apart.
    AudioEngine engine;

    const auto silent = std::make_shared<MockDevice>("Silent");
    engine.setDevice(0, silent);

    const auto loud = std::make_shared<MockDevice>("Loud");
    loud->setGenerateSignal(true); // The master carries 0 dB
    engine.setDevice(1, loud);

    const auto ducker = hardDucker();
    setParameter(ducker, Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f); // The silent slot
    engine.insertEffectRack().setEffect(0, ducker);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };
    engine.process(context);

    QVERIFY2(ducker->gainDb() > -0.5f, qPrintable(QString { "the master ducker followed the master instead of its source: %1 dB" }.arg(static_cast<double>(ducker->gainDb()))));
}

void SideChainAudioTest::test_audioEngine_insertDynamicEq_sideChain_shouldFollowTheNamedDevice()
{
    // A quiet device whose Dynamic EQ listens to a loud one at the band's own frequency
    AudioEngine engine;

    const auto kick = std::make_shared<MockDevice>("Kick");
    kick->setGenerateSignal(true);
    kick->setToneHz(1000.0);
    engine.setDevice(0, kick);

    const auto bass = std::make_shared<MockDevice>("Bass");
    bass->setGenerateSignal(true);
    bass->setToneHz(1000.0);
    bass->setVolume(0.01f);
    engine.setDevice(1, bass);

    const auto eq = std::make_shared<DynamicEq>();
    setParameter(eq, Constants::NahdXml::xmlKeyAttack(), 0.0f);
    setParameter(eq, Constants::NahdXml::xmlKeyDetectorSource(), 1.0f);
    setParameter(eq, Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f);
    bass->insertEffectRack().setEffect(0, eq);

    std::vector<double> buffer(1024, 0.0);
    AudioContext context { std::span(buffer.data(), 1024), 512, 44100 };
    for (int block = 0; block < 20; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    QVERIFY2(eq->currentGainDb() < -5.0f, qPrintable(QString { "the Dynamic EQ did not follow its side chain: %1 dB" }.arg(static_cast<double>(eq->currentGainDb()))));
}

void SideChainAudioTest::test_audioEngine_clearDevice_shouldStopFeedingItsSideChain()
{
    // A slot's output buffer is only ever written by the device in it, so removing the device left
    // its last block sitting there and anything side chained to the slot went on being driven by
    // audio that had stopped playing.
    AudioEngine engine;

    const auto kick = std::make_shared<MockDevice>("Kick");
    kick->setGenerateSignal(true);
    engine.setDevice(0, kick);

    const auto source = std::make_shared<MockDevice>("Source");
    source->setGenerateSignal(true);
    source->setReverbSend(0, 0.05f);
    engine.setDevice(1, source);

    const auto ducker = hardDucker();
    setParameter(ducker, Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f);
    engine.sendEffectRack().setEffect(0, ducker);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };
    engine.process(context);
    QVERIFY2(ducker->gainDb() < -3.0f, "the ducker did not engage to begin with");

    engine.clearDevice(0);

    // Long enough for the release to have run out if nothing is holding the detector up.
    for (int block = 0; block < 400; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    QVERIFY2(ducker->gainDb() > -0.5f, qPrintable(QString { "a removed device was still ducking: %1 dB" }.arg(static_cast<double>(ducker->gainDb()))));
}

void SideChainAudioTest::test_audioEngine_idleDevice_shouldLetItsMetersFallBack()
{
    // The engine skips a device that has gone silent. It still has to report that silence, or the
    // device's meters freeze at whatever they last showed and read as a device that is still
    // playing and still costing CPU.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Device");
    device->setGenerateSignal(true);
    engine.setDevice(0, device);
    device->meter().setActive(true);
    device->loadMeter().setActive(true);

    std::vector<double> buffer(128, 0.0);
    AudioContext context;
    context.frameCount = 64;
    context.sampleRate = 44100;
    context.buffer = std::span<double>(buffer.data(), 128);

    for (int i = 0; i < 20; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }
    QVERIFY2(device->meter().peakDb() > -1.0f, qPrintable(QString::number(device->meter().peakDb())));

    // The device falls silent and stops claiming activity, so the engine starts skipping it.
    device->setGenerateSignal(false);
    device->setHasActiveAudio(false);
    for (int i = 0; i < 2000; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    // The peak falls back at a fixed rate, so this only has to prove it is falling at all: frozen
    // would still read around 0 dB.
    QVERIFY2(device->meter().peakDb() < -50.0f, qPrintable(QString::number(device->meter().peakDb())));
    QVERIFY2(device->loadMeter().loadPercent() < 1.0f, qPrintable(QString::number(device->loadMeter().loadPercent())));
}

void SideChainAudioTest::test_audioEngine_rebuildProcessingGraph_shouldCorrectlySortIndependentDevices()
{
    AudioEngine engine;
    const auto device1 = std::make_shared<MockDevice>("Device 1");
    const auto device2 = std::make_shared<MockDevice>("Device 2");

    engine.setDevice(0, device1);
    engine.setDevice(1, device2);

    // No dependencies, should all be in layer 0
    std::vector<double> buffer(128, 0.0);
    AudioContext context;
    context.frameCount = 64;
    context.sampleRate = 44100;
    context.buffer = std::span<double>(buffer.data(), 128);
    engine.process(context);

    // Verify it doesn't crash and correctly processes.
    QVERIFY(true);
}

void SideChainAudioTest::test_audioEngine_rebuildProcessingGraph_shouldCorrectlySortDependentDevices()
{
    AudioEngine engine;
    const auto device1 = std::make_shared<MockDevice>("Device 1");
    const auto device2 = std::make_shared<MockDevice>("Device 2");

    // Add compressor to device 2 that side-chains from device 1 (slot 0)
    const auto compressor = std::make_shared<Compressor>();
    if (const auto p = compressor->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(0.0f); // Slot 0
        compressor->sync();
    }
    device2->insertEffectRack().setEffect(0, compressor);

    engine.setDevice(0, device1);
    engine.setDevice(1, device2);

    std::vector<double> buffer(128, 0.0);
    AudioContext context;
    context.frameCount = 64;
    context.sampleRate = 44100;
    context.buffer = std::span<double>(buffer.data(), 128);
    engine.process(context);

    QCOMPARE(compressor->sidechainSourceDeviceIndex().value_or(999), 0u);
}

void SideChainAudioTest::test_audioEngine_process_runtimeSidechainChange_shouldRebuildGraph()
{
    // The processing graph is now cached and only rebuilt when its inputs change. This is an
    // end-to-end guard that a sidechain routing change made *after* the devices are already
    // registered and processed still yields correct output (no crash, no stale/frozen state): the
    // compressor follows the newly selected source. device1 is loud, device2 is silent.
    AudioEngine engine;
    const auto target = std::make_shared<MockDevice>("Target");
    const auto loud = std::make_shared<MockDevice>("Loud");
    const auto silent = std::make_shared<MockDevice>("Silent");
    target->setGenerateSignal(true);
    loud->setGenerateSignal(true);
    silent->setGenerateSignal(false);

    const auto compressor = std::make_shared<Compressor>();
    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = compressor->parameter(key.toStdString()); p) {
            p->get().setValue(value);
            compressor->sync();
        }
    };
    setParam(Constants::NahdXml::xmlKeyThreshold(), 0.0f); // -60 dB
    setParam(Constants::NahdXml::xmlKeyRatio(), 1.0f); // 20:1
    setParam(Constants::NahdXml::xmlKeySideChainSourceDevice(), 1.0f); // Loud (slot 1)
    target->insertEffectRack().setEffect(0, compressor);

    engine.setDevice(0, target);
    engine.setDevice(1, loud);
    engine.setDevice(2, silent);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    // Sidechained from the loud source: significant reduction.
    engine.process(context);
    QVERIFY(compressor->reductionDb() < -1.0f);

    // Re-route the sidechain to the silent source at runtime; the graph must pick up the change.
    setParam(Constants::NahdXml::xmlKeySideChainSourceDevice(), 2.0f); // Silent (slot 2)

    // Let the envelope release settle over several buffers.
    for (int i = 0; i < 200; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    // With a silent detector there is essentially no reduction anymore.
    QVERIFY(compressor->reductionDb() > -0.5f);
    QCOMPARE(compressor->sidechainSourceDeviceIndex().value_or(999), 2u);
}

void SideChainAudioTest::test_audioEngine_rebuildProcessingGraph_shouldHandleCircularDependencyGracefully()
{
    AudioEngine engine;
    const auto device1 = std::make_shared<MockDevice>("Device 1");
    const auto device2 = std::make_shared<MockDevice>("Device 2");

    // Device 1 side-chains from Device 2
    const auto comp1 = std::make_shared<Compressor>();
    if (const auto p = comp1->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(1.0f); // Slot 1
        comp1->sync();
    }
    device1->insertEffectRack().setEffect(0, comp1);

    // Device 2 side-chains from Device 1
    const auto comp2 = std::make_shared<Compressor>();
    if (const auto p = comp2->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(0.0f); // Slot 0
        comp2->sync();
    }
    device2->insertEffectRack().setEffect(0, comp2);

    engine.setDevice(0, device1);
    engine.setDevice(1, device2);

    std::vector<double> buffer(128, 0.0);
    AudioContext context;
    context.frameCount = 64;
    context.sampleRate = 44100;
    context.buffer = std::span<double>(buffer.data(), 128);

    // Should not crash or infinite loop
    engine.process(context);
    QVERIFY(true);
}

void SideChainAudioTest::test_compressorEffect_process_shouldApplySidechainGainReduction()
{
    AudioEngine engine;
    const auto device1 = std::make_shared<MockDevice>("Source");
    const auto device2 = std::make_shared<MockDevice>("Target");

    device1->setGenerateSignal(true); // Source sends 1.0
    device2->setGenerateSignal(true); // Target sends 1.0

    const auto compressor = std::make_shared<Compressor>();
    // Set aggressive compression
    if (const auto p = compressor->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.0f); // -60dB
        compressor->sync();
    }
    if (const auto p = compressor->parameter(Constants::NahdXml::xmlKeyRatio().toStdString()); p) {
        p->get().setValue(1.0f); // 20:1
        compressor->sync();
    }
    // Set side-chain to slot 0 (device 1)
    if (const auto p = compressor->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(0.0f);
        compressor->sync();
    }
    device2->insertEffectRack().setEffect(0, compressor);

    engine.setDevice(0, device1);
    engine.setDevice(1, device2);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };
    engine.process(context);

    // With aggressive compression triggered by side-chain, reduction should be significant.
    // Device 1 (Source) = 1.0, Device 2 (Target) = 1.0 * reduction
    // Mixed result should be > 1.0 but < 2.0
    QVERIFY(buffer[0] > 1.0);
    QVERIFY(buffer[0] < 2.0);
    QVERIFY(compressor->reductionDb() < -1.0f);
}

void SideChainAudioTest::test_compressorEffect_sideChainLpf_bypass_shouldPreserveGainReduction()
{
    const int frameCount = 2048;
    const double sampleRate = 48000.0;

    // DC side-chain signal (1.0 per sample)
    std::vector<double> sideChainBuf(frameCount * 2, 1.0);
    std::array<std::span<const double>, 1> deviceSpans = {
        std::span<const double>(sideChainBuf.data(), sideChainBuf.size())
    };

    Compressor comp;
    if (const auto p = comp.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.0f); // -60 dB
    }
    if (const auto p = comp.parameter(Constants::NahdXml::xmlKeyRatio().toStdString()); p) {
        p->get().setValue(1.0f); // 20:1
    }
    if (const auto p = comp.parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(0.0f);
    }
    // LPF stays at default 1.0 (bypass) — the guard skips the filter
    comp.setSampleRate(sampleRate);
    comp.sync();

    std::vector<double> mainBuf(frameCount * 2, 0.0);
    AudioContext context;
    context.frameCount = static_cast<uint32_t>(frameCount);
    context.sampleRate = static_cast<uint32_t>(sampleRate);
    context.buffer = std::span<double>(mainBuf.data(), mainBuf.size());
    context.deviceOutputBuffers = std::span<const std::span<const double>>(deviceSpans.data(), deviceSpans.size());

    comp.process(context);

    QVERIFY(comp.reductionDb() < -1.0f);
}

void SideChainAudioTest::test_compressorEffect_sideChainLpf_lowCutoff_shouldAttenuateAcDetectorSignal()
{
    const int frameCount = 4096;
    const double sampleRate = 48000.0;

    // Alternating +1/-1 (Nyquist-frequency signal) as side-chain
    std::vector<double> sideChainBuf(frameCount * 2);
    for (int i = 0; i < frameCount; i++) {
        const double v = (i % 2 == 0) ? 1.0 : -1.0;
        sideChainBuf[i * 2] = v;
        sideChainBuf[i * 2 + 1] = v;
    }
    std::array<std::span<const double>, 1> deviceSpans = {
        std::span<const double>(sideChainBuf.data(), sideChainBuf.size())
    };

    auto makeCompressor = [&](float lpfCutoff) {
        auto comp = std::make_unique<Compressor>();
        if (const auto p = comp->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
            p->get().setValue(0.0f); // -60 dB
        }
        if (const auto p = comp->parameter(Constants::NahdXml::xmlKeyRatio().toStdString()); p) {
            p->get().setValue(1.0f); // 20:1
        }
        if (const auto p = comp->parameter(Constants::NahdXml::xmlKeyAttack().toStdString()); p) {
            p->get().setValue(0.0f); // fastest attack
        }
        if (const auto p = comp->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
            p->get().setValue(0.0f);
        }
        if (const auto p = comp->parameter(Constants::NahdXml::xmlKeySideChainLpf().toStdString()); p) {
            p->get().setValue(lpfCutoff);
        }
        comp->setSampleRate(sampleRate);
        comp->sync();
        return comp;
    };

    auto compBypass = makeCompressor(1.0f);
    auto compFiltered = makeCompressor(0.001f);

    std::vector<double> bufBypass(frameCount * 2, 0.0);
    std::vector<double> bufFiltered(frameCount * 2, 0.0);

    AudioContext ctx;
    ctx.frameCount = static_cast<uint32_t>(frameCount);
    ctx.sampleRate = static_cast<uint32_t>(sampleRate);
    ctx.deviceOutputBuffers = std::span<const std::span<const double>>(deviceSpans.data(), deviceSpans.size());

    ctx.buffer = std::span<double>(bufBypass.data(), bufBypass.size());
    compBypass->process(ctx);

    ctx.buffer = std::span<double>(bufFiltered.data(), bufFiltered.size());
    compFiltered->process(ctx);

    // Bypass: Nyquist detector not filtered → high level detected → more gain reduction
    // Filtered: LPF at 0.001 heavily attenuates the Nyquist signal → less gain reduction
    QVERIFY(compBypass->reductionDb() < -1.0f);
    QVERIFY(compBypass->reductionDb() < compFiltered->reductionDb());
}

void SideChainAudioTest::test_compressorEffect_sideChainLpf_serialization_shouldPreserveValue()
{
    const float expectedCutoff = 0.35f;

    QByteArray data;
    {
        Compressor comp;
        if (const auto p = comp.parameter(Constants::NahdXml::xmlKeySideChainLpf().toStdString()); p) {
            p->get().setValue(expectedCutoff);
        }
        NahdXmlWriter writer { data };
        writer.writeStartElement("compressor");
        comp.serializeParametersToXml(writer);
        writer.writeEndElement();
    }

    {
        Compressor comp;
        NahdXmlReader reader { data };
        while (!reader.atEnd() && !reader.isStartElement()) {
            reader.readNext();
        }
        // Reader is at <compressor>; deserializeParametersFromXml reads its children
        comp.deserializeParametersFromXml(reader);
        const auto p = comp.parameter(Constants::NahdXml::xmlKeySideChainLpf().toStdString());
        QVERIFY(p.has_value());
        QCOMPARE(p->get().value(), expectedCutoff);
    }
}

void SideChainAudioTest::test_compressorEffect_sideChainHpfAndAutoRelease_serialization_shouldPreserveValues()
{
    const float expectedHpfCutoff = 0.35f;
    const float expectedAutoRelease = 1.0f;

    QByteArray data;
    {
        Compressor comp;
        if (const auto p = comp.parameter(Constants::NahdXml::xmlKeySideChainHpf().toStdString()); p) {
            p->get().setValue(expectedHpfCutoff);
        }
        if (const auto p = comp.parameter(Constants::NahdXml::xmlKeyAutoRelease().toStdString()); p) {
            p->get().setValue(expectedAutoRelease);
        }
        NahdXmlWriter writer { data };
        writer.writeStartElement("compressor");
        comp.serializeParametersToXml(writer);
        writer.writeEndElement();
    }

    {
        Compressor comp;
        NahdXmlReader reader { data };
        while (!reader.atEnd() && !reader.isStartElement()) {
            reader.readNext();
        }
        comp.deserializeParametersFromXml(reader);
        const auto hpf { comp.parameter(Constants::NahdXml::xmlKeySideChainHpf().toStdString()) };
        QVERIFY(hpf.has_value());
        QCOMPARE(hpf->get().value(), expectedHpfCutoff);

        const auto autoRel { comp.parameter(Constants::NahdXml::xmlKeyAutoRelease().toStdString()) };
        QVERIFY(autoRel.has_value());
        QCOMPARE(autoRel->get().value(), expectedAutoRelease);
    }
}

void SideChainAudioTest::test_audioEngine_silentDeviceWithEngagedDucker_shouldKeepProcessingUntilItReleases()
{
    // The engine stops processing a device that has gone silent, which freezes its whole insert
    // rack. A ducker follows another device rather than its own input, so freezing it leaves the
    // gain reduction stuck wherever the last processed block left it, and the device's next note
    // starts on that stale amount instead of on what the detector says. How far off it lands
    // depends on the block size, so a render and real-time playback disagree about it.
    AudioEngine engine;
    const auto source = std::make_shared<MockDevice>("Source");
    const auto target = std::make_shared<MockDevice>("Target");
    source->setGenerateSignal(true);
    target->setGenerateSignal(true);

    const auto ducker = std::make_shared<AutoDucker>();
    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = ducker->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    setParam(Constants::NahdXml::xmlKeyAttack(), 0.0f); // Fastest
    setParam(Constants::NahdXml::xmlKeyRelease(), 0.0f); // 1 ms, so a few buffers are plenty
    setParam(Constants::NahdXml::xmlKeyHold(), 0.0f);
    setParam(Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f);
    ducker->sync();
    target->insertEffectRack().setEffect(0, ducker);

    engine.setDevice(0, source);
    engine.setDevice(1, target);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    // The source is loud, so the ducker engages.
    for (int i = 0; i < 20; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }
    QVERIFY2(ducker->gainDb() < -1.0f, qPrintable(QString::number(ducker->gainDb())));

    // The target's note ends and the detector falls quiet with it. The ducker now has a release to
    // run through, and the engine has to keep the device processing for as long as that takes.
    target->setGenerateSignal(false);
    target->setHasActiveAudio(false);
    source->setGenerateSignal(false);

    for (int i = 0; i < 200; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    QVERIFY2(ducker->gainDb() > -0.1f, qPrintable(QString { "the ducker froze at %1 dB" }.arg(ducker->gainDb())));
}

void SideChainAudioTest::test_audioEngine_silentDeviceWithIdleDucker_shouldStillFollowItsSideChain()
{
    // The other half of the freeze above: a ducker sitting at unity on a device that is not playing
    // reports itself settled, so the engine skips the device and the ducker never gets to see the
    // side chain at all. It can then only ever engage on a block where its own device happens to be
    // making sound, which is exactly backwards -- the whole point of a side chain is that the
    // detector is somebody else's signal.
    AudioEngine engine;
    const auto source = std::make_shared<MockDevice>("Source");
    const auto target = std::make_shared<MockDevice>("Target");
    source->setGenerateSignal(true);
    target->setGenerateSignal(false);
    target->setHasActiveAudio(false);

    const auto ducker = hardDucker();
    setParameter(ducker, Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f);
    target->insertEffectRack().setEffect(0, ducker);

    engine.setDevice(0, source);
    engine.setDevice(1, target);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    for (int i = 0; i < 20; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    QVERIFY2(ducker->gainDb() < -1.0f, qPrintable(QString { "the ducker never engaged: %1 dB" }.arg(ducker->gainDb())));
}

void SideChainAudioTest::test_audioEngine_silentDeviceWithStereoFieldMeter_shouldKeepMeasuringTheSilence()
{
    // A meter in an insert rack is the third way an effect has work to do on a device that has gone
    // quiet, after a release and a side chain: what it displays *is* the silence. Skipping the
    // device leaves the goniometer drawing the last block that had anything in it, and the numbers
    // beside it describing a stereo field that stopped existing seconds ago -- which is worse than
    // showing nothing, because it looks like a live reading.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Device");
    device->setGenerateSignal(true);

    const auto meter = std::make_shared<StereoFieldMeter>();
    meter->addAnalysisViewer();
    device->insertEffectRack().setEffect(0, meter);

    engine.setDevice(0, device);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    for (int i = 0; i < 2000; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }
    QVERIFY2(meter->reading().midDb > -6.0f, qPrintable(QString::number(meter->reading().midDb)));

    device->setGenerateSignal(false);
    device->setHasActiveAudio(false);
    for (int i = 0; i < 4000; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    QVERIFY2(meter->reading().midDb < -40.0f, qPrintable(QString { "the meter froze at %1 dB" }.arg(meter->reading().midDb)));
}

void SideChainAudioTest::test_audioEngine_silentDeviceWithRta_shouldKeepMeasuringTheSilence()
{
    // The same for the other analyser that can sit in an insert rack, and for the same reason: a
    // spectrum frozen at the last note reads as one that is still sounding.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Device");
    device->setGenerateSignal(true);

    device->setToneHz(1000.0);

    const auto rta = std::make_shared<Rta>();
    rta->addAnalysisViewer();
    device->insertEffectRack().setEffect(0, rta);

    engine.setDevice(0, device);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    const auto loudestBand = [&] {
        const auto bands = rta->bandMagnitudesDb();
        return bands.empty() ? -200.0f : *std::ranges::max_element(bands);
    };

    for (int i = 0; i < 2000; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }
    QVERIFY2(loudestBand() > -40.0f, qPrintable(QString::number(loudestBand())));

    device->setGenerateSignal(false);
    device->setHasActiveAudio(false);
    for (int i = 0; i < 4000; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        engine.process(context);
    }

    QVERIFY2(loudestBand() < -60.0f, qPrintable(QString { "the spectrum froze at %1 dB" }.arg(loudestBand())));
}

void SideChainAudioTest::test_audioEngine_serialAndExclusive_shouldProduceIdenticalOutput()
{
    // Real-time playback processes serially; offline render (exclusive mode) may fan out to worker
    // threads. The two paths must produce identical output. Several independent devices in one layer
    // exercise the parallel fan-out and the per-lane summing.
    const auto render = [](bool exclusive, std::vector<double> & out) {
        AudioEngine engine;
        engine.setIsExclusive(exclusive);
        for (int i = 0; i < 5; i++) {
            const auto device = std::make_shared<MockDevice>("Device " + std::to_string(i));
            device->setGenerateSignal(true);
            engine.setDevice(static_cast<size_t>(i), device);
        }
        out.assign(128, 0.0);
        AudioContext context { std::span(out.data(), 128), 64, 44100 };
        engine.process(context);
    };

    std::vector<double> serialOut;
    std::vector<double> exclusiveOut;
    render(false, serialOut);
    render(true, exclusiveOut);

    QCOMPARE(serialOut.size(), exclusiveOut.size());
    for (size_t i = 0; i < serialOut.size(); i++) {
        QVERIFY(std::abs(serialOut[i] - exclusiveOut[i]) < 1e-9);
    }
    // Five devices each emitting 1.0 sum to 5.0 per sample.
    QVERIFY(std::abs(serialOut[0] - 5.0) < 1e-9);
}

void SideChainAudioTest::test_audioEngine_sendEffectAddedAfterProcess_shouldBeApplied()
{
    // AudioEngine caches a snapshot of the send effect rack and only refreshes it when the rack's
    // version changes. A send effect added *after* the first process() must still be applied.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Source");
    device->setGenerateSignal(true); // Emits 1.0
    device->setReverbSend(0, 1.0f); // Route fully to send bus 0
    engine.setDevice(0, device);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    // No send effect yet: output is just the device's dry signal.
    engine.process(context);
    QVERIFY(std::abs(buffer[0] - 1.0) < 1e-9);

    // Add a send effect after the first process(); the cached snapshot must refresh.
    const auto volume = std::make_shared<Volume>();
    volume->setVolume(0.5f);
    engine.sendEffectRack().setEffect(0, volume);

    std::fill(buffer.begin(), buffer.end(), 0.0);
    engine.process(context);

    // Output = dry device (1.0) + wet send (0.5 * 1.0 - 1.0 = -0.5) = 0.5.
    QVERIFY(std::abs(buffer[0] - 0.5) < 1e-6);
}

void SideChainAudioTest::test_audioEngine_sendEffectRackDisabled_shouldStopTheSendEffects()
{
    // Bypassing the send rack has to silence what it returns, not merely stop it being edited.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Source");
    device->setGenerateSignal(true); // Emits 1.0
    device->setReverbSend(0, 1.0f);
    engine.setDevice(0, device);

    const auto volume = std::make_shared<Volume>();
    volume->setVolume(0.5f);
    engine.sendEffectRack().setEffect(0, volume);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    engine.process(context);
    QVERIFY2(std::abs(buffer[0] - 0.5) < 1e-6, "the send effect was not applied to begin with");

    engine.sendEffectRack().setEnabled(false);
    std::fill(buffer.begin(), buffer.end(), 0.0);
    engine.process(context);

    // Only the device's dry signal should remain.
    QVERIFY2(std::abs(buffer[0] - 1.0) < 1e-6, qPrintable(QString { "disabled rack still returned %1" }.arg(buffer[0])));
}

void SideChainAudioTest::test_audioEngine_sendEffectDisabled_shouldReturnNothing()
{
    // Disabling one effect has to silence it the way disabling the whole rack does. Insert racks
    // get this from EffectRack, which skips disabled effects; the send path runs each effect
    // directly and so has to honour the flag itself.
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Source");
    device->setGenerateSignal(true); // Emits 1.0
    device->setReverbSend(0, 1.0f);
    engine.setDevice(0, device);

    const auto volume = std::make_shared<Volume>();
    volume->setVolume(0.5f);
    engine.sendEffectRack().setEffect(0, volume);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    engine.process(context);
    QVERIFY2(std::abs(buffer[0] - 0.5) < 1e-6, "the send effect was not applied to begin with");

    volume->setEnabled(false);
    std::fill(buffer.begin(), buffer.end(), 0.0);
    engine.process(context);

    QVERIFY2(std::abs(buffer[0] - 1.0) < 1e-6, qPrintable(QString { "disabled effect still returned %1" }.arg(buffer[0])));
}

void SideChainAudioTest::test_audioEngine_reverbSendUpdatedAfterProcess_shouldRefreshSnapshot()
{
    AudioEngine engine;
    const auto device = std::make_shared<MockDevice>("Source");
    device->setGenerateSignal(true);
    device->setReverbSend(0, 0.0f);
    engine.setDevice(0, device);

    const auto volume = std::make_shared<Volume>();
    volume->setVolume(0.5f); // Send wet = (0.5 - 1.0) * sendLevel
    engine.sendEffectRack().setEffect(0, volume);

    std::vector<double> buffer(128, 0.0);
    AudioContext context { std::span(buffer.data(), 128), 64, 44100 };

    engine.process(context);
    QVERIFY2(std::abs(buffer[0] - 1.0) < 1e-6, qPrintable(QString { "initial send expected 1.0, got %1" }.arg(buffer[0])));

    // Updating the send level after rendering must invalidate the cached device-send snapshot.
    device->setReverbSend(0, 1.0f);
    std::fill(buffer.begin(), buffer.end(), 0.0);
    engine.process(context);
    QVERIFY2(std::abs(buffer[0] - 0.5) < 1e-6, qPrintable(QString { "updated send expected 0.5, got %1" }.arg(buffer[0])));

    // Clearing the device must refresh the cached device snapshot so it goes silent immediately.
    engine.clearDevice(0);
    std::fill(buffer.begin(), buffer.end(), 0.0);
    engine.process(context);
    QVERIFY2(std::abs(buffer[0]) < 1e-6, qPrintable(QString { "cleared device expected 0.0, got %1" }.arg(buffer[0])));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(side_chain_audio_test, noteahead::SideChainAudioTest)
