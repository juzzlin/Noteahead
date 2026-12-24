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

#include "synth_saw_test.hpp"

#include "common/constants/parameter_keys.hpp"
#include "domain/devices/device_factory.hpp"
#include "domain/dsp/audio_context.hpp"
#include "domain/dsp/sallen_key_filter.hpp"
#include "infra/midi/midi_cc_mapping.hpp"
#include "infra/xml/nahd_xml_reader.hpp"
#include "infra/xml/nahd_xml_writer.hpp"
#include "plugins/devices/synth_saw/synth_saw_device.hpp"
#include "plugins/devices/synth_saw/synth_saw_dialog_model.hpp"
#include "plugins/devices/synth_saw/synth_saw_keys.hpp"
#include "plugins/devices/synth_saw/synth_saw_oscillator.hpp"
#include "plugins/devices/synth_saw/synth_saw_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <span>
#include <vector>

namespace noteahead {

namespace {

constexpr uint32_t SampleRate { 48000 };
constexpr uint32_t BlockFrames { 512 };

struct BlockStats
{
    double rmsL { 0.0 };
    double rmsR { 0.0 };
    double peak { 0.0 };
    bool allFinite { true };
};

BlockStats renderStats(SynthSawDevice & device, size_t blocks)
{
    std::vector<double> buf(BlockFrames * 2, 0.0);
    double sumSqL { 0.0 };
    double sumSqR { 0.0 };
    double peak { 0.0 };
    bool allFinite { true };

    for (size_t b = 0; b < blocks; b++) {
        std::ranges::fill(buf, 0.0);
        AudioContext ctx { std::span<double>(buf), BlockFrames, SampleRate, 128.0 };
        device.processAudio(ctx);
        for (size_t i = 0; i < BlockFrames; i++) {
            const double l { buf[i * 2] };
            const double r { buf[i * 2 + 1] };
            if (!std::isfinite(l) || !std::isfinite(r)) {
                allFinite = false;
            }
            sumSqL += l * l;
            sumSqR += r * r;
            peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
        }
    }

    const double totalFrames { static_cast<double>(blocks * BlockFrames) };
    return {
        .rmsL = std::sqrt(sumSqL / totalFrames),
        .rmsR = std::sqrt(sumSqR / totalFrames),
        .peak = peak,
        .allFinite = allFinite,
    };
}

} // namespace

void SynthSawTest::test_sallenKeyFilter_shouldAttenuateHighFrequenciesAndStayStableUnderResonance()
{
    SallenKeyFilter filter;
    filter.setSampleRate(static_cast<double>(SampleRate));
    filter.setCutoff(300.0);
    filter.setResonance(0.15);
    filter.setDrive(0.1);

    const auto measureSineRms = [&](double freqHz) {
        filter.reset();
        double sumSq { 0.0 };
        constexpr size_t Warmup { 1024 };
        constexpr size_t Measure { 2048 };
        for (size_t i = 0; i < Warmup + Measure; i++) {
            const double x { 0.5 * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / SampleRate) };
            const double y { filter.process(x) };
            if (!std::isfinite(y)) {
                return std::numeric_limits<double>::quiet_NaN();
            }
            if (i >= Warmup) {
                sumSq += y * y;
            }
        }
        return std::sqrt(sumSq / Measure);
    };

    const double lowRms { measureSineRms(100.0) };
    const double highRms { measureSineRms(4000.0) };
    QVERIFY(std::isfinite(lowRms));
    QVERIFY(std::isfinite(highRms));
    QVERIFY(lowRms > highRms * 10.0);

    // Extreme resonance + drive must remain finite and bounded
    filter.reset();
    filter.setCutoff(800.0);
    filter.setResonance(1.0);
    filter.setDrive(1.0);
    double maxAbs { 0.0 };
    for (size_t i = 0; i < 4096; i++) {
        const double x { (i % 100 < 50) ? 1.0 : -1.0 };
        const double y { filter.process(x) };
        QVERIFY(std::isfinite(y));
        maxAbs = std::max(maxAbs, std::abs(y));
    }
    QVERIFY(maxAbs < 4.0);
}

void SynthSawTest::test_oscillatorModels_shouldProduceDistinctZeroDcBoundedWaveformsAndMorphSmoothly()
{
    SynthSawTableBank bank;
    bank.rebuild({
      .character = 0.65,
      .spectralTilt = 0.5,
      .harmonicLimit = 1.0,
      .oddEven = 0.5,
    });

    constexpr double PhaseStep { 220.0 / 48000.0 };
    constexpr size_t CycleSamples { 512 };

    const auto sampleModel = [&](double morph) {
        std::vector<double> cycle(CycleSamples, 0.0);
        for (size_t i = 0; i < CycleSamples; i++) {
            const double phase { static_cast<double>(i) / static_cast<double>(CycleSamples) };
            cycle[i] = bank.sampleMorphed(phase, PhaseStep, morph, 0.55, 0.5, 0.65);
        }
        return cycle;
    };
    const auto verifyFiniteAndBounded = [](const std::vector<double> & v) {
        for (double x : v) {
            QVERIFY(std::isfinite(x));
            QVERIFY(std::abs(x) <= 1.25);
        }
    };

    const auto m0 { sampleModel(0.0) }; // Fourier / Gibbs
    const auto m1 { sampleModel(1.0) }; // Lanczos Smooth
    const auto m2 { sampleModel(2.0) }; // PolyBLEP
    const auto m3 { sampleModel(3.0) }; // Curved Ramp
    verifyFiniteAndBounded(m0);
    verifyFiniteAndBounded(m1);
    verifyFiniteAndBounded(m2);
    verifyFiniteAndBounded(m3);

    const auto meanOf = [](const std::vector<double> & v) {
        double sum { 0.0 };
        for (double x : v) {
            sum += x;
        }
        return sum / static_cast<double>(v.size());
    };
    const auto diffRms = [](const std::vector<double> & a, const std::vector<double> & b) {
        double sumSq { 0.0 };
        for (size_t i = 0; i < a.size(); i++) {
            const double d { a[i] - b[i] };
            sumSq += d * d;
        }
        return std::sqrt(sumSq / static_cast<double>(a.size()));
    };
    const auto corrOf = [](const std::vector<double> & a, const std::vector<double> & b) {
        double ab { 0.0 };
        double aa { 0.0 };
        double bb { 0.0 };
        for (size_t i = 0; i < a.size(); i++) {
            ab += a[i] * b[i];
            aa += a[i] * a[i];
            bb += b[i] * b[i];
        }
        return ab / std::sqrt(aa * bb);
    };

    // Near-zero DC offset across all 4 models
    QVERIFY(std::abs(meanOf(m0)) < 0.02);
    QVERIFY(std::abs(meanOf(m1)) < 0.02);
    QVERIFY(std::abs(meanOf(m2)) < 0.05);
    QVERIFY(std::abs(meanOf(m3)) < 0.08);

    // Distinct waveforms yet phase-aligned (constructive crossfading across morph)
    QVERIFY(diffRms(m0, m1) > 0.02);
    QVERIFY(diffRms(m1, m2) > 0.02);
    QVERIFY(diffRms(m2, m3) > 0.02);
    QVERIFY(corrOf(m0, m1) > 0.80);
    QVERIFY(corrOf(m1, m2) > 0.80);
    QVERIFY(corrOf(m2, m3) > 0.70);

    // Midpoint morph should sit strictly between endpoints
    const auto m05 { sampleModel(0.5) };
    verifyFiniteAndBounded(m05);
    QVERIFY(diffRms(m05, m0) > 0.01);
    QVERIFY(diffRms(m05, m1) > 0.01);
}

void SynthSawTest::test_polyphonyAndUnison_shouldRenderStereoBalancedAudioAndReleaseCleanly()
{
    SynthSawDevice synth { "Synth Saw" };
    synth.setSampleRate(SampleRate);

    // Open filter and short release for deterministic checks
    synth.setKnob(Constants::NahdXml::xmlKeyCutoff(), 0.90f);
    synth.setKnob(Constants::NahdXml::xmlKeyAmpRelease(), 0.05f);
    synth.setKnob(Constants::NahdXml::xmlKeyUnisonWidth(), 0.9f);
    synth.setKnob(Constants::NahdXml::xmlKeyUnisonDetune(), 0.3f);

    // Check L/R energy balance across odd & even unison counts (1..8)
    for (int voices : { 1, 3, 5, 8 }) {
        synth.resetAudio();
        synth.setChoice(Constants::NahdXml::xmlKeyUnisonVoices(), voices);
        synth.processMidiNoteOn(60, 110);
        const auto stats { renderStats(synth, 128) };
        QVERIFY(stats.allFinite);
        QVERIFY(stats.rmsL > 0.02);
        QVERIFY(stats.rmsR > 0.02);
        const double balanceRatio { stats.rmsL / stats.rmsR };
        QVERIFY2(balanceRatio > 0.75 && balanceRatio < 1.33,
                 qPrintable(QString { "Unison=%1 L/R ratio=%2" }.arg(voices).arg(balanceRatio)));
    }

    // Play a 4-note chord and confirm clean release to silence
    synth.resetAudio();
    synth.setChoice(Constants::NahdXml::xmlKeyUnisonVoices(), 4);
    synth.setChoice(Constants::NahdXml::xmlKeyVoiceMode(), 0);
    for (uint8_t n : { uint8_t { 48 }, uint8_t { 55 }, uint8_t { 60 }, uint8_t { 67 } }) {
        synth.processMidiNoteOn(n, 100);
    }
    const auto chordStats { renderStats(synth, 8) };
    QVERIFY(chordStats.rmsL > 0.03);
    QVERIFY(synth.hasActiveAudio());

    for (uint8_t n : { uint8_t { 48 }, uint8_t { 55 }, uint8_t { 60 }, uint8_t { 67 } }) {
        synth.processMidiNoteOff(n);
    }
    renderStats(synth, 40);
    QVERIFY(!synth.hasActiveAudio());

    // Legato mode should glide smoothly without dropping active audio while keys remain held
    synth.reset();
    synth.setChoice(Constants::NahdXml::xmlKeyVoiceMode(), 2);
    synth.setKnob(Constants::NahdXml::xmlKeyGlide(), 0.25f);
    synth.processMidiNoteOn(48, 100);
    renderStats(synth, 2);
    synth.processMidiNoteOn(60, 100);
    const auto glideStats { renderStats(synth, 4) };
    QVERIFY(glideStats.allFinite);
    QVERIFY(glideStats.rmsL > 0.01);
    QVERIFY(synth.hasActiveAudio());
}

void SynthSawTest::test_filterModelsAndModulation_shouldAffectOutputWithoutInstability()
{
    for (int model : { 0, 1, 2 }) {
        SynthSawDevice synth { "Synth Saw" };
        synth.setSampleRate(SampleRate);
        synth.setChoice(Constants::NahdXml::xmlKeyFilterModel(), model);
        synth.setKnob(Constants::NahdXml::xmlKeyCutoff(), 0.45f);
        synth.setKnob(Constants::NahdXml::xmlKeyResonance(), 0.65f);
        synth.setKnob(Constants::NahdXml::xmlKeyFilterDrive(), 0.5f);
        synth.setKnob(Constants::NahdXml::xmlKeyFilterWidth(), 0.35f);
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Source(), 1); // BPM Sync LFO
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Rate(), 0.5f);
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Dest(), 1); // Cutoff
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Amount(), 0.85f);
        synth.setChoice(Constants::NahdXml::xmlKeyMod2Source(), 2); // Mod Envelope
        synth.setKnob(Constants::NahdXml::xmlKeyMod2Rate(), 0.3f);
        synth.setChoice(Constants::NahdXml::xmlKeyMod2Dest(), 3); // Model Morph
        synth.setKnob(Constants::NahdXml::xmlKeyMod2Amount(), 0.9f);

        synth.processMidiNoteOn(48, 120);
        const auto stats { renderStats(synth, 16) };
        QVERIFY(stats.allFinite);
        QVERIFY(stats.rmsL > 0.01);
        QVERIFY(stats.rmsR > 0.01);
        QVERIFY(stats.peak < 2.0);
    }

    // External automation of Cutoff must reach DSP
    SynthSawDevice autoSynth { "Synth Saw" };
    autoSynth.setSampleRate(SampleRate);
    autoSynth.setKnob(Constants::NahdXml::xmlKeyCutoff(), 0.1f);
    autoSynth.setKnob(Constants::NahdXml::xmlKeyFilterEnvAmount(), 0.5f);
    autoSynth.processMidiNoteOn(48, 120);
    const auto darkStats { renderStats(autoSynth, 6) };
    autoSynth.processMidiCc(static_cast<uint8_t>(MidiCcMapping::Controller::SoundController2), 120, 0);
    const auto brightStats { renderStats(autoSynth, 6) };
    QVERIFY(brightStats.rmsL > darkStats.rmsL * 2.0);
}

void SynthSawTest::test_presetsDialogModelAndXmlSerialization_shouldRoundTrip()
{
    DeviceFactory::init();
    const auto created { DeviceFactory::createDevice(SynthSawDevice::typeIdString(), "My Synth Saw") };
    QVERIFY(created != nullptr);
    QCOMPARE(QString::fromStdString(created->typeName()), Constants::synthSawDeviceName());

    const auto dev { std::dynamic_pointer_cast<SynthSawDevice>(created) };
    QVERIFY(dev != nullptr);

    // Every factory preset should produce finite, audible sound
    const auto & presets { SynthSawPresets::presets() };
    QVERIFY(presets.size() >= 10);
    for (int i = 0; i < static_cast<int>(presets.size()); i++) {
        dev->loadPreset(i);
        dev->setSampleRate(SampleRate);
        dev->processMidiNoteOn(60, 110);
        const auto stats { renderStats(*dev, 10) };
        QVERIFY2(stats.allFinite, qPrintable(QString::fromStdString(presets[static_cast<size_t>(i)].name)));
        QVERIFY2(stats.rmsL > 0.005, qPrintable(QString::fromStdString(presets[static_cast<size_t>(i)].name)));
    }

    // Dialog model exposes preview samples and reacts to parameter edits
    const auto model { std::make_shared<SynthSawDialogModel>(dev) };
    QCOMPARE(model->oscillatorPreview().size(), 256);
    QSignalSpy controlsSpy { model.get(), &SynthSawDialogModel::controlsChanged };
    model->setModelMorph(500);
    model->setUnisonVoices(7);
    QVERIFY(controlsSpy.count() >= 1);
    QCOMPARE(dev->choice(Constants::NahdXml::xmlKeyUnisonVoices()), 7);

    // XML round-trip
    dev->setKnob(Constants::NahdXml::xmlKeyModelMorph(), 0.72f);
    dev->setChoice(Constants::NahdXml::xmlKeyFilterModel(), 1);
    dev->setChoice(Constants::NahdXml::xmlKeyUnisonVoices(), 6);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        dev->serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    SynthSawDevice restored { "Restored" };
    restored.deserializeFromXml(reader);
    QVERIFY(std::abs(restored.knob(Constants::NahdXml::xmlKeyModelMorph()) - 0.72f) < 0.001f);
    QCOMPARE(restored.choice(Constants::NahdXml::xmlKeyFilterModel()), 1);
    QCOMPARE(restored.choice(Constants::NahdXml::xmlKeyUnisonVoices()), 6);

    DeviceFactory::clear();
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(synth_saw_test, noteahead::SynthSawTest)
