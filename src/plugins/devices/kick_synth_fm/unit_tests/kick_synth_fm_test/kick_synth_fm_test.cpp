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

#include "kick_synth_fm_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/plugin_type_keys.hpp"
#include "../../../../../common/parameter_mapper.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../kick_synth_fm_device.hpp"
#include "../../kick_synth_fm_keys.hpp"
#include "../../kick_synth_fm_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <set>
#include <span>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

constexpr uint32_t SampleRate { 48000 };

std::vector<double> renderHit(KickSynthFmDevice & device, uint8_t note = KickSynthFmDevice::RootNote, uint32_t frames = 24000)
{
    device.resetAudio();
    device.processDeviceMidiNoteOn(note, 127);

    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    constexpr uint32_t Chunk { 512 };
    for (uint32_t pos { 0 }; pos < frames; pos += Chunk) {
        const uint32_t count { std::min(Chunk, frames - pos) };
        AudioContext context { std::span<double> { buffer.data() + pos * 2, static_cast<size_t>(count) * 2 }, count, SampleRate };
        device.processAudio(context);
    }
    return buffer;
}

double peakOf(const std::vector<double> & buffer)
{
    double p { 0.0 };
    for (const double s : buffer) {
        p = std::max(p, std::abs(s));
    }
    return p;
}

double rmsDbOf(const std::vector<double> & buffer)
{
    double sumSq { 0.0 };
    for (const double s : buffer) {
        sumSq += s * s;
    }
    const double rms { std::sqrt(sumSq / static_cast<double>(std::max<size_t>(1, buffer.size()))) };
    return 20.0 * std::log10(std::max(1.0e-12, rms));
}

double pitchHz(const std::vector<double> & buffer, double fromSec, double toSec)
{
    const size_t start { static_cast<size_t>(fromSec * SampleRate) };
    const size_t end { std::min(buffer.size() / 2, static_cast<size_t>(toSec * SampleRate)) };
    std::vector<double> crossings {};
    for (size_t i { start + 1 }; i < end; i++) {
        const double prev { buffer.at((i - 1) * 2) };
        const double curr { buffer.at(i * 2) };
        if (prev < 0.0 && curr >= 0.0) {
            crossings.push_back(static_cast<double>(i - 1) + prev / (prev - curr));
        }
    }
    if (crossings.size() < 2) {
        return 0.0;
    }
    return static_cast<double>(SampleRate) * static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
}

double maxAbsDiff(const std::vector<double> & a, const std::vector<double> & b)
{
    double diff { 0.0 };
    const size_t count { std::min(a.size(), b.size()) };
    for (size_t i { 0 }; i < count; i++) {
        diff = std::max(diff, std::abs(a.at(i) - b.at(i)));
    }
    return diff;
}

} // namespace

void KickSynthFmTest::test_identity_andDefaults_shouldBeValid()
{
    const KickSynthFmDevice device { "Kick FM" };
    QCOMPARE(device.name(), std::string { "Kick FM" });
    QCOMPARE(device.category(), Xml::xmlValueDrums().toStdString());
    QCOMPARE(device.typeName(), Constants::kickSynthFmDeviceName().toStdString());
    QVERIFY(!device.supportsOctave());
    QVERIFY(!device.hasActiveAudio());

    for (size_t op { 0 }; op < KickSynthFmDevice::OperatorCount; op++) {
        QCOMPARE(device.knob(Xml::xmlKeyOperatorEnabled(op)), 1.0f);
    }
    QCOMPARE(device.knob(Xml::xmlKeyNoiseEnabled()), 1.0f);
    QCOMPARE(device.knob(Xml::xmlKeyChromaticMode()), 0.0f);
    QCOMPARE(device.knob(Xml::xmlKeyDrive()), 0.0f);
    QCOMPARE(device.discrete(Xml::xmlKeyDriveMode()), static_cast<int>(KickSynthFmDevice::DriveMode::Soft));

    const double tuneHz { ParameterMapper::mapExponential(static_cast<double>(device.knob(Xml::xmlKeyFrequency())), KickSynthFmDevice::MinFrequency, KickSynthFmDevice::MaxFrequency) };
    QVERIFY(std::abs(tuneHz - 48.0) < 0.5);
}

void KickSynthFmTest::test_noteOn_shouldProduceAudioAndTrackElapsed()
{
    KickSynthFmDevice device { "Kick FM" };
    QVERIFY(!device.elapsedSeconds().has_value());

    const auto audio { renderHit(device, KickSynthFmDevice::RootNote, 4096) };
    QVERIFY(device.hasActiveAudio());
    QVERIFY(device.elapsedSeconds().has_value());
    QVERIFY(*device.elapsedSeconds() > 0.0);
    QVERIFY(peakOf(audio) > 0.1);
}

void KickSynthFmTest::test_operatorAndNoiseToggles_shouldSilenceWithoutLosingKnobValue()
{
    KickSynthFmDevice device { "Kick FM" };
    // Mute Op 1 (the sole carrier in Serial algorithm 0): output drops to zero, Op 1 level knob kept
    device.setKnob(Xml::xmlKeyOperatorEnabled(0), 0.0f);
    QCOMPARE(device.knob(Xml::xmlKeyOperatorLevel(0)), 1.0f);
    QCOMPARE(peakOf(renderHit(device, KickSynthFmDevice::RootNote, 2048)), 0.0);

    // Re-enable Op 1 and compare Op 2 mute vs Op 2 level 0
    device.setKnob(Xml::xmlKeyOperatorEnabled(0), 1.0f);
    device.setKnob(Xml::xmlKeyOperatorEnabled(1), 0.0f);
    const auto op2Muted { renderHit(device, KickSynthFmDevice::RootNote, 4096) };

    device.setKnob(Xml::xmlKeyOperatorEnabled(1), 1.0f);
    device.setKnob(Xml::xmlKeyOperatorLevel(1), 0.0f);
    const auto op2Zero { renderHit(device, KickSynthFmDevice::RootNote, 4096) };
    QVERIFY(maxAbsDiff(op2Muted, op2Zero) < 1.0e-12);

    // Verify Noise toggle matches Noise level = 0 / Noise FM = 0
    device.setKnob(Xml::xmlKeyNoiseLevel(), 0.7f);
    device.setKnob(Xml::xmlKeyNoiseModulation(), 0.4f);
    device.setKnob(Xml::xmlKeyNoiseEnabled(), 0.0f);
    const auto noiseMuted { renderHit(device, KickSynthFmDevice::RootNote, 4096) };

    device.setKnob(Xml::xmlKeyNoiseEnabled(), 1.0f);
    device.setKnob(Xml::xmlKeyNoiseLevel(), 0.0f);
    device.setKnob(Xml::xmlKeyNoiseModulation(), 0.0f);
    const auto noiseZero { renderHit(device, KickSynthFmDevice::RootNote, 4096) };
    QVERIFY(maxAbsDiff(noiseMuted, noiseZero) < 1.0e-12);
}

void KickSynthFmTest::test_driveModes_shouldShapeAudioWithinBounds()
{
    KickSynthFmDevice device { "Drive" };
    const auto dry { renderHit(device, KickSynthFmDevice::RootNote, 4096) };

    device.setKnob(Xml::xmlKeyDrive(), 0.55f);
    for (int mode { 0 }; mode < static_cast<int>(KickSynthFmDevice::DriveMode::Count); mode++) {
        device.setDiscrete(Xml::xmlKeyDriveMode(), mode);
        const auto driven { renderHit(device, KickSynthFmDevice::RootNote, 4096) };
        QVERIFY2(peakOf(driven) > 0.1 && peakOf(driven) <= 1.0, qPrintable(QString::number(peakOf(driven))));
        QVERIFY(maxAbsDiff(dry, driven) > 0.05);
    }
}

void KickSynthFmTest::test_chromaticMode_shouldShiftAndClampPitch()
{
    KickSynthFmDevice device { "Chromatic" };
    device.setKnob(Xml::xmlKeyPitchDepth(), 0.5f); // 0 semitones bend so tail sits cleanly on base frequency
    const double baseHz { ParameterMapper::mapExponential(static_cast<double>(device.knob(Xml::xmlKeyFrequency())), KickSynthFmDevice::MinFrequency, KickSynthFmDevice::MaxFrequency) };

    // Non-chromatic: C-4 (MIDI 48) plays at base frequency, same as C-3 (MIDI 36)
    device.setKnob(Xml::xmlKeyChromaticMode(), 0.0f);
    const double fixedHz { pitchHz(renderHit(device, 48, 24000), 0.1, 0.4) };
    QVERIFY2(std::abs(fixedHz - baseHz) < 1.0, qPrintable(QString::number(fixedHz)));

    // Chromatic: +12 semitones doubles pitch; +36 semitones clamps to +24 semitones (4x pitch)
    device.setKnob(Xml::xmlKeyChromaticMode(), 1.0f);
    const double octaveHz { pitchHz(renderHit(device, KickSynthFmDevice::RootNote + 12, 24000), 0.1, 0.4) };
    QVERIFY2(std::abs(octaveHz - baseHz * 2.0) < 2.0, qPrintable(QString::number(octaveHz)));

    const double clampedHz { pitchHz(renderHit(device, KickSynthFmDevice::RootNote + 36, 24000), 0.1, 0.4) };
    QVERIFY2(std::abs(clampedHz - baseHz * 4.0) < 4.0, qPrintable(QString::number(clampedHz)));
}

void KickSynthFmTest::test_serialization_shouldPreserveParameters()
{
    KickSynthFmDevice out { "Out" };
    out.setDiscrete(Xml::xmlKeyAlgorithm(), 4);
    out.setKnob(Xml::xmlKeyFrequency(), 0.35f);
    out.setKnob(Xml::xmlKeyFeedback(), 0.62f);
    out.setKnob(Xml::xmlKeyOperatorEnabled(2), 0.0f);
    out.setKnob(Xml::xmlKeyNoiseEnabled(), 0.0f);
    out.setKnob(Xml::xmlKeyDrive(), 0.48f);
    out.setDiscrete(Xml::xmlKeyDriveMode(), static_cast<int>(KickSynthFmDevice::DriveMode::Tube));
    out.setKnob(Xml::xmlKeyChromaticMode(), 1.0f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Xml::xmlKeyDevice()) {
    }
    KickSynthFmDevice in { "In" };
    in.deserializeFromXml(reader);

    QCOMPARE(in.discrete(Xml::xmlKeyAlgorithm()), 4);
    QCOMPARE(in.knob(Xml::xmlKeyFrequency()), 0.35f);
    QCOMPARE(in.knob(Xml::xmlKeyFeedback()), 0.62f);
    QCOMPARE(in.knob(Xml::xmlKeyOperatorEnabled(2)), 0.0f);
    QCOMPARE(in.knob(Xml::xmlKeyNoiseEnabled()), 0.0f);
    QCOMPARE(in.knob(Xml::xmlKeyDrive()), 0.48f);
    QCOMPARE(in.discrete(Xml::xmlKeyDriveMode()), static_cast<int>(KickSynthFmDevice::DriveMode::Tube));
    QCOMPARE(in.knob(Xml::xmlKeyChromaticMode()), 1.0f);
}

void KickSynthFmTest::test_reset_shouldRestoreDefaultValues()
{
    KickSynthFmDevice device { "Reset" };
    device.loadPreset(10);
    QVERIFY(device.knob(Xml::xmlKeyFrequency()) != KickSynthFmDevice { "Ref" }.knob(Xml::xmlKeyFrequency()));

    device.reset();

    const KickSynthFmDevice reference { "Ref" };
    QCOMPARE(device.discrete(Xml::xmlKeyAlgorithm()), reference.discrete(Xml::xmlKeyAlgorithm()));
    QCOMPARE(device.knob(Xml::xmlKeyFrequency()), reference.knob(Xml::xmlKeyFrequency()));
    QCOMPARE(device.knob(Xml::xmlKeyDrive()), 0.0f);
    QCOMPARE(device.knob(Xml::xmlKeyChromaticMode()), 0.0f);
    QCOMPARE(device.knob(Xml::xmlKeyOperatorEnabled(0)), 1.0f);
}

void KickSynthFmTest::test_presets_count_shouldIncludeInitAndTwentyPresets()
{
    const auto & presets = KickSynthFmPresets::presets();
    QCOMPARE(presets.size(), size_t { 21 });
    QCOMPARE(presets.front().name, std::string { "Init" });
    QVERIFY(presets.front().parameters.empty());
}

void KickSynthFmTest::test_presets_everyParameter_shouldBeValidAndInRange()
{
    KickSynthFmDevice device { "Preset" };
    std::set<std::string> names {};
    for (auto && preset : KickSynthFmPresets::presets()) {
        QVERIFY2(names.insert(preset.name).second, preset.name.c_str());
        for (auto && [key, value] : preset.parameters) {
            const auto parameter = device.parameter(key);
            QVERIFY2(parameter.has_value(), qPrintable(QString::fromStdString(preset.name + ": " + key)));
            if (parameter->get().type() == Parameter::Type::Continuous) {
                QVERIFY2(value >= 0.0f && value <= 1.0f, qPrintable(QString::fromStdString(preset.name + ": " + key)));
            } else {
                QVERIFY2(value >= static_cast<float>(parameter->get().xmlMin()) && value <= static_cast<float>(parameter->get().xmlMax()), qPrintable(QString::fromStdString(preset.name + ": " + key)));
            }
        }
    }
}

void KickSynthFmTest::test_presets_everyOne_shouldPlayWithoutClipping()
{
    KickSynthFmDevice initDevice { "Init" };
    const auto initAudio { renderHit(initDevice) };
    const double initRmsDb { rmsDbOf(initAudio) };

    const auto & presets = KickSynthFmPresets::presets();
    for (int i { 0 }; i < static_cast<int>(presets.size()); i++) {
        KickSynthFmDevice device { "Preset" };
        device.loadPreset(i);
        const auto audio { renderHit(device) };
        const double peakDb { 20.0 * std::log10(std::max(1.0e-12, peakOf(audio))) };
        const double rmsDb { rmsDbOf(audio) };
        const auto label = QString { "%1: peak %2 dB, rms %3 dB, init rms %4 dB" }
                             .arg(QString::fromStdString(presets.at(static_cast<size_t>(i)).name))
                             .arg(peakDb)
                             .arg(rmsDb)
                             .arg(initRmsDb);
        QVERIFY2(peakDb < -1.0, qPrintable(label));
        QVERIFY2(peakDb > -15.0, qPrintable(label));
        QVERIFY2(std::abs(rmsDb - initRmsDb) < 12.0, qPrintable(label));
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(kick_synth_fm_test, noteahead::KickSynthFmTest)
