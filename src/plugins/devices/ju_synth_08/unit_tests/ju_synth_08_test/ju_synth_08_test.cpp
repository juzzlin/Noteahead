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

#include "ju_synth_08_test.hpp"
#include "../../../../../common/constants/audio_keys.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../ju_synth_08_device.hpp"
#include "../../ju_synth_08_keys.hpp"
#include "../../ju_synth_08_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"
#include <QRegularExpression>

#include <QBuffer>
#include <QSignalSpy>
#include <QTest>
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <utility>
#include <vector>

using namespace noteahead;

void JuSynth08Test::test_instantiation()
{
    JuSynth08Device synth { "Test JU Synth 08" };
    QCOMPARE(synth.name(), std::string("Test JU Synth 08"));
    QCOMPARE(synth.category(), Constants::NahdXml::xmlValueSynths().toStdString());
    QVERIFY(!synth.typeId().empty());
    QVERIFY(!synth.typeName().empty());
    QVERIFY(!synth.hasActiveAudio());
}

void JuSynth08Test::test_polyModeNoteOnAndOff()
{
    JuSynth08Device synth;
    synth.setSampleRate(44100.0);

    synth.processDeviceMidiNoteOn(60, 100);
    QVERIFY(synth.hasActiveAudio());

    std::vector<double> buffer(256 * 2, 0.0);
    AudioContext ctx {
        .buffer = buffer,
        .frameCount = 256,
        .sampleRate = 44100,
    };

    synth.processAudio(ctx);

    const double energy = std::accumulate(buffer.begin(), buffer.end(), 0.0, [](double sum, double val) {
        return sum + std::abs(val);
    });
    QVERIFY(energy > 0.001);

    synth.processDeviceMidiNoteOff(60);
}

void JuSynth08Test::test_soloModeLegatoGlide()
{
    const auto renderMono = [](JuSynth08Device & synth, size_t frames) {
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = static_cast<uint32_t>(frames), .sampleRate = 48000 };
        synth.processAudio(ctx);
        std::vector<double> mono(frames);
        for (size_t i = 0; i < frames; i++) {
            mono[i] = 0.5 * (buffer[i * 2] + buffer[i * 2 + 1]);
        }
        return mono;
    };
    const auto magAt = [](const std::vector<double> & mono, double hz) {
        double re = 0.0;
        double im = 0.0;
        for (size_t i = 0; i < mono.size(); i++) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(mono.size()));
            const double phase = 2.0 * M_PI * hz * static_cast<double>(i) / 48000.0;
            re += w * mono[i] * std::cos(phase);
            im += w * mono[i] * std::sin(phase);
        }
        return std::hypot(re, im);
    };

    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVoiceMode(static_cast<int>(JuSynth08Device::VoiceMode::Solo));
    synth.setVco1Waveform(static_cast<int>(JuSynth08Device::Vco1Waveform::Sine));
    synth.setVco2Level(0.0f);
    synth.setPortamento(0.7f);

    synth.processDeviceMidiNoteOn(48, 100);
    const auto initial = renderMono(synth, 12000);
    QVERIFY(magAt(initial, 130.8128) > 10.0 * magAt(initial, 261.6256));

    // Legato press C4 (261.63 Hz) while C3 (130.81 Hz) stays held
    synth.processDeviceMidiNoteOn(60, 100);
    const auto earlyGlide = renderMono(synth, 2400);
    QVERIFY(magAt(earlyGlide, 261.6256) < magAt(earlyGlide, 165.0));
    const auto settledUp = renderMono(synth, 48000);
    QVERIFY(magAt(settledUp, 261.6256) > 10.0 * magAt(settledUp, 130.8128));

    // Release C4: held-note stack should return smoothly back down to C3
    synth.processDeviceMidiNoteOff(60);
    const auto settledBack = renderMono(synth, 48000);
    QVERIFY(synth.hasActiveAudio());
    QVERIFY(magAt(settledBack, 130.8128) > 10.0 * magAt(settledBack, 261.6256));
}

void JuSynth08Test::test_unisonModeDetune()
{
    JuSynth08Device synth;
    synth.setSampleRate(44100.0);
    synth.setVoiceMode(static_cast<int>(JuSynth08Device::VoiceMode::Unison));
    synth.setUnisonDetune(0.5f);

    synth.processDeviceMidiNoteOn(60, 100);

    std::vector<double> buffer(256 * 2, 0.0);
    AudioContext ctx {
        .buffer = buffer,
        .frameCount = 256,
        .sampleRate = 44100,
    };
    synth.processAudio(ctx);

    const double energy = std::accumulate(buffer.begin(), buffer.end(), 0.0, [](double sum, double val) {
        return sum + std::abs(val);
    });
    QVERIFY(energy > 0.001);
}

void JuSynth08Test::test_vcfSlopeSwitching()
{
    const auto eighthHarmonic = [](JuSynth08Device::VcfSlope slope) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVco2Level(0.0f);
        synth.setLpfCutoff(0.45f);
        synth.setVcfSlope(static_cast<int>(slope));
        synth.processDeviceMidiNoteOn(60, 127);
        std::vector<double> buffer(16384 * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = 16384, .sampleRate = 48000 };
        synth.processAudio(ctx);
        double re = 0.0;
        double im = 0.0;
        for (size_t i = 4096; i < 16384; i++) {
            const double mono = 0.5 * (buffer[i * 2] + buffer[i * 2 + 1]);
            const double phase = 2.0 * M_PI * (261.6256 * 8.0) * static_cast<double>(i) / 48000.0;
            re += mono * std::cos(phase);
            im += mono * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    const double slope12 = eighthHarmonic(JuSynth08Device::VcfSlope::Slope12dB);
    const double slope24 = eighthHarmonic(JuSynth08Device::VcfSlope::Slope24dB);
    QVERIFY2(slope24 < 0.4 * slope12, qPrintable(QString { "24dB %1 vs 12dB %2" }.arg(slope24).arg(slope12)));
}

void JuSynth08Test::test_vco2HardSync()
{
    const auto vco1Fundamental = [](bool sync) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVco1Level(0.0f);
        synth.setVco2Level(1.0f);
        synth.setVco2CoarseTune(7);
        synth.setSync(sync);
        synth.processDeviceMidiNoteOn(60, 127);
        std::vector<double> buffer(16384 * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = 16384, .sampleRate = 48000 };
        synth.processAudio(ctx);
        double re = 0.0;
        double im = 0.0;
        for (size_t i = 4096; i < 16384; i++) {
            const double mono = 0.5 * (buffer[i * 2] + buffer[i * 2 + 1]);
            const double phase = 2.0 * M_PI * 261.6256 * static_cast<double>(i) / 48000.0;
            re += mono * std::cos(phase);
            im += mono * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    const double unsynced = vco1Fundamental(false);
    const double synced = vco1Fundamental(true);
    QVERIFY2(synced > 5.0 * unsynced + 1.0, qPrintable(QString { "synced %1 vs unsynced %2" }.arg(synced).arg(unsynced)));
}

void JuSynth08Test::test_crossModulationFm()
{
    const auto sidebandMagnitude = [](float crossMod) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVco1Waveform(static_cast<int>(JuSynth08Device::Vco1Waveform::Sine));
        synth.setVco1Level(1.0f);
        synth.setVco2Waveform(static_cast<int>(JuSynth08Device::Vco2Waveform::Triangle));
        synth.setVco2Level(0.0f);
        synth.setVco2CoarseTune(7);
        synth.setCrossMod(crossMod);
        synth.processDeviceMidiNoteOn(60, 127);
        std::vector<double> buffer(16384 * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = 16384, .sampleRate = 48000 };
        synth.processAudio(ctx);
        // Sideband near f1 + f2 (~261.6 + 392.0 = 653.6 Hz) under a Hann window to avoid fundamental leakage
        double re = 0.0;
        double im = 0.0;
        constexpr size_t from { 4096 };
        constexpr size_t to { 16384 };
        for (size_t i = from; i < to; i++) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i - from) / static_cast<double>(to - from));
            const double mono = 0.5 * (buffer[i * 2] + buffer[i * 2 + 1]);
            const double phase = 2.0 * M_PI * 653.6 * static_cast<double>(i) / 48000.0;
            re += w * mono * std::cos(phase);
            im += w * mono * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    const double dry = sidebandMagnitude(0.0f);
    const double fm = sidebandMagnitude(0.7f);
    QVERIFY2(fm > 10.0 * dry + 0.01, qPrintable(QString { "fm %1 vs dry %2" }.arg(fm).arg(dry)));
}

void JuSynth08Test::test_presetLoadingDoesNotDeadlock()
{
    JuSynth08Device synth;
    synth.setSampleRate(44100.0);

    QSignalSpy spy { &synth, &Device::dataChanged };

    const auto presetCount = static_cast<int>(JuSynth08Presets::presets().size());
    QVERIFY(presetCount > 0);

    for (int i = 0; i < presetCount; i++) {
        synth.loadPreset(i);
    }

    QCOMPARE(spy.count(), presetCount);
}

void JuSynth08Test::test_advanceIdle_shouldKeepTheLfoRunning()
{
    const auto ledAfterSilence = [](bool idle) {
        JuSynth08Device synth { "JU08" };
        const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
        constexpr uint32_t frames { 3000 };
        std::vector<double> silence(static_cast<size_t>(frames) * 2, 0.0);
        AudioContext context { .buffer = silence, .frameCount = frames, .sampleRate = rate };
        if (idle) {
            synth.advanceIdle(context);
        } else {
            synth.processAudio(context);
        }
        return synth.lfoLed(0);
    };
    const float rendered = ledAfterSilence(false);
    QVERIFY2(rendered > -0.99f, qPrintable(QString::number(rendered)));
    QVERIFY2(std::abs(ledAfterSilence(true) - rendered) < 1.0e-3f, qPrintable(QString::number(ledAfterSilence(true))));
}

namespace {

//! Holds @p note for @p seconds and returns the mono mix.
std::vector<double> renderHeldNote(JuSynth08Device & synth, uint8_t note, double seconds)
{
    constexpr uint32_t sampleRate { 48000 };
    constexpr size_t block { 256 };
    const auto blocks = static_cast<size_t>(seconds * sampleRate) / block;
    std::vector<double> mono;
    std::vector<double> buffer(block * 2);
    synth.processDeviceMidiNoteOn(note, 100);
    for (size_t i = 0; i < blocks; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext context { .buffer = buffer, .frameCount = block, .sampleRate = sampleRate };
        synth.processAudio(context);
        for (size_t frame = 0; frame < block; frame++) {
            mono.push_back(0.5 * (buffer[frame * 2] + buffer[frame * 2 + 1]));
        }
    }
    return mono;
}

double rms(const std::vector<double> & samples, size_t from, size_t to)
{
    double sum = 0.0;
    for (size_t i = from; i < to; i++) {
        sum += samples[i] * samples[i];
    }
    return std::sqrt(sum / static_cast<double>(to - from));
}

double peak(const std::vector<double> & samples)
{
    return std::ranges::max(samples, {}, [](double sample) { return std::abs(sample); });
}

//! Renders @p seconds and returns the left and right RMS.
std::pair<double, double> sideLevels(JuSynth08Device & synth, double seconds)
{
    const auto frames = static_cast<uint32_t>(seconds * 48000.0);
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    AudioContext context { .buffer = buffer, .frameCount = frames, .sampleRate = 48000 };
    synth.processAudio(context);
    double left = 0.0;
    double right = 0.0;
    for (size_t i = 0; i < frames; i++) {
        left += buffer[i * 2] * buffer[i * 2];
        right += buffer[i * 2 + 1] * buffer[i * 2 + 1];
    }
    return { std::sqrt(left / frames), std::sqrt(right / frames) };
}

//! Plays two notes one after the other and returns how far right of centre each sounded, in dB.
std::array<double, 2> successiveNoteBalance(JuSynth08Device::VoiceMode mode, float panSpread)
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVoiceMode(static_cast<int>(mode));
    synth.setPanSpread(panSpread);
    synth.setEnv2Release(0.0f);
    std::array<double, 2> balance {};
    for (auto && db : balance) {
        synth.processDeviceMidiNoteOn(60, 100);
        const auto [left, right] = sideLevels(synth, 0.2);
        db = 20.0 * std::log10(right / left);
        synth.processDeviceMidiNoteOff(60);
        sideLevels(synth, 0.2);
    }
    return balance;
}

//! Where the strongest partial within ten cents of @p hz sits, in cents from it, over the samples
//! from @p from to @p to.
double centsOff(const std::vector<double> & samples, size_t from, size_t to, double hz)
{
    const size_t count = to - from;
    double bestCents = 0.0;
    double bestMagnitude = 0.0;
    for (double cents = -10.0; cents <= 10.0; cents += 0.05) {
        const double probe = hz * std::exp2(cents / 1200.0);
        double re = 0.0;
        double im = 0.0;
        for (size_t i = 0; i < count; i++) {
            const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(count));
            const double phase = 2.0 * M_PI * probe * static_cast<double>(i) / 48000.0;
            re += window * samples[from + i] * std::cos(phase);
            im += window * samples[from + i] * std::sin(phase);
        }
        if (const double magnitude = std::hypot(re, im); magnitude > bestMagnitude) {
            bestMagnitude = magnitude;
            bestCents = cents;
        }
    }
    return bestCents;
}

//! How far a held C5 on VCO 1 alone wanders over four seconds, in cents from its lowest to its
//! highest, and the furthest it gets from concert pitch.
std::pair<double, double> wander(JuSynth08Device & synth)
{
    synth.setSampleRate(48000.0);
    synth.setVco2Level(0.0f);
    const auto mono = renderHeldNote(synth, 72, 4.0);
    constexpr size_t window { 12000 };
    double lowest = 100.0;
    double highest = -100.0;
    for (size_t from = 0; from + window <= mono.size(); from += window) {
        const double cents = centsOff(mono, from, from + window, 523.2511306);
        lowest = std::min(lowest, cents);
        highest = std::max(highest, cents);
    }
    return { highest - lowest, std::max(std::abs(lowest), std::abs(highest)) };
}

} // namespace

void JuSynth08Test::test_unisonNoteOn_shouldNotSpikeOnTheAttack()
{
    // Eight detuned voices started in step summed to a spike some 35 dB over the note they settle into
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVoiceMode(static_cast<int>(JuSynth08Device::VoiceMode::Unison));
    synth.setUnisonDetune(0.2f);
    const auto mono = renderHeldNote(synth, 48, 1.0);
    const double crest = std::abs(peak(mono)) / rms(mono, mono.size() / 2, mono.size());
    QVERIFY2(crest < 4.0, qPrintable(QString::number(crest)));
}

void JuSynth08Test::test_envMod_closedEnvelope_shouldLeaveTheCutoffAtTheKnob()
{
    // The envelope opens the filter from where the knob is: once it has decayed to nothing the
    // voice sounds as it does with no env mod at all, not two octaves darker
    const auto sustainedRms = [](float envMod) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setLpfCutoff(0.5f);
        synth.setEnvMod(envMod);
        synth.setEnv1Attack(0.0f);
        synth.setEnv1Decay(0.0f);
        synth.setEnv1Sustain(0.0f);
        const auto mono = renderHeldNote(synth, 48, 1.0);
        return rms(mono, mono.size() / 2, mono.size());
    };
    const double db = 20.0 * std::log10(sustainedRms(0.5f) / sustainedRms(0.0f));
    QVERIFY2(std::abs(db) < 1.0, qPrintable(QString::number(db)));
}

void JuSynth08Test::test_presets_heldNote_shouldBeAudibleAndUnclipped()
{
    const auto & presets = JuSynth08Presets::presets();
    for (size_t i = 0; i < presets.size(); i++) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.loadPreset(static_cast<int>(i));
        const double db = 20.0 * std::log10(std::abs(peak(renderHeldNote(synth, 60, 1.0))));
        QVERIFY2(db > -40.0 && db < -3.0, qPrintable(QString::fromStdString(presets[i].name) + ": " + QString::number(db)));
    }
}

void JuSynth08Test::test_initPreset_heldNote_shouldPlayAtConcertPitch()
{
    // Both bipolar controls sit at half travel after a reset. Read as unipolar, that put the pitch
    // envelope at +12 semitones and VCO 2 25 cents sharp on every preset.
    JuSynth08Device synth { "p" };
    synth.loadPreset(0);
    const auto mono = renderHeldNote(synth, 69, 2.0);
    const size_t from = mono.size() / 2;
    size_t rises = 0;
    for (size_t i = from + 1; i < mono.size(); i++) {
        rises += mono[i - 1] < 0.0 && mono[i] >= 0.0;
    }
    const double hz = static_cast<double>(rises) * 48000.0 / static_cast<double>(mono.size() - from);
    QVERIFY2(std::abs(hz - 440.0) < 2.0, qPrintable(QString::number(hz)));
}

void JuSynth08Test::test_oscillatorDrift_zero_shouldHoldThePitch()
{
    JuSynth08Device synth;
    const auto [spread, furthest] = wander(synth);
    QVERIFY2(spread < 0.2, qPrintable(QString::number(spread)));
    QVERIFY2(furthest < 0.2, qPrintable(QString::number(furthest)));
}

void JuSynth08Test::test_oscillatorDrift_full_shouldWanderAFewCents()
{
    JuSynth08Device synth;
    synth.setOscillatorDrift(1.0f);
    const auto [spread, furthest] = wander(synth);
    QVERIFY2(spread > 2.0, qPrintable(QString::number(spread)));
    QVERIFY2(furthest < 5.5, qPrintable(QString::number(furthest)));
}

void JuSynth08Test::test_oscillatorInstability_full_shouldWanderAFewCents()
{
    JuSynth08Device synth;
    synth.setOscillatorInstability(1.0f);
    const auto [spread, furthest] = wander(synth);
    QVERIFY2(spread > 2.0, qPrintable(QString::number(spread)));
    QVERIFY2(furthest < 3.5, qPrintable(QString::number(furthest)));
}

void JuSynth08Test::test_oscillatorInstability_full_shouldBeatTheTwoVcos()
{
    // The two VCOs at one pitch sum to a level that never moves, until each wanders on its own
    const auto levelSpread = [](float instability) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setOscillatorInstability(instability);
        const auto mono = renderHeldNote(synth, 60, 4.0);
        double lowest = 1.0;
        double highest = 0.0;
        for (size_t from = 24000; from + 4800 <= mono.size(); from += 4800) {
            const double level = rms(mono, from, from + 4800);
            lowest = std::min(lowest, level);
            highest = std::max(highest, level);
        }
        return 20.0 * std::log10(highest / lowest);
    };
    const double steady = levelSpread(0.0f);
    QVERIFY2(steady < 0.1, qPrintable(QString::number(steady)));
    const double beating = levelSpread(1.0f);
    QVERIFY2(beating > 1.0, qPrintable(QString::number(beating)));
}

void JuSynth08Test::test_oscillatorDrift_afterReset_shouldRenderTheSame()
{
    // As on the Synth: a bounce is repeatable, whatever was played before it
    const auto configure = [](JuSynth08Device & synth) {
        synth.setSampleRate(48000.0);
        synth.setOscillatorDrift(1.0f);
        synth.setOscillatorInstability(1.0f);
        synth.setVoiceTolerance(1.0f);
    };
    JuSynth08Device synth;
    configure(synth);
    const auto first = renderHeldNote(synth, 60, 1.0);
    synth.resetAudio();
    QVERIFY(renderHeldNote(synth, 60, 1.0) == first);
    JuSynth08Device other;
    configure(other);
    QVERIFY(renderHeldNote(other, 60, 1.0) == first);
}

void JuSynth08Test::test_voiceTolerance_full_shouldTuneTheVoicesApart()
{
    // C5 on the first voice alone, then on the second with C#4 holding the first: no partial of
    // C#4 comes within ten cents of C5
    const auto offsets = [](float tolerance) {
        std::array<double, 2> cents {};
        for (size_t slot = 0; slot < cents.size(); slot++) {
            JuSynth08Device synth;
            synth.setSampleRate(48000.0);
            synth.setVco2Level(0.0f);
            synth.setVoiceTolerance(tolerance);
            if (slot == 1) {
                synth.processDeviceMidiNoteOn(61, 100);
            }
            const auto mono = renderHeldNote(synth, 72, 0.5);
            cents[slot] = centsOff(mono, mono.size() / 4, mono.size(), 523.2511306);
        }
        return cents;
    };
    const auto exact = offsets(0.0f);
    QVERIFY2(std::abs(exact[0]) < 0.2 && std::abs(exact[1]) < 0.2, qPrintable(QString::number(exact[0]) + " " + QString::number(exact[1])));
    const auto apart = offsets(1.0f);
    QVERIFY2(std::abs(apart[0] - apart[1]) > 2.0, qPrintable(QString::number(apart[0]) + " " + QString::number(apart[1])));
    QVERIFY2(std::abs(apart[0]) < 5.5 && std::abs(apart[1]) < 5.5, qPrintable(QString::number(apart[0]) + " " + QString::number(apart[1])));
}

void JuSynth08Test::test_panSpread_zero_shouldBeCentredInEveryMode()
{
    for (auto && mode : { JuSynth08Device::VoiceMode::Poly, JuSynth08Device::VoiceMode::Solo, JuSynth08Device::VoiceMode::Unison }) {
        for (auto && db : successiveNoteBalance(mode, 0.0f)) {
            QVERIFY2(std::abs(db) < 0.01, qPrintable(QString::number(db)));
        }
    }
}

void JuSynth08Test::test_panSpread_poly_shouldAlternateSuccessiveNotes()
{
    // One note at a time took the first voice every time, which sat in the middle
    const auto balance = successiveNoteBalance(JuSynth08Device::VoiceMode::Poly, 1.0f);
    QVERIFY2(balance[0] < -10.0 && balance[1] > 10.0, qPrintable(QString::number(balance[0]) + " " + QString::number(balance[1])));
}

void JuSynth08Test::test_panSpread_solo_shouldAlternateSuccessiveNotes()
{
    const auto balance = successiveNoteBalance(JuSynth08Device::VoiceMode::Solo, 1.0f);
    QVERIFY2(balance[0] < -10.0 && balance[1] > 10.0, qPrintable(QString::number(balance[0]) + " " + QString::number(balance[1])));
}

void JuSynth08Test::test_panSpread_solo_legato_shouldKeepTheSide()
{
    // A legato note is the same note moving, so it stays where it started
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVoiceMode(static_cast<int>(JuSynth08Device::VoiceMode::Solo));
    synth.setPanSpread(1.0f);
    synth.processDeviceMidiNoteOn(60, 100);
    sideLevels(synth, 0.1);
    synth.processDeviceMidiNoteOn(64, 100);
    const auto [left, right] = sideLevels(synth, 0.2);
    QVERIFY2(left > 3.0 * right, qPrintable(QString::number(left) + " " + QString::number(right)));
}

void JuSynth08Test::test_panSpread_unison_shouldWidenTheStack()
{
    // The stack stays balanced, but its voices move apart: the difference of the sides grows
    const auto width = [](float panSpread) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVoiceMode(static_cast<int>(JuSynth08Device::VoiceMode::Unison));
        synth.setUnisonDetune(0.5f);
        synth.setPanSpread(panSpread);
        synth.processDeviceMidiNoteOn(48, 100);
        constexpr uint32_t frames { 48000 };
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { .buffer = buffer, .frameCount = frames, .sampleRate = 48000 };
        synth.processAudio(context);
        double mid = 0.0;
        double side = 0.0;
        for (size_t i = 0; i < frames; i++) {
            mid += std::pow(buffer[i * 2] + buffer[i * 2 + 1], 2.0);
            side += std::pow(buffer[i * 2] - buffer[i * 2 + 1], 2.0);
        }
        return std::sqrt(side / mid);
    };
    QVERIFY2(width(0.0f) < 1.0e-6, qPrintable(QString::number(width(0.0f))));
    QVERIFY2(width(1.0f) > 0.3, qPrintable(QString::number(width(1.0f))));
}

void JuSynth08Test::test_panSpread_changed_shouldMoveTheHeldNote()
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setPanSpread(0.0f);
    synth.processDeviceMidiNoteOn(60, 100);
    sideLevels(synth, 0.1);
    synth.setPanSpread(1.0f);
    const auto [left, right] = sideLevels(synth, 0.2);
    QVERIFY2(left > 3.0 * right, qPrintable(QString::number(left) + " " + QString::number(right)));
}

void JuSynth08Test::test_xmlSerialization()
{
    JuSynth08Device synth { "JuSynth08Source" };
    synth.setVcfSlope(static_cast<int>(JuSynth08Device::VcfSlope::Slope12dB));
    synth.setCrossMod(0.65f);
    synth.setUnisonDetune(0.42f);
    synth.setOscillatorDrift(0.35f);
    synth.setOscillatorInstability(0.45f);
    synth.setVoiceTolerance(0.55f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        synth.serializeToXml(writer);
    }

    JuSynth08Device restored { "JuSynth08Restored" };
    NahdXmlReader reader { xml };
    QVERIFY(reader.readNextStartElement());
    QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());
    restored.deserializeFromXml(reader);

    QCOMPARE(restored.vcfSlope(), static_cast<int>(JuSynth08Device::VcfSlope::Slope12dB));
    QCOMPARE(restored.crossMod(), 0.65f);
    QCOMPARE(restored.unisonDetune(), 0.42f);
    QCOMPARE(restored.oscillatorDrift(), 0.35f);
    QCOMPARE(restored.oscillatorInstability(), 0.45f);
    QCOMPARE(restored.voiceTolerance(), 0.55f);
}

void JuSynth08Test::test_octave_shouldShiftByItsOwnOctavesOnly()
{
    // The Device shifts the note before the synth sees it, so an octave up plays A3 as A4
    JuSynth08Device synth;
    synth.setOctave(1);
    constexpr uint32_t sampleRate { 48000 };
    constexpr size_t block { 256 };
    std::vector<double> mono;
    std::vector<double> buffer(block * 2);
    synth.processMidiNoteOn(57, 100);
    for (size_t i = 0; i < 64; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext context { .buffer = buffer, .frameCount = block, .sampleRate = sampleRate };
        synth.processAudio(context);
        for (size_t frame = 0; frame < block; frame++) {
            mono.push_back(0.5 * (buffer[frame * 2] + buffer[frame * 2 + 1]));
        }
    }
    const auto magnitudeAt = [&mono](double hz) {
        double re = 0.0;
        double im = 0.0;
        for (size_t i = mono.size() / 2; i < mono.size(); i++) {
            const double phase = 2.0 * M_PI * hz * static_cast<double>(i) / sampleRate;
            re += mono[i] * std::cos(phase);
            im += mono[i] * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    // A4's fundamental is there: with the octave applied twice the lowest partial is at 880 Hz
    QVERIFY2(magnitudeAt(440.0) > magnitudeAt(880.0) * 0.3, qPrintable(QString::number(magnitudeAt(440.0)) + " vs " + QString::number(magnitudeAt(880.0))));
}

void JuSynth08Test::test_hasActiveAudio_delayOn_shouldGoIdleAfterTheTail()
{
    // The delay level alone kept the synth busy for good, so it never went idle with the delay on
    JuSynth08Device synth;
    synth.setDelayLevel(0.5f);
    synth.processDeviceMidiNoteOn(60, 100);
    const auto renderSeconds = [&synth](double seconds) {
        for (int block = 0; block < static_cast<int>(seconds * 48000 / 256); block++) {
            std::vector<double> buffer(256 * 2, 0.0);
            AudioContext context { std::span(buffer.data(), buffer.size()), 256, 48000 };
            synth.processAudio(context);
        }
    };
    renderSeconds(0.5);
    synth.processDeviceMidiNoteOff(60);
    renderSeconds(20.0);
    QVERIFY(!synth.hasActiveAudio());
}

void JuSynth08Test::test_hpfCutoff_zeroIsTrueBypass_andRaisedThinsBass()
{
    const auto fundamental = [](float hpf) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVco2Level(0.0f);
        synth.setHpfCutoff(hpf);
        const auto mono = renderHeldNote(synth, 36, 0.5);
        double re = 0.0;
        double im = 0.0;
        for (size_t i = mono.size() / 4; i < mono.size(); i++) {
            const double phase = 2.0 * M_PI * 65.4064 * static_cast<double>(i) / 48000.0;
            re += mono[i] * std::cos(phase);
            im += mono[i] * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    const double bypass = fundamental(0.0f);
    const double active = fundamental(0.4f);
    const double raised = fundamental(0.7f);
    QVERIFY2(active < 0.7 * bypass, qPrintable(QString { "active %1 vs bypass %2" }.arg(active).arg(bypass)));
    QVERIFY2(raised < 0.2 * bypass, qPrintable(QString { "raised %1 vs bypass %2" }.arg(raised).arg(bypass)));
}

void JuSynth08Test::test_oversampleFactor_4x_shouldRenderCleanly()
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVco2Level(0.0f);
    synth.processDeviceMidiNoteOn(69, 100);
    std::vector<double> mono;
    for (int b = 0; b < 40; b++) {
        std::vector<double> buffer(256 * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = 256, .sampleRate = 48000, .oversampleFactor = 4 };
        synth.processAudio(ctx);
        for (size_t i = 0; i < 256; i++) {
            const double sample = 0.5 * (buffer[i * 2] + buffer[i * 2 + 1]);
            QVERIFY(std::isfinite(sample));
            mono.push_back(sample);
        }
    }
    QVERIFY(rms(mono, mono.size() / 4, mono.size()) > 0.01);
    QVERIFY(std::abs(peak(mono)) < 1.0);
    QVERIFY(std::abs(centsOff(mono, mono.size() / 4, mono.size(), 440.0)) < 2.0);
}

void JuSynth08Test::test_lfoWaveform_noiseShouldDifferFromSampleAndHold()
{
    const auto collectLfoSteps = [](int waveformIndex) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setLfoWaveform(waveformIndex);
        synth.setLfoRate(0.75f);
        std::vector<float> trace;
        for (int b = 0; b < 200; b++) {
            std::vector<double> silence(64 * 2, 0.0);
            AudioContext ctx { .buffer = silence, .frameCount = 64, .sampleRate = 48000 };
            synth.processAudio(ctx);
            trace.push_back(synth.lfoLed(0));
        }
        return trace;
    };

    const auto sh = collectLfoSteps(4);
    const auto noise = collectLfoSteps(5);
    double shDiffs = 0.0;
    double noiseDiffs = 0.0;
    int shChanges = 0;
    int noiseChanges = 0;
    for (size_t i = 1; i < sh.size(); i++) {
        if (std::abs(sh[i] - sh[i - 1]) > 1.0e-5f) {
            shChanges++;
            shDiffs += std::abs(sh[i] - sh[i - 1]);
        }
        if (std::abs(noise[i] - noise[i - 1]) > 1.0e-5f) {
            noiseChanges++;
            noiseDiffs += std::abs(noise[i] - noise[i - 1]);
        }
    }
    QVERIFY(noiseChanges > shChanges * 4);
    QVERIFY(shDiffs > 0.0 || noiseDiffs > 0.0);
}

void JuSynth08Test::test_voiceStealing_andRetrigger_shouldNotClick()
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setEnv2Attack(0.0f);
    for (uint8_t n = 48; n < 56; n++) {
        synth.processDeviceMidiNoteOn(n, 100);
    }
    sideLevels(synth, 0.1);
    synth.processDeviceMidiNoteOff(48);
    sideLevels(synth, 0.02);

    // Triggering 9th note steals oldest released voice (48), then retriggering note 49 preserves phase/filter continuity.
    synth.processDeviceMidiNoteOn(60, 100);
    synth.processDeviceMidiNoteOff(60);
    std::vector<double> buffer(256 * 2, 0.0);
    AudioContext ctx { .buffer = buffer, .frameCount = 256, .sampleRate = 48000 };
    synth.processAudio(ctx);
    const double tailSample = buffer[buffer.size() - 2];

    synth.processDeviceMidiNoteOn(60, 100);
    std::fill(buffer.begin(), buffer.end(), 0.0);
    synth.processAudio(ctx);
    QVERIFY2(std::abs(buffer[0] - tailSample) < 0.15, qPrintable(QString::number(std::abs(buffer[0] - tailSample))));
}

void JuSynth08Test::test_vco2CoarseTune_shouldShiftBySemitones()
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVco1Level(0.0f);
    synth.setVco2Level(1.0f);
    synth.setVco2CoarseTune(12);
    const auto mono = renderHeldNote(synth, 60, 0.5);
    QVERIFY2(std::abs(centsOff(mono, mono.size() / 4, mono.size(), 523.2511306)) < 2.0,
             qPrintable(QString::number(centsOff(mono, mono.size() / 4, mono.size(), 523.2511306))));
}

void JuSynth08Test::test_vcfEnvSource_env2_shouldModulateFilter()
{
    const auto sustainedRms = [](int envSource) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVcaMode(static_cast<int>(JuSynth08Device::VcaMode::Gate));
        synth.setLpfCutoff(0.2f);
        synth.setEnvMod(0.7f);
        synth.setVcfEnvSource(envSource);
        synth.setEnv1Attack(0.0f);
        synth.setEnv1Decay(0.0f);
        synth.setEnv1Sustain(0.0f);
        synth.setEnv2Attack(0.0f);
        synth.setEnv2Sustain(1.0f);
        const auto mono = renderHeldNote(synth, 60, 0.5);
        return rms(mono, mono.size() / 2, mono.size());
    };
    const double fromEnv1 = sustainedRms(0);
    const double fromEnv2 = sustainedRms(1);
    QVERIFY2(fromEnv2 > 3.0 * fromEnv1, qPrintable(QString { "env2 %1 vs env1 %2" }.arg(fromEnv2).arg(fromEnv1)));
}

void JuSynth08Test::test_delayTimeSweep_shouldStaySmoothAndProduceEchoes()
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setDelayTime(0.05f);
    synth.setDelayFeedback(0.5f);
    synth.setDelayLevel(0.7f);
    synth.setEnv2Release(0.0f);

    synth.processDeviceMidiNoteOn(60, 100);
    sideLevels(synth, 0.1);
    synth.processDeviceMidiNoteOff(60);

    // Sweep delay time while audio echoes circulate and ensure zero hard discontinuity
    double prevL = 0.0;
    double maxStep = 0.0;
    double echoEnergy = 0.0;
    for (int block = 0; block < 20; block++) {
        synth.setDelayTime(0.05f + 0.02f * static_cast<float>(block));
        std::vector<double> buffer(256 * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = 256, .sampleRate = 48000 };
        synth.processAudio(ctx);
        for (size_t i = 0; i < 256; i++) {
            const double sample = buffer[i * 2];
            if (block > 0 || i > 0) {
                maxStep = std::max(maxStep, std::abs(sample - prevL));
            }
            prevL = sample;
            if (block >= 5) {
                echoEnergy += sample * sample;
            }
        }
    }
    QVERIFY2(maxStep < 0.25, qPrintable(QString::number(maxStep)));
    QVERIFY2(echoEnergy > 1.0e-4, qPrintable(QString::number(echoEnergy)));
}

void JuSynth08Test::test_bipolarDisplays_shouldRestAtCentre()
{
    const JuSynth08Device synth;
    namespace C = Constants::NahdXml;
    for (const auto & key : { C::xmlKeyPitchEnvDepth(), C::xmlKeyVco2FineTune() }) {
        const auto param = synth.parameter(key.toStdString());
        QVERIFY(param.has_value());
        const auto & display = param->get().display();
        QVERIFY(display.has_value());
        QCOMPARE(display->mapping, ParameterDisplay::Mapping::Bipolar);
        QCOMPARE(display->rest, ParameterDisplay::Rest::Centre);
        QVERIFY(std::abs(display->restPosition() - 0.5) < 1.0e-9);
        QVERIFY(std::abs(display->toUnits(0.5)) < 1.0e-9);
        QVERIFY(std::abs(display->toUnits(0.0) - display->min) < 1.0e-9);
        QVERIFY(std::abs(display->toUnits(1.0) - display->max) < 1.0e-9);
    }
}

void JuSynth08Test::test_polyPortamento_shouldGlideFromPreviousNote()
{
    JuSynth08Device synth;
    synth.setSampleRate(48000.0);
    synth.setVoiceMode(static_cast<int>(JuSynth08Device::VoiceMode::Poly));
    synth.setVco2Level(0.0f);
    synth.setPortamento(0.5f);

    synth.processDeviceMidiNoteOn(48, 100);
    sideLevels(synth, 0.2);
    synth.processDeviceMidiNoteOff(48);

    synth.processDeviceMidiNoteOn(60, 100);
    const auto gliding = renderHeldNote(synth, 60, 0.05);
    double reLow = 0.0;
    double imLow = 0.0;
    double reHigh = 0.0;
    double imHigh = 0.0;
    for (size_t i = 0; i < gliding.size(); i++) {
        const double phaseLow = 2.0 * M_PI * 130.8128 * static_cast<double>(i) / 48000.0;
        const double phaseHigh = 2.0 * M_PI * 261.6256 * static_cast<double>(i) / 48000.0;
        reLow += gliding[i] * std::cos(phaseLow);
        imLow += gliding[i] * std::sin(phaseLow);
        reHigh += gliding[i] * std::cos(phaseHigh);
        imHigh += gliding[i] * std::sin(phaseHigh);
    }
    QVERIFY(std::hypot(reLow, imLow) > std::hypot(reHigh, imHigh));

    const auto settled = renderHeldNote(synth, 60, 1.5);
    QVERIFY(std::abs(centsOff(settled, settled.size() / 2, settled.size(), 261.6256)) < 2.0);
}

void JuSynth08Test::test_envKeyFollow_shouldShortenHigherNotes()
{
    const auto decayRatio = [](uint8_t note) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setEnv2KeyFollow(true);
        synth.setEnv2Attack(0.0f);
        synth.setEnv2Decay(0.45f);
        synth.setEnv2Sustain(0.0f);
        const auto mono = renderHeldNote(synth, note, 0.3);
        const double earlyRms = rms(mono, 0, mono.size() / 4);
        const double lateRms = rms(mono, mono.size() / 2, mono.size());
        return lateRms / std::max(1.0e-9, earlyRms);
    };
    const double lowRatio = decayRatio(36);
    const double highRatio = decayRatio(84);
    QVERIFY2(lowRatio > 3.0 * highRatio, qPrintable(QString { "low %1 vs high %2" }.arg(lowRatio).arg(highRatio)));
}

void JuSynth08Test::test_filterVelocitySensitivity_shouldBrightenLouderNotes()
{
    const auto fourthHarmonic = [](uint8_t velocity) {
        JuSynth08Device synth;
        synth.setSampleRate(48000.0);
        synth.setVco2Level(0.0f);
        synth.setLpfCutoff(0.35f);
        synth.setFilterVelocitySensitivity(1.0f);
        synth.processDeviceMidiNoteOn(60, velocity);
        std::vector<double> buffer(16384 * 2, 0.0);
        AudioContext ctx { .buffer = buffer, .frameCount = 16384, .sampleRate = 48000 };
        synth.processAudio(ctx);
        double re = 0.0;
        double im = 0.0;
        for (size_t i = 4096; i < 16384; i++) {
            const double mono = 0.5 * (buffer[i * 2] + buffer[i * 2 + 1]);
            const double phase = 2.0 * M_PI * (261.6256 * 4.0) * static_cast<double>(i) / 48000.0;
            re += mono * std::cos(phase);
            im += mono * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    const double soft = fourthHarmonic(30);
    const double loud = fourthHarmonic(127);
    QVERIFY2(loud > 3.0 * soft, qPrintable(QString { "soft %1 vs loud %2" }.arg(soft).arg(loud)));
}

void JuSynth08Test::test_envLink_shouldInitializeMirrorRenderAndSerialize()
{
    namespace C = Constants::NahdXml;

    JuSynth08Device synth { "JU-08" };
    synth.setSampleRate(48000);
    QCOMPARE(synth.envLink(), false);

    synth.setEnv2Attack(0.15f);
    synth.setEnv2Decay(0.42f);
    synth.setEnv2Sustain(0.60f);
    synth.setEnv2Release(0.35f);
    synth.setEnv2KeyFollow(true);
    synth.setEnv1Attack(0.80f);
    synth.setEnv1Decay(0.10f);
    synth.setEnv1Sustain(0.05f);
    synth.setEnv1Release(0.90f);
    synth.setEnv1KeyFollow(false);

    synth.setEnvLink(true);
    QCOMPARE(synth.envLink(), true);
    QVERIFY(std::abs(synth.env1Attack() - 0.15f) < 0.001f);
    QVERIFY(std::abs(synth.env1Decay() - 0.42f) < 0.001f);
    QVERIFY(std::abs(synth.env1Sustain() - 0.60f) < 0.001f);
    QVERIFY(std::abs(synth.env1Release() - 0.35f) < 0.001f);
    QCOMPARE(synth.env1KeyFollow(), true);

    synth.setEnv2Decay(0.28f);
    synth.setEnv2KeyFollow(false);
    QVERIFY(std::abs(synth.env1Decay() - 0.28f) < 0.001f);
    QCOMPARE(synth.env1KeyFollow(), false);

    JuSynth08Device ref { "Ref" };
    ref.setSampleRate(48000);
    ref.setEnv2Attack(0.15f);
    ref.setEnv2Decay(0.28f);
    ref.setEnv2Sustain(0.60f);
    ref.setEnv2Release(0.35f);
    ref.setEnv2KeyFollow(false);
    ref.setEnv1Attack(0.15f);
    ref.setEnv1Decay(0.28f);
    ref.setEnv1Sustain(0.60f);
    ref.setEnv1Release(0.35f);
    ref.setEnv1KeyFollow(false);

    std::vector<double> linkedBuf(1024 * 2, 0.0);
    std::vector<double> refBuf(1024 * 2, 0.0);
    AudioContext linkedCtx { .buffer = linkedBuf, .frameCount = 1024, .sampleRate = 48000 };
    AudioContext refCtx { .buffer = refBuf, .frameCount = 1024, .sampleRate = 48000 };
    synth.processMidiNoteOn(60, 110);
    ref.processMidiNoteOn(60, 110);
    synth.processAudio(linkedCtx);
    ref.processAudio(refCtx);
    for (size_t i = 0; i < linkedBuf.size(); i++) {
        QVERIFY(std::abs(linkedBuf[i] - refBuf[i]) < 1.0e-9);
    }

    QString xml;
    {
        NahdXmlWriter writer { xml };
        synth.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != C::xmlKeyDevice()) {
    }
    JuSynth08Device restored { "Restored" };
    restored.deserializeFromXml(reader);
    QCOMPARE(restored.envLink(), true);

    QString legacyXml { xml };
    legacyXml.remove(QRegularExpression { R"(\s*<Parameter\s+name="envLink"[^>]*/>\s*\n?)" });
    NahdXmlReader legacyReader { legacyXml };
    while (legacyReader.readNextStartElement() && legacyReader.name() != C::xmlKeyDevice()) {
    }
    JuSynth08Device legacy { "Legacy" };
    legacy.deserializeFromXml(legacyReader);
    QCOMPARE(legacy.envLink(), false);

    synth.setEnvLink(false);
    QVERIFY(std::abs(synth.env1Decay() - 0.28f) < 0.001f);
    synth.setEnv2Decay(0.88f);
    QVERIFY(std::abs(synth.env1Decay() - 0.28f) < 0.001f);
}

NOTEAHEAD_GUILESS_TEST_MAIN(ju_synth_08_test, JuSynth08Test)
