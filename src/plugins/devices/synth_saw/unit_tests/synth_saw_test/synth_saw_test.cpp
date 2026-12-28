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

#include "common/constants/audio_keys.hpp"
#include "common/constants/parameter_keys.hpp"
#include "domain/devices/device_factory.hpp"
#include "domain/dsp/audio_context.hpp"
#include "domain/dsp/sallen_key_filter.hpp"
#include "domain/tracker/parameter_display.hpp"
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
#include <tuple>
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

std::vector<double> renderLeftFrames(SynthSawDevice & device, size_t totalFrames, double bpm = 128.0)
{
    std::vector<double> out;
    out.reserve(totalFrames);
    std::vector<double> buf(BlockFrames * 2, 0.0);
    size_t remaining { totalFrames };
    while (remaining > 0) {
        const uint32_t frames { static_cast<uint32_t>(std::min<size_t>(remaining, BlockFrames)) };
        std::fill(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frames) * 2, 0.0);
        AudioContext ctx { std::span<double>(buf.data(), frames * 2), frames, SampleRate, bpm };
        device.processAudio(ctx);
        for (uint32_t i = 0; i < frames; i++) {
            out.push_back(buf[i * 2]);
        }
        remaining -= frames;
    }
    return out;
}

double estimateFundamentalHz(const std::vector<double> & samples, double minHz = 110.0, double maxHz = 300.0)
{
    double bestFreq { 0.0 };
    double bestMag { -1.0 };
    const size_t n { samples.size() };
    const double invDenom { 1.0 / static_cast<double>(n - 1) };
    for (double freq = minHz; freq <= maxHz; freq += 2.0) {
        const double omega { 2.0 * std::numbers::pi * freq / static_cast<double>(SampleRate) };
        double re { 0.0 };
        double im { 0.0 };
        for (size_t i = 0; i < n; i++) {
            const double w { 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) * invDenom)) };
            const double x { samples[i] * w };
            re += x * std::cos(omega * static_cast<double>(i));
            im -= x * std::sin(omega * static_cast<double>(i));
        }
        const double mag { std::hypot(re, im) };
        if (mag > bestMag) {
            bestMag = mag;
            bestFreq = freq;
        }
    }
    return bestFreq;
}

void configureCleanGlideSynth(SynthSawDevice & synth, int voiceMode, float glide)
{
    synth.reset();
    synth.setSampleRate(SampleRate);
    synth.setChoice(Constants::NahdXml::xmlKeyUnisonVoices(), 1);
    synth.setKnob(Constants::NahdXml::xmlKeyOscillatorDrift(), 0.0f);
    synth.setKnob(Constants::NahdXml::xmlKeyCutoff(), 1.0f);
    synth.setKnob(Constants::NahdXml::xmlKeyResonance(), 0.0f);
    synth.setKnob(Constants::NahdXml::xmlKeyModelMorph(), 2.0f / 3.0f); // PolyBLEP
    synth.setKnob(Constants::NahdXml::xmlKeyAmpAttack(), 0.0f);
    synth.setKnob(Constants::NahdXml::xmlKeyAmpSustain(), 1.0f);
    synth.setKnob(Constants::NahdXml::xmlKeyAmpRelease(), 0.05f);
    synth.setChoice(Constants::NahdXml::xmlKeyVoiceMode(), voiceMode);
    synth.setKnob(Constants::NahdXml::xmlKeyGlide(), glide);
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

void SynthSawTest::test_glide_polyMonoAndLegato_shouldSweepPitchSmoothly()
{
    constexpr size_t MidDelaySamples { 6144 };
    constexpr size_t WindowSamples { 2048 };
    constexpr size_t SettleSamples { 120000 };
    constexpr double TargetC4Hz { 261.6256 };

    const auto measureDetachedGlide = [&](int voiceMode, bool waitForSilence) {
        SynthSawDevice synth { "Synth Saw" };
        configureCleanGlideSynth(synth, voiceMode, 0.5f);

        synth.processMidiNoteOn(48, 100);
        renderLeftFrames(synth, 4096);
        synth.processMidiNoteOff(48);
        if (waitForSilence) {
            renderLeftFrames(synth, 4096);
            QVERIFY(!synth.hasActiveAudio());
        } else {
            renderLeftFrames(synth, 512);
        }

        synth.processMidiNoteOn(60, 100);
        renderLeftFrames(synth, MidDelaySamples);
        const double midHz { estimateFundamentalHz(renderLeftFrames(synth, WindowSamples)) };
        QVERIFY2(midHz > 145.0 && midHz < 230.0,
                 qPrintable(QString { "Mode=%1 expected mid-glide Hz in (145, 230), got %2" }.arg(voiceMode).arg(midHz)));

        renderLeftFrames(synth, SettleSamples);
        const double settledHz { estimateFundamentalHz(renderLeftFrames(synth, WindowSamples)) };
        QVERIFY2(std::abs(settledHz - TargetC4Hz) < 10.0,
                 qPrintable(QString { "Mode=%1 expected settled Hz near %2, got %3" }.arg(voiceMode).arg(TargetC4Hz).arg(settledHz)));
    };

    // 1. Poly mode detached notes (48 -> NoteOff -> 60)
    measureDetachedGlide(0, false);

    // 2. Mono mode detached notes (48 -> NoteOff -> wait until silent -> 60)
    measureDetachedGlide(1, true);

    // 3. Legato mode detached notes
    measureDetachedGlide(2, true);

    // 4. Legato mode overlapping notes should glide AND preserve active envelope without retriggering attack
    {
        SynthSawDevice synth { "Synth Saw" };
        configureCleanGlideSynth(synth, 2, 0.5f);
        synth.setKnob(Constants::NahdXml::xmlKeyAmpAttack(), 0.5f);

        synth.processMidiNoteOn(48, 100);
        renderLeftFrames(synth, 60000); // Finish slow attack on C3
        synth.processMidiNoteOn(60, 100);

        const auto early { renderLeftFrames(synth, 256) };
        double sumSq { 0.0 };
        for (const double s : early) {
            sumSq += s * s;
        }
        const double earlyRms { std::sqrt(sumSq / static_cast<double>(early.size())) };
        QVERIFY2(earlyRms > 0.02, qPrintable(QString { "Legato retriggered slow attack, early RMS=%1" }.arg(earlyRms)));

        renderLeftFrames(synth, MidDelaySamples - 256);
        const double midHz { estimateFundamentalHz(renderLeftFrames(synth, WindowSamples)) };
        QVERIFY2(midHz > 145.0 && midHz < 230.0,
                 qPrintable(QString { "Legato overlapping expected mid-glide Hz in (145, 230), got %1" }.arg(midHz)));
    }

    // 5. Glide = 0.0f should jump immediately to C4, and resetAudio() should clear glide history
    {
        SynthSawDevice synth { "Synth Saw" };
        configureCleanGlideSynth(synth, 0, 0.0f);
        synth.processMidiNoteOn(48, 100);
        renderLeftFrames(synth, 2048);
        synth.processMidiNoteOff(48);
        renderLeftFrames(synth, 512);
        synth.processMidiNoteOn(60, 100);
        const double immediateHz { estimateFundamentalHz(renderLeftFrames(synth, WindowSamples)) };
        QVERIFY2(std::abs(immediateHz - TargetC4Hz) < 10.0,
                 qPrintable(QString { "Glide=0 expected immediate %1 Hz, got %2" }.arg(TargetC4Hz).arg(immediateHz)));

        synth.setKnob(Constants::NahdXml::xmlKeyGlide(), 0.5f);
        synth.resetAudio();
        synth.processMidiNoteOn(60, 100);
        const double afterResetHz { estimateFundamentalHz(renderLeftFrames(synth, WindowSamples)) };
        QVERIFY2(std::abs(afterResetHz - TargetC4Hz) < 10.0,
                 qPrintable(QString { "After resetAudio expected immediate %1 Hz, got %2" }.arg(TargetC4Hz).arg(afterResetHz)));
    }
}

void SynthSawTest::test_panSpread_polyMonoAndLiveUpdate_shouldSpreadVoicesSymmetrically()
{
    auto setupClean = [](SynthSawDevice & synth, int voiceMode, int unisonVoices, float unisonWidth) {
        synth.setSampleRate(SampleRate);
        synth.setChoice(Constants::NahdXml::xmlKeyVoiceMode(), voiceMode);
        synth.setChoice(Constants::NahdXml::xmlKeyUnisonVoices(), unisonVoices);
        synth.setKnob(Constants::NahdXml::xmlKeyUnisonWidth(), unisonWidth);
        synth.setKnob(Constants::NahdXml::xmlKeyUnisonDetune(), 0.25f);
        synth.setKnob(Constants::NahdXml::xmlKeyCutoff(), 1.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyFilterEnvAmount(), 0.5f);
        synth.setKnob(Constants::NahdXml::xmlKeyAmpAttack(), 0.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyAmpSustain(), 1.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyAmpRelease(), 0.01f);
        synth.setKnob(Constants::NahdXml::xmlKeyPhaseRandomness(), 0.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyOscillatorDrift(), 0.0f);
    };

    // 1. Default panSpread = 0.0f with single unison voice is strictly centered mono
    {
        SynthSawDevice synth { "Synth Saw" };
        setupClean(synth, 0, 1, 0.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 0.0f);
        synth.processMidiNoteOn(60, 110);
        const auto stats { renderStats(synth, 32) };
        QVERIFY(stats.rmsL > 0.02);
        QVERIFY(std::abs(stats.rmsL - stats.rmsR) < 1e-6);
    }

    // 2. Poly mode with panSpread = 1.0f alternates slots (slot 0 -> hard Left, slot 1 -> hard Right) and balances chords
    {
        SynthSawDevice synth { "Synth Saw" };
        setupClean(synth, 0, 1, 0.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 1.0f);

        synth.processMidiNoteOn(60, 110);
        const auto leftNote { renderStats(synth, 32) };
        QVERIFY2(leftNote.rmsL > 0.02 && leftNote.rmsR < leftNote.rmsL * 0.01,
                 qPrintable(QString { "Poly note 0 L=%1 R=%2" }.arg(leftNote.rmsL).arg(leftNote.rmsR)));
        synth.processMidiNoteOff(60);
        renderStats(synth, 16);

        synth.processMidiNoteOn(64, 110);
        const auto rightNote { renderStats(synth, 32) };
        QVERIFY2(rightNote.rmsR > 0.02 && rightNote.rmsL < rightNote.rmsR * 0.01,
                 qPrintable(QString { "Poly note 1 L=%1 R=%2" }.arg(rightNote.rmsL).arg(rightNote.rmsR)));
        synth.processMidiNoteOff(64);
        renderStats(synth, 16);

        // Next 2-note chord occupies slots 2 (Left) & 3 (Right) -> balanced stereo
        synth.processMidiNoteOn(60, 110);
        synth.processMidiNoteOn(67, 110);
        const auto chordStats { renderStats(synth, 64) };
        const double ratio { chordStats.rmsL / chordStats.rmsR };
        QVERIFY2(ratio > 0.85 && ratio < 1.18, qPrintable(QString { "Chord L/R ratio=%1" }.arg(ratio)));
    }

    // 3. Stereo unison preserves energy without dropping layers when panned hard Left
    {
        SynthSawDevice synth { "Synth Saw" };
        setupClean(synth, 0, 4, 1.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 1.0f);
        synth.processMidiNoteOn(60, 110);
        const auto stats { renderStats(synth, 32) };
        QVERIFY2(stats.rmsL > 0.02 && stats.rmsR < stats.rmsL * 0.01,
                 qPrintable(QString { "Unison hard-L L=%1 R=%2" }.arg(stats.rmsL).arg(stats.rmsR)));
    }

    // 4. Mono alternates on detached notes; Legato keeps overlapping gesture on its starting side
    {
        SynthSawDevice monoSynth { "Synth Saw" };
        setupClean(monoSynth, 1, 1, 0.0f);
        monoSynth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 1.0f);
        monoSynth.processMidiNoteOn(60, 110);
        const auto mono0 { renderStats(monoSynth, 24) };
        QVERIFY(mono0.rmsL > 0.02 && mono0.rmsR < mono0.rmsL * 0.01);
        monoSynth.processMidiNoteOff(60);
        renderStats(monoSynth, 16);

        monoSynth.processMidiNoteOn(62, 110);
        const auto mono1 { renderStats(monoSynth, 24) };
        QVERIFY(mono1.rmsR > 0.02 && mono1.rmsL < mono1.rmsR * 0.01);

        SynthSawDevice legatoSynth { "Synth Saw" };
        setupClean(legatoSynth, 2, 1, 0.0f);
        legatoSynth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 1.0f);
        legatoSynth.processMidiNoteOn(60, 110);
        const auto leg0 { renderStats(legatoSynth, 24) };
        QVERIFY(leg0.rmsL > 0.02 && leg0.rmsR < leg0.rmsL * 0.01);
        // Overlapping legato note arrives while held -> stays on Left
        legatoSynth.processMidiNoteOn(64, 110);
        const auto leg1 { renderStats(legatoSynth, 24) };
        QVERIFY(leg1.rmsL > 0.02 && leg1.rmsR < leg1.rmsL * 0.01);
    }

    // 5. Live panSpread change affects an already-held voice without retriggering
    {
        SynthSawDevice synth { "Synth Saw" };
        setupClean(synth, 0, 1, 0.0f);
        synth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 0.0f);
        synth.processMidiNoteOn(60, 110);
        const auto centered { renderStats(synth, 24) };
        QVERIFY(std::abs(centered.rmsL - centered.rmsR) < 1e-6);

        synth.setKnob(Constants::NahdXml::xmlKeyPanSpread(), 1.0f);
        renderStats(synth, 2); // Let output DC blocker settle after channel switch
        const auto spread { renderStats(synth, 24) };
        QVERIFY2(spread.rmsL > 0.02 && spread.rmsR < spread.rmsL * 0.01,
                 qPrintable(QString { "Live update L=%1 R=%2" }.arg(spread.rmsL).arg(spread.rmsR)));
    }
}

void SynthSawTest::test_lfoSyncAndDelayFade_shouldFollowBpmDivisionsAndDelayVibrato()
{
    const auto sliceRms = [](const std::vector<double> & buf, size_t start, size_t len) {
        double sumSq { 0.0 };
        for (size_t i = start; i < start + len; i++) {
            sumSq += buf[i] * buf[i];
        }
        return std::sqrt(sumSq / static_cast<double>(len));
    };

    // 1. BPM sync 1/4 (0.25 -> 2 Hz at 120 BPM) and 1/2 (0.5 -> 1 Hz at 120 BPM) modulating Amp
    for (const auto & [rate, peakSample1, troughSample, peakSample2] : std::vector<std::tuple<float, size_t, size_t, size_t>> {
           { 0.25f, 6000, 18000, 30000 },
           { 0.50f, 12000, 36000, 60000 },
         }) {
        SynthSawDevice synth { "Synth Saw" };
        configureCleanGlideSynth(synth, 0, 0.0f);
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Source(), 1); // LFO Sync
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Waveform(), 3); // Sine
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Rate(), rate);
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Dest(), 10); // Amp
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Amount(), 1.0f); // +1.0
        renderLeftFrames(synth, BlockFrames, 120.0); // Ensure 120 BPM is latched before NoteOn

        synth.processMidiNoteOn(60, 110);
        const auto audio { renderLeftFrames(synth, peakSample2 + 2048, 120.0) };
        const double rPeak1 { sliceRms(audio, peakSample1 - 1024, 2048) };
        const double rTrough { sliceRms(audio, troughSample - 1024, 2048) };
        const double rPeak2 { sliceRms(audio, peakSample2 - 1024, 2048) };
        QVERIFY2(rPeak1 > rTrough * 2.0, qPrintable(QString { "rate=%1 rPeak1=%2 rTrough=%3" }.arg(rate).arg(rPeak1).arg(rTrough)));
        QVERIFY2(rPeak2 > rTrough * 2.0, qPrintable(QString { "rate=%1 rPeak2=%2 rTrough=%3" }.arg(rate).arg(rPeak2).arg(rTrough)));
    }

    // 2. Delayed + faded vibrato stays flat during Delay, then sweeps pitch after Delay + Fade
    {
        SynthSawDevice synth { "Synth Saw" };
        configureCleanGlideSynth(synth, 0, 0.0f);
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Source(), 0); // LFO Free
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Waveform(), 3); // Sine
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Rate(), 0.6f); // ~5.08 Hz
        synth.setChoice(Constants::NahdXml::xmlKeyMod1Dest(), 7); // Pitch
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Amount(), 0.75f); // +0.5 -> +/-6 st
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Delay(), 0.45f); // ~456 ms
        synth.setKnob(Constants::NahdXml::xmlKeyMod1Fade(), 0.35f); // ~214 ms

        synth.processMidiNoteOn(60, 110);
        const auto audio { renderLeftFrames(synth, 50000, 120.0) };
        constexpr double TargetC4Hz { 261.6256 };

        const std::vector<double> early1(audio.begin() + 2400, audio.begin() + 4448);
        const std::vector<double> early2(audio.begin() + 12000, audio.begin() + 14048);
        QVERIFY(std::abs(estimateFundamentalHz(early1, 150.0, 420.0) - TargetC4Hz) < 8.0);
        QVERIFY(std::abs(estimateFundamentalHz(early2, 150.0, 420.0) - TargetC4Hz) < 8.0);

        double minHz { 1000.0 };
        double maxHz { 0.0 };
        for (size_t w = 0; w < 10; w++) {
            const size_t start { 36000 + w * 1024 };
            const std::vector<double> win(audio.begin() + static_cast<std::ptrdiff_t>(start),
                                          audio.begin() + static_cast<std::ptrdiff_t>(start + 1024));
            const double hz { estimateFundamentalHz(win, 150.0, 420.0) };
            minHz = std::min(minHz, hz);
            maxHz = std::max(maxHz, hz);
        }
        QVERIFY2(maxHz - minHz > 60.0, qPrintable(QString { "Expected vibrato sweep > 60 Hz, got min=%1 max=%2" }.arg(minHz).arg(maxHz)));
    }

    // 3. LFO 1-Shot mode + DialogModel & XML round-trip for delay/fade
    {
        const auto dev { std::make_shared<SynthSawDevice>("Synth Saw") };
        dev->setSampleRate(SampleRate);
        dev->setChoice(Constants::NahdXml::xmlKeyMod1Source(), 3); // LFO 1-Shot
        dev->setChoice(Constants::NahdXml::xmlKeyMod1Dest(), 1); // Cutoff
        dev->setKnob(Constants::NahdXml::xmlKeyMod1Amount(), 0.8f);
        dev->setKnob(Constants::NahdXml::xmlKeyMod1Delay(), 0.1f);
        dev->setKnob(Constants::NahdXml::xmlKeyMod1Fade(), 0.2f);
        dev->processMidiNoteOn(60, 110);
        const auto stats { renderStats(*dev, 10) };
        QVERIFY(stats.allFinite);
        QVERIFY(stats.rmsL > 0.01);

        const auto model { std::make_shared<SynthSawDialogModel>(dev) };
        model->setMod1Delay(250);
        model->setMod1Fade(350);
        model->setMod2Delay(450);
        model->setMod2Fade(550);
        QCOMPARE(model->mod1Delay(), 250);
        QCOMPARE(model->mod1Fade(), 350);
        QCOMPARE(model->mod2Delay(), 450);
        QCOMPARE(model->mod2Fade(), 550);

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
        QVERIFY(std::abs(restored.knob(Constants::NahdXml::xmlKeyMod1Delay()) - 0.25f) < 0.002f);
        QVERIFY(std::abs(restored.knob(Constants::NahdXml::xmlKeyMod1Fade()) - 0.35f) < 0.002f);
        QVERIFY(std::abs(restored.knob(Constants::NahdXml::xmlKeyMod2Delay()) - 0.45f) < 0.002f);
        QVERIFY(std::abs(restored.knob(Constants::NahdXml::xmlKeyMod2Fade()) - 0.55f) < 0.002f);
    }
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
    model->setPanSpread(650);
    QVERIFY(controlsSpy.count() >= 1);
    QCOMPARE(dev->choice(Constants::NahdXml::xmlKeyUnisonVoices()), 7);
    QCOMPARE(model->panSpread(), 650);

    // XML round-trip
    dev->setKnob(Constants::NahdXml::xmlKeyModelMorph(), 0.72f);
    dev->setKnob(Constants::NahdXml::xmlKeyPanSpread(), 0.45f);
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
    QVERIFY(std::abs(restored.knob(Constants::NahdXml::xmlKeyPanSpread()) - 0.45f) < 0.001f);
    QCOMPARE(restored.choice(Constants::NahdXml::xmlKeyFilterModel()), 1);
    QCOMPARE(restored.choice(Constants::NahdXml::xmlKeyUnisonVoices()), 6);

    DeviceFactory::clear();
}

void SynthSawTest::test_envelopeParameterDisplays_shouldUseCubicMilliseconds()
{
    namespace Xml = Constants::NahdXml;

    SynthSawDevice synth { "Synth Saw" };

    struct ExpectedDisplay
    {
        QString key;
        double minMs;
        double maxMs;
    };

    const double maxLfoMs { Constants::maxLfoEnvelopeTimeSeconds() * 1000.0 };
    const std::vector<ExpectedDisplay> expected {
        { Xml::xmlKeyAmpAttack(), SynthSawVoice::MinAttackMs, SynthSawVoice::MaxAttackMs },
        { Xml::xmlKeyAmpDecay(), SynthSawVoice::MinDecayReleaseMs, SynthSawVoice::MaxDecayReleaseMs },
        { Xml::xmlKeyAmpRelease(), SynthSawVoice::MinDecayReleaseMs, SynthSawVoice::MaxDecayReleaseMs },
        { Xml::xmlKeyFilterAttack(), SynthSawVoice::MinAttackMs, SynthSawVoice::MaxAttackMs },
        { Xml::xmlKeyFilterDecay(), SynthSawVoice::MinDecayReleaseMs, SynthSawVoice::MaxDecayReleaseMs },
        { Xml::xmlKeyFilterRelease(), SynthSawVoice::MinDecayReleaseMs, SynthSawVoice::MaxDecayReleaseMs },
        { Xml::xmlKeyMod1Delay(), 0.0, maxLfoMs },
        { Xml::xmlKeyMod1Fade(), 0.0, maxLfoMs },
        { Xml::xmlKeyMod2Delay(), 0.0, maxLfoMs },
        { Xml::xmlKeyMod2Fade(), 0.0, maxLfoMs },
    };

    for (const auto & item : expected) {
        const auto param { synth.parameter(item.key.toStdString()) };
        QVERIFY2(param.has_value(), qPrintable(item.key));
        const auto display { param->get().display() };
        QVERIFY2(display.has_value(), qPrintable(item.key));
        QCOMPARE(display->mapping, ParameterDisplay::Mapping::Cubic);
        QCOMPARE(QString::fromStdString(display->unit), QString { "ms" });
        QCOMPARE(display->min, item.minMs);
        QCOMPARE(display->max, item.maxMs);
        QCOMPARE(display->toUnits(0.0), item.minMs);
        QCOMPARE(display->toUnits(1.0), item.maxMs);
    }
}

void SynthSawTest::test_envLink_shouldInitializeMirrorRenderAndSerialize()
{
    namespace Xml = Constants::NahdXml;

    SynthSawDevice synth { "Synth Saw" };
    synth.setSampleRate(SampleRate);
    QCOMPARE(synth.envLink(), false);

    synth.setKnob(Xml::xmlKeyAmpAttack(), 0.12f);
    synth.setKnob(Xml::xmlKeyAmpDecay(), 0.44f);
    synth.setKnob(Xml::xmlKeyAmpSustain(), 0.62f);
    synth.setKnob(Xml::xmlKeyAmpRelease(), 0.31f);
    synth.setKnob(Xml::xmlKeyAmpCurve(), 0.77f);
    synth.setKnob(Xml::xmlKeyFilterAttack(), 0.80f);
    synth.setKnob(Xml::xmlKeyFilterDecay(), 0.10f);
    synth.setKnob(Xml::xmlKeyFilterSustain(), 0.05f);
    synth.setKnob(Xml::xmlKeyFilterRelease(), 0.90f);
    synth.setKnob(Xml::xmlKeyFilterCurve(), 0.15f);

    synth.setEnvLink(true);
    QCOMPARE(synth.envLink(), true);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterAttack()) - 0.12f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterDecay()) - 0.44f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterSustain()) - 0.62f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterRelease()) - 0.31f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterCurve()) - 0.77f) < 0.001f);

    // Mirror Amp edits while linked
    synth.setKnob(Xml::xmlKeyAmpDecay(), 0.27f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterDecay()) - 0.27f) < 0.001f);

    // Compare rendered audio against unlinked reference with matching values
    SynthSawDevice ref { "Reference" };
    ref.setSampleRate(SampleRate);
    ref.setKnob(Xml::xmlKeyAmpAttack(), 0.12f);
    ref.setKnob(Xml::xmlKeyAmpDecay(), 0.27f);
    ref.setKnob(Xml::xmlKeyAmpSustain(), 0.62f);
    ref.setKnob(Xml::xmlKeyAmpRelease(), 0.31f);
    ref.setKnob(Xml::xmlKeyAmpCurve(), 0.77f);
    ref.setKnob(Xml::xmlKeyFilterAttack(), 0.12f);
    ref.setKnob(Xml::xmlKeyFilterDecay(), 0.27f);
    ref.setKnob(Xml::xmlKeyFilterSustain(), 0.62f);
    ref.setKnob(Xml::xmlKeyFilterRelease(), 0.31f);
    ref.setKnob(Xml::xmlKeyFilterCurve(), 0.77f);
    synth.processMidiNoteOn(60, 110);
    ref.processMidiNoteOn(60, 110);
    const auto linkedSamples { renderLeftFrames(synth, 1024) };
    const auto refSamples { renderLeftFrames(ref, 1024) };
    for (size_t i = 0; i < linkedSamples.size(); i++) {
        QVERIFY(std::abs(linkedSamples[i] - refSamples[i]) < 1.0e-9);
    }

    // XML round-trip preserves envLink = true
    QString xml;
    {
        NahdXmlWriter writer { xml };
        synth.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Xml::xmlKeyDevice()) {
    }
    SynthSawDevice restored { "Restored" };
    restored.deserializeFromXml(reader);
    QCOMPARE(restored.envLink(), true);

    // Legacy XML without envLink defaults to false
    QString legacyXml { xml };
    legacyXml.remove(QRegularExpression { R"(\s*<Parameter\s+name="envLink"[^>]*/>\s*\n?)" });
    NahdXmlReader legacyReader { legacyXml };
    while (legacyReader.readNextStartElement() && legacyReader.name() != Xml::xmlKeyDevice()) {
    }
    SynthSawDevice legacy { "Legacy" };
    legacy.deserializeFromXml(legacyReader);
    QCOMPARE(legacy.envLink(), false);

    // Unlink preserves values (no jump) and restores independence
    synth.setEnvLink(false);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterDecay()) - 0.27f) < 0.001f);
    synth.setKnob(Xml::xmlKeyAmpDecay(), 0.88f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyFilterDecay()) - 0.27f) < 0.001f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(synth_saw_test, noteahead::SynthSawTest)
