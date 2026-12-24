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

#include "stereo_percussions_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../stereo_percussions_device.hpp"
#include "../../stereo_percussions_dialog_model.hpp"
#include "../../stereo_percussions_keys.hpp"
#include "../../stereo_percussions_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Engine = StereoPercussionsDevice::Engine;

constexpr double SampleRate = 44100.0;
constexpr uint32_t BlockFrames = 64;

struct Stereo
{
    std::vector<double> left;
    std::vector<double> right;
};

struct NoteAt
{
    double seconds;
    uint8_t note = 60;
    uint8_t velocity = 127;
};

void setUnits(StereoPercussionsDevice & device, const QString & key, double units)
{
    const auto & knobs = StereoPercussionsDevice::knobParameters();
    const auto it = std::ranges::find(knobs, key, &StereoPercussionsDevice::KnobParameter::key);
    QVERIFY(it != knobs.end());
    device.setKnob(key, static_cast<float>(it->display.toPosition(units)));
}

//! Every hit the same and in the centre, so that what a test measures is the engine
void setNoRandomness(StereoPercussionsDevice & device)
{
    for (auto && key : { Xml::xmlKeyPanSpread(), Xml::xmlKeyPitchRandom(), Xml::xmlKeyDecayRandom(), Xml::xmlKeyColorRandom(), Xml::xmlKeyLevelRandom(), Xml::xmlKeyTimingRandom() }) {
        setUnits(device, key, 0.0);
    }
}

//! Renders @p seconds, striking each note at the first block that starts at or after its time
Stereo render(StereoPercussionsDevice & device, double seconds, const std::vector<NoteAt> & notes = { { 0.0 } })
{
    Stereo out;
    const auto frames = static_cast<uint32_t>(seconds * SampleRate);
    std::vector<double> block(BlockFrames * 2);
    size_t next = 0;
    for (uint32_t done = 0; done < frames; done += BlockFrames) {
        while (next < notes.size() && notes.at(next).seconds * SampleRate <= static_cast<double>(done)) {
            device.processMidiNoteOn(notes.at(next).note, notes.at(next).velocity);
            next++;
        }
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = BlockFrames, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device.processAudio(context);
        for (size_t i = 0; i < BlockFrames; i++) {
            out.left.push_back(block.at(i * 2));
            out.right.push_back(block.at(i * 2 + 1));
        }
    }
    return out;
}

std::vector<NoteAt> evenlySpaced(size_t count, double spacingSeconds)
{
    std::vector<NoteAt> notes;
    for (size_t i = 0; i < count; i++) {
        notes.push_back({ static_cast<double>(i) * spacingSeconds });
    }
    return notes;
}

double peak(const std::vector<double> & x, size_t from = 0, size_t to = SIZE_MAX)
{
    double result = 0.0;
    for (size_t i = from; i < std::min(to, x.size()); i++) {
        result = std::max(result, std::abs(x.at(i)));
    }
    return result;
}

double energy(const std::vector<double> & x, size_t from = 0, size_t to = SIZE_MAX)
{
    double result = 0.0;
    for (size_t i = from; i < std::min(to, x.size()); i++) {
        result += x.at(i) * x.at(i);
    }
    return result;
}

double decibels(double gain)
{
    return 20.0 * std::log10(std::max(gain, 1.0e-12));
}

QString engineName(int engine)
{
    return QString::fromUtf8(StereoPercussionHit::engineSpec(static_cast<Engine>(engine)).name);
}

//! The pitch over [from, to) seconds, from the spacing of the upward zero crossings
double pitchHz(const std::vector<double> & x, double from, double to)
{
    std::vector<double> crossings;
    for (size_t i = static_cast<size_t>(from * SampleRate) + 1; i < std::min(x.size(), static_cast<size_t>(to * SampleRate)); i++) {
        if (x.at(i - 1) < 0.0 && x.at(i) >= 0.0) {
            crossings.push_back(static_cast<double>(i - 1) + x.at(i - 1) / (x.at(i - 1) - x.at(i)));
        }
    }
    if (crossings.size() < 2) {
        return 0.0;
    }
    return SampleRate * static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
}

//! The mean peak of 16 hits: the noise engines differ from one hit to the next
double meanPeakDb(Engine engine, double tuneHz = 2000.0, double colorPercent = 50.0)
{
    constexpr size_t Hits = 16;
    constexpr double Spacing = 0.5;
    StereoPercussionsDevice device { "Test" };
    setNoRandomness(device);
    device.setEngine(engine);
    setUnits(device, Xml::xmlKeyTune(), tuneHz);
    setUnits(device, Xml::xmlKeyColor(), colorPercent);
    const auto out = render(device, Hits * Spacing, evenlySpaced(Hits, Spacing));
    double sumDb = 0.0;
    for (size_t hit = 0; hit < Hits; hit++) {
        const auto from = static_cast<size_t>(static_cast<double>(hit) * Spacing * SampleRate);
        const auto to = static_cast<size_t>((static_cast<double>(hit) + 1.0) * Spacing * SampleRate);
        sumDb += decibels(std::max(peak(out.left, from, to), peak(out.right, from, to)));
    }
    return sumDb / Hits;
}

//! A held note in Pattern mode: on at 0, off at @p offSeconds
Stereo renderPattern(StereoPercussionsDevice & device, double seconds, double offSeconds, double bpm = 120.0, uint8_t note = 60)
{
    Stereo out;
    const auto frames = static_cast<uint32_t>(seconds * SampleRate);
    std::vector<double> block(BlockFrames * 2);
    device.processMidiNoteOn(note, 127);
    bool held = true;
    for (uint32_t done = 0; done < frames; done += BlockFrames) {
        if (held && offSeconds * SampleRate <= static_cast<double>(done)) {
            device.processMidiNoteOff(note);
            held = false;
        }
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = BlockFrames, .sampleRate = static_cast<uint32_t>(SampleRate), .bpm = bpm };
        device.processAudio(context);
        for (size_t i = 0; i < BlockFrames; i++) {
            out.left.push_back(block.at(i * 2));
            out.right.push_back(block.at(i * 2 + 1));
        }
    }
    return out;
}

//! Short centred ticks, every one alike, played by a pattern of @p pulses in @p steps
void setPatternTicks(StereoPercussionsDevice & device, int steps, int pulses, StereoPercussionsDevice::Rate rate = StereoPercussionsDevice::Rate::Sixteenth)
{
    setNoRandomness(device);
    setUnits(device, Xml::xmlKeyDecay(), 5.0);
    setUnits(device, Xml::xmlKeyAccent(), 0.0);
    device.setMode(StereoPercussionsDevice::Mode::Pattern);
    device.setDiscrete(Xml::xmlKeySteps(), steps);
    device.setDiscrete(Xml::xmlKeyPulses(), pulses);
    device.setRate(rate);
}

//! Where each hit starts, in seconds: the first loud frame after at least 10 ms of quiet
std::vector<double> onsets(const std::vector<double> & x)
{
    const double threshold = peak(x) * 0.05;
    const auto quietFrames = static_cast<size_t>(0.01 * SampleRate);
    std::vector<double> result;
    size_t quiet = quietFrames;
    for (size_t i = 0; i < x.size(); i++) {
        if (std::abs(x.at(i)) >= threshold) {
            if (quiet >= quietFrames) {
                result.push_back(static_cast<double>(i) / SampleRate);
            }
            quiet = 0;
        } else {
            quiet++;
        }
    }
    return result;
}

void verifyOnsets(const std::vector<double> & actual, const std::vector<double> & expected)
{
    QCOMPARE(actual.size(), expected.size());
    for (size_t i = 0; i < expected.size(); i++) {
        QVERIFY2(std::abs(actual.at(i) - expected.at(i)) < 0.001, qPrintable(QString("hit %1 at %2 s, expected %3 s").arg(i).arg(actual.at(i)).arg(expected.at(i))));
    }
}

} // namespace

void StereoPercussionsTest::test_engines_defaultHit_shouldPeakNearTheSameLevel()
{
    // Switching engine must not jump in level, and a hit at full velocity has to sit well below
    // full scale: this is the quiet layer under the rest of the mix
    for (int engine = 0; engine < static_cast<int>(Engine::Count); engine++) {
        const double peakDb = meanPeakDb(static_cast<Engine>(engine));
        QVERIFY2(peakDb > -10.5 && peakDb < -9.5, qPrintable(QString { "%1 peaks at %2 dBFS" }.arg(engineName(engine)).arg(peakDb)));
    }
}

void StereoPercussionsTest::test_engines_tuneAndColor_shouldKeepTheirLevel()
{
    // Tune and Color change the sound, not how loud it is: a hit tuned high must not clip
    for (int engine = 0; engine < static_cast<int>(Engine::Count); engine++) {
        for (const double tuneHz : { 500.0, 2000.0, 8000.0 }) {
            for (const double color : { 0.0, 50.0, 100.0 }) {
                const double peakDb = meanPeakDb(static_cast<Engine>(engine), tuneHz, color);
                QVERIFY2(peakDb > -16.0 && peakDb < -5.0, qPrintable(QString { "%1 at %2 Hz, Color %3 % peaks at %4 dBFS" }.arg(engineName(engine)).arg(tuneHz).arg(color).arg(peakDb)));
            }
        }
    }
}

void StereoPercussionsTest::test_engines_hit_shouldEndAfterItsDecay()
{
    for (int engine = 0; engine < static_cast<int>(Engine::Count); engine++) {
        StereoPercussionsDevice device { "Test" };
        setNoRandomness(device);
        device.setEngine(static_cast<Engine>(engine));
        setUnits(device, Xml::xmlKeyDecay(), 80.0);
        const auto out = render(device, 0.4);
        QVERIFY2(!device.hasActiveAudio(), qPrintable(engineName(engine) + " is still sounding"));
        const auto tail = static_cast<size_t>(0.3 * SampleRate);
        QVERIFY2(peak(out.left, tail) < 1.0e-3, qPrintable(engineName(engine) + " has a tail"));
    }
}

void StereoPercussionsTest::test_noteOn_chromatic_shouldTransposeFromTune()
{
    // A Blip with no fall is a plain sine at the note's pitch, which is what makes the tuning readable
    for (const auto & [note, expectedHz] : std::vector<std::pair<uint8_t, double>> { { 60, 1000.0 }, { 72, 2000.0 }, { 55, 1000.0 * std::exp2(-5.0 / 12.0) } }) {
        StereoPercussionsDevice device { "Test" };
        setNoRandomness(device);
        device.setEngine(Engine::Blip);
        setUnits(device, Xml::xmlKeyColor(), 0.0);
        setUnits(device, Xml::xmlKeyWidth(), 0.0);
        setUnits(device, Xml::xmlKeyTune(), 1000.0);
        setUnits(device, Xml::xmlKeyDecay(), 1000.0);
        const auto out = render(device, 0.1, { { 0.0, note } });
        const auto measured = pitchHz(out.left, 0.01, 0.1);
        QVERIFY2(std::abs(measured / expectedHz - 1.0) < 0.005, qPrintable(QString { "Note %1 plays %2 Hz, expected %3" }.arg(note).arg(measured).arg(expectedHz)));
    }
}

void StereoPercussionsTest::test_width_zero_shouldBeMono()
{
    for (int engine = 0; engine < static_cast<int>(Engine::Count); engine++) {
        StereoPercussionsDevice device { "Test" };
        device.setEngine(static_cast<Engine>(engine));
        setUnits(device, Xml::xmlKeyWidth(), 0.0);
        const auto out = render(device, 1.0, evenlySpaced(8, 0.1));
        QVERIFY(peak(out.left) > 0.0);
        for (size_t i = 0; i < out.left.size(); i++) {
            QVERIFY2(out.left.at(i) == out.right.at(i), qPrintable(engineName(engine) + QString { " differs at %1" }.arg(i)));
        }
    }
}

void StereoPercussionsTest::test_width_full_shouldScatterHitsAcrossTheField()
{
    StereoPercussionsDevice device { "Test" };
    setNoRandomness(device);
    setUnits(device, Xml::xmlKeyPanSpread(), 100.0);
    setUnits(device, Xml::xmlKeyDecay(), 30.0);
    constexpr size_t Hits = 40;
    constexpr double Spacing = 0.1;
    const auto out = render(device, Hits * Spacing, evenlySpaced(Hits, Spacing));

    double leftmost = 1.0;
    double rightmost = 0.0;
    for (size_t hit = 0; hit < Hits; hit++) {
        const auto from = static_cast<size_t>(static_cast<double>(hit) * Spacing * SampleRate);
        const auto to = static_cast<size_t>((static_cast<double>(hit) + 1.0) * Spacing * SampleRate);
        const double left = energy(out.left, from, to);
        const double right = energy(out.right, from, to);
        const double position = right / (left + right);
        leftmost = std::min(leftmost, position);
        rightmost = std::max(rightmost, position);
    }
    QVERIFY2(leftmost < 0.2, qPrintable(QString { "No hit further left than %1" }.arg(leftmost)));
    QVERIFY2(rightmost > 0.8, qPrintable(QString { "No hit further right than %1" }.arg(rightmost)));
}

void StereoPercussionsTest::test_width_full_shouldStayMonoCompatible()
{
    // The two sides differ, but never against each other: summed to mono, nothing cancels
    for (int engine = 0; engine < static_cast<int>(Engine::Count); engine++) {
        StereoPercussionsDevice device { "Test" };
        device.setEngine(static_cast<Engine>(engine));
        setUnits(device, Xml::xmlKeyPanSpread(), 100.0);
        const auto out = render(device, 2.0, evenlySpaced(20, 0.1));
        double sum = 0.0;
        for (size_t i = 0; i < out.left.size(); i++) {
            sum += (out.left.at(i) + out.right.at(i)) * (out.left.at(i) + out.right.at(i));
        }
        const double ratio = sum / (energy(out.left) + energy(out.right));
        QVERIFY2(ratio > 0.9, qPrintable(engineName(engine) + QString { " keeps %1 of its energy in mono" }.arg(ratio)));
    }
}

void StereoPercussionsTest::test_hits_default_shouldDifferFromEachOther()
{
    StereoPercussionsDevice device { "Test" };
    const auto out = render(device, 0.4, { { 0.0 }, { 0.2 } });
    const auto offset = static_cast<size_t>(0.2 * SampleRate);
    double difference = 0.0;
    for (size_t i = 0; i < offset; i++) {
        difference = std::max(difference, std::abs(out.left.at(i) - out.left.at(i + offset)));
    }
    QVERIFY2(difference > 1.0e-3, qPrintable(QString { "Two hits differ by at most %1" }.arg(difference)));
}

void StereoPercussionsTest::test_render_afterReset_shouldRepeatExactly()
{
    // A song has to render the same every time, randomness and all
    StereoPercussionsDevice device { "Test" };
    setUnits(device, Xml::xmlKeyTimingRandom(), 10.0);
    const auto notes = evenlySpaced(10, 0.05);
    const auto first = render(device, 0.6, notes);
    device.resetAudio();
    const auto second = render(device, 0.6, notes);
    QCOMPARE(first.left, second.left);
    QCOMPARE(first.right, second.right);
}

void StereoPercussionsTest::test_levelRandom_full_shouldOnlyMakeHitsQuieter()
{
    const auto setUp = [](StereoPercussionsDevice & device) {
        setNoRandomness(device);
        device.setEngine(Engine::Blip);
        setUnits(device, Xml::xmlKeyWidth(), 0.0);
        setUnits(device, Xml::xmlKeyDecay(), 50.0);
    };
    StereoPercussionsDevice reference { "Reference" };
    setUp(reference);
    const double referencePeak = peak(render(reference, 0.2).left);

    StereoPercussionsDevice device { "Test" };
    setUp(device);
    setUnits(device, Xml::xmlKeyLevelRandom(), 12.0);
    constexpr size_t Hits = 30;
    constexpr double Spacing = 0.2;
    const auto out = render(device, Hits * Spacing, evenlySpaced(Hits, Spacing));
    double quietest = referencePeak;
    for (size_t hit = 0; hit < Hits; hit++) {
        const auto from = static_cast<size_t>(static_cast<double>(hit) * Spacing * SampleRate);
        const auto to = static_cast<size_t>((static_cast<double>(hit) + 1.0) * Spacing * SampleRate);
        const double hitPeak = peak(out.left, from, to);
        QVERIFY2(hitPeak <= referencePeak * 1.0001, qPrintable(QString { "Hit %1 peaks %2 dB above the note" }.arg(hit).arg(decibels(hitPeak / referencePeak))));
        quietest = std::min(quietest, hitPeak);
    }
    QVERIFY2(decibels(quietest / referencePeak) < -6.0, qPrintable(QString { "The quietest hit is only %1 dB down" }.arg(decibels(quietest / referencePeak))));
}

void StereoPercussionsTest::test_timingRandom_full_shouldDelayWithinItsRange()
{
    StereoPercussionsDevice device { "Test" };
    setNoRandomness(device);
    setUnits(device, Xml::xmlKeyTimingRandom(), 30.0);
    setUnits(device, Xml::xmlKeyDecay(), 20.0);
    constexpr size_t Hits = 30;
    constexpr double Spacing = 0.1;
    const auto out = render(device, Hits * Spacing, evenlySpaced(Hits, Spacing));
    double earliest = 1.0;
    double latest = 0.0;
    for (size_t hit = 0; hit < Hits; hit++) {
        // Notes land on block starts, which is where the delay is counted from
        const auto noteFrame = static_cast<size_t>(std::ceil(static_cast<double>(hit) * Spacing * SampleRate / BlockFrames)) * BlockFrames;
        size_t onset = noteFrame;
        while (onset < out.left.size() && std::abs(out.left.at(onset)) < 1.0e-6) {
            onset++;
        }
        const double delaySeconds = static_cast<double>(onset - noteFrame) / SampleRate;
        earliest = std::min(earliest, delaySeconds);
        latest = std::max(latest, delaySeconds);
    }
    QVERIFY2(latest <= 0.031, qPrintable(QString { "A hit came %1 ms late" }.arg(latest * 1000.0)));
    QVERIFY2(latest - earliest > 0.015, qPrintable(QString { "Hits spread over only %1 ms" }.arg((latest - earliest) * 1000.0)));
}

void StereoPercussionsTest::test_hits_moreThanMax_shouldStillPlayTheNewest()
{
    StereoPercussionsDevice device { "Test" };
    setNoRandomness(device);
    device.setEngine(Engine::Blip);
    setUnits(device, Xml::xmlKeyDecay(), 2000.0);
    std::vector<NoteAt> notes;
    for (size_t i = 0; i < StereoPercussionsDevice::MaxHits; i++) {
        notes.push_back({ 0.0, 40 });
    }
    // Far above the held notes, so that the new hit is easy to pick out
    notes.push_back({ 0.1, 96 });
    const auto out = render(device, 0.2, notes);

    // What is left after taking out the held notes' 40 is the new note's high sine
    StereoPercussionsDevice held { "Held" };
    setNoRandomness(held);
    held.setEngine(Engine::Blip);
    setUnits(held, Xml::xmlKeyDecay(), 2000.0);
    notes.pop_back();
    const auto heldOut = render(held, 0.2, notes);
    std::vector<double> difference;
    for (size_t i = static_cast<size_t>(0.11 * SampleRate); i < out.left.size(); i++) {
        difference.push_back(out.left.at(i) - heldOut.left.at(i));
    }
    QVERIFY2(peak(difference) > 0.01, "The newest hit did not sound");
}

void StereoPercussionsTest::test_isPulse_euclidean_shouldSpreadPulsesEvenly()
{
    const auto pattern = [](int steps, int pulses, int rotate) {
        QString result;
        for (int i = 0; i < steps; i++) {
            result += StereoPercussionsDevice::isPulse(i, steps, pulses, rotate) ? 'x' : '.';
        }
        return result;
    };
    QCOMPARE(pattern(8, 3, 0), QString { "x..x..x." });
    QCOMPARE(pattern(16, 4, 0), QString { "x...x...x...x..." });
    QCOMPARE(pattern(8, 3, 1), QString { ".x..x..x" });
    QCOMPARE(pattern(4, 0, 0), QString { "...." });
    QCOMPARE(pattern(4, 9, 0), QString { "xxxx" });
}

void StereoPercussionsTest::test_pattern_heldNote_shouldPlayItsPulsesInTime()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 8, 3);
    const auto out = renderPattern(device, 0.95, 0.95);
    // A 16th at 120 BPM is 125 ms
    verifyOnsets(onsets(out.left), { 0.0, 0.375, 0.75 });
}

void StereoPercussionsTest::test_pattern_noteOff_shouldStopThePattern()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 4, 4);
    const auto out = renderPattern(device, 1.0, 0.3);
    verifyOnsets(onsets(out.left), { 0.0, 0.125, 0.25 });
}

void StereoPercussionsTest::test_pattern_bpm_shouldSetTheStepLength()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 4, 4, StereoPercussionsDevice::Rate::EighthTriplet);
    const auto out = renderPattern(device, 0.8, 0.8, 90.0);
    // An 8th triplet at 90 BPM is 222 ms
    const double step = 60.0 / 90.0 / 3.0;
    verifyOnsets(onsets(out.left), { 0.0, step, 2.0 * step, 3.0 * step });
}

void StereoPercussionsTest::test_pattern_manualMode_shouldPlayOneHitPerNote()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 4, 4);
    device.setMode(StereoPercussionsDevice::Mode::Manual);
    const auto out = renderPattern(device, 1.0, 1.0);
    verifyOnsets(onsets(out.left), { 0.0 });
}

void StereoPercussionsTest::test_accent_full_shouldMakeOffBeatsQuieter()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 4, 4);
    setUnits(device, Xml::xmlKeyAccent(), 100.0);
    // A sine, so that every hit at one level peaks alike
    device.setEngine(Engine::Blip);
    const auto out = renderPattern(device, 0.6, 0.6);
    const auto stepFrames = static_cast<size_t>(0.125 * SampleRate);
    const double onBeat = peak(out.left, 0, stepFrames);
    for (size_t step = 1; step < 4; step++) {
        const double offBeat = peak(out.left, step * stepFrames, (step + 1) * stepFrames);
        QVERIFY2(std::abs(decibels(offBeat / onBeat) + StereoPercussionsDevice::MaxAccentDb) < 0.5, qPrintable(QString("step %1 at %2 dB").arg(step).arg(decibels(offBeat / onBeat))));
    }
    QVERIFY(std::abs(decibels(peak(out.left, 4 * stepFrames) / onBeat)) < 0.5);
}

void StereoPercussionsTest::test_ratchet_full_shouldStrikeEveryStepTwice()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 4, 1, StereoPercussionsDevice::Rate::Quarter);
    setUnits(device, Xml::xmlKeyRatchet(), 100.0);
    const auto out = renderPattern(device, 0.4, 0.4);
    // A quarter at 120 BPM is 500 ms: the second hit is halfway
    verifyOnsets(onsets(out.left), { 0.0, 0.25 });
}

void StereoPercussionsTest::test_probability_half_shouldPlayAboutHalfTheSteps()
{
    StereoPercussionsDevice device { "test" };
    setPatternTicks(device, 16, 16);
    setUnits(device, Xml::xmlKeyProbability(), 50.0);
    const auto out = renderPattern(device, 8.0, 8.0);
    const auto count = onsets(out.left).size();
    QVERIFY2(count >= 20 && count <= 44, qPrintable(QString("%1 of 64 steps played").arg(count)));
}

void StereoPercussionsTest::test_presets_every_shouldPlayWithoutClipping()
{
    const auto & presets = StereoPercussionsPresets::presets();
    QVERIFY(presets.size() > 1);
    for (size_t i = 0; i < presets.size(); i++) {
        StereoPercussionsDevice device { "test" };
        device.loadPreset(static_cast<int>(i));
        // A note held for two bars: one hit in Manual mode, the pattern in Pattern mode
        const auto out = renderPattern(device, 4.5, 4.0);
        const double peakDb = decibels(std::max(peak(out.left), peak(out.right)));
        QVERIFY2(peakDb < -1.0 && peakDb > -30.0, qPrintable(QString("%1 peaks at %2 dBFS").arg(QString::fromStdString(presets.at(i).name)).arg(peakDb)));
    }
}

void StereoPercussionsTest::test_presets_init_shouldBeTheDefaults()
{
    StereoPercussionsDevice device { "test" };
    device.setMode(StereoPercussionsDevice::Mode::Pattern);
    setUnits(device, Xml::xmlKeyColor(), 90.0);
    device.loadPreset(0);
    const StereoPercussionsDevice defaults { "defaults" };
    for (auto && [name, parameter] : defaults.parameters()) {
        QCOMPARE(device.parameters().at(name).xmlValue(), parameter.xmlValue());
    }
}

void StereoPercussionsTest::test_noteOn_velocityZero_shouldActAsNoteOff()
{
    // Manual mode: velocity 0 note-on must not trigger a spurious hit on key release
    {
        StereoPercussionsDevice device { "test" };
        setNoRandomness(device);
        device.setEngine(Engine::Blip);
        setUnits(device, Xml::xmlKeyVelocitySensitivity(), 0.0);
        setUnits(device, Xml::xmlKeyDecay(), 20.0);
        device.processMidiNoteOn(60, 127);
        QVERIFY(device.hasActiveAudio());
        const auto hitOnly { render(device, 0.25, {}) };
        QVERIFY(!device.hasActiveAudio());

        device.processMidiNoteOn(60, 0);
        QVERIFY(!device.hasActiveAudio());
        const auto afterRelease { render(device, 0.1, {}) };
        QVERIFY(peak(afterRelease.left) < 1.0e-6);
        QVERIFY(peak(hitOnly.left) > 0.1);
    }

    // Pattern mode: velocity 0 note-on stops the held Euclidean pattern immediately
    {
        StereoPercussionsDevice device { "test" };
        setPatternTicks(device, 4, 4);
        device.processMidiNoteOn(60, 127);
        // Render long enough for the first step's 5 ms tick to complete and go silent before releasing
        const auto stepZero { render(device, 0.06, {}) };
        QCOMPARE(onsets(stepZero.left).size(), size_t { 1 });

        device.processMidiNoteOn(60, 0);
        const auto afterRelease { render(device, 0.4, {}) };
        QVERIFY(peak(afterRelease.left) < 1.0e-5);
        QVERIFY(!device.hasActiveAudio());
    }
}

void StereoPercussionsTest::test_modes_nearNyquistWithDecorrelation_shouldStayCleanAndSymmetric()
{
    // Reusing a voice slot from a low note to a near-Nyquist note at full Width must never leave
    // stale resonator state or asymmetric mode counts between Left and Right
    for (const Engine engine : { Engine::Tick, Engine::Shaker, Engine::Wood, Engine::Metal, Engine::Rim, Engine::Tambourine, Engine::Membrane, Engine::Scrape }) {
        StereoPercussionsDevice device { "test" };
        setNoRandomness(device);
        device.setEngine(engine);
        setUnits(device, Xml::xmlKeyWidth(), 100.0);
        setUnits(device, Xml::xmlKeyDecay(), 40.0);
        setUnits(device, Xml::xmlKeyTune(), 200.0);
        // Play once and let it finish cleanly so the next hit reuses slot 0 without resetAudio()
        QVERIFY(peak(render(device, 0.25, { { 0.0, 48 } }).left) > 0.01);
        QVERIFY(!device.hasActiveAudio());

        for (const double tuneHz : { 7722.0, 16000.0 }) {
            setUnits(device, Xml::xmlKeyTune(), tuneHz);
            constexpr size_t Hits { 16 };
            constexpr double Spacing { 0.1 };
            const auto highOut { render(device, Hits * Spacing, evenlySpaced(Hits, Spacing)) };
            QVERIFY(!device.hasActiveAudio());
            for (size_t i { 0 }; i < highOut.left.size(); i++) {
                QVERIFY2(std::isfinite(highOut.left.at(i)) && std::isfinite(highOut.right.at(i)),
                         qPrintable(engineName(static_cast<int>(engine)) + " produced non-finite sample near Nyquist"));
            }
            const double eLeft { energy(highOut.left) };
            const double eRight { energy(highOut.right) };
            if (eLeft > 1.0e-9 || eRight > 1.0e-9) {
                const double ratio { std::min(eLeft, eRight) / std::max(eLeft, eRight) };
                QVERIFY2(ratio > 0.75,
                         qPrintable(QString { "%1 asymmetric L/R near Nyquist (%2 Hz): ratio=%3" }.arg(engineName(static_cast<int>(engine))).arg(tuneHz).arg(ratio)));
            }
        }
    }
}

void StereoPercussionsTest::test_voiceStealing_shouldPreferQuieterHit()
{
    const auto configure { [](StereoPercussionsDevice & dev) {
        setNoRandomness(dev);
        dev.setEngine(Engine::Blip);
        setUnits(dev, Xml::xmlKeyWidth(), 0.0);
        setUnits(dev, Xml::xmlKeyColor(), 0.0);
        setUnits(dev, Xml::xmlKeyTune(), 440.0);
        setUnits(dev, Xml::xmlKeyHpfCutoff(), 20.0);
        setUnits(dev, Xml::xmlKeyVelocitySensitivity(), 100.0);
        setUnits(dev, Xml::xmlKeyDecay(), 2000.0);
    } };

    StereoPercussionsDevice device { "test" };
    configure(device);

    std::vector<NoteAt> overflow;
    // Push 31 loud hits first (slots 0..30), then a newer quiet ghost hit into slot 31 (higher m_amplitude at t=0.02s, much lower level), then trigger one steal
    for (size_t i { 0 }; i < StereoPercussionsDevice::MaxHits - 1; i++) {
        overflow.push_back({ 0.0, 60, 127 });
    }
    overflow.push_back({ 0.01, 36, 10 });
    overflow.push_back({ 0.02, 72, 127 });
    const auto withSteal { render(device, 0.12, overflow) };

    // Compare against replacing the quiet ghost hit directly: all 31 loud note-60 voices must remain intact
    StereoPercussionsDevice reference { "ref" };
    configure(reference);
    std::vector<NoteAt> noGhost(StereoPercussionsDevice::MaxHits - 1, NoteAt { 0.0, 60, 127 });
    noGhost.push_back({ 0.02, 72, 127 });
    const auto withoutGhost { render(reference, 0.12, noGhost) };

    double postStealDiff { 0.0 };
    for (size_t i { static_cast<size_t>(0.03 * SampleRate) }; i < withSteal.left.size(); i++) {
        postStealDiff = std::max(postStealDiff, std::abs(withSteal.left.at(i) - withoutGhost.left.at(i)));
    }
    QVERIFY2(postStealDiff < 1.0e-9, qPrintable(QString { "Loud voice was stolen (diff=%1)" }.arg(postStealDiff)));
}

void StereoPercussionsTest::test_newEngines_color_shouldShapeTimbre()
{
    for (const Engine engine : { Engine::Rim, Engine::Clap, Engine::Tambourine, Engine::Membrane, Engine::Fm, Engine::Scrape }) {
        StereoPercussionsDevice lowColor { "low" };
        setNoRandomness(lowColor);
        lowColor.setEngine(engine);
        setUnits(lowColor, Xml::xmlKeyWidth(), 0.0);
        setUnits(lowColor, Xml::xmlKeyColor(), 0.0);
        const auto outLow { render(lowColor, 0.2) };

        StereoPercussionsDevice highColor { "high" };
        setNoRandomness(highColor);
        highColor.setEngine(engine);
        setUnits(highColor, Xml::xmlKeyWidth(), 0.0);
        setUnits(highColor, Xml::xmlKeyColor(), 100.0);
        const auto outHigh { render(highColor, 0.2) };

        double diffEnergy { 0.0 };
        for (size_t i { 0 }; i < outLow.left.size(); i++) {
            const double d { outHigh.left.at(i) - outLow.left.at(i) };
            diffEnergy += d * d;
        }
        const double relDiff { diffEnergy / std::max(energy(outLow.left), 1.0e-12) };
        QVERIFY2(relDiff > 0.15, qPrintable(QString { "%1 Color barely changes waveform (relDiff=%2)" }.arg(engineName(static_cast<int>(engine))).arg(relDiff)));
    }

    // Clap at 100 % Color spreads energy across taps later than 0 % finger snap
    StereoPercussionsDevice snap { "snap" };
    setNoRandomness(snap);
    snap.setEngine(Engine::Clap);
    setUnits(snap, Xml::xmlKeyWidth(), 0.0);
    setUnits(snap, Xml::xmlKeyDecay(), 80.0);
    setUnits(snap, Xml::xmlKeyColor(), 0.0);
    const auto snapOut { render(snap, 0.15) };

    StereoPercussionsDevice clap { "clap" };
    setNoRandomness(clap);
    clap.setEngine(Engine::Clap);
    setUnits(clap, Xml::xmlKeyWidth(), 0.0);
    setUnits(clap, Xml::xmlKeyDecay(), 80.0);
    setUnits(clap, Xml::xmlKeyColor(), 100.0);
    const auto clapOut { render(clap, 0.15) };

    const auto midStart { static_cast<size_t>(0.015 * SampleRate) };
    const auto midEnd { static_cast<size_t>(0.05 * SampleRate) };
    QVERIFY(energy(clapOut.left, midStart, midEnd) > energy(snapOut.left, midStart, midEnd) * 1.5);

    // Membrane at higher Color starts higher in pitch and sweeps down
    StereoPercussionsDevice drum { "drum" };
    setNoRandomness(drum);
    drum.setEngine(Engine::Membrane);
    setUnits(drum, Xml::xmlKeyWidth(), 0.0);
    setUnits(drum, Xml::xmlKeyTune(), 200.0);
    setUnits(drum, Xml::xmlKeyColor(), 100.0);
    setUnits(drum, Xml::xmlKeyDecay(), 250.0);
    const auto drumOut { render(drum, 0.12) };
    QVERIFY(pitchHz(drumOut.left, 0.0, 0.02) > pitchHz(drumOut.left, 0.06, 0.12) * 1.08);
}

void StereoPercussionsTest::test_dialogModel_engineNamesAndColorToolTip_shouldMatchSpecs()
{
    const auto device { std::make_shared<StereoPercussionsDevice>("test") };
    StereoPercussionsDialogModel model { device };

    const auto names { model.engineNames() };
    QCOMPARE(names.size(), static_cast<qsizetype>(Engine::Count));
    for (int i { 0 }; i < static_cast<int>(Engine::Count); i++) {
        QCOMPARE(names.at(i), QString::fromUtf8(StereoPercussionHit::engineSpec(static_cast<Engine>(i)).name));
    }

    QSignalSpy knobsSpy { &model, &StereoPercussionsDialogModel::knobsChanged };
    QSignalSpy tipSpy { &model, &StereoPercussionsDialogModel::colorToolTipChanged };

    model.setEngine(static_cast<int>(Engine::Clap));
    QCOMPARE(knobsSpy.count(), 1);
    QCOMPARE(tipSpy.count(), 1);
    QCOMPARE(model.colorToolTip(), QString::fromUtf8(StereoPercussionHit::engineSpec(Engine::Clap).colorToolTip));

    model.setEngine(static_cast<int>(Engine::Fm));
    QCOMPARE(knobsSpy.count(), 2);
    QCOMPARE(tipSpy.count(), 2);
    QCOMPARE(model.colorToolTip(), QString::fromUtf8(StereoPercussionHit::engineSpec(Engine::Fm).colorToolTip));
}

void StereoPercussionsTest::test_playhead_shouldTrackActiveStepAndResetOnStop()
{
    StereoPercussionsDevice device { "test" };
    QCOMPARE(device.currentStep(), -1);

    // Manual mode never activates the pattern playhead
    setNoRandomness(device);
    device.processMidiNoteOn(60, 127);
    QCOMPARE(device.currentStep(), -1);
    render(device, 0.1, {});
    QCOMPARE(device.currentStep(), -1);
    device.processMidiNoteOff(60);

    // Pattern mode advances through steps in time with BPM and wraps cleanly
    setPatternTicks(device, 4, 4, StereoPercussionsDevice::Rate::Quarter);
    const auto renderAt120Bpm = [&device](double seconds) {
        const auto blocks = static_cast<uint32_t>(std::ceil(seconds * SampleRate / BlockFrames));
        std::vector<double> block(BlockFrames * 2);
        for (uint32_t b { 0 }; b < blocks; b++) {
            std::ranges::fill(block, 0.0);
            AudioContext context { .buffer = block, .frameCount = BlockFrames, .sampleRate = static_cast<uint32_t>(SampleRate), .bpm = 120.0 };
            device.processAudio(context);
        }
    };

    device.processMidiNoteOn(60, 127);
    QCOMPARE(device.currentStep(), 0);
    renderAt120Bpm(0.05);
    QCOMPARE(device.currentStep(), 0);
    renderAt120Bpm(0.5);
    QCOMPARE(device.currentStep(), 1);
    renderAt120Bpm(0.5);
    QCOMPARE(device.currentStep(), 2);
    renderAt120Bpm(0.5);
    QCOMPARE(device.currentStep(), 3);
    renderAt120Bpm(0.5);
    QCOMPARE(device.currentStep(), 0);

    // Shrinking steps mid-pattern keeps currentStep within the new step count
    renderAt120Bpm(1.5);
    QCOMPARE(device.currentStep(), 3);
    device.setDiscrete(Xml::xmlKeySteps(), 2);
    QVERIFY(device.currentStep() >= 0 && device.currentStep() < 2);

    device.processMidiNoteOff(60);
    QCOMPARE(device.currentStep(), -1);

    // ManualPattern tracks steps identically and clears on AllNotesOff / resetDeviceAudio / mode switch
    device.setMode(StereoPercussionsDevice::Mode::ManualPattern);
    device.setDiscrete(Xml::xmlKeySteps(), 4);
    device.processMidiNoteOn(60, 127);
    QCOMPARE(device.currentStep(), 0);
    renderAt120Bpm(0.5);
    QCOMPARE(device.currentStep(), 1);
    device.processMidiAllNotesOff();
    QCOMPARE(device.currentStep(), -1);

    device.processMidiNoteOn(60, 127);
    QCOMPARE(device.currentStep(), 0);
    device.resetDeviceAudio();
    QCOMPARE(device.currentStep(), -1);

    device.processMidiNoteOn(60, 127);
    QCOMPARE(device.currentStep(), 0);
    device.setMode(StereoPercussionsDevice::Mode::Manual);
    QCOMPARE(device.currentStep(), -1);

    // Note-off arriving before the first audio block stops after step 0
    device.setMode(StereoPercussionsDevice::Mode::Pattern);
    device.processMidiNoteOn(60, 127);
    QCOMPARE(device.currentStep(), 0);
    device.processMidiNoteOff(60);
    renderAt120Bpm(0.01);
    QCOMPARE(device.currentStep(), -1);

    // DialogModel pollPlayhead() emits only when the active step changes
    const auto sharedDevice { std::make_shared<StereoPercussionsDevice>("modelTest") };
    sharedDevice->setMode(StereoPercussionsDevice::Mode::Pattern);
    sharedDevice->setDiscrete(Xml::xmlKeySteps(), 4);
    sharedDevice->setRate(StereoPercussionsDevice::Rate::Quarter);
    StereoPercussionsDialogModel model { sharedDevice };
    QSignalSpy playheadSpy { &model, &StereoPercussionsDialogModel::playheadStepChanged };

    model.pollPlayhead();
    QCOMPARE(playheadSpy.count(), 0);
    QCOMPARE(model.playheadStep(), -1);

    sharedDevice->processMidiNoteOn(60, 127);
    model.pollPlayhead();
    QCOMPARE(playheadSpy.count(), 1);
    QCOMPARE(model.playheadStep(), 0);

    model.pollPlayhead();
    QCOMPARE(playheadSpy.count(), 1);

    const uint32_t advanceBlocks { static_cast<uint32_t>(std::ceil(0.55 * SampleRate / BlockFrames)) };
    std::vector<double> block(BlockFrames * 2);
    for (uint32_t b { 0 }; b < advanceBlocks; b++) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = BlockFrames, .sampleRate = static_cast<uint32_t>(SampleRate), .bpm = 120.0 };
        sharedDevice->processAudio(context);
    }
    model.pollPlayhead();
    QCOMPARE(playheadSpy.count(), 2);
    QCOMPARE(model.playheadStep(), 1);

    sharedDevice->processMidiNoteOff(60);
    model.pollPlayhead();
    QCOMPARE(playheadSpy.count(), 3);
    QCOMPARE(model.playheadStep(), -1);
}

void StereoPercussionsTest::test_manualPattern_shouldPlayEditedStepsAndRespectControls()
{
    // DefaultStepMask matches the default 16-step / 7-pulse Euclidean pattern
    for (int step { 0 }; step < 16; step++) {
        const bool maskBit { (StereoPercussionsDevice::DefaultStepMask & (uint32_t { 1 } << step)) != 0 };
        QCOMPARE(maskBit, StereoPercussionsDevice::isPulse(step, 16, 7, 0));
    }

    StereoPercussionsDevice device { "test" };
    setNoRandomness(device);
    setUnits(device, Xml::xmlKeyDecay(), 5.0);
    setUnits(device, Xml::xmlKeyAccent(), 0.0);

    // stepMaskLow/High are Discrete and must stay out of automatableParameters()
    const auto automatable { device.automatableParameters() };
    QVERIFY(std::ranges::find(automatable, Xml::xmlKeyStepMaskLow().toStdString(), &AutomatableParameter::key) == automatable.end());
    QVERIFY(std::ranges::find(automatable, Xml::xmlKeyStepMaskHigh().toStdString(), &AutomatableParameter::key) == automatable.end());

    // Editing a step in Euclidean mode snapshots the pattern and switches to ManualPattern
    device.setMode(StereoPercussionsDevice::Mode::Pattern);
    device.setDiscrete(Xml::xmlKeySteps(), 8);
    device.setDiscrete(Xml::xmlKeyPulses(), 3);
    device.setDiscrete(Xml::xmlKeyRotate(), 1);
    std::vector<bool> expected(8);
    for (int i { 0 }; i < 8; i++) {
        expected.at(static_cast<size_t>(i)) = StereoPercussionsDevice::isPulse(i, 8, 3, 1);
    }
    const bool toggledStep2 { !expected.at(2) };
    expected.at(2) = toggledStep2;
    device.setStepEnabled(2, toggledStep2);
    QCOMPARE(device.mode(), StereoPercussionsDevice::Mode::ManualPattern);
    for (int i { 0 }; i < 8; i++) {
        QCOMPARE(device.isStepActive(i), expected.at(static_cast<size_t>(i)));
    }

    // Custom pattern spanning both stepMaskLow and stepMaskHigh plays exact steps
    device.clearManualSteps();
    device.setDiscrete(Xml::xmlKeySteps(), 24);
    device.setRate(StereoPercussionsDevice::Rate::Sixteenth);
    device.setStepEnabled(0, true);
    device.setStepEnabled(5, true);
    device.setStepEnabled(19, true);
    const auto out { renderPattern(device, 3.0, 2.95) };
    verifyOnsets(onsets(out.left), { 0.0, 5 * 0.125, 19 * 0.125 });

    // clearManualSteps() leaves no active steps and renders silence
    device.clearManualSteps();
    for (int i { 0 }; i < 24; i++) {
        QVERIFY(!device.isStepActive(i));
    }
    const auto silentOut { renderPattern(device, 0.6, 0.55) };
    QVERIFY(peak(silentOut.left) < 1.0e-9);

    // Accent and Ratchet still apply in ManualPattern mode
    device.setDiscrete(Xml::xmlKeySteps(), 4);
    device.setRate(StereoPercussionsDevice::Rate::Sixteenth);
    device.setStepEnabled(0, true);
    device.setStepEnabled(1, true);
    setUnits(device, Xml::xmlKeyAccent(), 100.0);
    const auto accentedOut { renderPattern(device, 0.4, 0.35) };
    const auto stepFrames { static_cast<size_t>(0.125 * SampleRate) };
    const double beatZero { peak(accentedOut.left, 0, stepFrames) };
    const double beatOne { peak(accentedOut.left, stepFrames, 2 * stepFrames) };
    QVERIFY2(std::abs(decibels(beatOne / beatZero) + StereoPercussionsDevice::MaxAccentDb) < 0.5,
             qPrintable(QString { "Manual off-beat at %1 dB" }.arg(decibels(beatOne / beatZero))));

    device.clearManualSteps();
    device.setStepEnabled(0, true);
    device.setRate(StereoPercussionsDevice::Rate::Quarter);
    setUnits(device, Xml::xmlKeyAccent(), 0.0);
    setUnits(device, Xml::xmlKeyRatchet(), 100.0);
    const auto ratchetedOut { renderPattern(device, 0.4, 0.4) };
    verifyOnsets(onsets(ratchetedOut.left), { 0.0, 0.25 });

    // DialogModel exposes 3 modes, updated pattern list, and editing actions
    const auto sharedDevice { std::make_shared<StereoPercussionsDevice>("dialogManual") };
    StereoPercussionsDialogModel model { sharedDevice };
    QCOMPARE(model.modeNames().size(), 3);
    model.setMode(static_cast<int>(StereoPercussionsDevice::Mode::Pattern));
    model.setSteps(6);
    model.setStepEnabled(4, !sharedDevice->isStepActive(4));
    QCOMPARE(model.mode(), static_cast<int>(StereoPercussionsDevice::Mode::ManualPattern));
    QCOMPARE(model.pattern().size(), 6);
    model.clearManualSteps();
    for (const auto & stepVal : model.pattern()) {
        QVERIFY(!stepVal.toBool());
    }
}

void StereoPercussionsTest::test_shaker_shouldSwellSmoothlyWithoutSpikes()
{
    const auto rmsRange = [](const std::vector<double> & x, size_t from, size_t to) {
        const size_t clampedTo { std::min(to, x.size()) };
        if (clampedTo <= from) {
            return 0.0;
        }
        return std::sqrt(energy(x, from, clampedTo) / static_cast<double>(clampedTo - from));
    };

    // Even at Attack = 0 ms, Shaker must swell smoothly over the first ~15 ms rather than cracking at t=0
    StereoPercussionsDevice device { "shaker" };
    setNoRandomness(device);
    device.setEngine(Engine::Shaker);
    setUnits(device, Xml::xmlKeyTune(), 6000.0);
    setUnits(device, Xml::xmlKeyColor(), 60.0);
    setUnits(device, Xml::xmlKeyAttack(), 0.0);
    setUnits(device, Xml::xmlKeyDecay(), 70.0);
    setUnits(device, Xml::xmlKeyWidth(), 100.0);

    const auto out { render(device, 0.15) };
    const double onsetRms { rmsRange(out.left, 0, static_cast<size_t>(0.002 * SampleRate)) };
    const double swellRms { rmsRange(out.left, static_cast<size_t>(0.010 * SampleRate), static_cast<size_t>(0.025 * SampleRate)) };
    const double swellDb { decibels(swellRms / std::max(onsetRms, 1.0e-12)) };
    QVERIFY2(swellDb > 15.0, qPrintable(QString { "Shaker onset swell only +%1 dB" }.arg(swellDb)));

    // Across all Color values, peak-to-RMS crest factor must remain controlled (no isolated Dirac spikes)
    for (const double color : { 0.0, 50.0, 100.0 }) {
        StereoPercussionsDevice colorDevice { "shakerColor" };
        setNoRandomness(colorDevice);
        colorDevice.setEngine(Engine::Shaker);
        setUnits(colorDevice, Xml::xmlKeyTune(), 2000.0);
        setUnits(colorDevice, Xml::xmlKeyColor(), color);
        setUnits(colorDevice, Xml::xmlKeyDecay(), 80.0);
        setUnits(colorDevice, Xml::xmlKeyWidth(), 0.0);

        const auto colorOut { render(colorDevice, 0.15) };
        const size_t bodyStart { static_cast<size_t>(0.010 * SampleRate) };
        const size_t bodyEnd { static_cast<size_t>(0.040 * SampleRate) };
        const double bodyPeak { peak(colorOut.left, bodyStart, bodyEnd) };
        const double bodyRms { rmsRange(colorOut.left, bodyStart, bodyEnd) };
        const double crestDb { decibels(bodyPeak / std::max(bodyRms, 1.0e-12)) };
        QVERIFY2(crestDb < 18.0, qPrintable(QString { "Shaker crest factor too spiky at Color %1%: %2 dB" }.arg(color).arg(crestDb)));
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(stereo_percussions_test, noteahead::StereoPercussionsTest)
