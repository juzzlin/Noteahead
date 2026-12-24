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

#include "string_voice_v3_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/formant_filter_bank.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../string_voice_v3_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QBuffer>
#include <QTest>
#include <algorithm>
#include <limits>
#include <numbers>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <vector>

namespace noteahead {

namespace {

AudioContext makeContext(std::vector<double> & buffer, uint32_t frameCount, uint32_t sampleRate = 44100)
{
    return AudioContext { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
}

double peakLevel(const std::vector<double> & buffer)
{
    double peak { 0.0 };
    for (const double s : buffer) {
        peak = std::max(peak, std::abs(s));
    }
    return peak;
}

double rmsLevel(const std::vector<double> & buffer)
{
    double sum { 0.0 };
    for (const double s : buffer) {
        sum += s * s;
    }
    return std::sqrt(sum / static_cast<double>(buffer.size()));
}

void renderFrames(StringVoiceV3Device & dev, uint32_t frames, uint32_t sampleRate = 44100)
{
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    auto ctx = makeContext(buffer, frames, sampleRate);
    dev.processAudio(ctx);
}

// Average number of samples between consecutive rising zero-crossings of the
// left channel within [startFrame, endFrame), used to detect pitch modulation
// (vibrato) between two portions of the same render.
double averageZeroCrossingPeriod(const std::vector<double> & buffer, uint32_t startFrame, uint32_t endFrame)
{
    std::vector<uint32_t> crossings;
    for (uint32_t i = startFrame + 1; i < endFrame; ++i) {
        const double prev = buffer[(i - 1) * 2];
        const double curr = buffer[i * 2];
        if (prev <= 0.0 && curr > 0.0) {
            crossings.push_back(i);
        }
    }
    if (crossings.size() < 2) {
        return 0.0;
    }
    return static_cast<double>(crossings.back() - crossings.front()) / static_cast<double>(crossings.size() - 1);
}

//! Energy between two frequencies, from log-spaced DFT probes. The voices drift a few cents by
//! design, so anything that measures at exact harmonic multiples would read low.
double bandEnergy(const std::vector<double> & buffer, uint32_t startFrame, uint32_t frames, double lowHz, double highHz, uint32_t sampleRate = 44100)
{
    constexpr int probes { 9 };
    double energy { 0.0 };
    for (int probe = 0; probe < probes; probe++) {
        const double frequency { lowHz * std::pow(highHz / lowHz, static_cast<double>(probe) / (probes - 1)) };
        const double omega { 2.0 * std::numbers::pi * frequency / sampleRate };
        double re { 0.0 };
        double im { 0.0 };
        for (uint32_t i = 0; i < frames; i++) {
            const double sample { buffer[(startFrame + i) * 2] };
            re += sample * std::cos(omega * i);
            im -= sample * std::sin(omega * i);
        }
        energy += re * re + im * im;
    }
    return energy;
}

//! One register on its own, held long enough for the envelope to settle.
std::vector<double> renderRegister(bool male, uint32_t frames)
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setSampleRate(44100);
    dev.setStringsUpper(false);
    dev.setStringsLower(false);
    dev.setVoiceMale8(male ? 1.0f : 0.0f);
    dev.setVoiceUpperMale8(0.0f);
    dev.setVoiceFemale4(male ? 0.0f : 1.0f);
    dev.setVoiceAttack(0.0f);
    dev.setEnsembleEnabled(false);
    dev.setVibratoDepth(0.0f);
    // The male register is asked for a note below the keyboard split and the female one above it,
    // which is the only place either sounds.
    dev.processMidiNoteOn(male ? 48 : 60, 100);

    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    auto ctx = makeContext(buffer, frames);
    dev.processAudio(ctx);
    return buffer;
}

} // namespace

void StringVoiceV3Test::test_midiNoteOn_shouldActivateAudio()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.processMidiNoteOn(60, 100);
    QVERIFY(dev.hasActiveAudio());
}

void StringVoiceV3Test::test_midiNoteOff_shouldDecayToSilence()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setStringsRelease(0.0f); // very short
    dev.setVoiceRelease(0.0f);
    dev.processMidiNoteOn(60, 100);

    renderFrames(dev, 256);
    QVERIFY(dev.hasActiveAudio());

    dev.processMidiNoteOff(60);

    // Render enough to release
    renderFrames(dev, 44100);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV3Test::test_polyphony_shouldSupportMultipleSimultaneousNotes()
{
    // With equal-power headroom compensation (added to prevent chords from
    // clipping, see test_polyphony_shouldNotClipWithManyNotes below), the
    // single-sample peak of a 2-note chord is no longer guaranteed to exceed
    // that of a single note played at full, uncompensated gain -- their
    // relative phase at any given sample is essentially random. Total energy
    // (RMS) across the buffer is the correct, interference-robust way to
    // verify that a second voice is genuinely contributing audio.
    // The window has to be long enough to resolve what the second voice adds. The mix is equal
    // power, so two notes carry only some 6 - 13 % more than one, and 256 frames is under two
    // cycles of the lower note: too short to tell that apart from where the two happen to interfere.
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setEnsembleEnabled(false);
    dev.processMidiNoteOn(60, 100);
    dev.processMidiNoteOn(64, 100);

    const uint32_t frameCount { 8192 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    auto ctx = makeContext(buffer, frameCount);
    dev.processAudio(ctx);

    const double rmsTwo { rmsLevel(buffer) };

    StringVoiceV3Device devOne { "Test StringVoice One" };
    devOne.setStringsAttack(0.0f);
    devOne.setVoiceAttack(0.0f);
    devOne.setEnsembleEnabled(false);
    devOne.processMidiNoteOn(60, 100);
    std::vector<double> bufferOne(static_cast<size_t>(frameCount) * 2, 0.0);
    auto ctxOne = makeContext(bufferOne, frameCount);
    devOne.processAudio(ctxOne);
    const double rmsOne { rmsLevel(bufferOne) };

    QVERIFY(rmsTwo > rmsOne);
}

void StringVoiceV3Test::test_polyphony_shouldNotClipWithManyNotes()
{
    // Regression test: stacking a full chord used to sum each voice at a
    // fixed level regardless of how many others were sounding, clipping
    // (and distorting) well before the voice pool was exhausted.
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);

    const std::array<uint8_t, 8> notes { 48, 52, 55, 60, 64, 67, 71, 72 };
    for (const auto note : notes) {
        dev.processMidiNoteOn(note, 127);
    }

    const uint32_t frameCount { 4096 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    auto ctx = makeContext(buffer, frameCount);
    dev.processAudio(ctx);

    QVERIFY(peakLevel(buffer) < 1.0);
}

void StringVoiceV3Test::test_allNotesOff_shouldSilenceAllVoices()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.0f);

    dev.processMidiNoteOn(60, 100);
    dev.processMidiNoteOn(64, 100);
    QVERIFY(dev.hasActiveAudio());

    dev.processMidiAllNotesOff();
    renderFrames(dev, 44100);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV3Test::test_serialization_shouldRestoreParameters()
{
    QByteArray data;
    QBuffer buffer { &data };
    buffer.open(QIODevice::WriteOnly);

    {
        NahdXmlWriter writer { buffer };
        StringVoiceV3Device dev { "Test StringVoice" };
        dev.setStringsBalance(0.35f);
        dev.setVoiceBalance(0.65f);
        dev.setStringsUpper(false);
        dev.setStringsLower(true);
        dev.setStringsTone(0.3f);
        dev.setVelocitySensitivity(0.8f);
        dev.setVoiceMale4(0.3f);
        dev.setVoiceUpperMale8(0.7f);
        dev.setEnsembleEnabled(false);
        dev.setEnsembleMode(1);
        dev.setVocoderEnabled(true);
        dev.setVocoderSidechain(3);
        dev.setLpfCutoff(0.65f);
        dev.setHpfCutoff(0.15f);
        dev.setPanSpread(0.85f);
        dev.serializeToXml(writer);
    }

    buffer.close();
    buffer.open(QIODevice::ReadOnly);

    {
        NahdXmlReader reader { buffer };
        StringVoiceV3Device dev { "Restored StringVoice" };

        QVERIFY(reader.readNextStartElement());
        QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());

        dev.deserializeFromXml(reader);

        QCOMPARE(dev.stringsBalance(), 0.35f);
        QCOMPARE(dev.voiceBalance(), 0.65f);
        QCOMPARE(dev.stringsUpper(), false);
        QCOMPARE(dev.stringsLower(), true);
        QCOMPARE(dev.stringsTone(), 0.3f);
        QCOMPARE(dev.velocitySensitivity(), 0.8f);
        QCOMPARE(dev.voiceMale4(), 0.3f);
        QCOMPARE(dev.voiceUpperMale8(), 0.7f);
        QCOMPARE(dev.ensembleEnabled(), false);
        QCOMPARE(dev.ensembleMode(), 1);
        QCOMPARE(dev.vocoderEnabled(), true);
        QCOMPARE(dev.vocoderSidechain(), 3);
        QCOMPARE(dev.lpfCutoff(), 0.65f);
        QCOMPARE(dev.hpfCutoff(), 0.15f);
        QCOMPARE(dev.panSpread(), 0.85f);
    }
}

void StringVoiceV3Test::test_audio_output_not_zero()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setSampleRate(44100);
    dev.processMidiNoteOn(60, 100);

    const uint32_t frameCount { 2048 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    auto ctx = makeContext(buffer, frameCount);
    dev.processAudio(ctx);

    const double peak { peakLevel(buffer) };
    QVERIFY(peak > 0.001);
}

void StringVoiceV3Test::test_realtimeCallbacks_shouldNotBeSilencedByEnsemble()
{
    // Real-time playback delivers many small callback buffers in a row (e.g. 256
    // frames), unlike a single big offline render call. The ensemble chorus is
    // enabled by default, so this must still produce sound.
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setSampleRate(44100);
    dev.processMidiNoteOn(60, 100);

    double maxAbs { 0.0 };
    for (int callback = 0; callback < 200; ++callback) {
        const uint32_t frameCount { 256 };
        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        auto ctx = makeContext(buffer, frameCount);
        dev.processAudio(ctx);
        maxAbs = std::max(maxAbs, peakLevel(buffer));
    }

    QVERIFY(maxAbs > 0.001);
}

void StringVoiceV3Test::test_vibrato_shouldModulatePitchWithinASingleBuffer()
{
    // The vibrato LFO must advance once per audio sample, not once per
    // processAudio() call. Render one long buffer and compare the average
    // zero-crossing period (a proxy for instantaneous pitch) between two
    // widely-separated windows: with deep, fast vibrato they must differ
    // noticeably. If the LFO were only stepped once per call, the pitch shift
    // would be frozen for the entire buffer and the two windows would match.
    // Isolate the (unfiltered) Strings section so this test tracks pure pitch
    // and isn't coupled to the choir's formant filtering, which shapes its
    // harmonic content (and therefore this zero-crossing heuristic's
    // sensitivity) independently of vibrato correctness.
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setSampleRate(44100);
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setVoiceMale8(0.0f);
    dev.setEnsembleEnabled(false);
    dev.setVibratoRate(1.0f); // fastest (~10 Hz)
    dev.setVibratoDepth(1.0f); // deepest
    dev.setVibratoDelay(0.0f);
    dev.processMidiNoteOn(69, 100); // A4, 440 Hz, short period for fine-grained zero-crossing measurement

    const uint32_t frameCount { 22050 }; // 0.5s: several vibrato cycles at ~10 Hz
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    auto ctx = makeContext(buffer, frameCount);
    dev.processAudio(ctx);

    // Measure over windows well short of one vibrato cycle and take the spread across the whole
    // render. Comparing two quarter-buffer windows instead would average out most of a ~10 Hz
    // modulation and leave what is left dependent on where those two windows happen to fall in its
    // phase, which is not what this test is about.
    constexpr int windows { 20 };
    double shortest { std::numeric_limits<double>::max() };
    double longest { 0.0 };
    for (int window = 0; window < windows; window++) {
        const double period { averageZeroCrossingPeriod(buffer, frameCount * window / windows, frameCount * (window + 1) / windows) };
        QVERIFY(period > 0.0);
        shortest = std::min(shortest, period);
        longest = std::max(longest, period);
    }

    // A semitone of vibrato is about 6 % peak to peak on the period.
    QVERIFY2(longest - shortest > shortest * 0.03,
             QString("Pitch only moved from %1 to %2 samples per cycle").arg(shortest).arg(longest).toUtf8().constData());
}

void StringVoiceV3Test::test_ensembleMode_shouldSupportChorusIPlusII()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setEnsembleMode(2); // Chorus I + II
    QCOMPARE(dev.ensembleMode(), 2);
}

void StringVoiceV3Test::test_voiceRegisters_shouldFollowTheKeyboardSplit()
{
    // The keyboard splits at C4 the way the hardware's does: below it a note sounds Male 8' and 4',
    // at or above it Male 8' and Female 4'. Neither pair may sound on the other side of the split.
    auto renderPeak = [](StringVoiceV3Device & dev) {
        std::vector<double> buffer(512 * 2, 0.0);
        auto ctx = makeContext(buffer, 512);
        dev.processAudio(ctx);
        return peakLevel(buffer);
    };

    auto onlyRegister = [](StringVoiceV3Device & dev, float male8, float male4, float upperMale8, float female4) {
        dev.setStringsUpper(false);
        dev.setStringsLower(false);
        dev.setVoiceMale8(male8);
        dev.setVoiceMale4(male4);
        dev.setVoiceUpperMale8(upperMale8);
        dev.setVoiceFemale4(female4);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
    };

    StringVoiceV3Device male4Lower { "Male4 lower" };
    onlyRegister(male4Lower, 0.0f, 1.0f, 0.0f, 0.0f);
    male4Lower.processMidiNoteOn(48, 100);
    QVERIFY2(renderPeak(male4Lower) > 0.001, "Male 4' was silent below the split, where it belongs");

    StringVoiceV3Device male4Upper { "Male4 upper" };
    onlyRegister(male4Upper, 0.0f, 1.0f, 0.0f, 0.0f);
    male4Upper.processMidiNoteOn(72, 100);
    QVERIFY2(renderPeak(male4Upper) < 0.001, "Male 4' sounded above the split, where the hardware has none");

    StringVoiceV3Device femaleUpper { "Female4 upper" };
    onlyRegister(femaleUpper, 0.0f, 0.0f, 0.0f, 1.0f);
    femaleUpper.processMidiNoteOn(72, 100);
    QVERIFY2(renderPeak(femaleUpper) > 0.001, "Female 4' was silent above the split, where it belongs");

    StringVoiceV3Device femaleLower { "Female4 lower" };
    onlyRegister(femaleLower, 0.0f, 0.0f, 0.0f, 1.0f);
    femaleLower.processMidiNoteOn(48, 100);
    QVERIFY2(renderPeak(femaleLower) < 0.001, "The female voice sounded below the split, which the hardware never does");

    StringVoiceV3Device upperMale { "UpperMale8" };
    onlyRegister(upperMale, 0.0f, 0.0f, 1.0f, 0.0f);
    upperMale.processMidiNoteOn(72, 100);
    QVERIFY2(renderPeak(upperMale) > 0.001, "Upper Male 8' was silent above the split");

    StringVoiceV3Device silentDev { "Silent" };
    silentDev.setStringsUpper(false);
    silentDev.setStringsLower(false);
    silentDev.setVoiceMale8(0.0f);
    silentDev.setVoiceMale4(0.0f);
    silentDev.setVoiceUpperMale8(0.0f);
    silentDev.setVoiceFemale4(0.0f);
    silentDev.setVoiceAttack(0.0f);
    silentDev.setEnsembleEnabled(false);
    silentDev.processMidiNoteOn(60, 100);
    QCOMPARE(renderPeak(silentDev), 0.0);
}

void StringVoiceV3Test::test_stringsSwitches_shouldFollowTheKeyboardSplit()
{
    // The hardware's Strings section has no footage: Upper and Lower only say which half of the
    // split it sounds on. A switch that is off must leave its half silent.
    const auto render = [](bool upper, bool lower, uint8_t note) {
        StringVoiceV3Device dev { "Test StringVoice" };
        dev.setSampleRate(44100);
        dev.setStringsUpper(upper);
        dev.setStringsLower(lower);
        dev.setStringsAttack(0.0f);
        dev.setVoiceMale8(0.0f);
        dev.setVoiceMale4(0.0f);
        dev.setVoiceUpperMale8(0.0f);
        dev.setVoiceFemale4(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setVibratoDepth(0.0f);
        dev.processMidiNoteOn(note, 100);
        std::vector<double> buffer(2048 * 2, 0.0);
        auto ctx = makeContext(buffer, 2048);
        dev.processAudio(ctx);
        return peakLevel(buffer);
    };

    // 48 is below the split at C4, 72 above it.
    QVERIFY2(render(false, true, 48) > 0.001, "Lower strings were silent below the split");
    QCOMPARE(render(false, true, 72), 0.0);

    QVERIFY2(render(true, false, 72) > 0.001, "Upper strings were silent above the split");
    QCOMPARE(render(true, false, 48), 0.0);

    QCOMPARE(render(false, false, 48), 0.0);
    QCOMPARE(render(false, false, 72), 0.0);
}

namespace {

//! Magnitude of @p buffer at exactly @p frequency over the given window. One Goertzel bin.
double binMagnitude(const std::vector<double> & buffer, uint32_t startFrame, uint32_t frames, double frequency, uint32_t sampleRate)
{
    const double omega { 2.0 * std::numbers::pi * frequency / sampleRate };
    double re { 0.0 };
    double im { 0.0 };
    for (uint32_t i = 0; i < frames; i++) {
        const double sample { buffer[(startFrame + i) * 2] };
        re += sample * std::cos(omega * i);
        im -= sample * std::sin(omega * i);
    }
    return std::sqrt(re * re + im * im);
}

//! Where the fundamental's energy sits within @p window, in cents from @p f0.
//!
//! The centroid rather than the tallest bin: the Strings sound as several copies a few cents apart,
//! and which of them happens to be tallest flips back and forth as they beat. Their centre of mass
//! does not, and that is what a listener follows as the pitch.
double fundamentalCentroidCents(const std::vector<double> & buffer, uint32_t startFrame, uint32_t frames, double f0, uint32_t sampleRate)
{
    constexpr int bins { 41 };
    constexpr double spanCents { 100.0 };
    double weighted { 0.0 };
    double total { 0.0 };
    for (int bin = 0; bin < bins; bin++) {
        const double cents { -spanCents + 2.0 * spanCents * bin / (bins - 1) };
        const double magnitude { binMagnitude(buffer, startFrame, frames, f0 * std::exp2(cents / 1200.0), sampleRate) };
        weighted += cents * magnitude;
        total += magnitude;
    }
    return total > 0.0 ? weighted / total : 0.0;
}

//! A device set up to sound its Strings section alone, with everything that could modulate the
//! pitch from elsewhere switched off.
void setUpStringsOnly(StringVoiceV3Device & dev, uint32_t sampleRate)
{
    dev.setSampleRate(sampleRate);
    dev.setStringsUpper(true);
    dev.setStringsLower(true);
    dev.setStringsAttack(0.0f);
    dev.setStringsTone(0.5f);
    dev.setVoiceMale8(0.0f);
    dev.setVoiceMale4(0.0f);
    dev.setVoiceUpperMale8(0.0f);
    dev.setVoiceFemale4(0.0f);
    dev.setVibratoDepth(0.0f);
    dev.setPanSpread(0.0f);
}

} // namespace

void StringVoiceV3Test::test_strings_withEnsembleOff_shouldStillBeModulated()
{
    // The bug this device exists to fix. On the hardware the Strings shimmer whether the Ensemble
    // switch is engaged or not, because the section sounds as several detuned copies of itself. V2
    // had no such thing and shared the one Ensemble across both sections, so with the switch off its
    // strings stood at exactly their nominal pitch and sounded synthetic.
    //
    // Detuned copies beat against one another, so the level in the fundamental band rises and falls.
    // That is what is measured here: a section that has gone still would hold a flat level.
    constexpr uint32_t sampleRate { 44100 };
    StringVoiceV3Device dev { "Strings" };
    setUpStringsOnly(dev, sampleRate);
    dev.setEnsembleEnabled(false);
    dev.processMidiNoteOn(60, 100);

    constexpr uint32_t frames { 131072 };
    std::vector<double> buffer(frames * 2, 0.0);
    auto ctx = AudioContext { std::span(buffer.data(), buffer.size()), frames, sampleRate };
    dev.processAudio(ctx);

    const double f0 { 440.0 * std::pow(2.0, (60.0 - 69.0) / 12.0) };
    constexpr uint32_t window { 4096 };
    std::vector<double> levels;
    for (uint32_t start = frames / 4; start + window < frames; start += window) {
        levels.push_back(binMagnitude(buffer, start, window, f0, sampleRate));
    }
    QVERIFY(levels.size() > 8);
    const double mean { std::accumulate(levels.begin(), levels.end(), 0.0) / static_cast<double>(levels.size()) };
    double variance { 0.0 };
    for (const auto level : levels) {
        variance += (level - mean) * (level - mean);
    }
    variance /= static_cast<double>(levels.size());
    const double fluctuation { std::sqrt(variance) / mean };
    QVERIFY2(fluctuation > 0.05, qPrintable(QString { "The strings held a flat level: %1" }.arg(fluctuation)));
}

void StringVoiceV3Test::test_strings_shouldShimmerRatherThanVibrate()
{
    // What the measured numbers alone did not catch. An earlier attempt gave the Strings the amount
    // of pitch movement the recordings show, but gave all of it to one oscillator, and a single
    // pitch swinging by that much is a vibrato -- which is not what the instrument does. On the
    // hardware the movement is spread across a cluster of components a few cents apart, so the
    // section shimmers while its centre of pitch stays put.
    //
    // So this asserts both halves: the fundamental is spread rather than a single line, and its
    // centre of mass barely moves. Either one alone would pass on something that sounds wrong.
    constexpr uint32_t sampleRate { 44100 };
    for (const uint8_t note : { uint8_t { 60 }, uint8_t { 84 } }) {
        StringVoiceV3Device dev { "Strings" };
        setUpStringsOnly(dev, sampleRate);
        dev.setEnsembleEnabled(false);
        dev.processMidiNoteOn(note, 100);

        constexpr uint32_t frames { 131072 };
        std::vector<double> buffer(frames * 2, 0.0);
        auto ctx = AudioContext { std::span(buffer.data(), buffer.size()), frames, sampleRate };
        dev.processAudio(ctx);

        const double f0 { 440.0 * std::pow(2.0, (static_cast<double>(note) - 69.0) / 12.0) };

        // Spread: the copies sit StringsDetuneCents apart, so energy reaches well off the nominal
        // pitch. A single oscillator would leave the neighbouring bins far below the centre.
        constexpr uint32_t wide { 65536 };
        const double centre { binMagnitude(buffer, frames / 4, wide, f0, sampleRate) };
        const double offset { binMagnitude(buffer, frames / 4, wide, f0 * std::exp2(7.0 / 1200.0), sampleRate) };
        QVERIFY2(offset > centre * 0.25, qPrintable(QString { "Note %1 was a single line: %2 vs %3" }.arg(note).arg(offset).arg(centre)));

        // No vibrato: the centre of mass stays within a couple of cents across the whole render.
        constexpr uint32_t window { 8192 };
        std::vector<double> centroids;
        for (uint32_t start = frames / 4; start + window < frames; start += window) {
            centroids.push_back(fundamentalCentroidCents(buffer, start, window, f0, sampleRate));
        }
        QVERIFY(centroids.size() > 4);
        const auto [lo, hi] = std::minmax_element(centroids.begin(), centroids.end());
        const double swing { *hi - *lo };
        // The bound is well above the spread itself on purpose. Beating moves the centre of mass
        // around on its own, because which copy is loudest keeps changing, and that alone can walk
        // it across most of the detuning. What it cannot do is carry it beyond the copies: only
        // every component moving together does that, which is what a vibrato is. The attempt that
        // sounded wrong swung several times this far.
        QVERIFY2(swing < 30.0, qPrintable(QString { "Note %1 swung %2 cents, which is a vibrato" }.arg(note).arg(swing)));
    }
}

void StringVoiceV3Test::test_ensemble_shouldNotReachTheStrings()
{
    // The other half of the same fix: the Ensemble switch is wired to the Voice section, so throwing
    // it must leave a strings-only patch sounding exactly as it did.
    constexpr uint32_t sampleRate { 44100 };
    const auto renderStrings = [](bool ensembleEnabled) {
        StringVoiceV3Device dev { "Strings" };
        setUpStringsOnly(dev, sampleRate);
        dev.setEnsembleEnabled(ensembleEnabled);
        dev.processMidiNoteOn(60, 100);
        std::vector<double> buffer(8192 * 2, 0.0);
        auto ctx = AudioContext { std::span(buffer.data(), buffer.size()), 8192, sampleRate };
        dev.processAudio(ctx);
        return buffer;
    };

    const auto off = renderStrings(false);
    const auto on = renderStrings(true);
    QCOMPARE(off.size(), on.size());
    for (size_t i = 0; i < off.size(); i++) {
        QVERIFY2(std::abs(off[i] - on[i]) < 1.0e-12, qPrintable(QString { "Ensemble changed the strings at sample %1" }.arg(i)));
    }
}

void StringVoiceV3Test::test_strings_shouldSoundAtPitchWithALiftedFundamental()
{
    // Measured against a VC340: the fundamental stands about 5.8 dB above where a saw would put it,
    // and there is no octave register anywhere. Were a 4' to creep back in, or the sine that does
    // the lifting to land in antiphase with the saw, this is what would catch it.
    StringVoiceV3Device dev { "Pitch" };
    dev.setSampleRate(44100);
    dev.setStringsUpper(false);
    dev.setStringsLower(true);
    dev.setStringsAttack(0.0f);
    dev.setStringsTone(0.5f);
    dev.setVoiceMale8(0.0f);
    dev.setVoiceMale4(0.0f);
    dev.setVoiceUpperMale8(0.0f);
    dev.setVoiceFemale4(0.0f);
    dev.setEnsembleEnabled(false);
    dev.setVibratoDepth(0.0f);
    dev.processMidiNoteOn(48, 100);

    constexpr uint32_t frames { 16384 };
    std::vector<double> buffer(frames * 2, 0.0);
    auto ctx = makeContext(buffer, frames);
    dev.processAudio(ctx);

    const double f0 { 440.0 * std::pow(2.0, (48.0 - 69.0) / 12.0) };
    const double fundamental { bandEnergy(buffer, frames / 2, frames / 2, f0 * 0.97, f0 * 1.03) };
    const double octave { bandEnergy(buffer, frames / 2, frames / 2, f0 * 1.94, f0 * 2.06) };

    // A saw alone would leave the octave 6 dB down, an energy ratio of 4. The lifted fundamental
    // pushes it well past that; a 4' register would pull it below.
    const double ratioDb { 10.0 * std::log10(fundamental / octave) };
    QVERIFY2(ratioDb > 8.0, qPrintable(QString { "Fundamental only %1 dB over the octave" }.arg(ratioDb)));
}

void StringVoiceV3Test::test_stringsTone_shouldOpenAndCloseTheTopEnd()
{
    // Tone sweeps the Strings low pass and nothing else, so turning it down has to cost high
    // frequencies without silencing the section.
    const auto renderHighEnergy = [](float tone) {
        StringVoiceV3Device dev { "Tone" };
        dev.setSampleRate(44100);
        dev.setStringsUpper(true);
        dev.setStringsLower(true);
        dev.setStringsAttack(0.0f);
        dev.setStringsTone(tone);
        dev.setVoiceMale8(0.0f);
        dev.setVoiceMale4(0.0f);
        dev.setVoiceUpperMale8(0.0f);
        dev.setVoiceFemale4(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setVibratoDepth(0.0f);
        dev.processMidiNoteOn(48, 100);
        constexpr uint32_t frames { 16384 };
        std::vector<double> buffer(frames * 2, 0.0);
        auto ctx = makeContext(buffer, frames);
        dev.processAudio(ctx);
        return bandEnergy(buffer, frames / 2, frames / 2, 4000.0, 8000.0);
    };

    const double dark { renderHighEnergy(0.0f) };
    const double middle { renderHighEnergy(0.5f) };
    const double bright { renderHighEnergy(1.0f) };

    QVERIFY2(middle > dark * 2.0, "Tone at the middle was no brighter than fully closed");
    QVERIFY2(bright > middle * 2.0, "Tone fully open was no brighter than at the middle");
}

void StringVoiceV3Test::test_balance_shouldScaleEachSectionIndependently()
{
    // One level per section, the hardware's Balance sliders. Turning one down must not touch the
    // other, which is the whole point of not having to reach for each register's footage.
    const auto render = [](float stringsBalance, float voiceBalance) {
        StringVoiceV3Device dev { "Test StringVoice" };
        dev.setSampleRate(44100);
        dev.setStringsUpper(true);
        dev.setStringsLower(true);
        dev.setVoiceMale8(1.0f);
        dev.setStringsAttack(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setStringsBalance(stringsBalance);
        dev.setVoiceBalance(voiceBalance);
        dev.processMidiNoteOn(48, 100);

        constexpr uint32_t frameCount { 8192 };
        std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
        auto ctx = makeContext(buffer, frameCount);
        dev.processAudio(ctx);
        return buffer;
    };

    const double both { rmsLevel(render(1.0f, 1.0f)) };
    const double stringsOnly { rmsLevel(render(1.0f, 0.0f)) };
    const double voiceOnly { rmsLevel(render(0.0f, 1.0f)) };
    const double neither { rmsLevel(render(0.0f, 0.0f)) };

    QVERIFY(both > 0.0);
    QVERIFY2(stringsOnly > 0.0 && voiceOnly > 0.0,
             QString("A section fell silent with its own balance up: strings %1, voice %2").arg(stringsOnly).arg(voiceOnly).toUtf8().constData());
    QVERIFY2(neither < both * 0.001,
             QString("Both balances down still gave %1 against %2").arg(neither).arg(both).toUtf8().constData());
    QVERIFY(stringsOnly < both);
    QVERIFY(voiceOnly < both);

    // Half of the strings section must land halfway in level, not somewhere the voice section moved.
    const double halfStrings { rmsLevel(render(0.5f, 0.0f)) };
    QVERIFY2(std::abs(halfStrings - stringsOnly * 0.5) < stringsOnly * 0.05,
             QString("Half balance gave %1, expected about %2").arg(halfStrings).arg(stringsOnly * 0.5).toUtf8().constData());
}

void StringVoiceV3Test::test_formants_male_shouldPeakAtOhFrequencies()
{
    // The male register sings an /o/, F1 700 and F2 900 Hz, which is where a VC340 recording of
    // the same registers puts that machine's formant region. It sang a textbook /u/ an octave below
    // until that measurement, which left it 20 - 32 dB short of the hardware right where the
    // hardware sings, and reading as a filtered string rather than a voice.
    constexpr uint32_t frames { 32768 };
    const auto buffer { renderRegister(true, frames) };
    const uint32_t start { frames / 4 };
    const uint32_t window { frames / 2 };

    // Bands wide enough to hold partials of the note being played: C3's land 131 Hz apart, so a
    // band narrower than that can fall between two of them and measure only the skirts.
    const double belowFormants { bandEnergy(buffer, start, window, 200.0, 450.0) };
    const double formants { bandEnergy(buffer, start, window, 600.0, 1050.0) };
    const double top { bandEnergy(buffer, start, window, 4000.0, 6000.0) };

    QVERIFY2(formants > belowFormants * 10.0,
             QString("The formant region (%1) does not dominate what lies below it (%2)").arg(formants).arg(belowFormants).toUtf8().constData());
    QVERIFY2(top < formants * 1.0e-3,
             QString("Too much above the formants: %1 at 4 - 6 kHz against %2 across them").arg(top).arg(formants).toUtf8().constData());
}

void StringVoiceV3Test::test_formants_female_shouldNotNotchBetweenPeaks()
{
    // Summing the resonances in phase cancelled between the peaks: the female register measured a
    // 28 dB hole between F1 and F2 where a real vowel has a valley of a few decibels.
    //
    // Measured on the bank itself rather than on a rendered note. The female voice only sounds an
    // octave above the keyboard split now, so its partials are too far apart to land either side of
    // a valley this narrow.
    constexpr int responseLength { 8192 };
    constexpr double sampleRate { 44100.0 };
    FormantFilterBank bank;
    bank.setSampleRate(sampleRate);

    std::vector<double> response(responseLength, 0.0);
    for (int i = 0; i < responseLength; i++) {
        double male { 0.0 };
        double female { 0.0 };
        bank.process(0.0, i == 0 ? 1.0 : 0.0, male, female);
        response[i] = female;
    }

    const auto magnitudeAt = [&response](double frequency) {
        double re { 0.0 };
        double im { 0.0 };
        for (size_t i = 0; i < response.size(); i++) {
            const double omega { 2.0 * std::numbers::pi * frequency * static_cast<double>(i) / sampleRate };
            re += response[i] * std::cos(omega);
            im -= response[i] * std::sin(omega);
        }
        return std::hypot(re, im);
    };

    const double f1 { magnitudeAt(850.0) };
    const double valley { magnitudeAt(1030.0) };

    QVERIFY2(valley > f1 * 0.1,
             QString("Notch between F1 (%1) and F2: %2 in between").arg(f1).arg(valley).toUtf8().constData());
}

void StringVoiceV3Test::test_voiceStealing_shouldRemainStableWhenOversubscribed()
{
    // Regression test: voice allocation used to steal in a blind round-robin
    // that could cut a note still in full sustain (and did so long before the
    // 32-voice pool was even exhausted, which combined with the missing
    // headroom compensation made the device feel "unplayable" with more than
    // a couple of notes). Playing well beyond the pool size must keep
    // producing sane, bounded, NaN-free audio.
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setStringsRelease(1.0f);
    dev.setVoiceRelease(1.0f);
    dev.setEnsembleEnabled(false);

    for (uint8_t note = 24; note < 24 + 40; ++note) {
        dev.processMidiNoteOn(note, 100);
    }
    QVERIFY(dev.hasActiveAudio());

    std::vector<double> buffer(512 * 2, 0.0);
    auto ctx = makeContext(buffer, 512);
    dev.processAudio(ctx);

    for (const double s : buffer) {
        QVERIFY(!std::isnan(s));
    }
    QVERIFY(peakLevel(buffer) < 2.0);
    QVERIFY(dev.hasActiveAudio());
}

void StringVoiceV3Test::test_hpfAndLpf_shouldAttenuateSignal()
{
    auto renderRms = [](StringVoiceV3Device & dev) {
        std::vector<double> buffer(2048 * 2, 0.0);
        auto ctx = makeContext(buffer, 2048);
        dev.processAudio(ctx);
        return rmsLevel(buffer);
    };

    StringVoiceV3Device openDev { "Open" };
    openDev.setStringsAttack(0.0f);
    openDev.setVoiceAttack(0.0f);
    openDev.setEnsembleEnabled(false);
    openDev.processMidiNoteOn(69, 100);
    const double openRms { renderRms(openDev) };
    QVERIFY(openRms > 0.001);

    StringVoiceV3Device closedLpfDev { "ClosedLpf" };
    closedLpfDev.setStringsAttack(0.0f);
    closedLpfDev.setVoiceAttack(0.0f);
    closedLpfDev.setEnsembleEnabled(false);
    closedLpfDev.setLpfCutoff(0.0f);
    closedLpfDev.processMidiNoteOn(69, 100);
    QVERIFY(renderRms(closedLpfDev) < openRms * 0.5);

    StringVoiceV3Device openHpfDev { "OpenHpf" };
    openHpfDev.setStringsAttack(0.0f);
    openHpfDev.setVoiceAttack(0.0f);
    openHpfDev.setEnsembleEnabled(false);
    openHpfDev.setHpfCutoff(1.0f);
    openHpfDev.processMidiNoteOn(69, 100);
    QVERIFY(renderRms(openHpfDev) < openRms * 0.5);
}

void StringVoiceV3Test::test_polyphony_shouldNotRescaleHeldNotes()
{
    // Voices are summed, as a divide-down string machine sums its keys. Scaling each by 1/sqrt(n)
    // would hold the total steady but tie every note's level to how many others happen to be down,
    // so releasing two notes of a chord would audibly lift the one still held.
    const auto render = [](std::initializer_list<uint8_t> notes) {
        StringVoiceV3Device dev { "Polyphony" };
        dev.setSampleRate(44100);
        dev.setStringsUpper(true);
        dev.setStringsLower(true);
        dev.setStringsAttack(0.0f);
        dev.setVoiceMale8(0.0f);
        dev.setVoiceMale4(0.0f);
        dev.setVoiceUpperMale8(0.0f);
        dev.setVoiceFemale4(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setVibratoDepth(0.0f);
        for (const auto note : notes) {
            dev.processMidiNoteOn(note, 100);
        }
        std::vector<double> settle(4096 * 2, 0.0);
        auto settleCtx = makeContext(settle, 4096);
        dev.processAudio(settleCtx);
        std::vector<double> buffer(4096 * 2, 0.0);
        auto ctx = makeContext(buffer, 4096);
        dev.processAudio(ctx);
        return std::pair { rmsLevel(buffer), peakLevel(buffer) };
    };

    const auto [soloRms, soloPeak] = render({ 48 });
    const auto [chordRms, chordPeak] = render({ 48, 51, 55 });
    Q_UNUSED(soloPeak)
    Q_UNUSED(chordPeak)

    // Three uncorrelated voices sum to about sqrt(3) of one. Rescaling by voice count would land
    // near 1.0 instead, which is what this catches.
    const double ratio { chordRms / soloRms };
    QVERIFY2(ratio > 1.6, qPrintable(QString { "A three-note chord was only %1x a single note" }.arg(ratio)));

    // And the summing has to stay well clear of the safety soft-clip, which is what let the
    // per-voice compensation go in the first place.
    const auto [sixRms, sixPeak] = render({ 48, 51, 55, 60, 63, 67 });
    Q_UNUSED(sixRms)
    QVERIFY2(sixPeak < 0.6, qPrintable(QString { "A six-note chord peaked at %1" }.arg(sixPeak)));
}

void StringVoiceV3Test::test_velocitySensitivity_shouldScaleBothSections()
{
    // One control over both sections, as the hardware has one keyboard. At 0 the sections ignore
    // how hard a key was struck; at 1 they follow it the whole way.
    const auto render = [](float sensitivity, uint8_t velocity, bool strings) {
        StringVoiceV3Device dev { "Velocity" };
        dev.setSampleRate(44100);
        dev.setVelocitySensitivity(sensitivity);
        dev.setStringsUpper(strings);
        dev.setStringsLower(strings);
        dev.setStringsAttack(0.0f);
        dev.setVoiceMale8(strings ? 0.0f : 1.0f);
        dev.setVoiceMale4(0.0f);
        dev.setVoiceUpperMale8(0.0f);
        dev.setVoiceFemale4(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setVibratoDepth(0.0f);
        dev.processMidiNoteOn(48, velocity);
        std::vector<double> settle(4096 * 2, 0.0);
        auto settleCtx = makeContext(settle, 4096);
        dev.processAudio(settleCtx);
        std::vector<double> buffer(4096 * 2, 0.0);
        auto ctx = makeContext(buffer, 4096);
        dev.processAudio(ctx);
        return rmsLevel(buffer);
    };

    for (const bool strings : { true, false }) {
        // Ignored entirely at 0.
        const double flatSoft { render(0.0f, 20, strings) };
        const double flatHard { render(0.0f, 127, strings) };
        QVERIFY2(std::abs(flatSoft - flatHard) < flatHard * 0.02, "Sensitivity at 0 still followed velocity");

        // Followed the whole way at 1: velocity 20 of 127 is about a sixth of the level.
        const double fullSoft { render(1.0f, 20, strings) };
        const double fullHard { render(1.0f, 127, strings) };
        QVERIFY2(fullSoft < fullHard * 0.3, "Sensitivity at 1 barely followed velocity");

        // And halfway between at the default.
        const double halfSoft { render(0.5f, 20, strings) };
        QVERIFY2(halfSoft > fullSoft && halfSoft < flatSoft, "The default did not sit between the two");
    }
}

void StringVoiceV3Test::test_panSpread_shouldCreateStereoSeparation()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setSampleRate(44100);
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setEnsembleEnabled(false); // disable chorus to isolate pan spread

    // With panSpread 0, left and right channels must be identical (mono)
    dev.setPanSpread(0.0f);
    dev.processMidiNoteOn(60, 100);
    std::vector<double> bufferMono(512 * 2, 0.0);
    auto ctxMono = makeContext(bufferMono, 512);
    dev.processAudio(ctxMono);

    for (uint32_t i = 0; i < 512; ++i) {
        QCOMPARE(bufferMono[i * 2], bufferMono[i * 2 + 1]);
    }

    dev.processMidiAllNotesOff();
    renderFrames(dev, 44100);

    // With panSpread 1.0, a single Strings note spreads symmetrically across L/R without tilting Left
    dev.setPanSpread(1.0f);
    dev.processMidiNoteOn(60, 100);
    std::vector<double> bufferStereo(4096 * 2, 0.0);
    auto ctxStereo = makeContext(bufferStereo, 4096);
    dev.processAudio(ctxStereo);

    double energyL { 0.0 };
    double energyR { 0.0 };
    double maxDiff { 0.0 };
    for (uint32_t i { 0 }; i < 4096; ++i) {
        const double l { bufferStereo[i * 2] };
        const double r { bufferStereo[i * 2 + 1] };
        energyL += l * l;
        energyR += r * r;
        maxDiff = std::max(maxDiff, std::abs(l - r));
    }
    QVERIFY(energyL > 0.001);
    QVERIFY(energyR > 0.001);
    QVERIFY(maxDiff > 0.001);
    const double lrDb { 10.0 * std::log10(energyL / energyR) };
    QVERIFY2(std::abs(lrDb) < 0.25, qPrintable(QString { "Single-note L/R skew = %1 dB" }.arg(lrDb)));
}

void StringVoiceV3Test::test_panSpread_chordsAndConstantPower_shouldStayBalancedAndLiveUpdatable()
{
    const auto measureLr = [](const std::vector<double> & buf) {
        double l2 { 0.0 };
        double r2 { 0.0 };
        double diff2 { 0.0 };
        const size_t frames { buf.size() / 2 };
        for (size_t i { 0 }; i < frames; i++) {
            const double l { buf[i * 2] };
            const double r { buf[i * 2 + 1] };
            l2 += l * l;
            r2 += r * r;
            diff2 += (l - r) * (l - r);
        }
        return std::tuple<double, double, double> { l2, r2, diff2 };
    };

    // 1. Dyad, triad, and 4-note chord with Strings only (Voice off, Ensemble off):
    //    must spread into stereo AND remain L/R balanced without +3 dB loudness jump
    for (const auto & chord : { std::vector<uint8_t> { 60, 64 },
                                std::vector<uint8_t> { 60, 64, 67 },
                                std::vector<uint8_t> { 57, 60, 64, 67 } }) {
        const auto renderChord = [&chord](float spread) {
            StringVoiceV3Device dev { "Test Strings" };
            dev.setSampleRate(44100);
            dev.setStringsBalance(1.0f);
            dev.setVoiceBalance(0.0f);
            dev.setStringsAttack(0.0f);
            dev.setEnsembleEnabled(false);
            dev.setPanSpread(spread);
            for (const uint8_t n : chord) {
                dev.processMidiNoteOn(n, 100);
            }
            std::vector<double> buf(8192 * 2, 0.0);
            auto ctx = makeContext(buf, 8192);
            dev.processAudio(ctx);
            return buf;
        };

        const auto [lMono, rMono, diffMono] = measureLr(renderChord(0.0f));
        QCOMPARE(diffMono, 0.0);

        const auto [lSpread, rSpread, diffSpread] = measureLr(renderChord(1.0f));
        QVERIFY(diffSpread > 1.0e-3);
        const double lrDb { 10.0 * std::log10(lSpread / rSpread) };
        QVERIFY2(std::abs(lrDb) < 0.6, qPrintable(QString { "Strings chord size %1 L/R skew = %2 dB" }.arg(chord.size()).arg(lrDb)));

        const double powerDeltaDb { 10.0 * std::log10((lSpread + rSpread) / (lMono + rMono)) };
        QVERIFY2(std::abs(powerDeltaDb) < 0.6, qPrintable(QString { "Strings chord size %1 power delta = %2 dB" }.arg(chord.size()).arg(powerDeltaDb)));
    }

    // 2. Choir-only (Strings off, Ensemble off):
    //    single note stays centered (L == R), 3-note triad spreads cleanly with constant power
    {
        const auto renderChoir = [](const std::vector<uint8_t> & notes, float spread) {
            StringVoiceV3Device dev { "Test Choir" };
            dev.setSampleRate(44100);
            dev.setStringsBalance(0.0f);
            dev.setVoiceBalance(1.0f);
            dev.setVoiceUpperMale8(0.8f);
            dev.setVoiceAttack(0.0f);
            dev.setEnsembleEnabled(false);
            dev.setPanSpread(spread);
            for (const uint8_t n : notes) {
                dev.processMidiNoteOn(n, 100);
            }
            std::vector<double> buf(8192 * 2, 0.0);
            auto ctx = makeContext(buf, 8192);
            dev.processAudio(ctx);
            return buf;
        };

        const auto [lSingle, rSingle, diffSingle] = measureLr(renderChoir({ 60 }, 1.0f));
        QVERIFY(lSingle > 1.0e-3);
        QVERIFY(rSingle > 1.0e-3);
        QCOMPARE(diffSingle, 0.0);

        const auto [lMono, rMono, diffMono] = measureLr(renderChoir({ 60, 64, 67 }, 0.0f));
        QCOMPARE(diffMono, 0.0);
        const auto [lTriad, rTriad, diffTriad] = measureLr(renderChoir({ 60, 64, 67 }, 1.0f));
        QVERIFY(diffTriad > 1.0e-3);
        const double triadLrDb { 10.0 * std::log10(lTriad / rTriad) };
        QVERIFY2(std::abs(triadLrDb) < 2.0, qPrintable(QString { "Choir triad L/R skew = %1 dB" }.arg(triadLrDb)));
        const double powerDeltaDb { 10.0 * std::log10((lTriad + rTriad) / (lMono + rMono)) };
        QVERIFY2(std::abs(powerDeltaDb) < 0.6, qPrintable(QString { "Choir triad power delta = %1 dB" }.arg(powerDeltaDb)));
    }

    // 3. Live Pan Spread update on a held chord takes effect immediately without retriggering
    {
        StringVoiceV3Device dev { "Test Live" };
        dev.setSampleRate(44100);
        dev.setStringsAttack(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setPanSpread(0.0f);
        for (const uint8_t n : { uint8_t { 60 }, uint8_t { 64 }, uint8_t { 67 } }) {
            dev.processMidiNoteOn(n, 100);
        }

        std::vector<double> buf0(2048 * 2, 0.0);
        auto ctx0 = makeContext(buf0, 2048);
        dev.processAudio(ctx0);
        const auto diff0 { std::get<2>(measureLr(buf0)) };
        QCOMPARE(diff0, 0.0);

        dev.setPanSpread(1.0f);
        std::vector<double> buf1(2048 * 2, 0.0);
        auto ctx1 = makeContext(buf1, 2048);
        dev.processAudio(ctx1);
        const auto [l1, r1, diff1] = measureLr(buf1);
        QVERIFY(diff1 > 1.0e-3);
        QVERIFY(std::abs(10.0 * std::log10(l1 / r1)) < 1.0);
    }
}

void StringVoiceV3Test::test_reset_shouldReplayPolyChordWithVibratoAndAllRegistersDeterministically()
{
    StringVoiceV3Device dev { "Test StringVoice" };
    dev.setSampleRate(44100);
    dev.setStringsUpper(true);
    dev.setStringsLower(true);
    dev.setVoiceMale8(0.8f);
    dev.setVoiceMale4(0.5f);
    dev.setVoiceUpperMale8(0.7f);
    dev.setVoiceFemale4(0.6f);
    dev.setVibratoDepth(0.45f);
    dev.setVibratoRate(0.5f);
    dev.setVibratoDelay(0.1f);
    dev.setPanSpread(0.75f);
    dev.setStringsAttack(0.05f);
    dev.setVoiceAttack(0.05f);

    const auto renderChord = [&dev]() {
        dev.reset();
        for (const uint8_t note : { 48, 52, 60, 67 }) {
            dev.processMidiNoteOn(note, 110);
        }
        std::vector<double> out(4096 * 2, 0.0);
        auto ctx = makeContext(out, 4096, 44100);
        dev.processAudio(ctx);
        return out;
    };

    const auto first = renderChord();
    QVERIFY(rmsLevel(first) > 0.01);
    for (const double sample : first) {
        QVERIFY(std::isfinite(sample));
    }

    const auto second = renderChord();
    QCOMPARE(first.size(), second.size());
    double maxDiff { 0.0 };
    for (size_t i = 0; i < first.size(); i++) {
        maxDiff = std::max(maxDiff, std::abs(first[i] - second[i]));
    }
    QVERIFY2(maxDiff < 1.0e-12, qPrintable(QString::number(maxDiff)));
}

void StringVoiceV3Test::test_voiceStealing_oneEnvelopeIdleWhileOtherReleasing_shouldStealReleasingVoice()
{
    StringVoiceV3Device dev { "Test Steal" };
    dev.setSampleRate(44100);
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setStringsRelease(0.0f); // finishes quickly -> Idle
    dev.setVoiceRelease(0.9f); // long tail -> still Release
    dev.setEnsembleEnabled(false);

    // Fill all 32 voices: note 36 is released first (its strings EG goes Idle while voice EG is releasing),
    // and notes 40..70 remain actively held.
    dev.processMidiNoteOn(36, 100);
    renderFrames(dev, 128);
    dev.processMidiNoteOff(36);

    for (uint8_t note = 40; note < 71; note++) {
        dev.processMidiNoteOn(note, 100);
    }
    // Advance enough for note 36's stringEg (5 ms) to become Idle while voiceEg (~5.5 s) stays Release.
    renderFrames(dev, 4096);

    // Trigger a 33rd note: must steal releasing note 36 rather than held note 40.
    dev.processMidiNoteOn(80, 100);
    dev.processMidiNoteOff(80);
    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.0f);
    // Releasing note 40 must still be active before noteOff(40), proving it wasn't stolen.
    // Verify via a dedicated 2-stage check: only note 40 held + note 80 vs note 36 released.
    dev.processMidiNoteOff(40);
    // If note 40 had been stolen earlier, noteOff(40) would have nothing to release; instead render enough
    // for note 40's short release and check audio remains from other held notes.
    QVERIFY(dev.hasActiveAudio());

    // Direct proof: release all held notes (41..70); if note 40 had already been stolen earlier, note 36
    // would still be releasing for seconds! With note 36 stolen for note 80, all notes now use 0.0f release
    // and go silent quickly.
    for (uint8_t note = 41; note < 71; note++) {
        dev.processMidiNoteOff(note);
    }
    renderFrames(dev, 44100);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV3Test::test_allNotesOff_shouldUseUpdatedReleaseTime()
{
    StringVoiceV3Device dev { "Test AllNotesOff" };
    dev.setSampleRate(44100);
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setStringsRelease(0.95f);
    dev.setVoiceRelease(0.95f);
    dev.processMidiNoteOn(60, 100);
    renderFrames(dev, 256);

    // Shorten release after note-on, then send AllNotesOff.
    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.0f);
    dev.processMidiAllNotesOff();
    renderFrames(dev, 44100);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV3Test::test_pitchBend_shouldShiftOutputFrequency()
{
    const auto measurePeriod = [](uint16_t bend) {
        StringVoiceV3Device dev { "Test PitchBend" };
        dev.setSampleRate(44100);
        dev.setStringsUpper(false);
        dev.setStringsLower(false);
        dev.setVoiceMale8(0.0f);
        dev.setVoiceUpperMale8(1.0f);
        dev.setVoiceFemale4(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        dev.processMidiPitchBend(bend, 0);
        dev.processMidiNoteOn(69, 100);

        std::vector<double> buffer(4096 * 2, 0.0);
        auto ctx = makeContext(buffer, 4096);
        dev.processAudio(ctx);
        return averageZeroCrossingPeriod(buffer, 512, 4096);
    };

    const double centerPeriod { measurePeriod(8192) };
    const double upPeriod { measurePeriod(16383) };
    const double downPeriod { measurePeriod(0) };

    QVERIFY(centerPeriod > 0.0);
    QVERIFY(upPeriod > 0.0 && upPeriod < centerPeriod * 0.92);
    QVERIFY(downPeriod > centerPeriod * 1.08);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(string_voice_v3_test, noteahead::StringVoiceV3Test)
