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

#include "piano_synth_acoustic_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/modal_grand_string.hpp"
#include "../../../../../domain/dsp/piano_soundboard.hpp"
#include "../../piano_synth_acoustic_device.hpp"
#include "../../piano_synth_acoustic_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <complex>
#include <tuple>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

constexpr double SampleRate = 48000.0;

//! The recording's peak level per key, every third key from A#0, against its own mean
constexpr std::array<std::pair<int, double>, 30> ReferencePeaks { { { 22, -21.6 }, { 25, -22.4 }, { 28, -22.9 }, { 31, -22.9 }, { 34, -21.9 }, { 37, -23.4 }, { 40, -23.9 }, { 43, -23.9 }, { 46, -23.3 }, { 49, -23.3 }, { 52, -23.5 }, { 55, -23.6 }, { 58, -23.6 }, { 61, -22.8 }, { 64, -21.5 }, { 67, -21.5 }, { 70, -22.0 }, { 73, -22.8 }, { 76, -21.5 }, { 79, -21.5 }, { 82, -20.7 }, { 85, -21.9 }, { 88, -22.9 }, { 91, -22.9 }, { 94, -20.2 }, { 97, -22.8 }, { 100, -24.3 }, { 103, -27.3 }, { 106, -29.9 }, { 108, -30.5 } } };

double noteHz(int note)
{
    return 440.0 * std::exp2((note - 69) / 12.0);
}

std::vector<double> renderString(ModalGrandString & string, double seconds, double dampAt = -1.0)
{
    std::vector<double> out;
    for (size_t i = 0; i < static_cast<size_t>(seconds * SampleRate); i++) {
        if (dampAt >= 0.0 && i == static_cast<size_t>(dampAt * SampleRate)) {
            string.damp();
        }
        double l = 0.0;
        double r = 0.0;
        string.process(l, r);
        out.push_back(0.5 * (l + r));
    }
    return out;
}

//! The strongest frequency near @p nominalHz, from a long Hann-windowed DFT around it
double peakHz(const std::vector<double> & x, double nominalHz)
{
    const double span = nominalHz * 0.02;
    double bestHz = nominalHz;
    double best = 0.0;
    const auto n = x.size();
    for (double hz = nominalHz - span; hz <= nominalHz + span; hz += nominalHz * 1.0e-5) {
        std::complex<double> sum {};
        const double w = 2.0 * M_PI * hz / SampleRate;
        for (size_t i = 0; i < n; i += 1) {
            const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(n));
            sum += x.at(i) * window * std::polar(1.0, -w * static_cast<double>(i));
        }
        if (std::abs(sum) > best) {
            best = std::abs(sum);
            bestHz = hz;
        }
    }
    return bestHz;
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

double peak(const std::vector<double> & x)
{
    double p = 0.0;
    for (auto && v : x) {
        p = std::max(p, std::abs(v));
    }
    return p;
}

double db(double value)
{
    return 20.0 * std::log10(std::max(value, 1.0e-12));
}

//! Renders @p seconds of the device, as the louder of its two channels
void renderDevice(PianoSynthAcousticDevice & device, double seconds, std::vector<double> & out)
{
    const auto frames = static_cast<uint32_t>(seconds * SampleRate);
    std::vector<double> block(512 * 2);
    for (uint32_t done = 0; done < frames; done += 512) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            out.push_back(std::max(std::abs(block.at(i * 2)), std::abs(block.at(i * 2 + 1))));
        }
    }
}

double notePeakDb(PianoSynthAcousticDevice & device, int note, int velocity = 100)
{
    device.processMidiNoteOn(static_cast<uint8_t>(note), static_cast<uint8_t>(velocity));
    std::vector<double> x;
    renderDevice(device, 0.4, x);
    device.processMidiNoteOff(static_cast<uint8_t>(note));
    renderDevice(device, 0.5, x);
    return db(peak(x));
}

//! How much louder the right channel is than the left, in dB, over the first half second of @p note
double rightOverLeftDb(float panSpread, int note)
{
    PianoSynthAcousticDevice device { "Piano" };
    device.setKnob(Xml::xmlKeyPanSpread(), panSpread);
    device.processMidiNoteOn(static_cast<uint8_t>(note), 100);
    double left = 0.0;
    double right = 0.0;
    std::vector<double> block(512 * 2);
    for (int b = 0; b < 48; b++) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            left += block.at(i * 2) * block.at(i * 2);
            right += block.at(i * 2 + 1) * block.at(i * 2 + 1);
        }
    }
    return 10.0 * std::log10(right / left);
}

ModalGrandString::Settings noUnison()
{
    ModalGrandString::Settings settings;
    settings.detune = 0.0f;
    return settings;
}

} // namespace

void PianoSynthAcousticTest::test_string_strike_shouldSoundAtTheStretchedPitch()
{
    ModalGrandString string;
    string.setSampleRate(SampleRate);
    string.strike(96, 0.8f, noUnison(), false);
    const auto x = renderString(string, 0.5);
    const double expected = noteHz(96) * std::exp2(ModalGrandString::stretchCents(96) / 1200.0);
    QVERIFY(ModalGrandString::stretchCents(96) > 10.0);
    QVERIFY(ModalGrandString::stretchCents(108) > ModalGrandString::stretchCents(96));
    QVERIFY(std::abs(1200.0 * std::log2(peakHz(x, expected) / expected)) < 1.0);
}

void PianoSynthAcousticTest::test_string_strike_stretchOff_shouldSoundEqualTempered()
{
    ModalGrandString string;
    string.setSampleRate(SampleRate);
    auto settings = noUnison();
    settings.stretch = 0.0f;
    string.strike(96, 0.8f, settings, false);
    const auto x = renderString(string, 0.5);
    QVERIFY(std::abs(1200.0 * std::log2(peakHz(x, noteHz(96)) / noteHz(96))) < 1.0);
}

void PianoSynthAcousticTest::test_string_partialLevel_shouldFollowRecordingHarmonicBalance()
{
    const auto h1OverH2Db = [](int note) {
        const double f0 = noteHz(note);
        const double h1 = ModalGrandString::partialLevel(note, 1, f0, 860.0);
        const double h2 = ModalGrandString::partialLevel(note, 2, 2.0 * f0, 860.0);
        return db(h1) - db(h2);
    };
    // Low bass (A1): overtones stronger than fundamental; high treble (C7): fundamental dominates by > 18 dB
    QVERIFY(h1OverH2Db(33) < -15.0);
    QVERIFY(h1OverH2Db(60) > h1OverH2Db(33));
    QVERIFY(h1OverH2Db(96) > 18.0);
}

void PianoSynthAcousticTest::test_string_damp_shouldDieFasterThanHeld()
{
    ModalGrandString held;
    held.setSampleRate(SampleRate);
    held.strike(60, 0.8f, {}, false);
    ModalGrandString damped;
    damped.setSampleRate(SampleRate);
    damped.strike(60, 0.8f, {}, false);
    const auto a = renderString(held, 0.6);
    const auto b = renderString(damped, 0.6, 0.1);
    QVERIFY(db(rms(b, 0.5, 0.6)) < db(rms(a, 0.5, 0.6)) - 30.0);
}

void PianoSynthAcousticTest::test_string_damp_undampedNote_shouldKeepRinging()
{
    ModalGrandString held;
    held.setSampleRate(SampleRate);
    held.strike(100, 0.8f, {}, false);
    ModalGrandString damped;
    damped.setSampleRate(SampleRate);
    damped.strike(100, 0.8f, {}, false);
    const auto a = renderString(held, 0.5);
    const auto b = renderString(damped, 0.5, 0.1);
    QVERIFY(std::abs(db(rms(b, 0.4, 0.5)) - db(rms(a, 0.4, 0.5))) < 0.1);
}

void PianoSynthAcousticTest::test_device_sustainPedal_shouldHoldReleasedNotes()
{
    const auto level = [](bool pedal) {
        PianoSynthAcousticDevice device { "Piano" };
        device.processDeviceMidiCc(64, pedal ? 127 : 0, 0);
        device.processMidiNoteOn(60, 100);
        std::vector<double> x;
        renderDevice(device, 0.1, x);
        device.processMidiNoteOff(60);
        renderDevice(device, 0.5, x);
        return db(rms(x, 0.5, 0.6));
    };
    QVERIFY(level(true) > level(false) + 30.0);
}

void PianoSynthAcousticTest::test_device_resonance_pedalDown_shouldRingTheOtherStrings()
{
    const auto level = [](float resonance) {
        PianoSynthAcousticDevice device { "Piano" };
        device.setKnob(Xml::xmlKeyResonance(), resonance);
        device.processDeviceMidiCc(64, 127, 0);
        device.processMidiNoteOn(48, 100);
        std::vector<double> x;
        renderDevice(device, 1.5, x);
        return db(rms(x, 1.0, 1.5));
    };
    QVERIFY(level(1.0f) > level(0.0f) + 0.5);
}

void PianoSynthAcousticTest::test_device_softPedal_shouldSoftenTheStrike()
{
    PianoSynthAcousticDevice normal { "Piano" };
    PianoSynthAcousticDevice soft { "Piano" };
    soft.processDeviceMidiCc(67, 127, 0);
    QVERIFY(notePeakDb(soft, 60) < notePeakDb(normal, 60) - 2.0);
}

void PianoSynthAcousticTest::test_device_panSpread_shouldPutTheBassLeftAndTheTrebleRight()
{
    QVERIFY(rightOverLeftDb(0.6f, 28) < -6.0);
    QVERIFY(rightOverLeftDb(0.6f, 96) > 6.0);
    QVERIFY(std::abs(rightOverLeftDb(0.6f, 60)) < 1.5);
}

void PianoSynthAcousticTest::test_device_panSpread_zero_shouldCentreEveryKey()
{
    QVERIFY(std::abs(rightOverLeftDb(0.0f, 28)) < 0.5);
    QVERIFY(std::abs(rightOverLeftDb(0.0f, 96)) < 0.5);
}

void PianoSynthAcousticTest::test_device_restrike_shouldKeepOneVoicePerStrike()
{
    PianoSynthAcousticDevice device { "Piano" };
    device.processMidiNoteOn(60, 100);
    std::vector<double> x;
    renderDevice(device, 0.05, x);
    device.processMidiNoteOn(60, 100);
    renderDevice(device, 0.05, x);
    // The first string rings out under its damper while the second sounds
    QCOMPARE(device.activeVoiceCount(), 2);
}

void PianoSynthAcousticTest::test_device_restrike_pedalDown_shouldNotStackVoicesForever()
{
    PianoSynthAcousticDevice device { "Piano" };
    device.processDeviceMidiCc(64, 127, 0);
    std::vector<double> x;
    for (int i = 0; i < 20; i++) {
        device.processMidiNoteOn(60, 100);
        renderDevice(device, 0.1, x);
    }
    QVERIFY2(device.activeVoiceCount() < 10, std::to_string(device.activeVoiceCount()).c_str());
}

void PianoSynthAcousticTest::test_device_voiceStealing_fullPolyphonyChord_shouldKeepAllChordNotes()
{
    PianoSynthAcousticDevice device { "Piano" };
    device.processDeviceMidiCc(64, 127, 0);
    for (int n = 21; n < 21 + PianoSynthAcousticDevice::MaxVoices; n++) {
        device.processMidiNoteOn(static_cast<uint8_t>(n), 100);
    }
    std::vector<double> x;
    renderDevice(device, 0.1, x);
    QCOMPARE(device.activeVoiceCount(), PianoSynthAcousticDevice::MaxVoices);

    const std::array<int, 4> chord { 85, 88, 92, 95 };
    for (int note : chord) {
        device.processMidiNoteOn(static_cast<uint8_t>(note), 70);
    }

    std::vector<double> mono;
    std::vector<double> block(512 * 2);
    const auto frames = static_cast<uint32_t>(0.25 * SampleRate);
    for (uint32_t done = 0; done < frames; done += 512) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            mono.push_back(0.5 * (block.at(i * 2) + block.at(i * 2 + 1)));
        }
    }

    const auto toneMag = [&](double hz) {
        std::complex<double> sum {};
        const double w { 2.0 * M_PI * hz / SampleRate };
        for (size_t i = 0; i < mono.size(); i++) {
            const double window { 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(mono.size())) };
            sum += mono.at(i) * window * std::polar(1.0, -w * static_cast<double>(i));
        }
        return std::abs(sum) / static_cast<double>(mono.size());
    };
    for (int note : chord) {
        const double expectedHz { noteHz(note) * std::exp2(ModalGrandString::stretchCents(note) / 1200.0) };
        const double mag { toneMag(expectedHz) };
        const double sideMag { toneMag(expectedHz * 1.03) };
        QVERIFY2(mag > 1.5e-3 && mag > 3.0 * sideMag, (std::to_string(note) + " mag=" + std::to_string(mag) + " side=" + std::to_string(sideMag)).c_str());
    }
}

void PianoSynthAcousticTest::test_device_hasActiveAudio_shouldGoIdleAfterNoteDecays()
{
    PianoSynthAcousticDevice device { "Piano" };
    QVERIFY(!device.hasActiveAudio());

    device.processMidiNoteOn(60, 100);
    QVERIFY(device.hasActiveAudio());

    std::vector<double> x;
    renderDevice(device, 0.1, x);
    device.processMidiNoteOff(60);

    bool wentIdle { false };
    for (int step = 0; step < 50; step++) {
        renderDevice(device, 0.2, x);
        if (!device.hasActiveAudio()) {
            wentIdle = true;
            break;
        }
    }
    QVERIFY2(wentIdle, "PianoSynthAcousticDevice never settled to idle after NoteOff");

    device.processMidiNoteOn(60, 100);
    QVERIFY(device.hasActiveAudio());
    device.resetAudio();
    QVERIFY(!device.hasActiveAudio());
}

void PianoSynthAcousticTest::test_soundboard_knock_shouldHavePositiveStereoCorrelationAndTrackPan()
{
    const auto renderKnock = [](uint8_t note, double panSpread) {
        PianoSoundboard sb;
        sb.setSampleRate(SampleRate);
        sb.setTuning(1.0, 1.0, panSpread);
        sb.knock(note, 1.0);
        double ll { 0.0 };
        double rr { 0.0 };
        double lr { 0.0 };
        for (int i = 0; i < 4800; i++) {
            double l { 0.0 };
            double r { 0.0 };
            sb.process(0.0, 1.0, 0.0, l, r);
            ll += l * l;
            rr += r * r;
            lr += l * r;
        }
        return std::tuple { ll, rr, lr / std::sqrt(std::max(1.0e-24, ll * rr)) };
    };

    const auto [llCenter, rrCenter, corrCenter] = renderKnock(60, 0.6);
    QVERIFY2(corrCenter > 0.85, std::to_string(corrCenter).c_str());

    const auto [llBass, rrBass, corrBass] = renderKnock(28, 0.6);
    QVERIFY(corrBass > 0.85);
    QVERIFY(llBass > rrBass * 1.5);

    const auto [llTreble, rrTreble, corrTreble] = renderKnock(96, 0.6);
    QVERIFY(corrTreble > 0.85);
    QVERIFY(rrTreble > llTreble * 1.5);

    const auto [llMono, rrMono, corrMono] = renderKnock(28, 0.0);
    QVERIFY(std::abs(llMono - rrMono) < 1.0e-12);
    QVERIFY(corrMono > 0.9999);
}

void PianoSynthAcousticTest::test_soundboard_stretchSweep_shouldNotResetOrThrow()
{
    PianoSoundboard sb;
    sb.setSampleRate(SampleRate);
    std::bitset<128> open;
    open.set(21);
    open.set(60);
    open.set(108);
    sb.setOpenStrings(open);

    double maxTail { 0.0 };
    for (int step = 0; step <= 20; step++) {
        sb.setTuning(static_cast<double>(step) / 20.0, 1.0, 0.6);
        for (int s = 0; s < 128; s++) {
            double l { 0.0 };
            double r { 0.0 };
            sb.process(s == 0 && step == 0 ? 1.0 : 0.0, 0.0, 1.0, l, r);
            QVERIFY(std::isfinite(l) && std::isfinite(r));
            if (step > 0) {
                maxTail = std::max(maxTail, std::max(std::abs(l), std::abs(r)));
            }
        }
    }
    // Tuning sweep preserves open-string ring rather than wiping delay buffers
    QVERIFY(maxTail > 1.0e-5);
}

void PianoSynthAcousticTest::test_device_noteOnVelocityZero_shouldReleaseNote()
{
    PianoSynthAcousticDevice device { "Piano" };
    device.processMidiNoteOn(60, 100);
    std::vector<double> x;
    renderDevice(device, 0.1, x);
    device.processMidiNoteOn(60, 0);
    renderDevice(device, 0.5, x);
    QVERIFY(db(rms(x, 0.5, 0.6)) < db(rms(x, 0.02, 0.1)) - 25.0);
}

void PianoSynthAcousticTest::test_device_programChange_shouldApplyPresetOnAutomationLayer()
{
    PianoSynthAcousticDevice device { "Piano" };
    device.setKnob(Xml::xmlKeyHardness(), 0.25f);
    device.processMidiProgramChange(1, 0);
    // Automation layer moved the live value without overwriting the authored value
    QVERIFY(device.knob(Xml::xmlKeyHardness()) > 0.7f);
    device.clearAutomation();
    QVERIFY(std::abs(device.knob(Xml::xmlKeyHardness()) - 0.25f) < 1.0e-5f);
}

void PianoSynthAcousticTest::test_device_midiCcControllers_shouldExposeFaderAndPan()
{
    PianoSynthAcousticDevice device { "Piano" };
    const auto controllers { device.deviceMidiCcControllers() };
    const bool hasVolume { std::ranges::any_of(controllers, [](const auto & c) { return c.number == 7; }) };
    const bool hasPan { std::ranges::any_of(controllers, [](const auto & c) { return c.number == 10; }) };
    QVERIFY(hasVolume);
    QVERIFY(hasPan);
}

void PianoSynthAcousticTest::test_device_releaseChangeWhileHeld_shouldAffectDamperTime()
{
    const auto tailAfterNoteOffDb = [](bool raiseReleaseWhileHeld) {
        PianoSynthAcousticDevice device { "Piano" };
        device.setKnob(Xml::xmlKeyReleaseTime(), 0.05f);
        device.processMidiNoteOn(60, 100);
        std::vector<double> x;
        renderDevice(device, 0.1, x);
        if (raiseReleaseWhileHeld) {
            device.setKnob(Xml::xmlKeyReleaseTime(), 0.95f);
        }
        device.processMidiNoteOff(60);
        renderDevice(device, 0.5, x);
        return db(rms(x, 0.35, 0.55));
    };
    const double heldLongDb { tailAfterNoteOffDb(true) };
    const double dryShortDb { tailAfterNoteOffDb(false) };
    QVERIFY2(heldLongDb > dryShortDb + 12.0, (std::to_string(heldLongDb) + " vs " + std::to_string(dryShortDb)).c_str());
}

void PianoSynthAcousticTest::test_string_sampleRateChange_shouldPreserveAmplitude()
{
    ModalGrandString string;
    string.setSampleRate(48000.0);
    string.strike(60, 0.8f, noUnison(), false);

    auto renderSlice = [](ModalGrandString & s, double rate, double seconds) {
        std::vector<double> out;
        const auto n { static_cast<size_t>(seconds * rate) };
        for (size_t i = 0; i < n; i++) {
            double l { 0.0 };
            double r { 0.0 };
            s.process(l, r);
            out.push_back(0.5 * (l + r));
        }
        return out;
    };
    auto sliceRms = [](const std::vector<double> & x) {
        double sum { 0.0 };
        for (double v : x) {
            sum += v * v;
        }
        return std::sqrt(sum / static_cast<double>(x.size()));
    };

    ModalGrandString reference;
    reference.setSampleRate(48000.0);
    reference.strike(60, 0.8f, noUnison(), false);
    std::ignore = renderSlice(reference, 48000.0, 0.05);
    const double ref1Rms { sliceRms(renderSlice(reference, 48000.0, 0.02)) };
    const double ref2Rms { sliceRms(renderSlice(reference, 48000.0, 0.02)) };

    const auto before { renderSlice(string, 48000.0, 0.05) };
    QVERIFY(!before.empty());

    string.setSampleRate(96000.0);
    const auto at96 { renderSlice(string, 96000.0, 0.02) };
    const double after96Rms { sliceRms(at96) };
    const double err96 { std::abs(db(after96Rms) - db(ref1Rms)) };
    QVERIFY2(err96 < 0.5, std::to_string(err96).c_str());

    string.setSampleRate(44100.0);
    const auto at44 { renderSlice(string, 44100.0, 0.02) };
    const double after44Rms { sliceRms(at44) };
    const double err44 { std::abs(db(after44Rms) - db(ref2Rms)) };
    QVERIFY2(err44 < 0.5, std::to_string(err44).c_str());

    // Switching before the first processed sample must match striking directly at the new rate
    ModalGrandString freshSwitched;
    freshSwitched.setSampleRate(48000.0);
    freshSwitched.strike(60, 0.8f, noUnison(), false);
    freshSwitched.setSampleRate(96000.0);
    ModalGrandString native96;
    native96.setSampleRate(96000.0);
    native96.strike(60, 0.8f, noUnison(), false);
    const double switchedRms { sliceRms(renderSlice(freshSwitched, 96000.0, 0.05)) };
    const double nativeRms { sliceRms(renderSlice(native96, 96000.0, 0.05)) };
    QVERIFY(std::abs(db(switchedRms) - db(nativeRms)) < 0.5);

    // Soundboard rate change preserves an already triggered knock
    PianoSoundboard sb;
    sb.setSampleRate(48000.0);
    sb.knock(48, 1.0);
    sb.setSampleRate(96000.0);
    double knockSum { 0.0 };
    for (int i = 0; i < 480; i++) {
        double l { 0.0 };
        double r { 0.0 };
        sb.process(0.0, 1.0, 0.0, l, r);
        knockSum += l * l + r * r;
    }
    QVERIFY(knockSum > 1.0e-3);
}

void PianoSynthAcousticTest::test_string_bichordDetune_shouldCenterAroundNominalPitch()
{
    ModalGrandString string;
    string.setSampleRate(SampleRate);
    ModalGrandString::Settings settings;
    settings.stretch = 0.0f;
    settings.detune = 1.0f;
    QCOMPARE(ModalGrandString::stringCount(36), 2);
    string.strike(36, 0.8f, settings, false);
    const auto x { renderString(string, 1.5) };
    const double nominalHz { noteHz(36) };
    QVERIFY(std::abs(1200.0 * std::log2(peakHz(x, nominalHz) / nominalHz)) < 0.8);
}

void PianoSynthAcousticTest::test_device_velocityDynamics_shouldSpanRealisticDynamicRange()
{
    PianoSynthAcousticDevice fff { "Piano" };
    PianoSynthAcousticDevice pp { "Piano" };
    PianoSynthAcousticDevice ppp { "Piano" };
    const double peak127 { notePeakDb(fff, 60, 127) };
    const double peak16 { notePeakDb(pp, 60, 16) };
    const double peak1 { notePeakDb(ppp, 60, 1) };
    QVERIFY2(peak127 - peak16 > 20.0, std::to_string(peak127 - peak16).c_str());
    QVERIFY2(peak16 - peak1 > 10.0, std::to_string(peak16 - peak1).c_str());
}

void PianoSynthAcousticTest::test_string_softHammer_shouldNotBoostFundamental()
{
    const auto fundamentalMag = [](float hardness) {
        ModalGrandString string;
        string.setSampleRate(SampleRate);
        auto settings = noUnison();
        settings.hardness = hardness;
        settings.stretch = 0.0f;
        string.strike(48, 100.0f / 127.0f, settings, false);
        const auto x { renderString(string, 0.3) };
        std::complex<double> sum {};
        const double w { 2.0 * M_PI * noteHz(48) / SampleRate };
        for (size_t i = 0; i < x.size(); i++) {
            const double window { 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(x.size())) };
            sum += x.at(i) * window * std::polar(1.0, -w * static_cast<double>(i));
        }
        return std::abs(sum) / static_cast<double>(x.size());
    };
    const double defaultDb { db(fundamentalMag(0.5f)) };
    const double softDb { db(fundamentalMag(0.1f)) };
    QVERIFY2(softDb <= defaultDb + 0.25, std::to_string(softDb - defaultDb).c_str());
}

void PianoSynthAcousticTest::test_soundboard_trebleSympathetic_shouldRingCleanly()
{
    PianoSoundboard sb;
    sb.setSampleRate(SampleRate);
    sb.setTuning(1.0, 2.0, 0.6, 0.3, 0.5, 0.5);
    std::bitset<128> open;
    open.set(96); // C7
    sb.setOpenStrings(open);

    const double c7Hz { noteHz(96) * std::exp2(ModalGrandString::stretchCents(96) / 1200.0) };
    std::vector<double> tail;
    for (int i = 0; i < static_cast<int>(1.5 * SampleRate); i++) {
        const double exc { i < 240 ? 0.25 * std::sin(2.0 * M_PI * c7Hz * static_cast<double>(i) / SampleRate) : 0.0 };
        double l { 0.0 };
        double r { 0.0 };
        sb.process(exc, 0.0, 1.0, l, r);
        tail.push_back(0.5 * (l + r));
    }
    const double earlyDb { db(rms(tail, 0.05, 0.25)) };
    const double lateDb { db(rms(tail, 1.0, 1.2)) };
    // At 1.0s post-excitation with decayScale = 2.0 (T60 ~ 5.5s), C7 sympathetic ring drops only ~11 dB
    QVERIFY2(lateDb > earlyDb - 18.0 && lateDb < earlyDb - 2.0, (std::to_string(earlyDb) + " -> " + std::to_string(lateDb)).c_str());

    // Extreme max sustain/decay/resonance stability check across all 88 strings
    sb.reset();
    sb.setTuning(1.0, 2.0, 0.6, 1.0, 0.0, 1.0);
    std::bitset<128> allOpen;
    for (int n = PianoSoundboard::LowestNote; n <= PianoSoundboard::HighestNote; n++) {
        allOpen.set(static_cast<size_t>(n));
    }
    sb.setOpenStrings(allOpen);
    double peakVal { 0.0 };
    for (int i = 0; i < static_cast<int>(2.0 * SampleRate); i++) {
        const double exc { i < 512 ? 0.5 * std::sin(2.0 * M_PI * c7Hz * static_cast<double>(i) / SampleRate) : 0.0 };
        double l { 0.0 };
        double r { 0.0 };
        sb.process(exc, 0.0, 1.0, l, r);
        QVERIFY(std::isfinite(l) && std::isfinite(r));
        peakVal = std::max(peakVal, std::max(std::abs(l), std::abs(r)));
    }
    QVERIFY2(peakVal < 1.0, std::to_string(peakVal).c_str());
}

void PianoSynthAcousticTest::test_soundboard_sampleRateInvariance_shouldMatchDecayBetween48kAnd96k()
{
    const auto renderResonanceAtRate = [](double rate) {
        PianoSoundboard sb;
        sb.setSampleRate(rate);
        sb.setTuning(1.0, 1.0, 0.6, 0.3, 0.5, 0.5);
        std::bitset<128> open;
        open.set(84); // C6 (1046 Hz)
        sb.setOpenStrings(open);

        const double c6Hz { noteHz(84) * std::exp2(ModalGrandString::stretchCents(84) / 1200.0) };
        const int excSamples { static_cast<int>(0.01 * rate) };
        const int totalSamples { static_cast<int>(1.2 * rate) };
        double earlySum { 0.0 };
        double lateSum { 0.0 };
        int earlyCount { 0 };
        int lateCount { 0 };
        for (int i = 0; i < totalSamples; i++) {
            const double exc { i < excSamples ? 0.25 * std::sin(2.0 * M_PI * c6Hz * static_cast<double>(i) / rate) : 0.0 };
            double l { 0.0 };
            double r { 0.0 };
            sb.process(exc, 0.0, 1.0, l, r);
            const double m { 0.5 * (l + r) };
            const double t { static_cast<double>(i) / rate };
            if (t >= 0.05 && t < 0.20) {
                earlySum += m * m;
                earlyCount++;
            } else if (t >= 0.90 && t < 1.15) {
                lateSum += m * m;
                lateCount++;
            }
        }
        const double dropDb { db(std::sqrt(lateSum / lateCount)) - db(std::sqrt(earlySum / earlyCount)) };
        return dropDb;
    };

    const double drop48 { renderResonanceAtRate(48000.0) };
    const double drop96 { renderResonanceAtRate(96000.0) };
    QVERIFY2(std::abs(drop48 - drop96) < 0.5, (std::to_string(drop48) + " vs " + std::to_string(drop96)).c_str());
}

void PianoSynthAcousticTest::test_device_halfPedal_shouldDampBetweenFullAndDry()
{
    const auto tailDb = [](uint8_t cc64Value) {
        PianoSynthAcousticDevice device { "Piano" };
        device.processDeviceMidiCc(64, cc64Value, 0);
        device.processMidiNoteOn(60, 100);
        std::vector<double> x;
        renderDevice(device, 0.1, x);
        device.processMidiNoteOff(60);
        renderDevice(device, 0.7, x);
        return db(rms(x, 0.4, 0.8));
    };

    const double dryDb { tailDb(0) };
    const double halfDb { tailDb(64) };
    const double fullDb { tailDb(127) };
    QVERIFY2(halfDb > dryDb + 4.0, (std::to_string(halfDb) + " vs dry " + std::to_string(dryDb)).c_str());
    QVERIFY2(fullDb > halfDb + 4.0, (std::to_string(fullDb) + " vs half " + std::to_string(halfDb)).c_str());
}

void PianoSynthAcousticTest::test_device_rePedal_shouldCatchDampingTail()
{
    const auto tailAfterRePedalDb = [](bool pressAgain) {
        PianoSynthAcousticDevice device { "Piano" };
        device.processMidiNoteOn(60, 100);
        std::vector<double> x;
        renderDevice(device, 0.1, x);
        device.processMidiNoteOff(60);
        // Let dampers land (~8 ms delay) and start damping before catching the string on re-pedal
        renderDevice(device, 0.035, x);
        if (pressAgain) {
            device.processDeviceMidiCc(64, 127, 0);
        }
        renderDevice(device, 0.45, x);
        return db(rms(x, 0.35, 0.55));
    };

    const double dryDb { tailAfterRePedalDb(false) };
    const double caughtDb { tailAfterRePedalDb(true) };
    QVERIFY2(caughtDb > dryDb + 10.0, (std::to_string(caughtDb) + " vs dry " + std::to_string(dryDb)).c_str());
}

void PianoSynthAcousticTest::test_device_sostenutoPedal_shouldHoldOnlyPreviouslyPressedKeys()
{
    PianoSynthAcousticDevice device { "Piano" };
    device.processMidiNoteOn(60, 100);
    std::vector<double> x;
    renderDevice(device, 0.05, x);
    // Sostenuto captures held note 60, then note 64 is struck afterwards
    device.processDeviceMidiCc(66, 127, 0);
    device.processMidiNoteOff(60);
    device.processMidiNoteOn(64, 100);
    renderDevice(device, 0.05, x);
    device.processMidiNoteOff(64);

    // Let non-sostenuto note 64 damp out cleanly while note 60 keeps ringing
    renderDevice(device, 0.35, x);
    std::vector<double> tailMono;
    std::vector<double> block(512 * 2);
    const auto frames { static_cast<uint32_t>(0.25 * SampleRate) };
    for (uint32_t done = 0; done < frames; done += 512) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            tailMono.push_back(0.5 * (block.at(i * 2) + block.at(i * 2 + 1)));
        }
    }
    const auto toneDb = [&](int note) {
        const double hz { noteHz(note) * std::exp2(ModalGrandString::stretchCents(note) / 1200.0) };
        std::complex<double> sum {};
        const double w { 2.0 * M_PI * hz / SampleRate };
        for (size_t i = 0; i < tailMono.size(); i++) {
            const double win { 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(tailMono.size())) };
            sum += tailMono.at(i) * win * std::polar(1.0, -w * static_cast<double>(i));
        }
        return db(std::abs(sum) / static_cast<double>(tailMono.size()));
    };
    const double c4Db { toneDb(60) };
    const double e4Db { toneDb(64) };
    QVERIFY2(c4Db > e4Db + 20.0, (std::to_string(c4Db) + " vs " + std::to_string(e4Db)).c_str());

    // Releasing sostenuto damps note 60 normally
    device.processDeviceMidiCc(66, 0, 0);
    std::vector<double> released;
    renderDevice(device, 0.5, released);
    QVERIFY(db(rms(released, 0.35, 0.5)) < c4Db - 10.0);
}

void PianoSynthAcousticTest::test_device_silentHeldChord_shouldResonateSympathetically()
{
    const auto chordRingDb = [](bool keepChordHeld) {
        PianoSynthAcousticDevice device { "Piano" };
        for (int n : { 60, 64, 67 }) {
            device.processMidiNoteOn(static_cast<uint8_t>(n), 1);
        }
        if (!keepChordHeld) {
            for (int n : { 60, 64, 67 }) {
                device.processMidiNoteOff(static_cast<uint8_t>(n));
            }
        }
        std::vector<double> x;
        renderDevice(device, 0.25, x);

        // Strike C2 (fundamental 65.4 Hz, harmonics at 261.6 Hz, 327 Hz, 392 Hz), then release C2
        device.processMidiNoteOn(36, 110);
        renderDevice(device, 0.45, x);
        device.processMidiNoteOff(36);
        renderDevice(device, 0.3, x);

        std::vector<double> tailMono;
        std::vector<double> block(512 * 2);
        const auto frames { static_cast<uint32_t>(0.3 * SampleRate) };
        for (uint32_t done = 0; done < frames; done += 512) {
            std::ranges::fill(block, 0.0);
            AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
            device.processAudio(context);
            for (size_t i = 0; i < 512; i++) {
                tailMono.push_back(0.5 * (block.at(i * 2) + block.at(i * 2 + 1)));
            }
        }
        const double hz { noteHz(60) * std::exp2(ModalGrandString::stretchCents(60) / 1200.0) };
        std::complex<double> sum {};
        const double w { 2.0 * M_PI * hz / SampleRate };
        for (size_t i = 0; i < tailMono.size(); i++) {
            const double win { 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(tailMono.size())) };
            sum += tailMono.at(i) * win * std::polar(1.0, -w * static_cast<double>(i));
        }
        return db(std::abs(sum) / static_cast<double>(tailMono.size()));
    };

    const double heldRingDb { chordRingDb(true) };
    const double dryRingDb { chordRingDb(false) };
    QVERIFY2(heldRingDb > dryRingDb + 20.0, (std::to_string(heldRingDb) + " vs dry " + std::to_string(dryRingDb)).c_str());
}

void PianoSynthAcousticTest::test_string_softPedal_shouldIncreaseSlowTailRatio()
{
    const auto tailOverAttackDb = [](bool softPedal) {
        ModalGrandString string;
        string.setSampleRate(SampleRate);
        string.strike(60, 100.0f / 127.0f, noUnison(), softPedal);
        const auto x { renderString(string, 1.4) };
        return db(rms(x, 0.8, 1.3)) - db(rms(x, 0.01, 0.08));
    };
    const double softRatio { tailOverAttackDb(true) };
    const double normalRatio { tailOverAttackDb(false) };
    QVERIFY2(softRatio > normalRatio + 2.0, (std::to_string(softRatio) + " vs " + std::to_string(normalRatio)).c_str());
}

void PianoSynthAcousticTest::test_soundboard_feltTransient_shouldAddHighFrequencyArticulationOnTreble()
{
    const auto bandDb = [](double hardness) {
        PianoSoundboard sb;
        sb.setSampleRate(SampleRate);
        sb.setTuning(1.0, 1.0, 0.6);
        sb.knock(96, 1.0, hardness);
        constexpr int N { 720 }; // First 15 ms at 48 kHz
        std::vector<double> mono(N, 0.0);
        for (int i = 0; i < N; i++) {
            double l { 0.0 };
            double r { 0.0 };
            sb.process(0.0, 1.0, 0.0, l, r);
            mono.at(static_cast<size_t>(i)) = 0.5 * (l + r);
        }
        double energy { 0.0 };
        for (double hz = 3500.0; hz <= 7500.0; hz += 250.0) {
            std::complex<double> sum {};
            const double w { 2.0 * M_PI * hz / SampleRate };
            for (int i = 0; i < N; i++) {
                sum += mono.at(static_cast<size_t>(i)) * std::polar(1.0, -w * static_cast<double>(i));
            }
            const double mag { std::abs(sum) / static_cast<double>(N) };
            energy += mag * mag;
        }
        return db(std::sqrt(energy));
    };

    const double hardAttackDb { bandDb(0.9) };
    const double softAttackDb { bandDb(0.1) };
    QVERIFY2(hardAttackDb > softAttackDb + 8.0, (std::to_string(hardAttackDb) + " vs soft " + std::to_string(softAttackDb)).c_str());
}

void PianoSynthAcousticTest::test_string_bassFortissimo_shouldShowPitchGlide()
{
    const auto glideCents = [](float velocity) {
        ModalGrandString string;
        string.setSampleRate(SampleRate);
        auto settings { noUnison() };
        settings.stretch = 0.0f;
        string.strike(33, velocity, settings, false); // A1 = 55 Hz, 8th partial ~ 441 Hz
        const auto x { renderString(string, 0.65) };
        const double b { ModalGrandString::inharmonicity(33) };
        const double nominal8Hz { 8.0 * noteHz(33) * std::sqrt((1.0 + 64.0 * b) / (1.0 + b)) };

        const auto earlyBegin { static_cast<size_t>(0.005 * SampleRate) };
        const auto earlyEnd { static_cast<size_t>(0.105 * SampleRate) };
        const auto lateBegin { static_cast<size_t>(0.35 * SampleRate) };
        const auto lateEnd { static_cast<size_t>(0.60 * SampleRate) };

        const std::vector<double> earlySlice(x.begin() + static_cast<ptrdiff_t>(earlyBegin), x.begin() + static_cast<ptrdiff_t>(earlyEnd));
        const std::vector<double> lateSlice(x.begin() + static_cast<ptrdiff_t>(lateBegin), x.begin() + static_cast<ptrdiff_t>(lateEnd));
        const double earlyHz { peakHz(earlySlice, nominal8Hz) };
        const double lateHz { peakHz(lateSlice, nominal8Hz) };
        return 1200.0 * std::log2(earlyHz / lateHz);
    };

    const double ffGlide { glideCents(1.0f) };
    const double ppGlide { glideCents(0.2f) };
    QVERIFY2(ffGlide > 3.0, std::to_string(ffGlide).c_str());
    QVERIFY2(ffGlide > ppGlide + 2.5, (std::to_string(ffGlide) + " vs pp " + std::to_string(ppGlide)).c_str());
}

void PianoSynthAcousticTest::test_string_largeUnisonDetune_shouldNotProduceCoherentFlangerSweep()
{
    constexpr int NumFrames { 30 };
    constexpr int NumPartials { 10 };
    const auto winLen { static_cast<size_t>(0.030 * SampleRate) };
    const auto hop { static_cast<size_t>(0.020 * SampleRate) };
    const auto startOffset { static_cast<size_t>(0.020 * SampleRate) };
    std::vector<double> window(winLen, 0.0);
    for (size_t i = 0; i < winLen; i++) {
        window.at(i) = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(winLen));
    }

    const std::array<int, 3> notes { 60, 64, 67 };
    const std::array<float, 2> detunes { 0.7f, 1.0f };
    for (float det : detunes) {
        double corrSum { 0.0 };
        double beatRmsSum { 0.0 };
        for (int note : notes) {
            ModalGrandString string;
            string.setSampleRate(SampleRate);
            ModalGrandString::Settings settings;
            settings.detune = det;
            settings.stretch = 0.0f;
            string.strike(static_cast<uint8_t>(note), 0.8f, settings, false);
            const auto x { renderString(string, 0.70) };

            const double f0 { noteHz(note) };
            const double b { ModalGrandString::inharmonicity(note) };
            std::array<std::array<double, NumPartials>, NumFrames> env {};
            for (int fIdx = 0; fIdx < NumFrames; fIdx++) {
                const size_t base { startOffset + static_cast<size_t>(fIdx) * hop };
                for (int kIdx = 0; kIdx < NumPartials; kIdx++) {
                    const int k { kIdx + 1 };
                    const double fk { static_cast<double>(k) * f0 * std::sqrt((1.0 + b * k * k) / (1.0 + b)) };
                    const double w { 2.0 * M_PI * fk / SampleRate };
                    std::complex<double> sum {};
                    for (size_t j = 0; j < winLen; j++) {
                        sum += x.at(base + j) * window.at(j) * std::polar(1.0, -w * static_cast<double>(j));
                    }
                    env.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx)) = db(std::abs(sum) / static_cast<double>(winLen));
                }
            }

            // Linear detrend per partial across frames to isolate beat modulation from envelope decay
            std::array<std::array<double, NumPartials>, NumFrames> res {};
            const double tMean { 0.5 * static_cast<double>(NumFrames - 1) };
            double tVar { 0.0 };
            for (int fIdx = 0; fIdx < NumFrames; fIdx++) {
                const double dt { static_cast<double>(fIdx) - tMean };
                tVar += dt * dt;
            }
            double k1Min { 0.0 };
            double noteBeatRms { 0.0 };
            for (int kIdx = 0; kIdx < NumPartials; kIdx++) {
                double vMean { 0.0 };
                for (int fIdx = 0; fIdx < NumFrames; fIdx++) {
                    vMean += env.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx));
                }
                vMean /= static_cast<double>(NumFrames);
                double cov { 0.0 };
                for (int fIdx = 0; fIdx < NumFrames; fIdx++) {
                    cov += (static_cast<double>(fIdx) - tMean) * (env.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx)) - vMean);
                }
                const double slope { cov / tVar };
                double sqSum { 0.0 };
                for (int fIdx = 0; fIdx < NumFrames; fIdx++) {
                    const double r { env.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx)) - (vMean + slope * (static_cast<double>(fIdx) - tMean)) };
                    res.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx)) = r;
                    sqSum += r * r;
                    if (kIdx == 0) {
                        k1Min = std::min(k1Min, r);
                    }
                }
                if (kIdx < 8) {
                    noteBeatRms += std::sqrt(sqSum / static_cast<double>(NumFrames)) / 8.0;
                }
            }
            QVERIFY2(k1Min > -4.0, (std::to_string(note) + " det=" + std::to_string(det) + " k1Min=" + std::to_string(k1Min)).c_str());

            double noteAdjCorr { 0.0 };
            for (int kIdx = 1; kIdx < NumPartials - 1; kIdx++) {
                double num { 0.0 };
                double denA { 0.0 };
                double denB { 0.0 };
                for (int fIdx = 0; fIdx < NumFrames; fIdx++) {
                    const double a { res.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx)) };
                    const double c { res.at(static_cast<size_t>(fIdx)).at(static_cast<size_t>(kIdx + 1)) };
                    num += a * c;
                    denA += a * a;
                    denB += c * c;
                }
                const double den { std::sqrt(denA * denB) };
                if (den > 1.0e-9) {
                    noteAdjCorr += (num / den) / static_cast<double>(NumPartials - 2);
                }
            }
            QVERIFY2(noteAdjCorr < 0.25, (std::to_string(note) + " det=" + std::to_string(det) + " adjCorr=" + std::to_string(noteAdjCorr)).c_str());
            corrSum += noteAdjCorr / static_cast<double>(notes.size());
            beatRmsSum += noteBeatRms / static_cast<double>(notes.size());
        }
        QVERIFY2(corrSum < 0.18, (std::string("det=") + std::to_string(det) + " meanAdjCorr=" + std::to_string(corrSum)).c_str());
        if (det >= 0.99f) {
            QVERIFY2(beatRmsSum > 1.5, std::to_string(beatRmsSum).c_str());
        }
    }
}

void PianoSynthAcousticTest::test_device_repeatedStrikes_shouldVarySubtlyYetResetDeterministically()
{
    const auto playOne = [](PianoSynthAcousticDevice & device) {
        device.processMidiNoteOn(60, 100);
        std::vector<double> out(static_cast<size_t>(0.15 * SampleRate) * 2, 0.0);
        std::vector<double> block(512 * 2, 0.0);
        for (size_t done = 0; done < out.size(); done += block.size()) {
            std::ranges::fill(block, 0.0);
            const auto frames { static_cast<uint32_t>(std::min(block.size(), out.size() - done) / 2) };
            AudioContext context { std::span(block.data(), frames * 2), frames, static_cast<uint32_t>(SampleRate) };
            device.processAudio(context);
            std::copy_n(block.data(), frames * 2, out.data() + done);
        }
        device.processMidiNoteOff(60);
        return out;
    };

    PianoSynthAcousticDevice device { "Piano" };
    const auto first { playOne(device) };
    std::vector<double> drain;
    for (int step = 0; step < 50 && device.hasActiveAudio(); step++) {
        renderDevice(device, 0.2, drain);
    }
    const auto second { playOne(device) };

    double maxDiff { 0.0 };
    for (size_t i = 0; i < first.size(); i++) {
        maxDiff = std::max(maxDiff, std::abs(first.at(i) - second.at(i)));
    }
    QVERIFY2(maxDiff > 1.0e-4, std::to_string(maxDiff).c_str());

    const auto sliceRms = [](const std::vector<double> & buf) {
        double sum { 0.0 };
        for (double s : buf) {
            sum += s * s;
        }
        return std::sqrt(sum / static_cast<double>(buf.size()));
    };
    QVERIFY(std::abs(db(sliceRms(first)) - db(sliceRms(second))) < 1.0);

    device.resetAudio();
    const auto afterReset { playOne(device) };
    QCOMPARE(afterReset, first);
}

void PianoSynthAcousticTest::test_keyboard_peaks_shouldFollowTheRecording()
{
    double referenceMean = 0.0;
    double ownMean = 0.0;
    std::vector<double> own;
    for (auto && [note, reference] : ReferencePeaks) {
        PianoSynthAcousticDevice device { "Piano" };
        own.push_back(notePeakDb(device, note));
        referenceMean += reference / static_cast<double>(ReferencePeaks.size());
        ownMean += own.back() / static_cast<double>(ReferencePeaks.size());
    }
    for (size_t i = 0; i < ReferencePeaks.size(); i++) {
        const double error = (own.at(i) - ownMean) - (ReferencePeaks.at(i).second - referenceMean);
        QVERIFY2(std::abs(error) < 3.0, std::to_string(ReferencePeaks.at(i).first).c_str());
    }
}

void PianoSynthAcousticTest::test_presets_every_shouldPeakNearInit()
{
    double initPeak = 0.0;
    for (size_t i = 0; i < PianoSynthAcousticPresets::presets().size(); i++) {
        PianoSynthAcousticDevice device { "Piano" };
        device.loadPreset(static_cast<int>(i));
        const double level = notePeakDb(device, 60);
        if (i == 0) {
            initPeak = level;
        }
        const std::string msg { PianoSynthAcousticPresets::presets().at(i).name + " diff=" + std::to_string(level - initPeak) };
        QVERIFY2(std::abs(level - initPeak) < 1.5, msg.c_str());
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(piano_synth_acoustic_test, noteahead::PianoSynthAcousticTest)
