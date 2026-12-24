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

#include "bass_synth_td_v2_test.hpp"

#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../acb_control_circuit.hpp"
#include "../../acb_diode_ladder_filter.hpp"
#include "../../bass_synth_td_v2_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QRegularExpression>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <tuple>
#include <vector>

namespace noteahead {

namespace {

std::vector<double> renderLeft(BassSynthTdV2Device & synth, double seconds, uint32_t sampleRate, uint8_t oversampleFactor = 2)
{
    const auto frameCount { static_cast<uint32_t>(std::round(seconds * sampleRate)) };
    std::vector<double> interleaved(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context {
        .buffer = std::span(interleaved.data(), interleaved.size()),
        .frameCount = frameCount,
        .sampleRate = sampleRate,
        .oversampleFactor = oversampleFactor,
    };
    synth.processAudio(context);

    std::vector<double> left(frameCount, 0.0);
    for (uint32_t i { 0 }; i < frameCount; i++) {
        left[i] = interleaved[static_cast<size_t>(i) * 2];
    }
    return left;
}

double peakRange(const std::vector<double> & samples, size_t begin, size_t end)
{
    double peak { 0.0 };
    for (size_t i { begin }; i < std::min(end, samples.size()); i++) {
        peak = std::max(peak, std::abs(samples[i]));
    }
    return peak;
}

double rmsRange(const std::vector<double> & samples, size_t begin, size_t end)
{
    const size_t clippedEnd { std::min(end, samples.size()) };
    if (clippedEnd <= begin) {
        return 0.0;
    }
    double sumSq { 0.0 };
    for (size_t i { begin }; i < clippedEnd; i++) {
        sumSq += samples[i] * samples[i];
    }
    return std::sqrt(sumSq / static_cast<double>(clippedEnd - begin));
}

double brightnessRatio(const std::vector<double> & samples, size_t begin, size_t end)
{
    const size_t clippedEnd { std::min(end, samples.size()) };
    if (clippedEnd <= begin + 1) {
        return 0.0;
    }
    double diffSq { 0.0 };
    double sigSq { 0.0 };
    for (size_t i { begin + 1 }; i < clippedEnd; i++) {
        const double d { samples[i] - samples[i - 1] };
        diffSq += d * d;
        sigSq += samples[i] * samples[i];
    }
    return sigSq > 1.0e-18 ? std::sqrt(diffSq / sigSq) : 0.0;
}

double harmonicMagnitude(const std::vector<double> & samples, size_t begin, size_t end, double freqHz, double sampleRate)
{
    const size_t clippedEnd { std::min(end, samples.size()) };
    if (clippedEnd <= begin + 1) {
        return 0.0;
    }
    const size_t length { clippedEnd - begin };
    double re { 0.0 };
    double im { 0.0 };
    for (size_t i { 0 }; i < length; i++) {
        const double w { 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(length - 1))) };
        const double x { samples[begin + i] * w };
        const double phase { 2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / sampleRate };
        re += x * std::cos(phase);
        im -= x * std::sin(phase);
    }
    return std::hypot(re, im) / static_cast<double>(length);
}

double measuredZeroCrossingFreqHz(const std::vector<double> & samples, size_t begin, size_t end, double sampleRate)
{
    const size_t clippedEnd { std::min(end, samples.size()) };
    int firstCrossing { -1 };
    int lastCrossing { -1 };
    int periods { 0 };
    for (size_t i { begin + 1 }; i < clippedEnd; i++) {
        if (samples[i - 1] <= 0.0 && samples[i] > 0.0) {
            if (firstCrossing < 0) {
                firstCrossing = static_cast<int>(i);
            } else {
                lastCrossing = static_cast<int>(i);
                periods++;
            }
        }
    }
    if (periods < 2 || lastCrossing <= firstCrossing) {
        return 0.0;
    }
    return static_cast<double>(periods) * sampleRate / static_cast<double>(lastCrossing - firstCrossing);
}

double midiFreqHz(uint8_t note)
{
    return 440.0 * std::pow(2.0, (static_cast<int>(note) - 69) / 12.0);
}

} // namespace

void BassSynthTdV2Test::test_serialization_shouldRestoreParameters()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setLpfCutoff(0.75f);
    synth.setWaveform(PolyBlepOscillator::Waveform::Square);
    synth.setSubLevel(0.5f);
    synth.setPitchBendRange(7);
    synth.setAmpDecay(0.25f);
    synth.setAmpDecayLink(false);

    QString xml;
    NahdXmlWriter writer { xml };
    synth.serializeToXml(writer);

    BassSynthTdV2Device synth2 { "Restored BassSynthTdV2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.lpfCutoff(), 0.75f);
    QCOMPARE(static_cast<int>(synth2.waveform()), static_cast<int>(PolyBlepOscillator::Waveform::Square));
    QCOMPARE(synth2.subLevel(), 0.5f);
    QCOMPARE(synth2.pitchBendRange(), 7);
    QVERIFY(std::abs(synth2.ampDecay() - 0.25f) < 0.002f);
    QCOMPARE(synth2.ampDecayLink(), false);
}

void BassSynthTdV2Test::test_midiProcessing_shouldTriggerAudio()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(44100);
    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    QVERIFY(!renderLeft(synth, 0.01, 44100).empty());
    synth.processMidiNoteOff(60);
    synth.processMidiAllNotesOff();
    QVERIFY(!renderLeft(synth, 0.07, 44100).empty());
    QVERIFY(!synth.hasActiveAudio());
}

void BassSynthTdV2Test::test_legatoSlide_shouldStayActive()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSlide(0.5f);

    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    synth.processMidiNoteOn(72, 100);
    QVERIFY(synth.hasActiveAudio());
}

void BassSynthTdV2Test::test_velocityAndAccent_shouldTriggerAudio()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };

    synth.processMidiNoteOn(60, 80);
    QVERIFY(synth.hasActiveAudio());

    synth.processMidiNoteOn(60, 110);
    QVERIFY(synth.hasActiveAudio());
}

void BassSynthTdV2Test::test_legatoSlide_shouldGlideWithoutRetriggeringEnvelopes()
{
    constexpr uint32_t SampleRate { 44100 };
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(SampleRate);
    synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
    synth.setLpfCutoff(1.0f);
    synth.setEnvMod(0.0f);
    synth.setDecay(0.2f);
    synth.setSlide(0.5f);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);

    synth.processMidiNoteOn(60, 100);
    QVERIFY(!renderLeft(synth, 0.03, SampleRate).empty());
    const auto beforeSlide { renderLeft(synth, 0.03, SampleRate) };
    const double peakBefore { peakRange(beforeSlide, 0, beforeSlide.size()) };

    // Overlapping NoteOn with no NoteOff glides pitch without restarting envelopes
    synth.processMidiNoteOn(72, 100);
    const auto rightAfterSlide { renderLeft(synth, 0.03, SampleRate) };
    const double peakAfter { peakRange(rightAfterSlide, 0, rightAfterSlide.size()) };
    QVERIFY2(peakAfter < peakBefore,
             QString("Expected exponential decay to continue across legato slide: peakBefore=%1 peakAfter=%2").arg(peakBefore).arg(peakAfter).toUtf8().constData());

    const auto settledSlide { renderLeft(synth, 0.06, SampleRate) };
    const double freqHz { measuredZeroCrossingFreqHz(settledSlide, 0, settledSlide.size(), SampleRate) };
    QVERIFY2(freqHz > 400.0, QString("Expected pitch to glide toward note 72 (523 Hz), got %1 Hz").arg(freqHz).toUtf8().constData());
}

void BassSynthTdV2Test::test_detachedNoteOn_withSlide_shouldRetriggerEnvelopes()
{
    constexpr uint32_t SampleRate { 44100 };
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(SampleRate);
    synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
    synth.setLpfCutoff(1.0f);
    synth.setEnvMod(0.0f);
    synth.setDecay(0.2f);
    synth.setSlide(0.5f);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);

    synth.processMidiNoteOn(60, 100);
    QVERIFY(!renderLeft(synth, 0.06, SampleRate).empty());

    synth.processMidiNoteOff(60);
    const auto tail { renderLeft(synth, 0.015, SampleRate) };
    const double tailPeak { peakRange(tail, tail.size() * 2 / 3, tail.size()) };

    synth.processMidiNoteOn(62, 100);
    const auto retriggered { renderLeft(synth, 0.02, SampleRate) };
    const double peak2 { peakRange(retriggered, 0, retriggered.size()) };
    QVERIFY2(peak2 > tailPeak && peak2 > 0.3,
             QString("Expected detached note-on to retrigger envelopes: tailPeak=%1 peak2=%2").arg(tailPeak).arg(peak2).toUtf8().constData());
}

void BassSynthTdV2Test::test_noClickOnSlideZero_shouldNotHaveLargeDiscontinuities()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSlide(0.0f);

    synth.processMidiNoteOn(60, 100);

    const int frameCount { 100 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context { .buffer = std::span(buffer.data(), buffer.size()), .frameCount = static_cast<uint32_t>(frameCount), .sampleRate = 44100 };
    synth.processAudio(context);

    synth.processMidiNoteOn(62, 100);
    std::fill(buffer.begin(), buffer.end(), 0.0);
    synth.processAudio(context);

    for (size_t i { 2 }; i < buffer.size(); i += 2) {
        const double diff { std::abs(buffer[i] - buffer[i - 2]) };
        QVERIFY2(diff < 0.5, QString("Large discontinuity detected: %1").arg(diff).toUtf8().constData());
    }
}

void BassSynthTdV2Test::test_outputLevel_shouldBeCorrect()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(44100);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);
    synth.setPan(0.5f);
    synth.setAccent(0.0f);
    synth.setWaveform(PolyBlepOscillator::Waveform::Square);
    synth.setSubLevel(0.0f);
    synth.setDistDrive(0.0f);
    synth.setLpfCutoff(1.0f);

    synth.processMidiNoteOn(60, 127);

    const auto left { renderLeft(synth, 0.03, 44100) };
    const double peak { peakRange(left, 0, left.size()) };

    QVERIFY2(peak > 0.5 && peak < 1.0, QString("Peak level incorrect: %1").arg(peak).toUtf8().constData());
}

void BassSynthTdV2Test::test_noteOff_shouldCutNoteQuickly()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(44100);
    synth.setDecay(1.0f);

    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    QVERIFY(!renderLeft(synth, 0.01, 44100).empty());
    synth.processMidiNoteOff(60);
    QVERIFY(!renderLeft(synth, 0.07, 44100).empty());

    QVERIFY(!synth.hasActiveAudio());
}

void BassSynthTdV2Test::test_sineWave_noClickAtAttack()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(44100);
    synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
    synth.setLpfCutoff(0.5f);
    synth.setEnvMod(0.5f);
    synth.setDecay(0.1f);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);

    for (int i { 0 }; i < 5; i++) {
        synth.processMidiAllNotesOff();
        synth.processMidiNoteOn(36, 100);

        const int frameCount { 128 };
        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { .buffer = std::span(buffer.data(), buffer.size()), .frameCount = static_cast<uint32_t>(frameCount), .sampleRate = 44100 };
        synth.processAudio(context);

        for (size_t j { 1 }; j < 10; j++) {
            const double diff { std::abs(buffer[j * 2] - buffer[(j - 1) * 2]) };
            QVERIFY2(diff < 0.05, QString("Click detected at sample %1: diff %2").arg(j).arg(diff).toUtf8().constData());
        }
    }
}

void BassSynthTdV2Test::test_midiVelocity_shouldAffectVolume()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(44100);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);
    synth.setAccent(0.0f);

    const auto getPeak { [&](uint8_t velocity) {
        synth.resetAudio();
        synth.processMidiNoteOn(60, velocity);
        const auto left { renderLeft(synth, 0.03, 44100) };
        return peakRange(left, 0, left.size());
    } };

    const double peakLow { getPeak(40) };
    const double peakHigh { getPeak(127) };

    QVERIFY2(peakHigh > peakLow, QString("Velocity did not affect volume: peakLow=%1, peakHigh=%2").arg(peakLow).arg(peakHigh).toUtf8().constData());
}

void BassSynthTdV2Test::test_subOscOptimization_shouldSkipSilentSubOsc()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(44100);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);
    synth.setLpfCutoff(1.0f);
    synth.setSubLevel(0.0f);

    const auto getOutput { [&]() {
        synth.resetAudio();
        synth.processMidiNoteOn(60, 100);
        return renderLeft(synth, 0.01, 44100);
    } };

    const auto buffer1 { getOutput() };
    synth.setSubOctave(2);
    const auto buffer2 { getOutput() };

    for (size_t i { 0 }; i < buffer1.size(); i++) {
        QVERIFY2(std::abs(buffer1[i] - buffer2[i]) < 1e-6,
                 QString("Output changed when Sub-oscillator parameters changed: diff=%1").arg(std::abs(buffer1[i] - buffer2[i])).toUtf8().constData());
    }
}

void BassSynthTdV2Test::test_pitchBendRange_shouldScaleBendOffset()
{
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    QCOMPARE(synth.pitchBendRange(), 2);
    QCOMPARE(synth.currentPitchBendOffset(), 0.0f);

    synth.processMidiPitchBend(16383, 0);
    QCOMPARE(std::round(synth.currentPitchBendOffset()), 2.0f);

    synth.processMidiPitchBend(0, 0);
    QCOMPARE(std::round(synth.currentPitchBendOffset()), -2.0f);

    synth.setPitchBendRange(12);
    synth.processMidiPitchBend(16383, 0);
    QCOMPARE(std::round(synth.currentPitchBendOffset()), 12.0f);
}

void BassSynthTdV2Test::test_pitchBendRange_shouldShiftRenderedFrequency()
{
    constexpr uint32_t sampleRate { 44100 };
    constexpr uint32_t frameCount { 8192 };

    const auto zeroCrossings { [=](uint16_t pitchBend) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(sampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.setEnvMod(0.0f);
        synth.setDecay(1.0f);
        synth.setPitchBendRange(12);
        synth.processMidiPitchBend(pitchBend, 0);
        synth.processMidiNoteOn(60, 100);

        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { .buffer = std::span(buffer.data(), buffer.size()), .frameCount = frameCount, .sampleRate = sampleRate };
        synth.processAudio(context);

        size_t crossings { 0 };
        for (size_t i { 2 }; i < buffer.size(); i += 2) {
            if ((buffer.at(i - 2) < 0.0) != (buffer.at(i) < 0.0)) {
                crossings++;
            }
        }
        return crossings;
    } };

    const auto centered { zeroCrossings(8192) };
    QVERIFY(centered > 0);

    const auto bentUp { zeroCrossings(16383) };
    QVERIFY(static_cast<double>(bentUp) > static_cast<double>(centered) * 1.8);
    QVERIFY(static_cast<double>(bentUp) < static_cast<double>(centered) * 2.2);
}

void BassSynthTdV2Test::test_tuning_shouldMatchEqualTemperamentA440()
{
    constexpr uint32_t sampleRate { 48000 };

    for (const uint8_t midiNote : { uint8_t { 24 }, uint8_t { 36 }, uint8_t { 48 }, uint8_t { 60 }, uint8_t { 72 } }) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(sampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.setEnvMod(0.0f);
        synth.setDecay(1.0f);
        synth.processMidiNoteOn(midiNote, 100);

        const auto left { renderLeft(synth, 0.35, sampleRate) };
        const double measuredFreq { measuredZeroCrossingFreqHz(left, 1024, left.size(), sampleRate) };
        QVERIFY(measuredFreq > 0.0);
        const double expectedFreq { midiFreqHz(midiNote) };
        const double centsError { std::abs(1200.0 * std::log2(measuredFreq / expectedFreq)) };
        QVERIFY2(centsError < 5.0, QString("MIDI note %1 tuning error too large: %2 cents").arg(midiNote).arg(centsError).toUtf8().constData());
    }
}

void BassSynthTdV2Test::test_resonanceSweep_shouldBoostResonantPeakWithoutSelfOscillation()
{
    constexpr uint32_t sampleRate { 48000 };

    const auto measureHarmonicRatio { [&](float resonance) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(sampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(0.45f);
        synth.setLpfResonance(resonance);
        synth.setEnvMod(0.0f);
        synth.setDecay(1.0f);
        synth.setAccent(0.0f);
        synth.processMidiNoteOn(36, 100);

        const auto left { renderLeft(synth, 0.10, sampleRate) };
        const double f0 { midiFreqHz(36) };
        const double h1 { harmonicMagnitude(left, 1024, left.size(), f0, sampleRate) };
        double maxResonantHarmonic { 0.0 };
        for (int h { 5 }; h <= 9; h++) {
            maxResonantHarmonic = std::max(maxResonantHarmonic, harmonicMagnitude(left, 1024, left.size(), static_cast<double>(h) * f0, sampleRate));
        }

        const double hHigh { harmonicMagnitude(left, 1024, left.size(), 120.0 * f0, sampleRate) };
        return std::tuple { h1, maxResonantHarmonic / std::max(h1, 1e-9), hHigh };
    } };

    const auto [h1Res0, ratioRes0, highRes0] { measureHarmonicRatio(0.0f) };
    const auto [h1Res2, ratioRes2, highRes2] { measureHarmonicRatio(0.2f) };
    const auto [h1Res5, ratioRes5, highRes5] { measureHarmonicRatio(0.5f) };
    const auto [h1Res8, ratioRes8, highRes8] { measureHarmonicRatio(0.8f) };
    const auto [h1Res10, ratioRes10, highRes10] { measureHarmonicRatio(1.0f) };

    Q_UNUSED(highRes0);
    Q_UNUSED(highRes2);
    QVERIFY(ratioRes2 > ratioRes0);
    QVERIFY(ratioRes5 > ratioRes2);
    QVERIFY(ratioRes8 > ratioRes5);
    QVERIFY(ratioRes10 > ratioRes8);

    const double h1DropDb { 20.0 * std::log10(h1Res10 / h1Res0) };
    QVERIFY2(h1DropDb > -12.0 && h1DropDb < -4.0, QString("Unexpected H1 drop at max resonance: %1 dB").arg(h1DropDb).toUtf8().constData());

    QVERIFY(highRes5 < h1Res5 * 0.1);
    QVERIFY(highRes8 < h1Res8 * 0.1);
    QVERIFY(highRes10 < h1Res10 * 0.1);
}

void BassSynthTdV2Test::test_squareWave_shouldHaveAsymmetricEvenHarmonics()
{
    constexpr uint32_t SampleRate { 48000 };
    constexpr size_t SettleFrames { 4096 };

    const auto measureH2Ratio { [&](uint8_t note) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Square);
        synth.setLpfCutoff(1.0f);
        synth.setEnvMod(0.0f);
        synth.setSubLevel(0.0f);
        synth.setDistDrive(0.0f);
        synth.setDecay(1.0f);
        synth.setAccent(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(note, 100);

        const auto left { renderLeft(synth, 0.40, SampleRate) };
        const double f0 { midiFreqHz(note) };
        const double h1 { harmonicMagnitude(left, SettleFrames, left.size(), f0, SampleRate) };
        const double h2 { harmonicMagnitude(left, SettleFrames, left.size(), 2.0 * f0, SampleRate) };
        return h2 / std::max(h1, 1.0e-12);
    } };

    const double h2RatioC1 { measureH2Ratio(24) };
    const double h2RatioC2 { measureH2Ratio(36) };
    const double h2RatioC3 { measureH2Ratio(48) };

    QVERIFY2(h2RatioC1 > 0.08, QString("Expected strong even harmonic at C1, got H2/H1=%1").arg(h2RatioC1).toUtf8().constData());
    QVERIFY2(h2RatioC2 > 0.08, QString("Expected strong even harmonic at C2, got H2/H1=%1").arg(h2RatioC2).toUtf8().constData());
    QVERIFY2(h2RatioC1 > h2RatioC3, QString("Expected higher H2/H1 at C1 (%1) than C3 (%2)").arg(h2RatioC1).arg(h2RatioC3).toUtf8().constData());

    BassSynthTdV2Device subSynth { "Test BassSynthTdV2" };
    subSynth.setSampleRate(SampleRate);
    subSynth.setWaveform(PolyBlepOscillator::Waveform::Sine);
    subSynth.setLpfCutoff(1.0f);
    subSynth.setEnvMod(0.0f);
    subSynth.setSubOctave(2);
    subSynth.setSubLevel(1.0f);
    subSynth.setDistDrive(0.0f);
    subSynth.setDecay(1.0f);
    subSynth.setAccent(0.0f);
    subSynth.processMidiNoteOn(60, 100);

    const auto subOut { renderLeft(subSynth, 0.40, SampleRate) };
    const double fSub { midiFreqHz(60) * 0.25 };
    const double subH1 { harmonicMagnitude(subOut, SettleFrames, subOut.size(), fSub, SampleRate) };
    const double subH2 { harmonicMagnitude(subOut, SettleFrames, subOut.size(), 2.0 * fSub, SampleRate) };
    const double subH3 { harmonicMagnitude(subOut, SettleFrames, subOut.size(), 3.0 * fSub, SampleRate) };
    QVERIFY(subH2 / std::max(subH1, 1.0e-12) < 0.03);
    QVERIFY(subH3 / std::max(subH1, 1.0e-12) > 0.15);
}

void BassSynthTdV2Test::test_envelopes_shouldBeExponentialAndDecoupleVcaFromFastFilterDecay()
{
    constexpr uint32_t SampleRate { 44100 };

    {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setDecay(0.0f);
        synth.setEnvMod(1.0f);
        synth.setLpfCutoff(0.35f);
        synth.setLpfResonance(0.0f);
        synth.setAccent(0.0f);
        synth.setDistDrive(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(36, 100);

        const auto left { renderLeft(synth, 0.20, SampleRate) };
        const double earlyBright { brightnessRatio(left, static_cast<size_t>(0.005 * SampleRate), static_cast<size_t>(0.035 * SampleRate)) };
        const double lateBright { brightnessRatio(left, static_cast<size_t>(0.065 * SampleRate), static_cast<size_t>(0.100 * SampleRate)) };
        const double tailRms { rmsRange(left, static_cast<size_t>(0.120 * SampleRate), static_cast<size_t>(0.160 * SampleRate)) };

        QVERIFY2(lateBright < earlyBright * 0.6,
                 QString("Expected fast filter decay to darken early: earlyBright=%1 lateBright=%2").arg(earlyBright).arg(lateBright).toUtf8().constData());
        QVERIFY2(tailRms > 0.01,
                 QString("Expected decoupled VCA body to remain audible at 120-160 ms, tailRms=%1").arg(tailRms).toUtf8().constData());
    }

    {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
        synth.setLpfCutoff(1.0f);
        synth.setEnvMod(0.0f);
        synth.setAccent(0.0f);
        synth.setDistDrive(0.0f);
        synth.setDecay(0.5f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(48, 100);

        const auto left { renderLeft(synth, 0.55, SampleRate) };
        const double rmsEarly { rmsRange(left, static_cast<size_t>(0.005 * SampleRate), static_cast<size_t>(0.055 * SampleRate)) };
        const double rmsLate { rmsRange(left, static_cast<size_t>(0.450 * SampleRate), static_cast<size_t>(0.500 * SampleRate)) };
        const double dropDb { 20.0 * std::log10(rmsEarly / std::max(rmsLate, 1.0e-12)) };
        QVERIFY2(dropDb > 8.0, QString("Expected exponential VCA drop > 8 dB by 450-500 ms, got %1 dB").arg(dropDb).toUtf8().constData());
    }
}

void BassSynthTdV2Test::test_distortion_shouldBeAsymmetricPostVcaAndSampleRateInvariant()
{
    constexpr uint32_t SampleRate { 48000 };
    constexpr size_t SettleFrames { 4096 };
    const double f48 { midiFreqHz(48) };

    {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
        synth.setLpfCutoff(1.0f);
        synth.setEnvMod(0.0f);
        synth.setAccent(0.0f);
        synth.setDistDrive(0.6f);
        synth.setDistTone(1.0f);
        synth.setDecay(1.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(48, 127);

        const auto left { renderLeft(synth, 0.30, SampleRate) };
        const double h1 { harmonicMagnitude(left, SettleFrames, left.size(), f48, SampleRate) };
        const double h2 { harmonicMagnitude(left, SettleFrames, left.size(), 2.0 * f48, SampleRate) };
        const double h2Ratio { h2 / std::max(h1, 1.0e-12) };
        QVERIFY2(h2Ratio > 0.03, QString("Expected asymmetric H2/H1 > 0.03, got %1").arg(h2Ratio).toUtf8().constData());
    }

    {
        const auto brightnessForOversample { [](uint8_t osFactor) {
            BassSynthTdV2Device synth { "Test BassSynthTdV2" };
            synth.setSampleRate(SampleRate);
            synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
            synth.setLpfCutoff(1.0f);
            synth.setEnvMod(0.0f);
            synth.setDistDrive(0.7f);
            synth.setDistTone(0.25f);
            synth.setDecay(1.0f);
            synth.setVolume(1.0f);
            synth.setGain(0.5f);
            synth.processMidiNoteOn(36, 100);
            const auto left { renderLeft(synth, 0.20, SampleRate, osFactor) };
            return brightnessRatio(left, 2048, left.size());
        } };
        const double b1x { brightnessForOversample(1) };
        const double b4x { brightnessForOversample(4) };
        const double diffDb { std::abs(20.0 * std::log10(b1x / std::max(b4x, 1.0e-12))) };
        QVERIFY2(diffDb < 2.5, QString("Expected DistTone invariance across 1x vs 4x, diff=%1 dB").arg(diffDb).toUtf8().constData());
    }

    {
        const auto thdForVelocity { [&](uint8_t vel) {
            BassSynthTdV2Device synth { "Test BassSynthTdV2" };
            synth.setSampleRate(SampleRate);
            synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
            synth.setLpfCutoff(1.0f);
            synth.setEnvMod(0.0f);
            synth.setAccent(0.0f);
            synth.setDistDrive(0.4f);
            synth.setDistTone(1.0f);
            synth.setDecay(1.0f);
            synth.setVolume(1.0f);
            synth.setGain(0.5f);
            synth.processMidiNoteOn(48, vel);
            const auto left { renderLeft(synth, 0.30, SampleRate) };
            const double h1 { harmonicMagnitude(left, SettleFrames, left.size(), f48, SampleRate) };
            const double h2 { harmonicMagnitude(left, SettleFrames, left.size(), 2.0 * f48, SampleRate) };
            const double h3 { harmonicMagnitude(left, SettleFrames, left.size(), 3.0 * f48, SampleRate) };
            return (h2 + h3) / std::max(h1, 1.0e-12);
        } };
        const double thdLow { thdForVelocity(30) };
        const double thdHigh { thdForVelocity(127) };
        QVERIFY2(thdHigh > thdLow * 2.0,
                 QString("Expected high velocity distortion (%1) > 2x low velocity (%2)").arg(thdHigh).arg(thdLow).toUtf8().constData());
    }
}

void BassSynthTdV2Test::test_accent_shouldShortenFilterDecayAndBoostResonantSweep()
{
    constexpr uint32_t SampleRate { 44100 };
    const auto measureNote { [](uint8_t velocity) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setDecay(0.8f);
        synth.setAccent(1.0f);
        synth.setLpfCutoff(0.2f);
        synth.setEnvMod(0.5f);
        synth.setLpfResonance(0.7f);
        synth.setDistDrive(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(36, velocity);

        const auto left { renderLeft(synth, 0.50, SampleRate) };
        const double early { brightnessRatio(left, static_cast<size_t>(0.010 * SampleRate), static_cast<size_t>(0.045 * SampleRate)) };
        const double late { brightnessRatio(left, static_cast<size_t>(0.250 * SampleRate), static_cast<size_t>(0.350 * SampleRate)) };
        return std::tuple { early, late / std::max(early, 1.0e-12) };
    } };

    const auto [earlyUnacc, decayRatioUnacc] { measureNote(90) };
    const auto [earlyAcc, decayRatioAcc] { measureNote(127) };

    QVERIFY2(earlyAcc > earlyUnacc,
             QString("Expected accented early transient to be brighter: acc=%1 unacc=%2").arg(earlyAcc).arg(earlyUnacc).toUtf8().constData());
    QVERIFY2(decayRatioAcc < decayRatioUnacc,
             QString("Expected accented filter decay to drop faster: acc=%1 unacc=%2").arg(decayRatioAcc).arg(decayRatioUnacc).toUtf8().constData());
}

void BassSynthTdV2Test::test_lowCutoffSweep_shouldSustainDeepSweetResonanceAndSmoothTravel()
{
    constexpr uint32_t SampleRate { 48000 };

    const auto lowFundamentalDb { [&](float resonance) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(0.15f);
        synth.setLpfResonance(resonance);
        synth.setEnvMod(0.0f);
        synth.setDecay(1.0f);
        synth.setAccent(0.0f);
        synth.setDistDrive(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(36, 100);
        const auto left { renderLeft(synth, 0.25, SampleRate) };
        const double mag { harmonicMagnitude(left, 2048, left.size(), midiFreqHz(36), SampleRate) };
        return 20.0 * std::log10(std::max(mag, 1.0e-12));
    } };

    const double res0Db { lowFundamentalDb(0.0f) };
    const double res85Db { lowFundamentalDb(0.85f) };
    QVERIFY2(res85Db - res0Db > 6.0,
             QString("Expected strong low-cutoff resonant lift at 65 Hz: res0=%1 dB res85=%2 dB").arg(res0Db).arg(res85Db).toUtf8().constData());

    const auto sweepBrightness { [&](float cutoff) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(cutoff);
        synth.setLpfResonance(0.6f);
        synth.setEnvMod(0.25f);
        synth.setDecay(0.3f);
        synth.setAccent(0.0f);
        synth.setDistDrive(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(36, 100);
        const auto left { renderLeft(synth, 0.20, SampleRate) };
        return brightnessRatio(left, 512, left.size());
    } };

    const double b15 { sweepBrightness(0.15f) };
    const double b30 { sweepBrightness(0.30f) };
    const double b45 { sweepBrightness(0.45f) };
    const double b60 { sweepBrightness(0.60f) };
    QVERIFY2(b30 > b15 && b45 > b30 && b60 > b45,
             QString("Expected monotonic sweep brightness: 0.15=%1 0.30=%2 0.45=%3 0.60=%4").arg(b15).arg(b30).arg(b45).arg(b60).toUtf8().constData());
}

void BassSynthTdV2Test::test_noteOn_velocityZero_shouldReleaseVoice()
{
    constexpr uint32_t SampleRate { 44100 };
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(SampleRate);
    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());
    QVERIFY(!renderLeft(synth, 0.01, SampleRate).empty());

    synth.processMidiNoteOn(60, 0);
    QVERIFY(!renderLeft(synth, 0.07, SampleRate).empty());
    QVERIFY(!synth.hasActiveAudio());
}

void BassSynthTdV2Test::test_acbLadder_shouldGenerateEvenHarmonicsOnSymmetricSubAtHighResonance()
{
    constexpr uint32_t SampleRate { 192000 };
    constexpr size_t TotalFrames { 38400 };
    constexpr double FreqHz { 65.406 };

    const auto measureSubEvenHarmonics { [&](double resonance) {
        AcbDiodeLadderFilter filter;
        filter.setSampleRate(SampleRate);
        filter.setCutoff(0.44);
        filter.setResonance(resonance);
        filter.setDrive(0.0);

        std::vector<double> out(TotalFrames, 0.0);
        for (size_t i { 0 }; i < TotalFrames; i++) {
            const double phase { std::fmod(FreqHz * static_cast<double>(i) / static_cast<double>(SampleRate), 1.0) };
            const float sq { phase < 0.5 ? 0.65f : -0.65f };
            out[i] = static_cast<double>(filter.process(sq));
        }

        const double h1 { harmonicMagnitude(out, TotalFrames / 3, TotalFrames, FreqHz, SampleRate) };
        const double h6 { harmonicMagnitude(out, TotalFrames / 3, TotalFrames, 6.0 * FreqHz, SampleRate) };
        const double h8 { harmonicMagnitude(out, TotalFrames / 3, TotalFrames, 8.0 * FreqHz, SampleRate) };
        return 20.0 * std::log10(std::max(h6 + h8, 1.0e-12) / std::max(h1, 1.0e-12));
    } };

    const double evenRelRes0Db { measureSubEvenHarmonics(0.0) };
    const double evenRelRes95Db { measureSubEvenHarmonics(0.95) };
    const double bloomDb { evenRelRes95Db - evenRelRes0Db };
    QVERIFY2(bloomDb > 10.0,
             QString("Expected nonlinear diode ladder even-harmonic bloom > 10 dB: res0=%1 dB res95=%2 dB").arg(evenRelRes0Db).arg(evenRelRes95Db).toUtf8().constData());
}

void BassSynthTdV2Test::test_acbLadder_extremeSettingsStress_shouldStayFiniteAndBounded()
{
    constexpr uint32_t BaseRate { 48000 };
    for (const uint8_t os : { uint8_t { 1 }, uint8_t { 2 }, uint8_t { 4 } }) {
        const uint32_t sr { BaseRate * os };
        const size_t n { sr / 20 };
        for (const double cutoff : { 0.0, 0.15, 0.5, 0.99, 1.0 }) {
            AcbDiodeLadderFilter filter;
            filter.setSampleRate(sr);
            filter.setCutoff(cutoff);
            filter.setResonance(1.0);
            filter.setDrive(1.0);

            double maxAbs { 0.0 };
            for (size_t i { 0 }; i < n; i++) {
                const double phase { std::fmod(65.406 * static_cast<double>(i) / static_cast<double>(sr), 1.0) };
                const float saw { static_cast<float>((2.0 * phase - 1.0) * 1.2) };
                const float y { filter.process(saw) };
                QVERIFY2(std::isfinite(y),
                         QString("Non-finite output at OS=%1 cutoff=%2").arg(os).arg(cutoff).toUtf8().constData());
                maxAbs = std::max(maxAbs, std::abs(static_cast<double>(y)));
            }
            const double maxAllowed { os >= 2 ? 5.0 : 35.0 };
            QVERIFY2(maxAbs <= maxAllowed,
                     QString("Unbounded output at OS=%1 cutoff=%2: maxAbs=%3").arg(os).arg(cutoff).arg(maxAbs).toUtf8().constData());
        }
    }
}

void BassSynthTdV2Test::test_accentWowCapacitor_shouldStackOnConsecutiveAccents()
{
    constexpr uint32_t SampleRate { 48000 };
    BassSynthTdV2Device synth { "Test BassSynthTdV2" };
    synth.setSampleRate(SampleRate);
    synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
    synth.setLpfCutoff(0.22f);
    synth.setLpfResonance(0.85f);
    synth.setEnvMod(0.55f);
    synth.setDecay(0.45f);
    synth.setAccent(0.95f);
    synth.setDistDrive(0.0f);
    synth.setVolume(1.0f);
    synth.setGain(0.5f);

    const auto playStep { [&](uint8_t velocity) {
        synth.processMidiNoteOn(36, velocity);
        const auto seg { renderLeft(synth, 0.125, SampleRate, 4) };
        return brightnessRatio(seg, static_cast<size_t>(0.005 * SampleRate), static_cast<size_t>(0.060 * SampleRate));
    } };

    const double b1 { playStep(127) };
    const double b2 { playStep(127) };
    const double b3 { playStep(127) };
    const double b4 { playStep(90) };

    QVERIFY2(b2 > b1, QString("Expected 2nd consecutive accent to brighten over 1st: b1=%1 b2=%2").arg(b1).arg(b2).toUtf8().constData());
    QVERIFY2(b3 > b2, QString("Expected 3rd consecutive accent to stack over 2nd: b2=%1 b3=%2").arg(b2).arg(b3).toUtf8().constData());
    QVERIFY2(b4 < b3, QString("Expected unaccented 4th note to drop below 3rd accent: b3=%1 b4=%2").arg(b3).arg(b4).toUtf8().constData());
}

void BassSynthTdV2Test::test_envMod_shouldShiftRestingCutoffDarkerWhilePeaksBrighter()
{
    constexpr uint32_t SampleRate { 48000 };
    const auto renderWithEnvMod { [&](float envMod) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setLpfCutoff(0.35f);
        synth.setLpfResonance(0.0f);
        synth.setEnvMod(envMod);
        synth.setDecay(0.0f); // Fast filter decay so late body reveals resting cutoff
        synth.setAccent(0.0f);
        synth.setDistDrive(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(36, 100);
        const auto left { renderLeft(synth, 0.25, SampleRate) };
        const double early { brightnessRatio(left, static_cast<size_t>(0.003 * SampleRate), static_cast<size_t>(0.025 * SampleRate)) };
        const double late { brightnessRatio(left, static_cast<size_t>(0.150 * SampleRate), static_cast<size_t>(0.220 * SampleRate)) };
        return std::tuple { early, late };
    } };

    const auto [earlyLow, lateLow] { renderWithEnvMod(0.0f) };
    const auto [earlyHigh, lateHigh] { renderWithEnvMod(0.9f) };

    QVERIFY2(earlyHigh > earlyLow,
             QString("Expected higher EnvMod to brighten attack peak: low=%1 high=%2").arg(earlyLow).arg(earlyHigh).toUtf8().constData());
    QVERIFY2(lateHigh < lateLow,
             QString("Expected higher EnvMod to pull resting tail darker: low=%1 high=%2").arg(lateLow).arg(lateHigh).toUtf8().constData());
}

void BassSynthTdV2Test::test_cvSlide_shouldGlideExponentiallyInPitch()
{
    constexpr double SampleRate { 96000.0 };
    AcbControlCircuit ctrl;
    ctrl.setSampleRate(SampleRate);
    ctrl.setParameters(0.5, 0.0, 0.0, 0.5, 0.0);

    // Note 36 (C-2 = 65.41 Hz) -> Note 60 (C-4 = 261.63 Hz); exponential midpoint is C-3 (130.81 Hz),
    // whereas linear-Hz midpoint would be 163.52 Hz.
    ctrl.triggerNote(36, false, false);
    for (int i { 0 }; i < 100; i++) {
        (void)ctrl.process();
    }
    ctrl.triggerNote(60, false, true);

    double freqAtGeometricMidpoint { 0.0 };
    const double targetFreq { 261.625565 };
    const double startFreq { 65.406391 };
    const double linearMidHz { 0.5 * (startFreq + targetFreq) };
    double timeTo130Hz { -1.0 };
    double timeToTotal80Pct { -1.0 };
    for (int i { 0 }; i < static_cast<int>(SampleRate * 0.5); i++) {
        const auto step { ctrl.process() };
        const double t { static_cast<double>(i) / SampleRate };
        if (timeTo130Hz < 0.0 && step.pitchFreqHz >= 130.81) {
            timeTo130Hz = t;
            freqAtGeometricMidpoint = step.pitchFreqHz;
        }
        if (timeToTotal80Pct < 0.0 && step.pitchFreqHz >= 210.0) {
            timeToTotal80Pct = t;
        }
    }
    // Exponential CV glide reaches geometric midpoint C-3 (~130.8 Hz) at <= 30% of the time needed
    // for linear-Hz glide to reach 80% (~210 Hz), and stays well below linearMidHz at half the RC step.
    QVERIFY(timeTo130Hz > 0.0 && timeToTotal80Pct > timeTo130Hz);
    QVERIFY(freqAtGeometricMidpoint < linearMidHz);

    // Verify exact exponential symmetry in log2(freq): after 1 * tau, pitch CV covers (1 - 1/e) of 2 octaves = +1.2642 octaves -> ~157.0 Hz
    AcbControlCircuit ctrlTau;
    ctrlTau.setSampleRate(SampleRate);
    ctrlTau.setParameters(0.5, 0.0, 0.0, 0.5, 0.0);
    ctrlTau.triggerNote(36, false, false);
    ctrlTau.triggerNote(60, false, true);
    const double tauSlide { (0.01 * std::pow(200.0, 0.5)) / 4.6 }; // RC tau matching mapExponential(0.5, 0.01, 2.0) / 4.6
    const int nTau { static_cast<int>(std::round(tauSlide * SampleRate)) };
    double fAtTau { 0.0 };
    for (int i { 0 }; i < nTau; i++) {
        fAtTau = ctrlTau.process().pitchFreqHz;
    }
    const double expectedExpMid { startFreq * std::exp2(2.0 * (1.0 - std::exp(-1.0))) };
    QVERIFY2(std::abs(fAtTau - expectedExpMid) < 1.0,
             QString("Expected exponential CV pitch at tau (%1 Hz), got %2 Hz (linear would be %3 Hz)").arg(expectedExpMid).arg(fAtTau).arg(linearMidHz).toUtf8().constData());
}

void BassSynthTdV2Test::test_continuousRcEnvelope_shouldRechargeSmoothlyWithoutClick()
{
    constexpr double SampleRate { 96000.0 };
    AcbControlCircuit ctrl;
    ctrl.setSampleRate(SampleRate);
    ctrl.setParameters(0.4, 0.5, 0.5, 0.0, 0.5);

    ctrl.triggerNote(36, false, false);
    double beforeRetriggerAmp { 0.0 };
    for (int i { 0 }; i < static_cast<int>(0.04 * SampleRate); i++) {
        beforeRetriggerAmp = ctrl.process().ampEnv;
    }
    QVERIFY(beforeRetriggerAmp > 0.2);

    // Retrigger while decaying: capacitor voltage must never drop toward zero first
    ctrl.triggerNote(48, false, false);
    const double firstAfterRetrigger { ctrl.process().ampEnv };
    QVERIFY2(firstAfterRetrigger >= beforeRetriggerAmp * 0.99,
             QString("Envelope dropped on retrigger: before=%1 after=%2").arg(beforeRetriggerAmp).arg(firstAfterRetrigger).toUtf8().constData());
}

void BassSynthTdV2Test::test_td3moResonanceSweepCalibration()
{
    constexpr uint32_t SampleRate { 48000 };
    constexpr double F0 { 65.406 };

    const auto measure { [&](float res) {
        BassSynthTdV2Device synth { "Test BassSynthTdV2" };
        synth.setSampleRate(SampleRate);
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(0.22f);
        synth.setLpfResonance(res);
        synth.setEnvMod(0.35f);
        synth.setDecay(0.45f);
        synth.setAccent(0.0f);
        synth.setDistDrive(0.0f);
        synth.setVolume(1.0f);
        synth.setGain(0.5f);
        synth.processMidiNoteOn(36, 100);

        const auto left { renderLeft(synth, 0.15, SampleRate, 4) };
        const size_t b { static_cast<size_t>(0.020 * SampleRate) };
        const size_t e { static_cast<size_t>(0.070 * SampleRate) };
        const double h1 { harmonicMagnitude(left, b, e, F0, SampleRate) };
        double maxComp { -999.0 };
        for (int k { 1 }; k <= 12; k++) {
            const double m { harmonicMagnitude(left, b, e, k * F0, SampleRate) };
            const double comp { 20.0 * std::log10(std::max(m, 1.0e-12)) + 20.0 * std::log10(static_cast<double>(k)) };
            maxComp = std::max(maxComp, comp);
        }
        const double h1Comp { 20.0 * std::log10(std::max(h1, 1.0e-12)) };
        return std::tuple { h1, maxComp - h1Comp };
    } };

    const auto [h1_0, boost_0] { measure(0.0f) };
    const auto [h1_5, boost_5] { measure(0.5f) };
    const auto [h1_10, boost_10] { measure(1.0f) };

    const double drop5 { 20.0 * std::log10(h1_5 / h1_0) };
    const double drop10 { 20.0 * std::log10(h1_10 / h1_0) };

    QVERIFY2(drop5 > -7.0 && drop5 < -3.0, QString("Expected Res 0.5 H1 drop near -5.2 dB, got %1 dB").arg(drop5).toUtf8().constData());
    QVERIFY2(drop10 > -9.5 && drop10 < -5.5, QString("Expected Res 1.0 H1 drop near -7.4 dB, got %1 dB").arg(drop10).toUtf8().constData());
    QVERIFY2(boost_5 > 2.0 && boost_5 < 7.0, QString("Expected Res 0.5 peak boost near +2.5..+5 dB, got %1 dB").arg(boost_5).toUtf8().constData());
    QVERIFY2(boost_10 > 8.5 && boost_10 < 15.0, QString("Expected Res 1.0 peak boost near +10..+13 dB, got %1 dB").arg(boost_10).toUtf8().constData());
    Q_UNUSED(boost_0);
}

void BassSynthTdV2Test::test_ampDecayUnlinked_shouldAllowTightPluckAndIndependentFilterDecay()
{
    constexpr uint32_t SampleRate { 48000 };

    // 1. Short Amp Decay (0.0f -> 30 ms) with long filter Decay (0.8f): plucks tightly to silence
    BassSynthTdV2Device pluck { "Pluck" };
    pluck.setSampleRate(SampleRate);
    pluck.setWaveform(PolyBlepOscillator::Waveform::Sine);
    pluck.setLpfCutoff(1.0f);
    pluck.setEnvMod(0.0f);
    pluck.setDecay(0.8f);
    pluck.setAmpDecayLink(false);
    pluck.setAmpDecay(0.0f);
    pluck.setAccent(0.0f);
    pluck.setVolume(1.0f);
    pluck.setGain(0.5f);
    pluck.processMidiNoteOn(48, 100);

    const auto pluckAudio { renderLeft(pluck, 0.12, SampleRate) };
    const double earlyPeak { peakRange(pluckAudio, 0, static_cast<size_t>(0.01 * SampleRate)) };
    const double latePeak { peakRange(pluckAudio, static_cast<size_t>(0.06 * SampleRate), pluckAudio.size()) };
    QVERIFY(earlyPeak > 0.3);
    QVERIFY2(latePeak < 0.01, QString("Expected unlinked 30 ms amp decay to fall below 0.01 by 60 ms, got %1").arg(latePeak).toUtf8().constData());

    // 2. Long Amp Decay (0.8f) with short filter Decay (0.0f): sustains amp tail past 200 ms
    BassSynthTdV2Device longBody { "LongBody" };
    longBody.setSampleRate(SampleRate);
    longBody.setWaveform(PolyBlepOscillator::Waveform::Sine);
    longBody.setLpfCutoff(0.6f);
    longBody.setEnvMod(0.4f);
    longBody.setDecay(0.0f);
    longBody.setAmpDecayLink(false);
    longBody.setAmpDecay(0.8f);
    longBody.setAccent(0.0f);
    longBody.setVolume(1.0f);
    longBody.setGain(0.5f);
    longBody.processMidiNoteOn(48, 100);

    const auto longAudio { renderLeft(longBody, 0.25, SampleRate) };
    const double tailRms { rmsRange(longAudio, static_cast<size_t>(0.20 * SampleRate), longAudio.size()) };
    QVERIFY2(tailRms > 0.15, QString("Expected long unlinked amp decay to remain audible at 200 ms, got %1").arg(tailRms).toUtf8().constData());
}

void BassSynthTdV2Test::test_ampDecayLegacyXml_shouldPreserveBitIdenticalLinkedBehavior()
{
    constexpr uint32_t SampleRate { 48000 };

    for (const float decayVal : { 0.0f, 0.7f }) {
        BassSynthTdV2Device reference { "Reference" };
        reference.setSampleRate(SampleRate);
        reference.setDecay(decayVal);
        reference.setEnvMod(0.6f);
        reference.setLpfResonance(0.4f);
        reference.setAccent(0.5f);
        reference.setVolume(1.0f);
        reference.setGain(0.5f);

        QString xml;
        NahdXmlWriter writer { xml };
        reference.serializeToXml(writer);

        // Strip ampDecay and ampDecayLink to simulate a pre-feature saved project
        const QString legacyXml {
            QString { xml }.remove(QRegularExpression { R"(\s*<Parameter\s+name="ampDecay(?:Link)?"[^>]*/>\s*\n?)" })
        };
        QVERIFY(legacyXml != xml);

        BassSynthTdV2Device legacy { "Legacy" };
        legacy.setSampleRate(SampleRate);

        NahdXmlReader reader { legacyXml };
        QVERIFY(reader.readNextStartElement());
        legacy.deserializeFromXml(reader);

        QCOMPARE(legacy.ampDecayLink(), true);

        reference.processMidiNoteOn(40, 110);
        legacy.processMidiNoteOn(40, 110);

        const auto refAudio { renderLeft(reference, 0.25, SampleRate) };
        const auto legAudio { renderLeft(legacy, 0.25, SampleRate) };
        QCOMPARE(legAudio.size(), refAudio.size());

        double maxDiff { 0.0 };
        for (size_t i { 0 }; i < refAudio.size(); i++) {
            maxDiff = std::max(maxDiff, std::abs(refAudio[i] - legAudio[i]));
        }
        QVERIFY2(maxDiff == 0.0, QString("Legacy XML diverged for decay=%1: maxDiff=%2").arg(decayVal).arg(maxDiff).toUtf8().constData());
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(bass_synth_td_v2_test, noteahead::BassSynthTdV2Test)
