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

#include "kick_909_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/ui_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/drum/kick_909_engine.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../../../../view/controllers/drum_hit_waveform_model.hpp"
#include "../../kick_909_device.hpp"
#include "../../kick_909_dialog_model.hpp"
#include "../../kick_909_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <optional>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

constexpr double SampleRate = 44100.0;

std::vector<double> render(Kick909Engine & engine, double seconds, float velocity = 1.0f)
{
    engine.setSampleRate(SampleRate);
    engine.trigger(velocity);
    std::vector<double> out;
    for (size_t i = 0; i < static_cast<size_t>(seconds * SampleRate); i++) {
        out.push_back(static_cast<double>(engine.nextSample()));
    }
    return out;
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
    return crossings.size() < 2 ? 0.0 : SampleRate * static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
}

double peak(const std::vector<double> & x, size_t from = 0, size_t to = SIZE_MAX)
{
    double p = 0.0;
    for (size_t i = from; i < std::min(to, x.size()); i++) {
        p = std::max(p, std::abs(x.at(i)));
    }
    return p;
}

//! Seconds until the signal last reaches 40 dB under its peak
double decaySeconds(const std::vector<double> & x)
{
    const double floor = peak(x) * 0.01;
    for (size_t i = x.size(); i > 0; i--) {
        if (std::abs(x.at(i - 1)) > floor) {
            return static_cast<double>(i) / SampleRate;
        }
    }
    return 0.0;
}

std::vector<double> renderDevice(Kick909Device & device, double seconds, uint8_t note = 36, std::optional<double> noteOffAt = {})
{
    device.processDeviceMidiNoteOn(note, 127);
    const auto frames = static_cast<uint32_t>(seconds * SampleRate);
    std::vector<double> left;
    std::vector<double> block(512 * 2);
    for (uint32_t done = 0; done < frames; done += 512) {
        if (noteOffAt && done >= static_cast<uint32_t>(*noteOffAt * SampleRate)) {
            device.processDeviceMidiNoteOff(note);
            noteOffAt.reset();
        }
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            left.push_back(block.at(i * 2));
        }
    }
    return left;
}

} // namespace

void Kick909Test::test_engine_init_shouldSettleAtTheRd9Pitch()
{
    // An RD-9 with every knob at noon is still 2 Hz above it at 300 ms, its sweep is that long
    Kick909Engine engine;
    engine.setAttack(0.0f);
    engine.setDecay(1.0f);
    const auto hit = render(engine, 0.8);
    QVERIFY2(std::abs(pitchHz(hit, 0.35, 0.7) - Kick909Engine::DefaultPitchHz) < 2.0, qPrintable(QString::number(pitchHz(hit, 0.35, 0.7))));
}

void Kick909Test::test_engine_sweep_shouldStartAsTheRd9Does()
{
    // Without Attack's noise, which crosses zero as well
    Kick909Engine engine;
    engine.setAttack(0.0f);
    const auto hit = render(engine, 0.1);
    // The RD-9 at noon: 290 Hz over its first cycle after the click, 270 Hz over the next
    const double start = pitchHz(hit, 0.003, 0.012);
    QVERIFY2(start > 250.0 && start < 300.0, qPrintable(QString::number(start)));
}

void Kick909Test::test_engine_tune_shouldLengthenTheSweep()
{
    // The 909 recordings at 20 to 30 ms: about 70 Hz at Tune 0, 150 Hz at Tune 10, around noon
    // scaled to the RD-9's own
    Kick909Engine low;
    low.setTune(0.0f);
    low.setAttack(0.0f);
    Kick909Engine high;
    high.setTune(1.0f);
    high.setAttack(0.0f);
    const double lowHz = pitchHz(render(low, 0.1), 0.015, 0.035);
    const double highHz = pitchHz(render(high, 0.1), 0.015, 0.035);
    QVERIFY2(highHz / lowHz > 1.5, qPrintable(QString::number(lowHz) + " " + QString::number(highHz)));
}

void Kick909Test::test_engine_decay_shouldMatchTheRd9()
{
    // The RD-9's -40 dB at 0, noon and 10: 0.23 s, 0.39 s and 1.74 s
    Kick909Engine shortest;
    shortest.setDecay(0.0f);
    Kick909Engine noon;
    Kick909Engine longest;
    longest.setDecay(1.0f);
    const double shortSeconds = decaySeconds(render(shortest, 3.0));
    const double noonSeconds = decaySeconds(render(noon, 3.0));
    const double longSeconds = decaySeconds(render(longest, 3.0));
    QVERIFY2(shortSeconds > 0.19 && shortSeconds < 0.25, qPrintable(QString::number(shortSeconds)));
    QVERIFY2(noonSeconds > 0.35 && noonSeconds < 0.44, qPrintable(QString::number(noonSeconds)));
    QVERIFY2(longSeconds > 1.55 && longSeconds < 1.95, qPrintable(QString::number(longSeconds)));
}

void Kick909Test::test_engine_decay_short_shouldStopDead()
{
    // At Decay 0 the envelope curves down faster than an exponential (curve > 2), falling past
    // -60 dB by 0.28 s instead of dragging out a long exponential tail
    Kick909Engine engine;
    engine.setDecay(0.0f);
    engine.setAttack(0.0f);
    const auto hit = render(engine, 0.4);
    const double before = peak(hit, static_cast<size_t>(0.150 * SampleRate), static_cast<size_t>(0.165 * SampleRate)) / peak(hit);
    const double after = peak(hit, static_cast<size_t>(0.280 * SampleRate)) / peak(hit);
    QVERIFY2(20.0 * std::log10(before) > -25.0, qPrintable(QString::number(20.0 * std::log10(before))));
    QVERIFY2(20.0 * std::log10(after) < -60.0, qPrintable(QString::number(20.0 * std::log10(after))));
    QVERIFY(!engine.isActive());
}

void Kick909Test::test_engine_authenticDecay_shouldMatchTr909()
{
    // Authentic mode switches Decay to the vintage TR-909 curve: ~0.105 s at 0, ~0.23 s at noon
    // and ~0.44 s at 10, while Pitch and Pitch Depth stay active
    Kick909Engine shortest;
    shortest.setEnhancedDecay(false);
    shortest.setDecay(0.0f);
    Kick909Engine noon;
    noon.setEnhancedDecay(false);
    Kick909Engine longest;
    longest.setEnhancedDecay(false);
    longest.setDecay(1.0f);

    const double shortSeconds = decaySeconds(render(shortest, 1.0));
    const double noonSeconds = decaySeconds(render(noon, 1.0));
    const double longSeconds = decaySeconds(render(longest, 1.0));
    QVERIFY2(shortSeconds > 0.08 && shortSeconds < 0.13, qPrintable(QString::number(shortSeconds)));
    QVERIFY2(noonSeconds > 0.19 && noonSeconds < 0.27, qPrintable(QString::number(noonSeconds)));
    QVERIFY2(longSeconds > 0.39 && longSeconds < 0.50, qPrintable(QString::number(longSeconds)));

    // Pitch and Pitch Depth still move the oscillator in Authentic mode
    Kick909Engine pitched;
    pitched.setEnhancedDecay(false);
    pitched.setAttack(0.0f);
    pitched.setDecay(1.0f);
    pitched.setPitch(0.8f);
    const auto pitchedHit = render(pitched, 0.5);
    QVERIFY(std::abs(pitchHz(pitchedHit, 0.15, 0.35) - 1.83 * Kick909Engine::DefaultPitchHz) < 5.0);

    Kick909Engine deep;
    deep.setEnhancedDecay(false);
    deep.setAttack(0.0f);
    deep.setDecay(1.0f);
    deep.setPitchDepth(1.0f);
    QVERIFY(std::abs(pitchHz(render(deep, 0.5), 0.15, 0.35) - 2.018 * Kick909Engine::DefaultPitchHz) < 5.0);
}

void Kick909Test::test_engine_decay_shouldSwellOverTheFirstCycles()
{
    // Uncompressed, the RD-9's body starts at full level right after the click and holds nearly
    // flat over the first 50 ms before decaying
    Kick909Engine engine;
    engine.setAttack(0.0f);
    const auto hit = render(engine, 0.1);
    const double start = peak(hit, static_cast<size_t>(0.004 * SampleRate), static_cast<size_t>(0.012 * SampleRate));
    const double later = peak(hit, static_cast<size_t>(0.045 * SampleRate), static_cast<size_t>(0.060 * SampleRate));
    QVERIFY2(std::abs(20.0 * std::log10(later / start)) < 2.0, qPrintable(QString::number(20.0 * std::log10(later / start))));
}

void Kick909Test::test_engine_attack_low_shouldLeaveTheClick()
{
    // The RD-9's Attack adds only a tenth of its range up to 2, and most of its work between 5 and 8
    Kick909Engine none;
    none.setAttack(0.0f);
    Kick909Engine low;
    low.setAttack(0.2f);
    const double noneDb = 20.0 * std::log10(peak(render(none, 0.004)));
    const double lowDb = 20.0 * std::log10(peak(render(low, 0.004)));
    QVERIFY2(lowDb - noneDb > 0.3 && lowDb - noneDb < 1.2, qPrintable(QString::number(lowDb - noneDb)));
}

void Kick909Test::test_engine_attack_full_shouldRaiseTheClick()
{
    // The click's spike over the body's peak: on the uncompressed RD-9 0.6 dB at Attack 0 and 6.7 dB at full
    const auto clickOverBodyDb = [](float attack) {
        Kick909Engine engine;
        engine.setAttack(attack);
        const auto hit = render(engine, 0.3);
        return 20.0 * std::log10(peak(hit, 0, static_cast<size_t>(0.004 * SampleRate)) / peak(hit, static_cast<size_t>(0.004 * SampleRate)));
    };
    const double noneDb = clickOverBodyDb(0.0f);
    const double fullDb = clickOverBodyDb(1.0f);
    QVERIFY2(noneDb > 0.2 && noneDb < 2.0, qPrintable(QString::number(noneDb)));
    QVERIFY2(fullDb > 5.5 && fullDb < 8.0, qPrintable(QString::number(fullDb)));
}

void Kick909Test::test_engine_pitch_shouldMoveTheWholeSweep()
{
    // The RD-9 at Pitch 8: 1.83 times noon, the sweep and its end alike
    Kick909Engine noon;
    noon.setAttack(0.0f);
    Kick909Engine high;
    high.setAttack(0.0f);
    high.setPitch(0.8f);
    const auto noonHit = render(noon, 0.5);
    const auto highHit = render(high, 0.5);
    QVERIFY(std::abs(pitchHz(highHit, 0.15, 0.4) / pitchHz(noonHit, 0.15, 0.4) - 1.83) < 0.05);
    QVERIFY(std::abs(pitchHz(highHit, 0.015, 0.035) / pitchHz(noonHit, 0.015, 0.035) - 1.83) < 0.15);
}

void Kick909Test::test_engine_pitchDepth_zero_shouldFallToZeroHertz()
{
    // As on the RD-9: the sweep starts near 235 Hz at 6 ms and runs on down past the drum, to a standstill
    Kick909Engine engine;
    engine.setAttack(0.0f);
    engine.setPitchDepth(0.0f);
    const auto hit = render(engine, 0.5);
    const double early = pitchHz(hit, 0.006, 0.05);
    QVERIFY2(early > 110.0 && early < 180.0, qPrintable(QString::number(early)));
    QVERIFY2(pitchHz(hit, 0.2, 0.5) < 10.0, qPrintable(QString::number(pitchHz(hit, 0.2, 0.5))));
}

void Kick909Test::test_engine_pitchDepth_full_shouldRaiseTheEnd()
{
    // The RD-9 at Pitch Depth 10 ends 2.02 times as high as at noon
    Kick909Engine engine;
    engine.setAttack(0.0f);
    engine.setPitchDepth(1.0f);
    QVERIFY(std::abs(pitchHz(render(engine, 0.5), 0.2, 0.45) - 2.018 * Kick909Engine::DefaultPitchHz) < 4.0);
}

void Kick909Test::test_engine_drive_full_shouldKeepTheBody()
{
    // Past the click, whose spike the drive flattens
    Kick909Engine clean;
    Kick909Engine driven;
    driven.setDrive(1.0f);
    const auto body = static_cast<size_t>(0.003 * SampleRate);
    const double cleanDb = 20.0 * std::log10(peak(render(clean, 0.3), body));
    const double drivenDb = 20.0 * std::log10(peak(render(driven, 0.3), body));
    QVERIFY2(std::abs(drivenDb - cleanDb) < 3.0, qPrintable(QString::number(drivenDb - cleanDb)));
}

void Kick909Test::test_engine_trigger_shouldFallSilent()
{
    Kick909Engine engine;
    engine.setDecay(1.0f);
    const auto hit = render(engine, 4.0);
    QVERIFY(peak(hit) > 0.5);
    QVERIFY(!engine.isActive());
    for (const auto sample : hit) {
        QVERIFY(std::isfinite(sample));
    }
}

void Kick909Test::test_presets_every_shouldMatchInitsBody()
{
    // The body's peak, past the click: the click is what the presets differ in, and its spike goes
    // 4 to 9 dB over the body at Attack 0 to 10
    const auto body = static_cast<size_t>(0.003 * SampleRate);
    double initPeak = 0.0;
    for (size_t i = 0; i < Kick909Presets::presets().size(); i++) {
        Kick909Device device { "Kick" };
        device.loadPreset(static_cast<int>(i));
        const double level = 20.0 * std::log10(peak(renderDevice(device, 1.0), body));
        if (i == 0) {
            initPeak = level;
            // Where the Kick Synth puts its own
            QVERIFY2(std::abs(level + 5.0) < 1.0, qPrintable(QString::number(level)));
        }
        QVERIFY2(std::abs(level - initPeak) < 1.0, qPrintable(QString::fromStdString(Kick909Presets::presets().at(i).name) + " " + QString::number(level - initPeak)));
    }
}

void Kick909Test::test_device_chromatic_shouldMovePitchWithTheNote()
{
    Kick909Device device { "Kick" };
    device.setChromatic(true);
    device.setKnob(Xml::xmlKeyDecay(), 1.0f);
    QVERIFY(std::abs(pitchHz(renderDevice(device, 0.8, 48), 0.35, 0.7) - 2.0 * Kick909Engine::DefaultPitchHz) < 4.0);
    device.setChromatic(false);
    QVERIFY(std::abs(pitchHz(renderDevice(device, 0.8, 48), 0.35, 0.7) - Kick909Engine::DefaultPitchHz) < 2.0);
}

void Kick909Test::test_device_ampEnvelope_shouldShortenTheHit()
{
    Kick909Device open { "Kick" };
    Kick909Device gated { "Kick" };
    QVERIFY(!gated.ampEnvelopeEnabled());
    gated.setKnob(Xml::xmlKeyAmpSustain(), 0.0f);
    gated.setKnob(Xml::xmlKeyAmpDecay(), 0.1f);
    QVERIFY(gated.ampEnvelopeEnabled());
    QVERIFY(decaySeconds(renderDevice(gated, 1.0)) < decaySeconds(renderDevice(open, 1.0)) * 0.5);
}

void Kick909Test::test_device_enhancedDecay_shouldSerializeAndPreserveLegacyXml()
{
    Kick909Device device { "Kick" };
    QVERIFY(device.enhancedDecay());
    device.setKnob(Xml::xmlKeyDecay(), 0.0f);
    device.setEnhancedDecay(false);
    QVERIFY(!device.enhancedDecay());

    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }

    const auto readInto = [](Kick909Device & target, const QString & source) {
        NahdXmlReader reader { source };
        while (reader.readNextStartElement() && reader.name() != Xml::xmlKeyDevice()) {
        }
        target.deserializeFromXml(reader);
    };

    Kick909Device restored { "Kick" };
    readInto(restored, xml);
    QVERIFY(!restored.enhancedDecay());
    QVERIFY(decaySeconds(renderDevice(restored, 1.0)) < 0.13);

    // A pre-feature XML has no enhancedDecay element: loading it into a device currently set to
    // Authentic must restore Enhanced mode so existing songs play bit-for-bit identically.
    QString legacyXml = xml;
    legacyXml.remove(QRegularExpression { "<Parameter[^>]*name=\"" + Xml::xmlKeyEnhancedDecay() + "\"[^>]*/>" });
    QVERIFY2(legacyXml.length() < xml.length(), "enhancedDecay was not stripped from XML");

    Kick909Device legacyTarget { "Kick" };
    legacyTarget.setEnhancedDecay(false);
    readInto(legacyTarget, legacyXml);
    QVERIFY(legacyTarget.enhancedDecay());

    Kick909Device expected { "Kick" };
    expected.setKnob(Xml::xmlKeyDecay(), 0.0f);
    QCOMPARE(renderDevice(legacyTarget, 1.0), renderDevice(expected, 1.0));

    // MIDI CC 82 (GeneralPurpose7) switches between Authentic and Enhanced
    const auto cc = static_cast<uint8_t>(MidiCcMapping::Controller::GeneralPurpose7);
    legacyTarget.processDeviceMidiCc(cc, 0, 0);
    QVERIFY(!legacyTarget.enhancedDecay());
    legacyTarget.processDeviceMidiCc(cc, 127, 0);
    QVERIFY(legacyTarget.enhancedDecay());
}

void Kick909Test::test_preview_render_shouldDrawTheHit()
{
    const auto device = std::make_shared<Kick909Device>("Kick");
    Kick909DialogModel model { device };
    const auto waveform = qobject_cast<DrumHitWaveformModel *>(model.waveform());
    QVERIFY(waveform);
    QSignalSpy spy { waveform, &DrumHitWaveformModel::waveformChanged };
    waveform->setRequest(200, true);
    QVERIFY(spy.wait(2000));
    QCOMPARE(waveform->waveformData().size(), 200);
    QVERIFY(waveform->waveformDuration() > 0.2);
    QVERIFY(std::abs(waveform->audibleLength() - waveform->waveformDuration()) < 0.01);
    // Drawn on a copy: the device in the rack was never struck
    QVERIFY(!device->hasActiveAudio());
}

void Kick909Test::test_preview_playhead_shouldFollowTheHit()
{
    const auto device = std::make_shared<Kick909Device>("Kick");
    Kick909DialogModel model { device };
    const auto waveform = qobject_cast<DrumHitWaveformModel *>(model.waveform());
    QSignalSpy spy { waveform, &DrumHitWaveformModel::waveformChanged };
    waveform->setRequest(200, true);
    QVERIFY(spy.wait(2000));
    QVERIFY(!waveform->sounding());

    // Struck and rendered in whole blocks of 512 frames
    const auto rendered = renderDevice(*device, 0.1);
    QVERIFY(waveform->sounding());
    const double expected = static_cast<double>(rendered.size()) / SampleRate / waveform->waveformDuration();
    QVERIFY2(std::abs(waveform->playbackPosition() - expected) < 0.02, qPrintable(QString::number(waveform->playbackPosition()) + " vs " + QString::number(expected)));
}

void Kick909Test::test_dialogModel_noteTuning_shouldEndTheSweepAtTheNote()
{
    const auto device = std::make_shared<Kick909Device>("Kick");
    device->setKnob(Xml::xmlKeyAttack(), 0.0f);
    device->setKnob(Xml::xmlKeyDecay(), 1.0f);
    Kick909DialogModel model { device };

    // From a quarter of 83 Hz to two and a half times it with Pitch Depth at noon
    const auto choices = model.noteChoices();
    QCOMPARE(choices.size(), 40);
    QCOMPARE(choices.first().toMap().value("midiNote").toInt(), 16);
    QCOMPARE(choices.last().toMap().value("midiNote").toInt(), 55);

    // G-3 is where the sweep ends: it is still a little above it while it sounds
    model.setNote(43);
    QCOMPARE(choices.at(model.noteIndex()).toMap().value("midiNote").toInt(), 43);
    QVERIFY(std::abs(Kick909Engine::settledHz(device->knob(Xml::xmlKeyPitch()), 0.5f) - 98.0) < 0.01);
    const auto hit = renderDevice(*device, 0.8);
    const double frequency = pitchHz(hit, 0.35, 0.7);
    QVERIFY2(frequency > 98.0 && frequency < 101.0, qPrintable(QString::number(frequency)));

    // The note only set the knob: moving it off the note keeps the new value
    model.setPitch(model.pitch() + 100);
    QCOMPARE(model.noteIndex(), -1);
    const float pitch = device->knob(Xml::xmlKeyPitch());
    model.setNote(15);
    model.setNote(56);
    QCOMPARE(device->knob(Xml::xmlKeyPitch()), pitch);

    // Pitch Depth moves where the notes are, and at 0 the sweep ends at 0 Hz, on none
    model.setPitchDepth(Constants::uiInternalScaling());
    QVERIFY(model.noteChoices().last().toMap().value("midiNote").toInt() > 55);
    model.setPitchDepth(0);
    QVERIFY(model.noteChoices().isEmpty());
    QCOMPARE(model.noteIndex(), -1);
    model.setNote(43);
    QCOMPARE(device->knob(Xml::xmlKeyPitch()), pitch);
}

void Kick909Test::test_engine_pitchForHz_shouldInvertSettledHz()
{
    for (const float depth : { 0.2f, 0.5f, 1.0f }) {
        for (const float pitch : { 0.0f, 0.1f, 0.35f, 0.5f, 0.65f, 0.9f, 1.0f }) {
            const auto inverted = Kick909Engine::pitchForHz(Kick909Engine::settledHz(pitch, depth), depth);
            QVERIFY(inverted);
            QVERIFY2(std::abs(*inverted - pitch) < 1e-5f, qPrintable(QString::number(*inverted)));
        }
    }
    QVERIFY(!Kick909Engine::pitchForHz(Kick909Engine::settledHz(1.0f, 0.5f) * 1.01, 0.5f));
    QVERIFY(!Kick909Engine::pitchForHz(100.0, 0.0f));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(kick_909_test, noteahead::Kick909Test)
