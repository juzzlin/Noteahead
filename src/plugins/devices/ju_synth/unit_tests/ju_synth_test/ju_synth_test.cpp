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

#include "ju_synth_test.hpp"

#include "../../../../../common/constants/audio_keys.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../ju_synth_device.hpp"
#include "../../ju_synth_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <span>
#include <utility>
#include <vector>

namespace noteahead {

namespace {

constexpr uint32_t SampleRate { 48000 };
constexpr double MiddleC { 261.6255653 };

//! Plays a note, lets it settle, and returns the next 8192 frames, interleaved.
std::vector<double> render(JuSynthDevice & synth, uint8_t note = 60, size_t frames = 8192)
{
    synth.processMidiNoteOn(note, 127);
    std::vector<double> warmUp(2048 * 2, 0.0);
    AudioContext warmUpContext { std::span(warmUp.data(), warmUp.size()), 2048, SampleRate };
    synth.processAudio(warmUpContext);

    std::vector<double> buffer(frames * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frames), SampleRate };
    synth.processAudio(context);
    return buffer;
}

//! Magnitude at one frequency in the left channel of an interleaved buffer, by correlation under a
//! Hann window, so that a strong note nearby does not leak into the one being measured.
double magnitudeAt(const std::vector<double> & buffer, double hz)
{
    const size_t frames = buffer.size() / 2;
    double re = 0.0;
    double im = 0.0;
    for (size_t i = 0; i < frames; i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(frames));
        const double phase = 2.0 * M_PI * hz * static_cast<double>(i) / SampleRate;
        re += window * buffer[i * 2] * std::cos(phase);
        im += window * buffer[i * 2] * std::sin(phase);
    }
    return std::hypot(re, im) / static_cast<double>(frames);
}

//! RMS of one side of an interleaved buffer, 0 left and 1 right.
double sideRms(const std::vector<double> & buffer, size_t side)
{
    double sum = 0.0;
    for (size_t i = side; i < buffer.size(); i += 2) {
        sum += buffer[i] * buffer[i];
    }
    return std::sqrt(sum / static_cast<double>(buffer.size() / 2));
}

std::vector<double> renderFrames(JuSynthDevice & synth, size_t frames)
{
    std::vector<double> buffer(frames * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frames), SampleRate };
    synth.processAudio(context);
    return buffer;
}

double rms(const std::vector<double> & buffer)
{
    double sum = 0.0;
    for (auto && sample : buffer) {
        sum += sample * sample;
    }
    return std::sqrt(sum / static_cast<double>(buffer.size()));
}

//! Where the strongest partial within ten cents of @p hz sits, in cents from it, over the frames
//! from @p from to @p to of the left channel.
double centsOff(const std::vector<double> & buffer, size_t from, size_t to, double hz)
{
    const size_t frames = to - from;
    double bestCents = 0.0;
    double bestMagnitude = 0.0;
    for (double cents = -10.0; cents <= 10.0; cents += 0.05) {
        const double probe = hz * std::exp2(cents / 1200.0);
        double re = 0.0;
        double im = 0.0;
        for (size_t i = 0; i < frames; i++) {
            const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(frames));
            const double phase = 2.0 * M_PI * probe * static_cast<double>(i) / SampleRate;
            re += window * buffer[(from + i) * 2] * std::cos(phase);
            im += window * buffer[(from + i) * 2] * std::sin(phase);
        }
        if (const double magnitude = std::hypot(re, im); magnitude > bestMagnitude) {
            bestMagnitude = magnitude;
            bestCents = cents;
        }
    }
    return bestCents;
}

//! How far a held C5 wanders over four seconds, in cents from its lowest to its highest, and the
//! furthest it gets from concert pitch.
std::pair<double, double> wander(JuSynthDevice & synth)
{
    synth.processMidiNoteOn(72, 127);
    const auto buffer = renderFrames(synth, SampleRate * 4);
    constexpr size_t window { SampleRate / 4 };
    double lowest = 100.0;
    double highest = -100.0;
    for (size_t from = 0; from + window <= SampleRate * 4; from += window) {
        const double cents = centsOff(buffer, from, from + window, MiddleC * 2.0);
        lowest = std::min(lowest, cents);
        highest = std::max(highest, cents);
    }
    return { highest - lowest, std::max(std::abs(lowest), std::abs(highest)) };
}

} // namespace

void JuSynthTest::test_portamento_poly_shouldGlideFromThePreviousNote()
{
    // Six notes, each on a voice of its own, then a seventh that lands back on the first voice. It
    // has to glide in from the sixth note, A4, not from the C4 that voice played last.
    JuSynthDevice synth { "Test" };
    synth.setSampleRate(SampleRate);
    synth.setPortamento(0.5f);
    synth.setRelease(0.0f);
    for (uint8_t note : { 60, 62, 64, 65, 67, 69 }) {
        synth.processMidiNoteOn(note, 127);
        renderFrames(synth, 4800);
        synth.processMidiNoteOff(note);
        renderFrames(synth, 4800);
    }
    synth.processMidiNoteOn(72, 127);
    const auto buffer = renderFrames(synth, 960);

    // Rising zero crossings over the first 20 ms, past the few samples of latency
    std::vector<double> crossings;
    for (size_t i = 49; i < 960; i++) {
        const double a = buffer[(i - 1) * 2];
        const double b = buffer[i * 2];
        if (a < 0.0 && b >= 0.0) {
            crossings.push_back(static_cast<double>(i - 1) + a / (a - b));
        }
    }
    QVERIFY(crossings.size() > 2);
    const double hz = static_cast<double>(crossings.size() - 1) * SampleRate / (crossings.back() - crossings.front());
    QVERIFY2(hz > 420.0 && hz < 530.0, qPrintable(QString::number(hz)));
}

void JuSynthTest::test_noteOn_default_shouldPlayTheNotePitch()
{
    JuSynthDevice synth { "JU" };
    const auto buffer = render(synth);
    QVERIFY(rms(buffer) > 1.0e-3);
    // A saw at 8': the fundamental is the note, and stronger than anything half an octave off it
    QVERIFY(magnitudeAt(buffer, MiddleC) > 4.0 * magnitudeAt(buffer, MiddleC * std::sqrt(2.0)));
}

void JuSynthTest::test_range_16Feet_shouldPlayAnOctaveDown()
{
    JuSynthDevice synth { "JU" };
    synth.setRange(0);
    const auto buffer = render(synth);
    QVERIFY(magnitudeAt(buffer, MiddleC / 2.0) > 4.0 * magnitudeAt(buffer, MiddleC * 0.75));
}

void JuSynthTest::test_subLevel_shouldAddAnOctaveBelow()
{
    JuSynthDevice withoutSub { "JU" };
    const auto dry = render(withoutSub);

    JuSynthDevice withSub { "JU" };
    withSub.setSubLevel(1.0f);
    const auto sub = render(withSub);

    QVERIFY(magnitudeAt(dry, MiddleC / 2.0) < 1.0e-3);
    QVERIFY2(magnitudeAt(sub, MiddleC / 2.0) > 10.0 * magnitudeAt(dry, MiddleC / 2.0) + 1.0e-3,
             qPrintable(QString { "dry %1, with sub %2" }.arg(magnitudeAt(dry, MiddleC / 2.0)).arg(magnitudeAt(sub, MiddleC / 2.0))));
}

void JuSynthTest::test_pulseWidth_narrowed_shouldAddEvenHarmonics()
{
    // A square has no even harmonics; a narrow pulse has plenty
    const auto secondHarmonicShare = [](float pulseWidth) {
        JuSynthDevice synth { "JU" };
        synth.setSawEnabled(false);
        synth.setPulseEnabled(true);
        synth.setPwmSource(JuSynthDevice::PwmSource::Manual);
        synth.setPulseWidth(pulseWidth);
        const auto buffer = render(synth);
        return magnitudeAt(buffer, MiddleC * 2.0) / magnitudeAt(buffer, MiddleC);
    };
    const double square = secondHarmonicShare(0.0f);
    const double narrow = secondHarmonicShare(0.8f);
    QVERIFY2(square < 0.05, qPrintable(QString::number(square)));
    QVERIFY2(narrow > 0.3, qPrintable(QString::number(narrow)));
}

void JuSynthTest::test_lpfCutoff_lowered_shouldDarkenTheTone()
{
    const auto eighthHarmonic = [](float cutoff) {
        JuSynthDevice synth { "JU" };
        synth.setLpfCutoff(cutoff);
        return magnitudeAt(render(synth), MiddleC * 8.0);
    };
    // About 500 Hz against wide open
    QVERIFY(eighthHarmonic(0.47f) < 0.1 * eighthHarmonic(1.0f));
}

void JuSynthTest::test_lpfResonance_shouldBoostAroundTheCutoff()
{
    // Cutoff on the fourth harmonic, about 1050 Hz
    const auto fourthHarmonic = [](float resonance) {
        JuSynthDevice synth { "JU" };
        synth.setLpfCutoff(0.573f);
        synth.setLpfResonance(resonance);
        return magnitudeAt(render(synth), MiddleC * 4.0);
    };
    QVERIFY2(fourthHarmonic(0.8f) > 2.0 * fourthHarmonic(0.0f), qPrintable(QString { "%1 vs %2" }.arg(fourthHarmonic(0.8f)).arg(fourthHarmonic(0.0f))));
}

void JuSynthTest::test_hpfCutoff_raised_shouldThinTheBass()
{
    const auto fundamental = [](float hpf) {
        JuSynthDevice synth { "JU" };
        synth.setHpfCutoff(hpf);
        return magnitudeAt(render(synth), MiddleC);
    };
    // About 2 kHz
    QVERIFY(fundamental(0.67f) < 0.25 * fundamental(0.0f));
}

void JuSynthTest::test_chorusMode_off_shouldBeMono()
{
    JuSynthDevice synth { "JU" };
    const auto buffer = render(synth);
    for (size_t i = 0; i < buffer.size(); i += 2) {
        QCOMPARE(buffer[i], buffer[i + 1]);
    }
}

void JuSynthTest::test_chorusMode_on_shouldSpreadTheSides()
{
    for (auto && mode : { JunoChorus::Mode::I, JunoChorus::Mode::II, JunoChorus::Mode::Both }) {
        JuSynthDevice synth { "JU" };
        synth.setChorusMode(mode);
        const auto buffer = render(synth);
        double difference = 0.0;
        for (size_t i = 0; i < buffer.size(); i += 2) {
            difference += std::abs(buffer[i] - buffer[i + 1]);
        }
        QVERIFY(difference / (static_cast<double>(buffer.size()) / 2.0) > 0.1 * rms(buffer));
    }
}

void JuSynthTest::test_voices_seventhNote_shouldStealTheOldest()
{
    // Six notes held and a seventh: the first one goes, the rest keep sounding. Spread out, so
    // that no note sits close enough to another to be mistaken for it.
    JuSynthDevice synth { "JU" };
    for (auto && note : { 48, 52, 55, 59, 62, 65 }) {
        synth.processMidiNoteOn(static_cast<uint8_t>(note), 127);
    }
    synth.processMidiNoteOn(72, 127);
    std::vector<double> buffer(8192 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 8192, SampleRate };
    synth.processAudio(context);

    const auto noteHz = [](int note) { return 440.0 * std::exp2((note - 69) / 12.0); };
    QVERIFY(magnitudeAt(buffer, noteHz(72)) > 1.0e-3);
    QVERIFY(magnitudeAt(buffer, noteHz(65)) > 1.0e-3);
    QVERIFY2(magnitudeAt(buffer, noteHz(48)) < 0.05 * magnitudeAt(buffer, noteHz(52)),
             qPrintable(QString { "48: %1, 52: %2" }.arg(magnitudeAt(buffer, noteHz(48))).arg(magnitudeAt(buffer, noteHz(52)))));
}

void JuSynthTest::test_panSpread_zero_shouldBeMono()
{
    JuSynthDevice synth { "JU" };
    for (auto && note : { 48, 55, 60 }) {
        synth.processMidiNoteOn(static_cast<uint8_t>(note), 127);
    }
    const auto buffer = renderFrames(synth, 8192);
    for (size_t i = 0; i < buffer.size(); i += 2) {
        QVERIFY(std::abs(buffer[i] - buffer[i + 1]) < 1.0e-9);
    }
}

void JuSynthTest::test_panSpread_full_shouldAlternateSides()
{
    // Two notes one after the other, the first let go before the second: each takes the next voice,
    // so they come out on opposite sides rather than both on the first voice's
    JuSynthDevice synth { "JU" };
    synth.setPanSpread(1.0f);
    synth.processMidiNoteOn(60, 127);
    const auto first = renderFrames(synth, 8192);
    synth.processMidiNoteOff(60);
    renderFrames(synth, 48000);
    QVERIFY(!synth.hasActiveAudio());
    synth.processMidiNoteOn(64, 127);
    const auto second = renderFrames(synth, 8192);

    QVERIFY2(sideRms(first, 0) > 10.0 * sideRms(first, 1), qPrintable(QString { "%1 vs %2" }.arg(sideRms(first, 0)).arg(sideRms(first, 1))));
    QVERIFY2(sideRms(second, 1) > 10.0 * sideRms(second, 0), qPrintable(QString { "%1 vs %2" }.arg(sideRms(second, 1)).arg(sideRms(second, 0))));
}

void JuSynthTest::test_panSpread_full_shouldKeepTheChordBalanced()
{
    JuSynthDevice synth { "JU" };
    synth.setPanSpread(1.0f);
    for (auto && note : { 48, 52, 55, 59, 62, 65 }) {
        synth.processMidiNoteOn(static_cast<uint8_t>(note), 127);
    }
    renderFrames(synth, 4096);
    const auto buffer = renderFrames(synth, 16384);
    const double balanceDb = 20.0 * std::log10(sideRms(buffer, 0) / sideRms(buffer, 1));
    QVERIFY2(std::abs(balanceDb) < 0.5, qPrintable(QString::number(balanceDb)));
}

void JuSynthTest::test_vcaMode_gate_shouldIgnoreTheEnvelope()
{
    const auto level = [](JuSynthDevice::VcaMode mode) {
        JuSynthDevice synth { "JU" };
        synth.setSustain(0.0f);
        synth.setDecay(0.1f);
        synth.setVcaMode(mode);
        return rms(render(synth, 60, 16384));
    };
    // With no sustain the envelope has died away; the gate holds the note at full level
    QVERIFY(level(JuSynthDevice::VcaMode::Envelope) < 0.01 * level(JuSynthDevice::VcaMode::Gate));
}

void JuSynthTest::test_settings_shouldRoundTrip()
{
    JuSynthDevice out { "JU" };
    out.setLfoRate(0.3f);
    out.setLfoDelay(0.4f);
    out.setRange(2);
    out.setPitchLfoDepth(0.2f);
    out.setPulseWidth(0.6f);
    out.setPwmSource(JuSynthDevice::PwmSource::Envelope);
    out.setSawEnabled(false);
    out.setPulseEnabled(true);
    out.setSubLevel(0.7f);
    out.setNoiseLevel(0.1f);
    out.setHpfCutoff(0.2f);
    out.setLpfCutoff(0.4f);
    out.setLpfResonance(0.5f);
    out.setEnvInverted(true);
    out.setEnvMod(0.3f);
    out.setFilterLfoDepth(0.25f);
    out.setKeyTrack(0.8f);
    out.setVcaMode(JuSynthDevice::VcaMode::Gate);
    out.setVelocitySensitivity(0.6f);
    out.setAttack(0.1f);
    out.setDecay(0.2f);
    out.setSustain(0.3f);
    out.setRelease(0.4f);
    out.setChorusMode(JunoChorus::Mode::Both);
    out.setPortamento(0.5f);
    out.setPitchBendRange(7);
    out.setPanSpread(0.8f);
    out.setOscillatorDrift(0.35f);
    out.setVoiceTolerance(0.45f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    JuSynthDevice in { "JU" };
    in.deserializeFromXml(reader);

    const auto near = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    QVERIFY(near(in.lfoRate(), 0.3f));
    QVERIFY(near(in.lfoDelay(), 0.4f));
    QCOMPARE(in.range(), 2);
    QVERIFY(near(in.pitchLfoDepth(), 0.2f));
    QVERIFY(near(in.pulseWidth(), 0.6f));
    QCOMPARE(in.pwmSource(), JuSynthDevice::PwmSource::Envelope);
    QCOMPARE(in.sawEnabled(), false);
    QCOMPARE(in.pulseEnabled(), true);
    QVERIFY(near(in.subLevel(), 0.7f));
    QVERIFY(near(in.noiseLevel(), 0.1f));
    QVERIFY(near(in.hpfCutoff(), 0.2f));
    QVERIFY(near(in.lpfCutoff(), 0.4f));
    QVERIFY(near(in.lpfResonance(), 0.5f));
    QCOMPARE(in.envInverted(), true);
    QVERIFY(near(in.envMod(), 0.3f));
    QVERIFY(near(in.filterLfoDepth(), 0.25f));
    QVERIFY(near(in.keyTrack(), 0.8f));
    QCOMPARE(in.vcaMode(), JuSynthDevice::VcaMode::Gate);
    QVERIFY(near(in.velocitySensitivity(), 0.6f));
    QVERIFY(near(in.attack(), 0.1f));
    QVERIFY(near(in.decay(), 0.2f));
    QVERIFY(near(in.sustain(), 0.3f));
    QVERIFY(near(in.release(), 0.4f));
    QCOMPARE(in.chorusMode(), JunoChorus::Mode::Both);
    QVERIFY(near(in.portamento(), 0.5f));
    QCOMPARE(in.pitchBendRange(), 7);
    QVERIFY(near(in.panSpread(), 0.8f));
    QVERIFY(near(in.oscillatorDrift(), 0.35f));
    QVERIFY(near(in.voiceTolerance(), 0.45f));
}

void JuSynthTest::test_oscillatorDrift_zero_shouldHoldThePitch()
{
    JuSynthDevice synth { "JU" };
    const auto [spread, furthest] = wander(synth);
    QVERIFY2(spread < 0.2, qPrintable(QString::number(spread)));
    QVERIFY2(furthest < 0.2, qPrintable(QString::number(furthest)));
}

void JuSynthTest::test_oscillatorDrift_full_shouldWanderAFewCents()
{
    JuSynthDevice synth { "JU" };
    synth.setOscillatorDrift(1.0f);
    const auto [spread, furthest] = wander(synth);
    QVERIFY2(spread > 2.0, qPrintable(QString::number(spread)));
    QVERIFY2(furthest < 5.5, qPrintable(QString::number(furthest)));
}

void JuSynthTest::test_oscillatorDrift_afterReset_shouldRenderTheSame()
{
    // As on the Synth: a bounce is repeatable, whatever was played before it
    const auto play = [](JuSynthDevice & synth) {
        synth.processMidiNoteOn(60, 127);
        synth.processMidiNoteOn(64, 127);
        return renderFrames(synth, SampleRate);
    };
    JuSynthDevice synth { "JU" };
    synth.setOscillatorDrift(1.0f);
    synth.setVoiceTolerance(1.0f);
    const auto first = play(synth);
    synth.resetAudio();
    QVERIFY(play(synth) == first);
    JuSynthDevice other { "JU" };
    other.setOscillatorDrift(1.0f);
    other.setVoiceTolerance(1.0f);
    QVERIFY(play(other) == first);
}

void JuSynthTest::test_voiceTolerance_full_shouldTuneTheVoicesApart()
{
    // The same note on the first voice and then on the second, which the allocation takes next
    const auto offsets = [](float tolerance) {
        JuSynthDevice synth { "JU" };
        synth.setVoiceTolerance(tolerance);
        synth.setRelease(0.0f);
        std::array<double, 2> cents {};
        for (auto && offset : cents) {
            synth.processMidiNoteOn(72, 127);
            const auto buffer = renderFrames(synth, SampleRate / 2);
            offset = centsOff(buffer, SampleRate / 8, SampleRate / 2, MiddleC * 2.0);
            synth.processMidiNoteOff(72);
            renderFrames(synth, SampleRate / 10);
        }
        return cents;
    };
    const auto exact = offsets(0.0f);
    QVERIFY2(std::abs(exact[0]) < 0.2 && std::abs(exact[1]) < 0.2, qPrintable(QString::number(exact[0]) + " " + QString::number(exact[1])));
    const auto apart = offsets(1.0f);
    QVERIFY2(std::abs(apart[0] - apart[1]) > 2.0, qPrintable(QString::number(apart[0]) + " " + QString::number(apart[1])));
    QVERIFY2(std::abs(apart[0]) < 5.5 && std::abs(apart[1]) < 5.5, qPrintable(QString::number(apart[0]) + " " + QString::number(apart[1])));
}

void JuSynthTest::test_presets_shouldAllLoadAndBeNamedOnce()
{
    const auto & presets = JuSynthPresets::presets();
    QVERIFY(presets.size() > 10);
    QCOMPARE(presets.front().name, std::string { "Init" });

    std::set<std::string> names;
    for (int i = 0; i < static_cast<int>(presets.size()); i++) {
        const auto & preset = presets.at(static_cast<size_t>(i));
        QVERIFY2(names.insert(preset.name).second, preset.name.c_str());

        // Every key a preset names has to be a parameter, or it silently does nothing
        JuSynthDevice synth { "JU" };
        for (auto && [key, value] : preset.parameters) {
            QVERIFY2(synth.parameter(key).has_value(), (preset.name + ": " + key).c_str());
        }
        synth.loadPreset(i);
        QVERIFY2(rms(render(synth)) > 1.0e-4, preset.name.c_str());
    }
}

void JuSynthTest::test_programChange_shouldLoadThePreset()
{
    JuSynthDevice synth { "JU" };
    synth.processMidiProgramChange(1, 0);
    QCOMPARE(synth.chorusMode(), JunoChorus::Mode::II);
}

void JuSynthTest::test_automatableParameters_shouldOfferTheMainControls()
{
    const JuSynthDevice synth { "JU" };
    std::set<std::string> automatable;
    for (auto && entry : synth.automatableParameters()) {
        automatable.insert(entry.key);
    }
    namespace C = Constants::NahdXml;
    for (auto && key : { C::xmlKeyLpfCutoff(), C::xmlKeyLpfResonance(), C::xmlKeyHpfCutoff(), C::xmlKeyEnvMod(), C::xmlKeyPulseWidth(), C::xmlKeyLfoRate(), C::xmlKeyPanSpread() }) {
        QVERIFY2(automatable.contains(key.toStdString()), qPrintable(key));
    }
}

void JuSynthTest::test_advanceIdle_shouldKeepTheLfoRunning()
{
    // The engine skips a silent device, and the LFO has to go on running through it as the Juno's does
    const auto ledAfterSilence = [](bool idle) {
        JuSynthDevice synth { "JU" };
        const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
        constexpr uint32_t frames { 3000 };
        std::vector<double> silence(static_cast<size_t>(frames) * 2, 0.0);
        AudioContext context { std::span(silence.data(), silence.size()), frames, rate };
        if (idle) {
            synth.advanceIdle(context);
        } else {
            synth.processAudio(context);
        }
        return synth.lfoLed(0);
    };
    const float rendered = ledAfterSilence(false);
    QVERIFY2(rendered > -0.99f, qPrintable(QString::number(rendered)));
    QVERIFY2(std::abs(ledAfterSilence(true) - rendered) < 1.0e-4f, qPrintable(QString::number(ledAfterSilence(true))));
}

void JuSynthTest::test_noteOn_velocityZero_shouldReleaseTheNote()
{
    JuSynthDevice synth { "JU" };
    synth.setRelease(0.0f);
    synth.processMidiNoteOn(60, 100);
    renderFrames(synth, 1024);
    QVERIFY(synth.hasActiveAudio());

    synth.processMidiNoteOn(60, 0);
    renderFrames(synth, 48000);
    QVERIFY(!synth.hasActiveAudio());
}

void JuSynthTest::test_hasActiveAudio_chorusTail_shouldStayActiveThenGoIdle()
{
    JuSynthDevice synth { "JU" };
    synth.setChorusMode(JunoChorus::Mode::I);
    synth.setRelease(0.0f);
    synth.processMidiNoteOn(60, 100);
    renderFrames(synth, 1024);
    synth.processMidiNoteOff(60);

    // Release is 2 ms, so the voice finishes well within 2000 frames while the 100 ms chorus tail remains active.
    renderFrames(synth, 2000);
    QVERIFY(synth.hasActiveAudio());

    renderFrames(synth, 6000);
    QVERIFY(!synth.hasActiveAudio());
}

void JuSynthTest::test_envInverted_shouldCloseFilterOnAttack()
{
    const auto fourthHarmonic = [](bool inverted) {
        JuSynthDevice synth { "JU" };
        synth.setLpfCutoff(0.7f);
        synth.setEnvMod(0.6f);
        synth.setEnvInverted(inverted);
        synth.setAttack(0.0f);
        synth.setDecay(0.5f);
        synth.setSustain(1.0f);
        return magnitudeAt(render(synth), MiddleC * 4.0);
    };
    const double opened = fourthHarmonic(false);
    const double closed = fourthHarmonic(true);
    QVERIFY2(closed < 0.1 * opened, qPrintable(QString { "%1 vs %2" }.arg(closed).arg(opened)));
}

void JuSynthTest::test_pwmSource_lfoAndEnvelope_shouldModulatePulse()
{
    {
        JuSynthDevice synth { "JU" };
        synth.setSawEnabled(false);
        synth.setPulseEnabled(true);
        synth.setPwmSource(JuSynthDevice::PwmSource::Lfo);
        synth.setPulseWidth(0.9f);
        synth.setLfoRate(0.75f);
        synth.processMidiNoteOn(60, 127);
        const auto a = renderFrames(synth, 4096);
        const auto b = renderFrames(synth, 4096);
        const double ratioA = magnitudeAt(a, MiddleC * 2.0) / std::max(1.0e-9, magnitudeAt(a, MiddleC));
        const double ratioB = magnitudeAt(b, MiddleC * 2.0) / std::max(1.0e-9, magnitudeAt(b, MiddleC));
        QVERIFY2(std::abs(ratioA - ratioB) > 0.05, qPrintable(QString { "%1 vs %2" }.arg(ratioA).arg(ratioB)));
    }
    {
        JuSynthDevice synth { "JU" };
        synth.setSawEnabled(false);
        synth.setPulseEnabled(true);
        synth.setPwmSource(JuSynthDevice::PwmSource::Envelope);
        synth.setPulseWidth(0.9f);
        synth.setAttack(0.5f);
        synth.setDecay(0.0f);
        synth.setSustain(1.0f);
        synth.processMidiNoteOn(60, 127);
        const auto early = renderFrames(synth, 4096);
        renderFrames(synth, 48000);
        const auto late = renderFrames(synth, 8192);
        const double ratioEarly = magnitudeAt(early, MiddleC * 2.0) / std::max(1.0e-9, magnitudeAt(early, MiddleC));
        const double ratioLate = magnitudeAt(late, MiddleC * 2.0) / std::max(1.0e-9, magnitudeAt(late, MiddleC));
        QVERIFY2(ratioLate > ratioEarly + 0.15, qPrintable(QString { "%1 vs %2" }.arg(ratioEarly).arg(ratioLate)));
    }
}

void JuSynthTest::test_lfoDelay_shouldHoldModulationBeforeFadingIn()
{
    JuSynthDevice synth { "JU" };
    synth.setLfoRate(0.8f);
    synth.setLfoDelay(1.0f);
    synth.setPitchLfoDepth(0.5f);
    synth.processMidiNoteOn(69, 127);

    // Inside the 1.5 s silent hold: pitch must remain steady
    const auto held = renderFrames(synth, SampleRate);
    double maxEarlySpread = 0.0;
    for (size_t from = 0; from + 6000 <= held.size() / 2; from += 6000) {
        maxEarlySpread = std::max(maxEarlySpread, std::abs(centsOff(held, from, from + 6000, 440.0)));
    }
    QVERIFY2(maxEarlySpread < 0.3, qPrintable(QString::number(maxEarlySpread)));

    // Skip through the fade-in to 3.0 s
    renderFrames(synth, SampleRate * 2);
    const auto active = renderFrames(synth, SampleRate);
    double lowest = 100.0;
    double highest = -100.0;
    for (size_t from = 0; from + 6000 <= active.size() / 2; from += 6000) {
        const double c = centsOff(active, from, from + 6000, 440.0);
        lowest = std::min(lowest, c);
        highest = std::max(highest, c);
    }
    QVERIFY2(highest - lowest > 5.0, qPrintable(QString { "%1..%2" }.arg(lowest).arg(highest)));
}

void JuSynthTest::test_midiCc_shouldAutomateLpfAndHpfCutoff()
{
    JuSynthDevice synth { "JU" };
    const auto baseline = render(synth);
    const double openFourth = magnitudeAt(baseline, MiddleC * 4.0);
    const double openFund = magnitudeAt(baseline, MiddleC);

    synth.processMidiCc(static_cast<uint8_t>(MidiCcMapping::Controller::SoundController5), 32, 0);
    const double darkenedFourth = magnitudeAt(render(synth), MiddleC * 4.0);
    QVERIFY2(darkenedFourth < 0.15 * openFourth, qPrintable(QString { "%1 vs %2" }.arg(darkenedFourth).arg(openFourth)));

    synth.processMidiCc(static_cast<uint8_t>(MidiCcMapping::Controller::SoundController5), 127, 0);
    synth.processMidiCc(static_cast<uint8_t>(MidiCcMapping::Controller::GeneralPurpose6), 100, 0);
    const double thinnedFund = magnitudeAt(render(synth), MiddleC);
    QVERIFY2(thinnedFund < 0.25 * openFund, qPrintable(QString { "%1 vs %2" }.arg(thinnedFund).arg(openFund)));
}

void JuSynthTest::test_keyTrack_shouldBrightenHigherNotes()
{
    const auto fourthHarmonicC5 = [](float keyTrack) {
        JuSynthDevice synth { "JU" };
        synth.setLpfCutoff(0.35f);
        synth.setKeyTrack(keyTrack);
        return magnitudeAt(render(synth, 72), MiddleC * 2.0 * 4.0);
    };
    const double untracked = fourthHarmonicC5(0.0f);
    const double tracked = fourthHarmonicC5(1.0f);
    QVERIFY2(tracked > 2.5 * untracked, qPrintable(QString { "%1 vs %2" }.arg(tracked).arg(untracked)));
}

void JuSynthTest::test_panSpread_changedWhileHeld_shouldMoveTheNote()
{
    JuSynthDevice synth { "JU" };
    synth.setPanSpread(0.0f);
    synth.processMidiNoteOn(60, 127);
    const auto centred = renderFrames(synth, 8192);
    QVERIFY(std::abs(sideRms(centred, 0) - sideRms(centred, 1)) < 1.0e-6);

    synth.setPanSpread(1.0f);
    const auto panned = renderFrames(synth, 8192);
    QVERIFY2(sideRms(panned, 0) > 10.0 * sideRms(panned, 1), qPrintable(QString { "%1 vs %2" }.arg(sideRms(panned, 0)).arg(sideRms(panned, 1))));
}

void JuSynthTest::test_filterVelocitySensitivity_shouldBrightenLouderNotes()
{
    const auto fourthHarmonic = [](uint8_t velocity) {
        JuSynthDevice synth { "JU" };
        synth.setLpfCutoff(0.35f);
        synth.setFilterVelocitySensitivity(1.0f);
        synth.processMidiNoteOn(60, velocity);
        renderFrames(synth, 2048);
        return magnitudeAt(renderFrames(synth, 8192), MiddleC * 4.0);
    };
    const double soft = fourthHarmonic(30);
    const double loud = fourthHarmonic(127);
    QVERIFY2(loud > 3.0 * soft, qPrintable(QString { "%1 vs %2" }.arg(soft).arg(loud)));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(ju_synth_test, noteahead::JuSynthTest)
