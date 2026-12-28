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

#include "synth_d_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/synth_d_voice.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../synth_d_device.hpp"
#include "../../synth_d_dialog_model.hpp"
#include "../../synth_d_keys.hpp"
#include "../../synth_d_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <complex>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Voice = SynthDVoice;

constexpr double SampleRate = 48000.0;

struct Stereo
{
    std::vector<double> left;
    std::vector<double> right;

    std::vector<double> mono() const
    {
        std::vector<double> out(left.size());
        for (size_t i = 0; i < left.size(); i++) {
            out.at(i) = 0.5 * (left.at(i) + right.at(i));
        }
        return out;
    }
};

void render(SynthDDevice & device, double seconds, Stereo & out, uint8_t oversampleFactor = 2)
{
    const auto blocks = static_cast<int>(seconds * SampleRate / 512.0);
    std::vector<double> block(512 * 2);
    for (int b = 0; b < blocks; b++) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate), .oversampleFactor = oversampleFactor };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            out.left.push_back(block.at(i * 2));
            out.right.push_back(block.at(i * 2 + 1));
        }
    }
}

//! A device with the analogue wander and tolerances off, so that it plays exactly in tune
std::unique_ptr<SynthDDevice> exactDevice()
{
    auto device = std::make_unique<SynthDDevice>("Synth D");
    device->setKnob(Xml::xmlKeyOscillatorDrift(), 0.0f);
    device->setKnob(Xml::xmlKeyOscillatorInstability(), 0.0f);
    device->setKnob(Xml::xmlKeyVoiceTolerance(), 0.0f);
    return device;
}

double rms(const std::vector<double> & x, double from, double to)
{
    double sum = 0.0;
    const auto a = static_cast<size_t>(from * SampleRate);
    const auto b = std::min(x.size(), static_cast<size_t>(to * SampleRate));
    for (size_t i = a; i < b; i++) {
        sum += x.at(i) * x.at(i);
    }
    return b > a ? std::sqrt(sum / static_cast<double>(b - a)) : 0.0;
}

//! The loudest 50 ms of the first @p seconds: a percussive patch is judged by its hit, not its tail
double loudestDb(const std::vector<double> & x, double seconds)
{
    double loudest = 0.0;
    for (double t = 0.0; t + 0.05 <= seconds; t += 0.025) {
        loudest = std::max(loudest, rms(x, t, t + 0.05));
    }
    return 20.0 * std::log10(std::max(loudest, 1.0e-12));
}

double db(double value)
{
    return 20.0 * std::log10(std::max(value, 1.0e-12));
}

//! The strongest frequency within 3 % of @p nominalHz over the given stretch
double peakHz(const std::vector<double> & x, double nominalHz, double from, double to)
{
    const auto a = static_cast<size_t>(from * SampleRate);
    const auto b = std::min(x.size(), static_cast<size_t>(to * SampleRate));
    const auto n = b - a;
    double bestHz = nominalHz;
    double best = 0.0;
    for (double hz = nominalHz * 0.97; hz <= nominalHz * 1.03; hz += nominalHz * 2.0e-4) {
        std::complex<double> sum {};
        const double w = 2.0 * M_PI * hz / SampleRate;
        for (size_t i = 0; i < n; i += 2) {
            const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(n));
            sum += x.at(a + i) * window * std::polar(1.0, -w * static_cast<double>(i));
        }
        if (std::abs(sum) > best) {
            best = std::abs(sum);
            bestHz = hz;
        }
    }
    return bestHz;
}

double cents(double hz, double reference)
{
    return 1200.0 * std::log2(hz / reference);
}

double magnitudeAtHz(const std::vector<double> & x, double hz, double from, double to)
{
    const auto a = static_cast<size_t>(from * SampleRate);
    const auto b = std::min(x.size(), static_cast<size_t>(to * SampleRate));
    const auto n = b - a;
    std::complex<double> sum {};
    const double w = 2.0 * M_PI * hz / SampleRate;
    for (size_t i = 0; i < n; i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(n));
        sum += x.at(a + i) * window * std::polar(1.0, -w * static_cast<double>(i));
    }
    return std::abs(sum) / static_cast<double>(n);
}

//! A 2 Hz square LFO opening and closing the filter, with an LFO delay of 1.2 s
std::unique_ptr<SynthDDevice> delayedLfoDevice()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 0.3f);
    device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
    device->setChoice(Xml::xmlKeyModSource2(), static_cast<int>(Voice::ModSource2::Lfo));
    device->setChoice(Xml::xmlKeyLfoWaveform(), static_cast<int>(Voice::LfoWaveform::Square));
    device->setChoice(Xml::xmlKeyFilterModulation(), 1);
    device->setKnob(Xml::xmlKeyModMix(), 1.0f);
    device->setKnob(Xml::xmlKeyModDepth(), 1.0f);
    device->setKnob(Xml::xmlKeyLfoRate(), static_cast<float>(std::log(2.0 / 0.05) / std::log(4000.0)));
    device->setKnob(Xml::xmlKeyLfoDelay(), static_cast<float>(1.2 / Voice::MaxLfoDelaySeconds));
    return device;
}

//! How far the level moves between the open and the closed half of the LFO cycle starting at @p from
double lfoSwingDb(const std::vector<double> & x, double from)
{
    return std::abs(db(rms(x, from + 0.05, from + 0.2)) - db(rms(x, from + 0.3, from + 0.45)));
}

//! A patch whose loudness contour decays to silence in a tenth of a second and stays there
void percussive(SynthDDevice & device)
{
    device.setKnob(Xml::xmlKeyEnv2Decay(), 0.15f);
    device.setKnob(Xml::xmlKeyEnv2Sustain(), 0.0f);
}

} // namespace

void SynthDTest::test_initPreset_heldNote_shouldPlayAtConcertPitch()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 0.9f);
    device->processMidiNoteOn(69, 100);
    Stereo out;
    render(*device, 0.6, out);
    const double hz = peakHz(out.mono(), 440.0, 0.1, 0.6);
    QVERIFY2(std::abs(cents(hz, 440.0)) < 3.0, qPrintable(QString::number(hz)));
}

void SynthDTest::test_range_feet16_shouldPlayAnOctaveDown()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 0.9f);
    device->setChoice(Xml::xmlKeyVco1Range(), static_cast<int>(Voice::Range::Feet16));
    device->processMidiNoteOn(69, 100);
    Stereo out;
    render(*device, 0.6, out);
    const double hz = peakHz(out.mono(), 220.0, 0.1, 0.6);
    QVERIFY2(std::abs(cents(hz, 220.0)) < 3.0, qPrintable(QString::number(hz)));
}

void SynthDTest::test_osc3_keyboardControlOff_shouldIgnoreTheKey()
{
    for (const uint8_t note : { 48, 72 }) {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyCutoff(), 0.9f);
        device->setChoice(Xml::xmlKeyVco1On(), 0);
        device->setChoice(Xml::xmlKeyVco3On(), 1);
        device->setChoice(Xml::xmlKeyVco3KeyboardControl(), 0);
        device->processMidiNoteOn(note, 100);
        Stereo out;
        render(*device, 0.6, out);
        const double expected = Voice::oscillatorHz(Voice::Range::Feet8, Voice::Osc3FixedNote);
        const double hz = peakHz(out.mono(), expected, 0.1, 0.6);
        QVERIFY2(std::abs(cents(hz, expected)) < 3.0, qPrintable(QString::number(hz)));
    }
}

void SynthDTest::test_timeKnobs_panelMarks_shouldMatchThePanel()
{
    QCOMPARE(Voice::attackSeconds(0.0), 0.001);
    QVERIFY(std::abs(Voice::attackSeconds(0.2) - 0.2) < 1.0e-9);
    QVERIFY(std::abs(Voice::attackSeconds(0.6) - 1.0) < 1.0e-9);
    QVERIFY(std::abs(Voice::attackSeconds(1.0) - 10.0) < 1.0e-9);
    QVERIFY(std::abs(Voice::decaySeconds(0.0) - 0.004) < 1.0e-9);
    QVERIFY(std::abs(Voice::decaySeconds(1.0) - 35.0) < 1.0e-9);
}

void SynthDTest::test_notePriority_low_shouldKeepTheLowestKey()
{
    SynthDDevice device { "Synth D" };
    device.processMidiNoteOn(60, 100);
    device.processMidiNoteOn(64, 100);
    QCOMPARE(device.soundingNote(), std::optional<uint8_t> { 60 });
    device.processMidiNoteOn(55, 100);
    QCOMPARE(device.soundingNote(), std::optional<uint8_t> { 55 });
    device.processMidiNoteOff(55);
    device.processMidiNoteOff(60);
    QCOMPARE(device.soundingNote(), std::optional<uint8_t> { 64 });
    device.processMidiNoteOff(64);
    QVERIFY(!device.soundingNote());
}

void SynthDTest::test_notePriority_last_shouldFollowTheNewestKey()
{
    SynthDDevice device { "Synth D" };
    device.setChoice(Xml::xmlKeyNotePriority(), static_cast<int>(SynthDDevice::NotePriority::Last));
    device.processMidiNoteOn(60, 100);
    device.processMidiNoteOn(64, 100);
    QCOMPARE(device.soundingNote(), std::optional<uint8_t> { 64 });
    device.processMidiNoteOff(64);
    QCOMPARE(device.soundingNote(), std::optional<uint8_t> { 60 });
}

void SynthDTest::test_multiTrigger_off_shouldNotRestartTheContours()
{
    auto device = exactDevice();
    percussive(*device);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.5, out);
    // Legato: the second key moves the pitch, but the contours have run their course
    device->processMidiNoteOn(43, 100);
    render(*device, 0.3, out);
    QVERIFY2(db(rms(out.mono(), 0.55, 0.65)) < db(rms(out.mono(), 0.0, 0.05)) - 40.0, "a held key restarted the contours");
}

void SynthDTest::test_multiTrigger_on_shouldRestartTheContours()
{
    auto device = exactDevice();
    percussive(*device);
    device->setChoice(Xml::xmlKeyRetrigger(), 1);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.5, out);
    device->processMidiNoteOn(43, 100);
    render(*device, 0.3, out);
    QVERIFY2(db(rms(out.mono(), 0.5, 0.55)) > db(rms(out.mono(), 0.0, 0.05)) - 6.0, "the new key did not restart the contours");
}

void SynthDTest::test_decaySwitch_off_shouldStopAtOnce()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyEnv2Decay(), 0.6f);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.3, out);
    device->processMidiNoteOff(48);
    render(*device, 0.3, out);
    QVERIFY(db(rms(out.mono(), 0.35, 0.4)) < db(rms(out.mono(), 0.2, 0.25)) - 60.0);
    QVERIFY(!device->hasActiveAudio());
}

void SynthDTest::test_decaySwitch_on_shouldRingForTheDecayTime()
{
    auto device = exactDevice();
    // A one-second decay at 6
    device->setKnob(Xml::xmlKeyEnv2Decay(), 0.6f);
    device->setChoice(Xml::xmlKeyEnv2DecaySwitch(), 1);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.3, out);
    device->processMidiNoteOff(48);
    render(*device, 1.5, out);
    const double held = db(rms(out.mono(), 0.2, 0.25));
    const double half = db(rms(out.mono(), 0.75, 0.8));
    const double after = db(rms(out.mono(), 1.5, 1.55));
    QVERIFY2(half < held - 10.0 && half > held - 30.0, qPrintable(QString::number(half - held)));
    QVERIFY2(after < held - 40.0, qPrintable(QString::number(after - held)));
}

void SynthDTest::test_emphasis_full_shouldSingWithEverySourceOff()
{
    auto device = exactDevice();
    device->setChoice(Xml::xmlKeyVco1On(), 0);
    device->setKnob(Xml::xmlKeyResonance(), 1.0f);
    device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
    device->processMidiNoteOn(60, 100);
    Stereo out;
    render(*device, 1.5, out);
    QVERIFY2(db(rms(out.mono(), 1.0, 1.5)) > -40.0, qPrintable(QString::number(db(rms(out.mono(), 1.0, 1.5)))));
}

void SynthDTest::test_mixer_threeLoudOscillators_shouldLightTheOverloadLed()
{
    auto device = exactDevice();
    device->setChoice(Xml::xmlKeyVco2On(), 1);
    device->setChoice(Xml::xmlKeyVco3On(), 1);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.2, out);
    QVERIFY(device->lfoLed(SynthDDevice::OverloadLed) > 0.5f);
}

void SynthDTest::test_mixer_oneOscillator_shouldLeaveTheOverloadLedDark()
{
    auto device = exactDevice();
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.2, out);
    QVERIFY(device->lfoLed(SynthDDevice::OverloadLed) < -0.5f);
}

void SynthDTest::test_lfo_idle_shouldKeepTheLedRunning()
{
    auto device = exactDevice();
    std::vector<double> block(512 * 2);
    float lowest = 1.0f;
    float highest = -1.0f;
    for (int i = 0; i < static_cast<int>(SampleRate / 512.0); i++) {
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device->advanceIdle(context);
        lowest = std::min(lowest, device->lfoLed(SynthDDevice::LfoLed));
        highest = std::max(highest, device->lfoLed(SynthDDevice::LfoLed));
    }
    QVERIFY(lowest < -0.8f);
    QVERIFY(highest > 0.8f);
}

void SynthDTest::test_lfo_filterModulation_shouldSweepTheCutoff()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 0.3f);
    device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
    device->setChoice(Xml::xmlKeyModSource2(), static_cast<int>(Voice::ModSource2::Lfo));
    device->setChoice(Xml::xmlKeyLfoWaveform(), static_cast<int>(Voice::LfoWaveform::Square));
    device->setChoice(Xml::xmlKeyFilterModulation(), 1);
    device->setKnob(Xml::xmlKeyModMix(), 1.0f);
    device->setKnob(Xml::xmlKeyModDepth(), 1.0f);
    device->setKnob(Xml::xmlKeyLfoRate(), static_cast<float>(std::log(1.0 / 0.05) / std::log(4000.0))); // 1 Hz
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 1.0, out);
    const double open = db(rms(out.mono(), 0.1, 0.4));
    const double closed = db(rms(out.mono(), 0.6, 0.9));
    QVERIFY2(open - closed > 6.0, qPrintable(QString("%1 %2").arg(open).arg(closed)));
}

void SynthDTest::test_feedback_full_shouldStayBounded()
{
    auto device = exactDevice();
    device->setChoice(Xml::xmlKeyVco2On(), 1);
    device->setChoice(Xml::xmlKeyVco3On(), 1);
    device->setChoice(Xml::xmlKeyFeedbackOn(), 1);
    device->setKnob(Xml::xmlKeyFeedback(), 1.0f);
    device->setKnob(Xml::xmlKeyResonance(), 1.0f);
    device->processMidiNoteOn(36, 127);
    Stereo out;
    render(*device, 1.0, out);
    for (auto && v : out.left) {
        QVERIFY(std::isfinite(v));
        QVERIFY(std::abs(v) < 2.0);
    }
}

void SynthDTest::test_panSpread_zero_shouldBeMono()
{
    auto device = exactDevice();
    device->setChoice(Xml::xmlKeyVco2On(), 1);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.3, out);
    // The output panner at centre is cos and sin of the same angle, which differ in the last bit
    for (size_t i = 0; i < out.left.size(); i++) {
        QVERIFY(std::abs(out.left.at(i) - out.right.at(i)) < 1.0e-12);
    }
}

void SynthDTest::test_panSpread_full_shouldPutOsc1Left()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyPanSpread(), 1.0f);
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 0.3, out);
    QVERIFY(db(rms(out.right, 0.1, 0.3)) < db(rms(out.left, 0.1, 0.3)) - 60.0);
}

void SynthDTest::test_panSpread_alternating_zero_shouldBeMono()
{
    auto device { exactDevice() };
    device->setChoice(Xml::xmlKeyPanSpreadMode(), static_cast<int>(Voice::PanSpreadMode::Alternating));
    device->setKnob(Xml::xmlKeyPanSpread(), 0.0f);
    device->processMidiNoteOn(48, 100);
    Stereo out {};
    render(*device, 0.3, out);
    for (size_t i = 0; i < out.left.size(); i++) {
        QVERIFY(std::abs(out.left.at(i) - out.right.at(i)) < 1.0e-12);
    }
}

void SynthDTest::test_panSpread_alternating_shouldAlternateLeftAndRight()
{
    auto device { exactDevice() };
    device->setChoice(Xml::xmlKeyPanSpreadMode(), static_cast<int>(Voice::PanSpreadMode::Alternating));
    device->setKnob(Xml::xmlKeyPanSpread(), 1.0f);

    const auto playNote = [&]() {
        device->processMidiNoteOn(48, 100);
        Stereo out {};
        render(*device, 0.3, out);
        device->processMidiNoteOff(48);
        Stereo tail {};
        render(*device, 0.05, tail);
        return out;
    };

    const Stereo note1 { playNote() };
    const double note1LeftDb { db(rms(note1.left, 0.05, 0.25)) };
    const double note1RightDb { db(rms(note1.right, 0.05, 0.25)) };
    QVERIFY(note1RightDb < note1LeftDb - 60.0);

    const Stereo note2 { playNote() };
    const double note2LeftDb { db(rms(note2.left, 0.05, 0.25)) };
    const double note2RightDb { db(rms(note2.right, 0.05, 0.25)) };
    QVERIFY(note2LeftDb < note2RightDb - 60.0);
    QVERIFY(std::abs(note2RightDb - note1LeftDb) < 0.2);

    const Stereo note3 { playNote() };
    QVERIFY(db(rms(note3.right, 0.05, 0.25)) < db(rms(note3.left, 0.05, 0.25)) - 60.0);
}

void SynthDTest::test_panSpread_alternating_legato_shouldHoldSideAndRetriggerShouldFlip()
{
    // With Multi-Trigger off, a legato note keeps playing on the first note's side
    {
        auto device { exactDevice() };
        device->setChoice(Xml::xmlKeyPanSpreadMode(), static_cast<int>(Voice::PanSpreadMode::Alternating));
        device->setKnob(Xml::xmlKeyPanSpread(), 1.0f);
        device->setChoice(Xml::xmlKeyRetrigger(), 0);
        device->processMidiNoteOn(48, 100);
        Stereo out1 {};
        render(*device, 0.2, out1);
        QVERIFY(db(rms(out1.right, 0.05, 0.18)) < db(rms(out1.left, 0.05, 0.18)) - 60.0);

        device->processMidiNoteOn(43, 100);
        QCOMPARE(device->soundingNote(), std::optional<uint8_t> { 43 });
        Stereo out2 {};
        render(*device, 0.2, out2);
        QVERIFY(db(rms(out2.right, 0.05, 0.18)) < db(rms(out2.left, 0.05, 0.18)) - 60.0);
    }

    // With Multi-Trigger on, a retriggered held transition flips to the opposite side
    {
        auto device { exactDevice() };
        device->setChoice(Xml::xmlKeyPanSpreadMode(), static_cast<int>(Voice::PanSpreadMode::Alternating));
        device->setKnob(Xml::xmlKeyPanSpread(), 1.0f);
        device->setChoice(Xml::xmlKeyRetrigger(), 1);
        device->processMidiNoteOn(48, 100);
        Stereo out1 {};
        render(*device, 0.2, out1);
        QVERIFY(db(rms(out1.right, 0.05, 0.18)) < db(rms(out1.left, 0.05, 0.18)) - 60.0);

        device->processMidiNoteOn(43, 100);
        QCOMPARE(device->soundingNote(), std::optional<uint8_t> { 43 });
        Stereo out2 {};
        render(*device, 0.25, out2);
        QVERIFY(db(rms(out2.left, 0.05, 0.22)) < db(rms(out2.right, 0.05, 0.22)) - 60.0);
    }
}

void SynthDTest::test_presets_all_shouldPlayAtSimilarLevels()
{
    const auto & presets = SynthDPresets::presets();
    double initDb = 0.0;
    QString levels;
    bool ok = true;
    for (size_t i = 0; i < presets.size(); i++) {
        SynthDDevice device { "Synth D" };
        device.loadPreset(static_cast<int>(i));
        device.processMidiNoteOn(48, 100);
        Stereo out;
        render(device, 0.8, out);
        device.processMidiNoteOff(48);
        render(device, 0.4, out);
        const double level = loudestDb(out.mono(), 0.8);
        if (i == 0) {
            initDb = level;
        }
        levels += QString { "%1 %2 dB\n" }.arg(QString::fromStdString(presets.at(i).name)).arg(level - initDb, 0, 'f', 1);
        ok &= std::abs(level - initDb) < 4.0;
    }
    QVERIFY2(ok, qPrintable(levels));
}

void SynthDTest::test_presets_all_shouldStayFinite()
{
    const auto & presets = SynthDPresets::presets();
    for (size_t i = 0; i < presets.size(); i++) {
        SynthDDevice device { "Synth D" };
        device.loadPreset(static_cast<int>(i));
        Stereo out;
        for (const uint8_t note : { 36, 60, 84 }) {
            device.processMidiNoteOn(note, 127);
            render(device, 0.3, out);
            device.processMidiNoteOff(note);
            render(device, 0.1, out);
        }
        for (auto && v : out.left) {
            QVERIFY(std::isfinite(v));
            QVERIFY2(std::abs(v) < 2.0, presets.at(i).name.c_str());
        }
    }
}

void SynthDTest::test_filter_selfOscillation_shouldMatchCutoffAt48kHz()
{
    const float cutoffKnob = static_cast<float>(std::log(1000.0 / Voice::LowestCutoffHz) / std::log(Voice::HighestCutoffHz / Voice::LowestCutoffHz));
    for (const uint8_t factor : { uint8_t { 1 }, uint8_t { 2 }, uint8_t { 4 } }) {
        auto device = exactDevice();
        device->setChoice(Xml::xmlKeyVco1On(), 0);
        device->setChoice(Xml::xmlKeyKeyboardControl1(), 0);
        device->setChoice(Xml::xmlKeyKeyboardControl2(), 0);
        device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
        device->setKnob(Xml::xmlKeyResonance(), 1.0f);
        device->setKnob(Xml::xmlKeyCutoff(), cutoffKnob);
        device->processMidiNoteOn(60, 100);
        Stereo out;
        render(*device, 1.5, out, factor);
        const auto mono = out.mono();
        QVERIFY2(db(rms(mono, 0.8, 1.5)) > -40.0, qPrintable(QString { "%1x level %2" }.arg(factor).arg(db(rms(mono, 0.8, 1.5)))));
        const double hz = peakHz(mono, 1000.0, 0.8, 1.5);
        QVERIFY2(std::abs(cents(hz, 1000.0)) < 25.0, qPrintable(QString { "%1x self-osc %2 Hz" }.arg(factor).arg(hz)));
    }
}

void SynthDTest::test_oversampleFactor_1x2x4x_shouldMatchPitchAndLevel()
{
    double sawBaselineDb = 0.0;
    for (const uint8_t factor : { uint8_t { 1 }, uint8_t { 2 }, uint8_t { 4 } }) {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyCutoff(), 0.9f);
        device->processMidiNoteOn(69, 100);
        Stereo out;
        render(*device, 0.6, out, factor);
        const auto mono = out.mono();
        const double hz = peakHz(mono, 440.0, 0.1, 0.6);
        QVERIFY2(std::abs(cents(hz, 440.0)) < 3.0, qPrintable(QString { "%1x saw %2 Hz" }.arg(factor).arg(hz)));
        const double levelDb = db(rms(mono, 0.1, 0.6));
        if (factor == 1) {
            sawBaselineDb = levelDb;
        } else {
            QVERIFY2(std::abs(levelDb - sawBaselineDb) < 1.5, qPrintable(QString { "%1x saw level %2 vs %3" }.arg(factor).arg(levelDb).arg(sawBaselineDb)));
        }
    }

    for (const int colour : { static_cast<int>(Voice::NoiseColour::White), static_cast<int>(Voice::NoiseColour::Pink) }) {
        double noiseBaselineDb = 0.0;
        for (const uint8_t factor : { uint8_t { 1 }, uint8_t { 2 }, uint8_t { 4 } }) {
            auto device = exactDevice();
            device->setChoice(Xml::xmlKeyVco1On(), 0);
            device->setChoice(Xml::xmlKeyNoiseOn(), 1);
            device->setKnob(Xml::xmlKeyNoiseLevel(), 1.0f);
            device->setChoice(Xml::xmlKeyColor(), colour);
            device->setKnob(Xml::xmlKeyCutoff(), 1.0f);
            device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
            device->processMidiNoteOn(60, 100);
            Stereo out;
            render(*device, 0.6, out, factor);
            const double levelDb = db(rms(out.mono(), 0.1, 0.6));
            if (factor == 1) {
                noiseBaselineDb = levelDb;
            } else {
                QVERIFY2(std::abs(levelDb - noiseBaselineDb) < 1.5, qPrintable(QString { "colour %1 %2x noise level %3 vs %4" }.arg(colour).arg(factor).arg(levelDb).arg(noiseBaselineDb)));
            }
        }
    }
}

void SynthDTest::test_osc3_audioRateModulation_shouldProduceCleanFmSidebands()
{
    const double osc3Hz = Voice::oscillatorHz(Voice::Range::Feet8, Voice::Osc3FixedNote);
    const double sidebandHz = 440.0 + osc3Hz;

    for (const uint8_t factor : { uint8_t { 2 }, uint8_t { 4 } }) {
        // VCO audio-rate FM
        {
            auto device = exactDevice();
            device->setChoice(Xml::xmlKeyVco1Waveform(), static_cast<int>(Voice::Waveform::Triangle));
            device->setChoice(Xml::xmlKeyVco3Waveform(), static_cast<int>(Voice::Waveform::Triangle));
            device->setChoice(Xml::xmlKeyVco3Range(), static_cast<int>(Voice::Range::Feet8));
            device->setChoice(Xml::xmlKeyVco3KeyboardControl(), 0);
            device->setChoice(Xml::xmlKeyModSource1(), static_cast<int>(Voice::ModSource1::Osc3));
            device->setChoice(Xml::xmlKeyOscillatorModulation(), 1);
            device->setKnob(Xml::xmlKeyModMix(), 0.0f);
            device->setKnob(Xml::xmlKeyModDepth(), 0.6f);
            device->setKnob(Xml::xmlKeyCutoff(), 0.9f);
            device->processMidiNoteOn(69, 100);
            Stereo out;
            render(*device, 0.6, out, factor);
            const auto mono = out.mono();
            for (const double v : mono) {
                QVERIFY(std::isfinite(v));
                QVERIFY(std::abs(v) < 2.0);
            }
            const double carrier = magnitudeAtHz(mono, 440.0, 0.1, 0.6);
            const double sideband = magnitudeAtHz(mono, sidebandHz, 0.1, 0.6);
            const double floorMag = magnitudeAtHz(mono, 570.0, 0.1, 0.6);
            QVERIFY2(db(sideband) > db(floorMag) + 20.0, qPrintable(QString { "%1x VCO FM sideband %2 vs floor %3" }.arg(factor).arg(db(sideband)).arg(db(floorMag))));
            QVERIFY2(db(sideband) > db(carrier) - 20.0, qPrintable(QString { "%1x VCO FM sideband %2 vs carrier %3" }.arg(factor).arg(db(sideband)).arg(db(carrier))));
        }

        // Filter audio-rate FM
        {
            auto device = exactDevice();
            device->setChoice(Xml::xmlKeyVco1Waveform(), static_cast<int>(Voice::Waveform::Saw));
            device->setChoice(Xml::xmlKeyVco3Waveform(), static_cast<int>(Voice::Waveform::Triangle));
            device->setChoice(Xml::xmlKeyVco3Range(), static_cast<int>(Voice::Range::Feet8));
            device->setChoice(Xml::xmlKeyVco3KeyboardControl(), 0);
            device->setChoice(Xml::xmlKeyModSource1(), static_cast<int>(Voice::ModSource1::Osc3));
            device->setChoice(Xml::xmlKeyFilterModulation(), 1);
            device->setKnob(Xml::xmlKeyModMix(), 0.0f);
            device->setKnob(Xml::xmlKeyModDepth(), 0.7f);
            device->setKnob(Xml::xmlKeyCutoff(), 0.55f);
            device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
            device->setKnob(Xml::xmlKeyResonance(), 0.4f);
            device->processMidiNoteOn(69, 100);
            Stereo out;
            render(*device, 0.6, out, factor);
            const auto mono = out.mono();
            for (const double v : mono) {
                QVERIFY(std::isfinite(v));
                QVERIFY(std::abs(v) < 2.0);
            }
            const double sideband = magnitudeAtHz(mono, sidebandHz, 0.1, 0.6);
            const double floorMag = magnitudeAtHz(mono, 570.0, 0.1, 0.6);
            QVERIFY2(db(sideband) > db(floorMag) + 15.0, qPrintable(QString { "%1x Filter FM sideband %2 vs floor %3" }.arg(factor).arg(db(sideband)).arg(db(floorMag))));
        }
    }
}

void SynthDTest::test_osc3_loRange_keyboardControlOff_shouldSweepWideLfoRange()
{
    const auto measureHz = [](double frequency, double seconds) {
        Voice voice;
        voice.setSampleRate(SampleRate);
        Voice::Settings settings {};
        settings.oscillators[0].on = false;
        settings.oscillators[1].on = false;
        settings.oscillators[2].on = true;
        settings.oscillators[2].range = Voice::Range::Lo;
        settings.oscillators[2].waveform = Voice::Waveform::Square;
        settings.oscillators[2].frequency = frequency;
        settings.osc3KeyboardControl = false;
        settings.cutoff = 1.0;
        settings.contourAmount = 0.0;
        settings.keyboardControl1 = false;
        settings.keyboardControl2 = false;
        settings.drift = 0.0;
        settings.instability = 0.0;
        settings.tolerance = 0.0;
        voice.setSettings(settings);
        voice.play(60, 1.0, true);

        const auto warmup = static_cast<size_t>(0.1 * SampleRate);
        const auto frames = static_cast<size_t>(seconds * SampleRate);
        int crossings = 0;
        bool below = false;
        for (size_t i = 0; i < warmup + frames; i++) {
            double left = 0.0;
            double right = 0.0;
            voice.process(left, right);
            if (left < -0.2) {
                below = true;
            } else if (below && left > 0.2) {
                if (i >= warmup) {
                    crossings++;
                }
                below = false;
            }
        }
        return static_cast<double>(crossings) / seconds;
    };

    const double lowHz = measureHz(-7.0, 24.0);
    const double centerHz = measureHz(0.0, 4.0);
    const double highHz = measureHz(7.0, 2.0);
    const double expectedCenterHz = Voice::oscillatorHz(Voice::Range::Lo, Voice::Osc3FixedNote);

    QVERIFY2(lowHz > 0.05 && lowHz < 0.25, qPrintable(QString::number(lowHz)));
    QVERIFY2(std::abs(centerHz - expectedCenterHz) < 0.1 * expectedCenterHz, qPrintable(QString { "%1 vs %2" }.arg(centerHz).arg(expectedCenterHz)));
    QVERIFY2(highHz > 25.0, qPrintable(QString::number(highHz)));
}

void SynthDTest::test_processAudio_whenInactive_shouldAdvanceLfoAndStaySilent()
{
    auto device = exactDevice();
    QVERIFY(!device->hasActiveAudio());

    std::vector<double> block(512 * 2);
    float lowest = 1.0f;
    float highest = -1.0f;
    const int blocks = static_cast<int>(SampleRate / 512.0);
    for (int i = 0; i < blocks; i++) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate), .oversampleFactor = 2 };
        device->processAudio(context);
        for (const double sample : block) {
            QCOMPARE(sample, 0.0);
        }
        QCOMPARE(device->lfoLed(SynthDDevice::OverloadLed), -1.0f);
        lowest = std::min(lowest, device->lfoLed(SynthDDevice::LfoLed));
        highest = std::max(highest, device->lfoLed(SynthDDevice::LfoLed));
    }
    QVERIFY(lowest < -0.8f);
    QVERIFY(highest > 0.8f);
}

void SynthDTest::test_dialogModel_pitchKnobs_shouldSetCents()
{
    const auto device = std::make_shared<SynthDDevice>("SynthD");
    SynthDDialogModel model { device };
    const int centre = SynthDDialogModel::FineKnobScaling / 2;

    // One step is 14 semitones over FineKnobScaling, under a cent and a half; a thousandth of the
    // range was 1.4 cents, too coarse to set a slow beat with
    model.setOsc2Frequency(centre + 1);
    QVERIFY((device->knob(Constants::NahdXml::xmlKeyVco2Pitch()) - 0.5f) * 14.0f < 0.002f);
    QCOMPARE(model.osc2Frequency(), centre + 1);

    // Five cents either way, on all three pitch knobs
    const int fiveCents = static_cast<int>(std::round(0.05 / 14.0 * SynthDDialogModel::FineKnobScaling));
    model.setOsc3Frequency(centre - fiveCents);
    QVERIFY(std::abs((device->knob(Constants::NahdXml::xmlKeyVco3Pitch()) - 0.5f) * 14.0f + 0.05f) < 0.001f);
    const int tuneFiveCents = static_cast<int>(std::round(0.05 / 4.0 * SynthDDialogModel::FineKnobScaling));
    model.setTune(centre + tuneFiveCents);
    QVERIFY(std::abs((device->knob(Constants::NahdXml::xmlKeyTune()) - 0.5f) * 4.0f - 0.05f) < 0.001f);
}

void SynthDTest::test_lfoDelay_firstKey_shouldFadeTheLfoIn()
{
    auto device = delayedLfoDevice();
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 2.5, out);
    const auto x = out.mono();

    // Held out for the first half of the delay, fully in once it is over
    QVERIFY2(lfoSwingDb(x, 0.0) < 0.5, qPrintable(QString::number(lfoSwingDb(x, 0.0))));
    QVERIFY2(lfoSwingDb(x, 1.5) > 6.0, qPrintable(QString::number(lfoSwingDb(x, 1.5))));

    // And without the delay, it is there from the start
    auto undelayed = delayedLfoDevice();
    undelayed->setKnob(Xml::xmlKeyLfoDelay(), 0.0f);
    undelayed->processMidiNoteOn(48, 100);
    Stereo direct;
    render(*undelayed, 0.5, direct);
    QVERIFY(lfoSwingDb(direct.mono(), 0.0) > 6.0);
}

void SynthDTest::test_lfoDelay_legatoNote_shouldLeaveTheLfoRunning()
{
    auto device = delayedLfoDevice();
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 2.0, out);
    device->processMidiNoteOn(50, 100);
    render(*device, 0.5, out);

    QVERIFY2(lfoSwingDb(out.mono(), 2.0) > 6.0, qPrintable(QString::number(lfoSwingDb(out.mono(), 2.0))));
}

void SynthDTest::test_lfoDelay_keyAfterSilence_shouldStartTheDelayOver()
{
    auto device = delayedLfoDevice();
    device->processMidiNoteOn(48, 100);
    Stereo out;
    render(*device, 2.0, out);
    device->processMidiNoteOff(48);
    render(*device, 0.5, out);
    device->processMidiNoteOn(48, 100);
    render(*device, 0.5, out);

    QVERIFY2(lfoSwingDb(out.mono(), 2.5) < 0.5, qPrintable(QString::number(lfoSwingDb(out.mono(), 2.5))));
}

void SynthDTest::test_envLink_shouldInitializeMirrorRenderAndSerialize()
{
    namespace Xml = Constants::NahdXml;

    SynthDDevice synth { "Synth D" };
    synth.setSampleRate(48000);
    QCOMPARE(synth.envLink(), false);

    synth.setKnob(Xml::xmlKeyEnv2Attack(), 0.14f);
    synth.setKnob(Xml::xmlKeyEnv2Decay(), 0.48f);
    synth.setKnob(Xml::xmlKeyEnv2Sustain(), 0.65f);
    synth.setChoice(Xml::xmlKeyEnv2DecaySwitch(), 1);
    synth.setKnob(Xml::xmlKeyEnv1Attack(), 0.80f);
    synth.setKnob(Xml::xmlKeyEnv1Decay(), 0.10f);
    synth.setKnob(Xml::xmlKeyEnv1Sustain(), 0.05f);
    synth.setChoice(Xml::xmlKeyEnv1DecaySwitch(), 0);

    synth.setEnvLink(true);
    QCOMPARE(synth.envLink(), true);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Attack()) - 0.14f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.48f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Sustain()) - 0.65f) < 0.001f);
    QCOMPARE(synth.choice(Xml::xmlKeyEnv1DecaySwitch()), 1);

    synth.setKnob(Xml::xmlKeyEnv2Decay(), 0.30f);
    synth.setChoice(Xml::xmlKeyEnv2DecaySwitch(), 0);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.30f) < 0.001f);
    QCOMPARE(synth.choice(Xml::xmlKeyEnv1DecaySwitch()), 0);

    SynthDDevice ref { "Ref" };
    ref.setSampleRate(48000);
    ref.setKnob(Xml::xmlKeyEnv2Attack(), 0.14f);
    ref.setKnob(Xml::xmlKeyEnv2Decay(), 0.30f);
    ref.setKnob(Xml::xmlKeyEnv2Sustain(), 0.65f);
    ref.setChoice(Xml::xmlKeyEnv2DecaySwitch(), 0);
    ref.setKnob(Xml::xmlKeyEnv1Attack(), 0.14f);
    ref.setKnob(Xml::xmlKeyEnv1Decay(), 0.30f);
    ref.setKnob(Xml::xmlKeyEnv1Sustain(), 0.65f);
    ref.setChoice(Xml::xmlKeyEnv1DecaySwitch(), 0);

    synth.processMidiNoteOn(48, 110);
    ref.processMidiNoteOn(48, 110);
    Stereo linkedOut;
    Stereo refOut;
    render(synth, 0.05, linkedOut);
    render(ref, 0.05, refOut);
    const auto linkedMono { linkedOut.mono() };
    const auto refMono { refOut.mono() };
    QCOMPARE(linkedMono.size(), refMono.size());
    for (size_t i = 0; i < linkedMono.size(); i++) {
        QVERIFY(std::abs(linkedMono[i] - refMono[i]) < 1.0e-9);
    }

    QString xml;
    {
        NahdXmlWriter writer { xml };
        synth.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Xml::xmlKeyDevice()) {
    }
    SynthDDevice restored { "Restored" };
    restored.deserializeFromXml(reader);
    QCOMPARE(restored.envLink(), true);

    QString legacyXml { xml };
    legacyXml.remove(QRegularExpression { R"(\s*<Parameter\s+name="envLink"[^>]*/>\s*\n?)" });
    NahdXmlReader legacyReader { legacyXml };
    while (legacyReader.readNextStartElement() && legacyReader.name() != Xml::xmlKeyDevice()) {
    }
    SynthDDevice legacy { "Legacy" };
    legacy.deserializeFromXml(legacyReader);
    QCOMPARE(legacy.envLink(), false);

    synth.setEnvLink(false);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.30f) < 0.001f);
    synth.setKnob(Xml::xmlKeyEnv2Decay(), 0.90f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.30f) < 0.001f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(synth_d_test, noteahead::SynthDTest)
