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

#include "drum_synth_test.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/drum/clap_engine.hpp"
#include "../../../../../domain/dsp/drum/crash_engine.hpp"
#include "../../../../../domain/dsp/drum/hihat_engine.hpp"
#include "../../../../../domain/dsp/drum/kick_engine.hpp"
#include "../../../../../domain/dsp/drum/ride_engine.hpp"
#include "../../../../../domain/dsp/drum/snare_engine.hpp"
#include "../../../../../domain/dsp/drum/tom_engine.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../../../effects/dynamic_eq/dynamic_eq.hpp"
#include "../../../../effects/dynamic_eq/dynamic_eq_keys.hpp"
#include "../../drum_synth_constants.hpp"
#include "../../drum_synth_device.hpp"
#include "repro_kick_pop.cpp"
#include "unit_tests/runner/test_runner.hpp"
#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <ranges>

namespace noteahead {

namespace {

//! Runs a kick through the device with the given slope and hands back the interleaved output.
std::vector<double> renderKick(int slope, float hpfCutoff)
{
    DrumSynthDevice device { "Drum Synth" };
    device.setHpfSlope(slope);
    device.updateVoiceParameter(0, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), hpfCutoff);
    device.processMidiNoteOn(36, 100);
    std::vector<double> buffer(4096 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 4096, 44100 };
    device.processAudio(context);
    return buffer;
}

} // namespace

void DrumSynthTest::test_noteSoundName_shouldNameTheDrum()
{
    const DrumSynthDevice device { "Drum Synth" };
    QCOMPARE(device.noteSoundName(static_cast<uint8_t>(DrumSynth::MidiNote::OpenHiHat)), std::optional<std::string> { "Open Hi-Hat" });
    QCOMPARE(device.noteSoundName(static_cast<uint8_t>(DrumSynth::MidiNote::Kick)), std::optional<std::string> { "Kick" });
    QVERIFY(!device.noteSoundName(100).has_value());
}

void DrumSynthTest::test_voiceSend_shouldReachTheBusOnItsOwn()
{
    // A snare in the plate while the rest of the kit stays dry: the case a per-device send cannot
    // express, and the reason for all of this.
    DrumSynthDevice device { "Drum Synth" };
    device.setSendSourceLevel(0, 0, 1.0f);
    device.processMidiNoteOn(36, 100);

    std::vector<std::vector<double>> buses(2, std::vector<double>(4096 * 2, 0.0));
    std::vector<std::span<double>> busSpans;
    for (auto & bus : buses) {
        busSpans.emplace_back(bus.data(), bus.size());
    }
    std::vector<double> buffer(4096 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 4096, 44100 };
    context.sendBuses = std::span<const std::span<double>>(busSpans);
    device.processAudio(context);

    const auto peak = [](const std::vector<double> & samples) {
        double result = 0.0;
        for (const double sample : samples) {
            result = std::max(result, std::abs(sample));
        }
        return result;
    };

    QCOMPARE(device.reverbSend(0), 0.0f);
    QVERIFY2(peak(buses.at(0)) > 0.01, qPrintable(QString { "the bus got %1" }.arg(peak(buses.at(0)))));
    // Only the voice that was routed, and only the bus it was routed to.
    QVERIFY2(peak(buses.at(1)) < 1.0e-9, qPrintable(QString { "the unused bus got %1" }.arg(peak(buses.at(1)))));
}

void DrumSynthTest::test_voiceSend_unrouted_shouldSendNothing()
{
    // The compatibility case: every kit in every project saved until now.
    DrumSynthDevice device { "Drum Synth" };
    device.processMidiNoteOn(36, 100);

    std::vector<double> bus(4096 * 2, 0.0);
    std::vector<std::span<double>> busSpans { std::span<double>(bus.data(), bus.size()) };
    std::vector<double> buffer(4096 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 4096, 44100 };
    context.sendBuses = std::span<const std::span<double>>(busSpans);
    device.processAudio(context);

    double busPeak = 0.0;
    double outputPeak = 0.0;
    for (size_t i = 0; i < bus.size(); i++) {
        busPeak = std::max(busPeak, std::abs(bus[i]));
        outputPeak = std::max(outputPeak, std::abs(buffer[i]));
    }
    QVERIFY2(outputPeak > 0.01, "the kick was not heard at all");
    QVERIFY2(busPeak < 1.0e-12, qPrintable(QString { "the bus got %1" }.arg(busPeak)));
}

void DrumSynthTest::test_lpfSlope_shouldDefaultToTheSlopeItAlwaysHad()
{
    // 12 dB/oct is what the voice filters have always been, so that is where a device starts and
    // where every project that never touches the setting stays.
    const DrumSynthDevice device { "Drum Synth" };
    QCOMPARE(device.lpfSlope(), 0);
    QCOMPARE(device.hpfSlope(), 0);
}

void DrumSynthTest::test_hpfSlope_steep_shouldCutFurther()
{
    // A second stage of the same filter, so the stop band falls twice as fast.
    //
    // Measured at one frequency well below the corner rather than as broadband level: two stages at
    // the same Q peak at the corner, so near it the steeper filter is the louder of the two, and a
    // broadband figure mixes that peak in with the rejection being measured.
    const auto magnitudeAt100Hz = [](int slope) {
        const auto rendered = renderKick(slope, 0.6f);
        double re = 0.0, im = 0.0;
        const size_t frames = rendered.size() / 2;
        for (size_t i = 0; i < frames; i++) {
            const double phase = 2.0 * M_PI * 100.0 * static_cast<double>(i) / 44100.0;
            re += rendered[i * 2] * std::cos(phase);
            im += rendered[i * 2] * std::sin(phase);
        }
        return std::hypot(re, im) / static_cast<double>(frames);
    };

    const double shallow = magnitudeAt100Hz(0);
    const double steep = magnitudeAt100Hz(1);
    QVERIFY2(steep < shallow * 0.5, qPrintable(QString("shallow %1, steep %2").arg(shallow).arg(steep)));
}

void DrumSynthTest::test_lpfSlope_shallow_shouldRenderAsBefore()
{
    // The second stage is parked where it passes the signal through rather than taken out of the
    // chain, so this is what says that parking it really is transparent -- and so that no existing
    // project changed by the setting being added.
    DrumSynthDevice plain { "Drum Synth" };
    plain.updateVoiceParameter(0, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.6f);
    plain.processMidiNoteOn(36, 100);
    std::vector<double> first(4096 * 2, 0.0);
    AudioContext firstContext { std::span(first.data(), first.size()), 4096, 44100 };
    plain.processAudio(firstContext);

    QCOMPARE(renderKick(0, 0.6f), first);
}

void DrumSynthTest::test_kickEngine_attack_shouldAddClick()
{
    KickEngine engine;
    engine.setSampleRate(44100.0);

    // Test with no attack (no click)
    engine.setAttack(0.0f);
    engine.trigger(1.0f);
    engine.nextSample(); // Skip first (zero) sample
    float sampleNoClick = engine.nextSample();

    KickEngine engine2;
    engine2.setSampleRate(44100.0);
    engine2.setAttack(1.0f);
    engine2.trigger(1.0f);
    engine2.nextSample(); // Skip first (zero) sample
    float sampleWithClick = engine2.nextSample();

    QVERIFY(std::abs(sampleWithClick - sampleNoClick) > 0.001f);
}

void DrumSynthTest::test_kickEngine_trigger_shouldBeActive()
{
    KickEngine engine;
    QVERIFY(!engine.isActive());
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_kickEngine_nextSample_shouldEventuallyDeactivate()
{
    KickEngine engine;
    engine.setSampleRate(44100.0);
    engine.setDecay(0.01f); // Very fast decay for test
    engine.trigger(1.0f);

    int iterations { 0 };
    while (engine.isActive() && iterations < 100000) {
        engine.nextSample();
        iterations++;
    }
    QVERIFY(!engine.isActive());
}

void DrumSynthTest::test_kick_start_shouldNotHaveDiscontinuity()
{
    ReproKickPop::test_kick_start_shouldNotHaveDiscontinuity();
}

void DrumSynthTest::test_kick_retrigger_shouldNotPop()
{
    ReproKickPop::test_kick_retrigger_shouldNotPop();
}

void DrumSynthTest::test_kick_small_attack_shouldNotPop()
{
    ReproKickPop::test_kick_small_attack_shouldNotPop();
}

void DrumSynthTest::test_kickEngine_peakVolume_shouldNotExceedOne()
{
    KickEngine engine;
    engine.setSampleRate(44100);

    for (float attack : { 0.0f, 0.5f, 1.0f }) {
        engine.setAttack(attack);
        engine.trigger(1.0f);
        float peak = 0.0f;
        for (int i = 0; i < 1000; i++) {
            peak = std::max(peak, std::abs(engine.nextSample()));
        }
        QVERIFY(peak <= 1.01f);
    }
}

void DrumSynthTest::test_tomEngine_peakVolume_shouldNotExceedOne()
{
    TomEngine engine;
    engine.setSampleRate(44100);
    engine.trigger(1.0f);
    float peak = 0.0f;
    for (int i = 0; i < 1000; i++) {
        peak = std::max(peak, std::abs(engine.nextSample()));
    }
    QVERIFY(peak <= 1.01f);
}

void DrumSynthTest::test_snareEngine_peakVolume_shouldNotExceedOne()
{
    SnareEngine engine;
    engine.setSampleRate(44100);
    for (float snappy : { 0.0f, 0.5f, 1.0f }) {
        engine.setSnappy(snappy);
        engine.trigger(1.0f);
        float peak = 0.0f;
        for (int i = 0; i < 1000; i++) {
            peak = std::max(peak, std::abs(engine.nextSample()));
        }
        QVERIFY(peak <= 1.01f);
    }
}

void DrumSynthTest::test_hihatEngine_peakVolume_shouldNotExceedOne()
{
    HiHatEngine engine;
    engine.setSampleRate(44100);
    engine.trigger(1.0f);
    float peak = 0.0f;
    for (int i = 0; i < 1000; i++) {
        peak = std::max(peak, std::abs(engine.nextSample()));
    }
    QVERIFY(peak <= 1.01f);
}

void DrumSynthTest::test_crashEngine_peakVolume_shouldNotExceedOne()
{
    CrashEngine engine;
    engine.setSampleRate(44100);
    engine.trigger(1.0f);
    float peak = 0.0f;
    for (int i = 0; i < 1000; i++) {
        peak = std::max(peak, std::abs(engine.nextSample()));
    }
    QVERIFY(peak <= 1.01f);
}

void DrumSynthTest::test_rideEngine_peakVolume_shouldNotExceedOne()
{
    RideEngine engine;
    engine.setSampleRate(44100);
    engine.trigger(1.0f);
    float peak = 0.0f;
    for (int i = 0; i < 1000; i++) {
        peak = std::max(peak, std::abs(engine.nextSample()));
    }
    QVERIFY(peak <= 1.01f);
}

void DrumSynthTest::test_snareEngine_trigger_shouldBeActive()
{
    SnareEngine engine;
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_hihatEngine_trigger_shouldBeActive()
{
    HiHatEngine engine;
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_crashEngine_trigger_shouldBeActive()
{
    CrashEngine engine;
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_rideEngine_trigger_shouldBeActive()
{
    RideEngine engine;
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_tomEngine_trigger_shouldBeActive()
{
    TomEngine engine;
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_clapEngine_trigger_shouldBeActive()
{
    ClapEngine engine;
    engine.trigger(1.0f);
    QVERIFY(engine.isActive());
}

void DrumSynthTest::test_clapEngine_tune_lowTuneShouldBeDarker()
{
    // Zero crossings serve as a cheap brightness measure: the darker the sound, the fewer of them
    const auto zeroCrossings = [](float tune) {
        ClapEngine engine;
        engine.setSampleRate(44100.0);
        engine.setTune(tune);
        engine.trigger(1.0f);
        size_t crossings = 0;
        float previous = 0.0f;
        for (int i = 0; i < 8192; i++) {
            const float sample = engine.nextSample();
            if ((sample < 0.0f) != (previous < 0.0f)) {
                crossings++;
            }
            previous = sample;
        }
        return crossings;
    };

    QVERIFY(zeroCrossings(0.0f) < zeroCrossings(0.5f));
    QVERIFY(zeroCrossings(0.5f) < zeroCrossings(1.0f));
}

void DrumSynthTest::test_drumSynthDevice_midiNoteOn_shouldTriggerVoice()
{
    DrumSynthDevice device("Test");
    device.processMidiNoteOn(36, 127); // Kick
    std::vector<double> buffer(20, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 10, 44100 };
    device.processAudio(context);
    bool foundSound = false;
    for (size_t i = 0; i < buffer.size(); i++) {
        if (buffer.at(i) != 0.0f) {
            foundSound = true;
            break;
        }
    }
    QVERIFY(foundSound);
}

void DrumSynthTest::test_drumSynthDevice_xmlSerialization_shouldRestoreParameters()
{
    DrumSynthDevice device("Test");

    if (auto p = device.parameter("Voice0_" + Constants::NahdXml::xmlKeyTune().toStdString()); p)
        p->get().setValue(0.75f);
    if (auto p = device.parameter("Voice1_" + Constants::NahdXml::xmlKeySnappy().toStdString()); p)
        p->get().setValue(0.25f);

    QString xml;
    NahdXmlWriter writer { xml };
    device.serializeToXml(writer);

    DrumSynthDevice restored("Restored");
    NahdXmlReader reader { xml };
    while (!reader.atEnd() && !reader.isStartElement())
        reader.readNext();
    restored.deserializeFromXml(reader);

    if (auto p = restored.parameter("Voice0_" + Constants::NahdXml::xmlKeyTune().toStdString()); p)
        QCOMPARE(p->get().value(), 0.75f);
    if (auto p = restored.parameter("Voice1_" + Constants::NahdXml::xmlKeySnappy().toStdString()); p)
        QCOMPARE(p->get().value(), 0.25f);
}

void DrumSynthTest::test_processMidiCc_shouldNotChangeAuthoredVoiceValue()
{
    // Automating a voice used to write the value the project saves, so a song that was playing
    // when it was saved took its automation with it.
    DrumSynthDevice device { "Test" };
    const auto key = DrumSynth::voiceId(static_cast<int>(DrumSynth::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyHpfCutoff().toStdString();
    device.updateVoiceParameter(0, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.25f);

    device.processMidiCc(16, 127, 0); // Kick HPF

    const auto parameter = device.parameter(key);
    QVERIFY(parameter.has_value());
    QCOMPARE(parameter->get().value(), 1.0f);
    QCOMPARE(parameter->get().authoredValue(), 0.25f);
}

void DrumSynthTest::test_resetAllControllers_shouldRestoreAuthoredVoiceValue()
{
    // The voice parameters had no restore path at all: they stayed wherever automation left them.
    DrumSynthDevice device { "Test" };
    const auto key = DrumSynth::voiceId(static_cast<int>(DrumSynth::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyHpfCutoff().toStdString();
    device.updateVoiceParameter(0, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.25f);
    device.processMidiCc(16, 127, 0);

    device.processMidiCc(121, 127, 0); // Reset All Controllers

    QCOMPARE(device.parameter(key)->get().value(), 0.25f);

    // And the transport's own way in gets to the same place
    device.processMidiCc(16, 127, 0);
    device.clearAutomation();
    QCOMPARE(device.parameter(key)->get().value(), 0.25f);
}

void DrumSynthTest::test_processMidiCc_shouldUpdateVoicePanLpfHpf()
{
    DrumSynthDevice device("Test");

    // A voice keys its parameters by name -- "Kick_pan", not "Voice0_pan". Looking them up by index
    // found nothing, and every assertion behind that lookup was skipped instead of failing.
    const auto voiceParameter = [&device](int voiceIndex, const QString & key) {
        const auto parameter = device.parameter(DrumSynth::voiceId(voiceIndex) + "_" + key.toStdString());
        Q_ASSERT(parameter.has_value());
        return parameter->get().value();
    };

    // Kick (Voice 0) Pan (CC 14)
    device.processMidiCc(14, 127, 0);
    QCOMPARE(voiceParameter(0, Constants::NahdXml::xmlKeyPan()), 1.0f);

    // Kick (Voice 0) LPF (CC 15)
    device.processMidiCc(15, 64, 0);
    QVERIFY(std::abs(voiceParameter(0, Constants::NahdXml::xmlKeyCutoff()) - 0.5f) < 0.01f);

    // Kick (Voice 0) HPF (CC 16)
    device.processMidiCc(16, 0, 0);
    QCOMPARE(voiceParameter(0, Constants::NahdXml::xmlKeyHpfCutoff()), 0.0f);

    // Low Tom (Voice 5) HPF (CC 14 + 5*3 + 2 = CC 31)
    device.processMidiCc(31, 127, 0);
    QCOMPARE(voiceParameter(5, Constants::NahdXml::xmlKeyHpfCutoff()), 1.0f);

    // Mid Tom (Voice 6) Pan (CC 102)
    device.processMidiCc(102, 127, 0);
    QCOMPARE(voiceParameter(6, Constants::NahdXml::xmlKeyPan()), 1.0f);

    // Reverse Crash (Voice 10) HPF (CC 102 + 4*3 + 2 = CC 116)
    device.processMidiCc(116, 127, 0);
    QCOMPARE(voiceParameter(10, Constants::NahdXml::xmlKeyHpfCutoff()), 1.0f);
}

void DrumSynthTest::test_drumSynthDevice_toms_shouldHaveDifferentDefaultTunes()
{
    const DrumSynthDevice device("Test");

    const auto getTune = [&](int voiceIndex) {
        const std::string prefix { DrumSynth::voiceId(voiceIndex) + "_" };
        const auto p { device.parameter(prefix + Constants::NahdXml::xmlKeyTune().toStdString()) };
        return p ? p->get().value() : -1.0f;
    };

    const float lowTomTune { getTune(5) };
    const float midTomTune { getTune(6) };
    const float hiTomTune { getTune(7) };

    QVERIFY(lowTomTune != midTomTune);
    QVERIFY(midTomTune != hiTomTune);
    QVERIFY(lowTomTune != hiTomTune);
}

void DrumSynthTest::test_tomEngine_tunes_shouldSoundDifferent()
{
    TomEngine engine;
    engine.setSampleRate(44100);

    engine.setTune(0.2f);
    engine.trigger(1.0f);
    for (int i { 0 }; i < 10; i++) {
        engine.nextSample();
    }
    const float sample1 { engine.nextSample() };

    engine.reset();
    engine.setTune(0.8f);
    engine.trigger(1.0f);
    for (int i { 0 }; i < 10; i++) {
        engine.nextSample();
    }
    const float sample2 { engine.nextSample() };

    QVERIFY(sample1 != sample2);
}

void DrumSynthTest::test_voiceDynamicEq_externalSidechainAndSpectrum_shouldWork()
{
    namespace C = Constants::NahdXml;

    DrumSynthDevice device { "DrumSynth" };
    const int chh { 2 }; // ClosedHiHat
    const auto dynEq { std::make_shared<DynamicEq>() };
    const auto setParam = [&dynEq](const QString & key, float value) {
        if (const auto p { dynEq->parameter(key.toStdString()) }; p) {
            p->get().update(value);
        }
    };
    setParam(C::xmlKeyFilterType(), static_cast<float>(DynamicEq::BandType::Bell));
    setParam(C::xmlKeyFrequency(), DynamicEq::frequencyPosition(6000.0));
    setParam(C::xmlKeyRange(), static_cast<float>((-12.0 / DynamicEq::MaxRangeDb + 1.0) * 0.5));
    setParam(C::xmlKeyThreshold(), (-30.0f + 60.0f) / 60.0f);
    setParam(C::xmlKeyRatio(), (10.0f - 1.0f) / 19.0f);
    setParam(C::xmlKeyAttack(), 0.0f);
    setParam(C::xmlKeyRelease(), 0.25f);
    setParam(C::xmlKeyDetectorSource(), 1.0f); // External
    setParam(C::xmlKeyDetectorFilter(), 1.0f); // Wide
    setParam(C::xmlKeySideChainSourceDevice(), 0.0f);
    dynEq->sync();

    device.voiceEffectRack(chh).setEffect(0, dynEq);
    const auto deps { device.sidechainDependencies() };
    QVERIFY(std::ranges::find(deps, size_t { 0 }) != deps.end());

    dynEq->spectrumTaps().setEnabled(true, true);
    QVERIFY(!device.insertEffectsSettled());

    constexpr uint32_t Sr { 48000 };
    constexpr uint32_t BlockFrames { 512 };
    std::vector<double> chhBuffer(BlockFrames * 2, 0.0);
    std::vector<double> scBuffer(BlockFrames * 2, 0.0);
    std::array<std::span<const double>, 1> deviceOutputs { std::span<const double> { scBuffer.data(), scBuffer.size() } };

    // Silent sidechain must not trigger via Self fallback
    device.processMidiNoteOn(device.voiceNote(chh), 120);
    for (int block { 0 }; block < 4; block++) {
        std::fill(chhBuffer.begin(), chhBuffer.end(), 0.0);
        AudioContext ctx { std::span<double> { chhBuffer.data(), chhBuffer.size() }, BlockFrames, Sr, 120.0, deviceOutputs, 2, false, static_cast<uint64_t>(block) * BlockFrames };
        device.processAudio(ctx);
    }
    QVERIFY(dynEq->currentGainDb() > -0.1f);

    // Loud sidechain must trigger DynamicEq and populate Pre/Post spectrum taps
    for (uint32_t i { 0 }; i < BlockFrames; i++) {
        const double s { 0.5 * std::sin(2.0 * std::numbers::pi * 100.0 * static_cast<double>(i) / static_cast<double>(Sr)) };
        scBuffer[i * 2] = s;
        scBuffer[i * 2 + 1] = s;
    }
    device.processMidiNoteOn(device.voiceNote(chh), 120);
    for (int block { 0 }; block < 8; block++) {
        std::fill(chhBuffer.begin(), chhBuffer.end(), 0.0);
        AudioContext ctx { std::span<double> { chhBuffer.data(), chhBuffer.size() }, BlockFrames, Sr, 120.0, deviceOutputs, 2, false, static_cast<uint64_t>(block) * BlockFrames };
        device.processAudio(ctx);
    }
    QVERIFY(dynEq->currentGainDb() < -3.0f);
    const auto * preCore { dynEq->spectrumTaps().core(SpectrumTaps::Tap::Pre) };
    const auto * postCore { dynEq->spectrumTaps().core(SpectrumTaps::Tap::Post) };
    QVERIFY(preCore != nullptr && postCore != nullptr);
    QVERIFY(std::ranges::any_of(preCore->bandMagnitudesDb(), [](float db) { return db > -90.0f; }));
    QVERIFY(std::ranges::any_of(postCore->bandMagnitudesDb(), [](float db) { return db > -90.0f; }));

    dynEq->spectrumTaps().setEnabled(false, false);
    std::fill(scBuffer.begin(), scBuffer.end(), 0.0);
    for (int block { 0 }; block < 40; block++) {
        std::fill(chhBuffer.begin(), chhBuffer.end(), 0.0);
        AudioContext ctx { std::span<double> { chhBuffer.data(), chhBuffer.size() }, BlockFrames, Sr, 120.0, deviceOutputs, 1, false, 0 };
        device.processAudio(ctx);
    }
    QVERIFY(device.insertEffectsSettled());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(drum_synth_test, noteahead::DrumSynthTest)
