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

#include "bass_synth_td_test.hpp"

#include "../../../../../common/constants.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../bass_synth_td_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <tuple>
#include <vector>

namespace noteahead {

namespace {

std::vector<double> renderLeft(BassSynthTdDevice & synth, double seconds, uint32_t sampleRate, uint8_t oversampleFactor = 1)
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

void BassSynthTdTest::test_serialization_shouldRestoreParameters()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setLpfCutoff(0.75f);
    synth.setWaveform(PolyBlepOscillator::Waveform::Square);
    synth.setSubLevel(0.5f);
    synth.setPitchBendRange(7);

    QString xml;
    NahdXmlWriter writer { xml };
    synth.serializeToXml(writer);

    BassSynthTdDevice synth2 { "Restored BassSynthTd" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.lpfCutoff(), 0.75f);
    QCOMPARE(static_cast<int>(synth2.waveform()), static_cast<int>(PolyBlepOscillator::Waveform::Square));
    QCOMPARE(synth2.subLevel(), 0.5f);
    QCOMPARE(synth2.pitchBendRange(), 7);
}

void BassSynthTdTest::test_midiProcessing_shouldTriggerAudio()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    synth.processMidiNoteOff(60);
    synth.processMidiAllNotesOff();
    const int frameCount { 1024 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
    synth.processAudio(context);
    QVERIFY(!synth.hasActiveAudio());
}

void BassSynthTdTest::test_legatoSlide_shouldStayActive()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setSlide(0.5f);

    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    synth.processMidiNoteOn(72, 100);
    QVERIFY(synth.hasActiveAudio());
}

void BassSynthTdTest::test_velocityAndAccent_shouldTriggerAudio()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };

    synth.processMidiNoteOn(60, 80);
    QVERIFY(synth.hasActiveAudio());

    synth.processMidiNoteOn(60, 110);
    QVERIFY(synth.hasActiveAudio());
}

void BassSynthTdTest::test_legatoSlide_shouldGlideWithoutRetriggeringEnvelopes()
{
    constexpr uint32_t SampleRate { 44100 };
    BassSynthTdDevice synth { "Test BassSynthTd" };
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

void BassSynthTdTest::test_detachedNoteOn_withSlide_shouldRetriggerEnvelopes()
{
    constexpr uint32_t SampleRate { 44100 };
    BassSynthTdDevice synth { "Test BassSynthTd" };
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

    // A detached NoteOn after NoteOff must retrigger envelopes cleanly even when Slide > 0
    synth.processMidiNoteOn(62, 100);
    const auto retriggered { renderLeft(synth, 0.02, SampleRate) };
    const double peak2 { peakRange(retriggered, 0, retriggered.size()) };
    QVERIFY2(peak2 > tailPeak && peak2 > 0.3,
             QString("Expected detached note-on to retrigger envelopes: tailPeak=%1 peak2=%2").arg(tailPeak).arg(peak2).toUtf8().constData());
}

void BassSynthTdTest::test_noClickOnSlideZero_shouldNotHaveLargeDiscontinuities()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setSlide(0.0f);

    synth.processMidiNoteOn(60, 100);

    const int frameCount { 100 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
    synth.processAudio(context);

    synth.processMidiNoteOn(62, 100);
    synth.processAudio(context);

    for (size_t i { 1 }; i < buffer.size(); i++) {
        const double diff { std::abs(buffer[i] - buffer[i - 1]) };
        QVERIFY2(diff < 0.5, QString("Large discontinuity detected: %1").arg(diff).toUtf8().constData());
    }
}

void BassSynthTdTest::test_outputLevel_shouldBeCorrect()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setVolume(1.0f);
    synth.setGain(0.5f);
    synth.setPan(0.5f);
    synth.setAccent(0.0f);
    synth.setWaveform(PolyBlepOscillator::Waveform::Square);
    synth.setSubLevel(0.0f);
    synth.setDistDrive(0.0f);
    synth.setLpfCutoff(1.0f);

    synth.processMidiNoteOn(60, 127);

    const int frameCount { 1000 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
    synth.processAudio(context);

    double peak { 0.0 };
    for (const double sample : buffer) {
        peak = std::max(peak, std::abs(sample));
    }

    QVERIFY2(peak > 0.6 && peak < 1.0, QString("Peak level incorrect: %1").arg(peak).toUtf8().constData());
}

void BassSynthTdTest::test_noteOff_shouldCutNoteQuickly()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setDecay(1.0f);

    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    const uint32_t sampleRate { 44100 };
    const uint32_t frameCount { static_cast<uint32_t>(sampleRate * 0.01) };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
    synth.processAudio(context);

    synth.processMidiNoteOff(60);

    const uint32_t frameCount2 { static_cast<uint32_t>(sampleRate * 0.02) };
    std::vector<double> buffer2(static_cast<size_t>(frameCount2) * 2, 0.0);
    AudioContext context2 { std::span(buffer2.data(), buffer2.size()), frameCount2, sampleRate };
    synth.processAudio(context2);

    QVERIFY(!synth.hasActiveAudio());
}

void BassSynthTdTest::test_sineWave_noClickAtAttack()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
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
        AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
        synth.processAudio(context);

        for (size_t j { 1 }; j < 10; j++) {
            const double diff { std::abs(buffer[j * 2] - buffer[(j - 1) * 2]) };
            QVERIFY2(diff < 0.05, QString("Click detected at sample %1: diff %2").arg(j).arg(diff).toUtf8().constData());
        }
    }
}

void BassSynthTdTest::test_midiVelocity_shouldAffectVolume()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setVolume(1.0f);
    synth.setGain(0.5f);
    synth.setAccent(0.0f);

    const auto getPeak { [&](uint8_t velocity) {
        synth.processMidiAllNotesOff();
        synth.processMidiNoteOn(60, velocity);

        const int frameCount { 1000 };
        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
        synth.processAudio(context);

        double peak { 0.0 };
        for (const double sample : buffer) {
            peak = std::max(peak, std::abs(sample));
        }
        return peak;
    } };

    const double peakLow { getPeak(40) };
    const double peakHigh { getPeak(127) };

    QVERIFY2(peakHigh > peakLow, QString("Velocity did not affect volume: peakLow=%1, peakHigh=%2").arg(peakLow).arg(peakHigh).toUtf8().constData());
}

void BassSynthTdTest::test_subOscOptimization_shouldSkipSilentSubOsc()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.setVolume(1.0f);
    synth.setGain(0.5f);
    synth.setLpfCutoff(1.0f);
    synth.setSubLevel(0.0f);

    const auto getOutput { [&]() {
        synth.resetAudio();
        synth.processMidiNoteOn(60, 100);
        const int frameCount { 100 };
        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
        synth.processAudio(context);
        return buffer;
    } };

    const auto buffer1 { getOutput() };
    synth.setSubOctave(2);
    const auto buffer2 { getOutput() };

    for (size_t i { 0 }; i < buffer1.size(); i++) {
        QVERIFY2(std::abs(buffer1[i] - buffer2[i]) < 1e-6,
                 QString("Output changed when Sub-oscillator parameters changed: diff=%1").arg(std::abs(buffer1[i] - buffer2[i])).toUtf8().constData());
    }
}

void BassSynthTdTest::test_pitchBendRange_shouldScaleBendOffset()
{
    BassSynthTdDevice synth { "Test BassSynthTd" };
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

void BassSynthTdTest::test_pitchBendRange_shouldShiftRenderedFrequency()
{
    constexpr uint32_t sampleRate { 44100 };
    constexpr uint32_t frameCount { 8192 };

    const auto zeroCrossings { [=](uint16_t pitchBend) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
        synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.setDecay(1.0f);
        synth.setPitchBendRange(12);
        synth.processMidiPitchBend(pitchBend, 0);
        synth.processMidiNoteOn(60, 100);

        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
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

void BassSynthTdTest::test_tuning_shouldMatchEqualTemperamentA440()
{
    constexpr uint32_t sampleRate { 48000 };
    constexpr uint32_t frameCount { 16384 };

    for (const uint8_t midiNote : { uint8_t { 24 }, uint8_t { 36 }, uint8_t { 48 }, uint8_t { 60 }, uint8_t { 72 } }) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
        synth.setWaveform(PolyBlepOscillator::Waveform::Sine);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.setEnvMod(0.0f);
        synth.setDecay(1.0f);
        synth.processMidiNoteOn(midiNote, 100);

        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
        synth.processAudio(context);

        int firstCrossing { -1 };
        int lastCrossing { -1 };
        int periods { 0 };
        for (uint32_t i { 1024 }; i < frameCount; i++) {
            const double prev { buffer[static_cast<size_t>(i - 1) * 2] };
            const double curr { buffer[static_cast<size_t>(i) * 2] };
            if (prev <= 0.0 && curr > 0.0) {
                if (firstCrossing < 0) {
                    firstCrossing = static_cast<int>(i);
                } else {
                    lastCrossing = static_cast<int>(i);
                    periods++;
                }
            }
        }

        QVERIFY(periods > 4);
        const double measuredFreq { static_cast<double>(periods) * static_cast<double>(sampleRate) / static_cast<double>(lastCrossing - firstCrossing) };
        const double expectedFreq { midiFreqHz(midiNote) };
        const double centsError { std::abs(1200.0 * std::log2(measuredFreq / expectedFreq)) };
        QVERIFY2(centsError < 5.0, QString("MIDI note %1 tuning error too large: %2 cents").arg(midiNote).arg(centsError).toUtf8().constData());
    }
}

void BassSynthTdTest::test_resonanceSweep_shouldBoostResonantPeakWithoutSelfOscillation()
{
    constexpr uint32_t sampleRate { 48000 };
    constexpr uint32_t frameCount { 4096 };

    const auto measureHarmonicRatio { [&](float resonance) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
        synth.setWaveform(PolyBlepOscillator::Waveform::Saw);
        synth.setSubLevel(0.0f);
        synth.setLpfCutoff(0.45f);
        synth.setLpfResonance(resonance);
        synth.setEnvMod(0.0f);
        synth.setDecay(1.0f);
        synth.setAccent(0.0f);
        synth.processMidiNoteOn(36, 100);

        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
        synth.processAudio(context);

        std::vector<double> left(frameCount, 0.0);
        for (uint32_t i { 0 }; i < frameCount; i++) {
            left[i] = buffer[static_cast<size_t>(i) * 2];
        }

        const double f0 { midiFreqHz(36) };
        const double h1 { harmonicMagnitude(left, 1024, frameCount, f0, sampleRate) };
        double maxResonantHarmonic { 0.0 };
        for (int h { 5 }; h <= 9; h++) {
            maxResonantHarmonic = std::max(maxResonantHarmonic, harmonicMagnitude(left, 1024, frameCount, static_cast<double>(h) * f0, sampleRate));
        }

        const double hHigh { harmonicMagnitude(left, 1024, frameCount, 120.0 * f0, sampleRate) };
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

void BassSynthTdTest::test_squareWave_shouldHaveAsymmetricEvenHarmonics()
{
    constexpr uint32_t SampleRate { 48000 };
    constexpr size_t SettleFrames { 4096 };

    const auto measureH2Ratio { [&](uint8_t note) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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

    // Sub-oscillator (-2 Oct) must remain a symmetric 50% odd-harmonic square
    BassSynthTdDevice subSynth { "Test BassSynthTd" };
    subSynth.setWaveform(PolyBlepOscillator::Waveform::Sine);
    subSynth.setLpfCutoff(1.0f);
    subSynth.setEnvMod(0.0f);
    subSynth.setSubOctave(2);
    subSynth.setSubLevel(1.0f);
    subSynth.setDistDrive(0.0f);
    subSynth.setDecay(1.0f);
    subSynth.setAccent(0.0f);
    subSynth.processMidiNoteOn(60, 100); // VCO Sine is 4 * f_sub; H1_sub..H3_sub are solely Sub

    const auto subOut { renderLeft(subSynth, 0.40, SampleRate) };
    const double fSub { midiFreqHz(60) * 0.25 };
    const double subH1 { harmonicMagnitude(subOut, SettleFrames, subOut.size(), fSub, SampleRate) };
    const double subH2 { harmonicMagnitude(subOut, SettleFrames, subOut.size(), 2.0 * fSub, SampleRate) };
    const double subH3 { harmonicMagnitude(subOut, SettleFrames, subOut.size(), 3.0 * fSub, SampleRate) };
    QVERIFY(subH2 / std::max(subH1, 1.0e-12) < 0.03);
    QVERIFY(subH3 / std::max(subH1, 1.0e-12) > 0.15);
}

void BassSynthTdTest::test_envelopes_shouldBeExponentialAndDecoupleVcaFromFastFilterDecay()
{
    constexpr uint32_t SampleRate { 44100 };

    // 1. Fast filter decay (Decay = 0.0 -> 0.1s) drops brightness rapidly while decoupled VCA retains body
    {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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
        QVERIFY2(tailRms > 0.03,
                 QString("Expected decoupled VCA body to remain audible at 120-160 ms, tailRms=%1").arg(tailRms).toUtf8().constData());
    }

    // 2. Exponential curvature drops far more steeply in the first half than a linear ramp
    {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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

void BassSynthTdTest::test_distortion_shouldBeAsymmetricPostVcaAndSampleRateInvariant()
{
    constexpr uint32_t SampleRate { 48000 };
    constexpr size_t SettleFrames { 4096 };
    const double f48 { midiFreqHz(48) };

    // 1. Asymmetric diode clipper produces clear even harmonics
    {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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

    // 2. Distortion Tone filter is invariant across 1x and 4x oversampling
    {
        const auto brightnessForOversample { [](uint8_t osFactor) {
            BassSynthTdDevice synth { "Test BassSynthTd" };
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

    // 3. Post-VCA position lets MIDI velocity drive saturation level
    {
        const auto thdForVelocity { [&](uint8_t vel) {
            BassSynthTdDevice synth { "Test BassSynthTd" };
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

void BassSynthTdTest::test_accent_shouldShortenFilterDecayAndBoostResonantSweep()
{
    constexpr uint32_t SampleRate { 44100 };
    const auto measureNote { [](uint8_t velocity) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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
        const double early { brightnessRatio(left, static_cast<size_t>(0.010 * SampleRate), static_cast<size_t>(0.040 * SampleRate)) };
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

void BassSynthTdTest::test_noteOn_velocityZero_shouldReleaseVoice()
{
    constexpr uint32_t SampleRate { 44100 };
    BassSynthTdDevice synth { "Test BassSynthTd" };
    synth.processMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());
    QVERIFY(!renderLeft(synth, 0.01, SampleRate).empty());

    synth.processMidiNoteOn(60, 0);
    QVERIFY(!renderLeft(synth, 0.02, SampleRate).empty());
    QVERIFY(!synth.hasActiveAudio());
}

void BassSynthTdTest::test_lowCutoffSweep_shouldSustainDeepSweetResonanceAndSmoothTravel()
{
    constexpr uint32_t SampleRate { 48000 };

    // 1. Low cutoff (0.15 -> ~56 Hz) retains strong singing resonance instead of phase-canceling below ~80 Hz
    const auto lowFundamentalDb { [&](float resonance) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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

    // 2. With EnvMod and moderate Resonance, sweep brightness increases strictly monotonically across the mid-bottom zone
    const auto sweepBrightness { [&](float cutoff) {
        BassSynthTdDevice synth { "Test BassSynthTd" };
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

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(bass_synth_td_test, noteahead::BassSynthTdTest)
