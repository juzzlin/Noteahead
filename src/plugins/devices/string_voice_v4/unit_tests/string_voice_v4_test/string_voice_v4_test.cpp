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

#include "string_voice_v4_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/vc340_vocoder.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../string_voice_v4_device.hpp"
#include "../../string_voice_v4_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QBuffer>
#include <QTest>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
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

void renderFrames(StringVoiceV4Device & dev, uint32_t frames, uint32_t sampleRate = 44100)
{
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    auto ctx = makeContext(buffer, frames, sampleRate);
    dev.processAudio(ctx);
}

double dftMagnitude(const std::vector<double> & buffer, uint32_t startFrame, uint32_t endFrame, double freqHz, uint32_t sampleRate = 44100)
{
    double sumCos { 0.0 };
    double sumSin { 0.0 };
    const double omega { 2.0 * std::numbers::pi * freqHz / static_cast<double>(sampleRate) };
    for (uint32_t i = startFrame; i < endFrame; i++) {
        const double x { buffer[i * 2] };
        const double angle { omega * static_cast<double>(i) };
        sumCos += x * std::cos(angle);
        sumSin += x * std::sin(angle);
    }
    const double n { static_cast<double>(endFrame - startFrame) };
    return std::hypot(sumCos, sumSin) / n;
}

} // namespace

void StringVoiceV4Test::test_midiNoteOn_shouldActivateAudio()
{
    StringVoiceV4Device dev { "Test V4" };
    dev.processMidiNoteOn(60, 100);
    QVERIFY(dev.hasActiveAudio());
}

void StringVoiceV4Test::test_midiNoteOff_shouldDecayToSilenceAfterBbdTail()
{
    StringVoiceV4Device dev { "Test V4" };
    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.0f);
    dev.processMidiNoteOn(60, 100);
    renderFrames(dev, 512);
    QVERIFY(dev.hasActiveAudio());

    dev.processMidiNoteOff(60);
    // Render enough for 5 ms envelope release (~220 frames), while 15 ms BBD tail (~662 frames) stays active.
    renderFrames(dev, 300);
    QVERIFY(dev.hasActiveAudio());

    // After draining the BBD tail as well, hasActiveAudio() becomes false.
    renderFrames(dev, 2048);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV4Test::test_polyphony_shouldSupportMultipleSimultaneousNotes()
{
    const auto renderChord = [](const std::vector<uint8_t> & notes) {
        StringVoiceV4Device dev { "Test Poly" };
        dev.setStringsAttack(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        for (const uint8_t n : notes) {
            dev.processMidiNoteOn(n, 100);
        }
        std::vector<double> buffer(8192 * 2, 0.0);
        auto ctx = makeContext(buffer, 8192);
        dev.processAudio(ctx);
        return rmsLevel(buffer);
    };

    QVERIFY(renderChord({ 60, 64 }) > renderChord({ 60 }));
}

void StringVoiceV4Test::test_polyphony_shouldNotClipWithManyNotes()
{
    StringVoiceV4Device dev { "Test Clip" };
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);

    for (const uint8_t note : { uint8_t { 48 }, uint8_t { 52 }, uint8_t { 55 }, uint8_t { 60 }, uint8_t { 64 }, uint8_t { 67 }, uint8_t { 71 }, uint8_t { 72 } }) {
        dev.processMidiNoteOn(note, 127);
    }

    std::vector<double> buffer(4096 * 2, 0.0);
    auto ctx = makeContext(buffer, 4096);
    dev.processAudio(ctx);
    QVERIFY(peakLevel(buffer) < 1.0);
}

void StringVoiceV4Test::test_allNotesOff_shouldUseUpdatedReleaseTime()
{
    StringVoiceV4Device dev { "Test AllNotesOff" };
    dev.setSampleRate(44100);
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setStringsRelease(0.95f);
    dev.setVoiceRelease(0.95f);
    dev.processMidiNoteOn(60, 100);
    renderFrames(dev, 256);

    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.0f);
    dev.processMidiAllNotesOff();
    renderFrames(dev, 44100);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV4Test::test_serialization_shouldPreserveFinePrecision()
{
    QByteArray data;
    QBuffer buffer { &data };
    buffer.open(QIODevice::WriteOnly);

    {
        NahdXmlWriter writer { buffer };
        StringVoiceV4Device dev { "Test V4" };
        dev.setStringsBalance(0.3542f);
        dev.setVoiceBalance(0.6518f);
        dev.setStringsUpper(false);
        dev.setStringsLower(true);
        dev.setStringsTone(0.3125f);
        dev.setVelocitySensitivity(0.8123f);
        dev.setStringsAttack(0.1234f);
        dev.setStringsRelease(0.5678f);
        dev.setVoiceMale4(0.305f);
        dev.setVoiceUpperMale8(0.712f);
        dev.setVibratoRate(0.596f);
        dev.setEnsembleEnabled(false);
        dev.setVocoderEnabled(true);
        dev.setVocoderSidechain(3);
        dev.setVocoderSibilance(0.425f);
        dev.setPitchBendRange(7);
        dev.setLpfCutoff(0.6543f);
        dev.setHpfCutoff(0.1521f);
        dev.setPanSpread(0.8575f);
        dev.serializeToXml(writer);
    }

    buffer.close();
    buffer.open(QIODevice::ReadOnly);

    {
        NahdXmlReader reader { buffer };
        StringVoiceV4Device dev { "Restored V4" };
        QVERIFY(reader.readNextStartElement());
        QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());
        dev.deserializeFromXml(reader);

        QVERIFY(std::abs(dev.stringsBalance() - 0.3542f) < 0.0002f);
        QVERIFY(std::abs(dev.voiceBalance() - 0.6518f) < 0.0002f);
        QCOMPARE(dev.stringsUpper(), false);
        QCOMPARE(dev.stringsLower(), true);
        QVERIFY(std::abs(dev.stringsTone() - 0.3125f) < 0.0002f);
        QVERIFY(std::abs(dev.velocitySensitivity() - 0.8123f) < 0.0002f);
        QVERIFY(std::abs(dev.stringsAttack() - 0.1234f) < 0.0002f);
        QVERIFY(std::abs(dev.stringsRelease() - 0.5678f) < 0.0002f);
        QVERIFY(std::abs(dev.vibratoRate() - 0.596f) < 0.0002f);
        QCOMPARE(dev.ensembleEnabled(), false);
        QCOMPARE(dev.vocoderEnabled(), true);
        QCOMPARE(dev.vocoderSidechain(), 3);
        QVERIFY(std::abs(dev.vocoderSibilance() - 0.425f) < 0.0002f);
        QCOMPARE(dev.pitchBendRange(), 7);
        QVERIFY(std::abs(dev.lpfCutoff() - 0.6543f) < 0.0002f);
        QVERIFY(std::abs(dev.hpfCutoff() - 0.1521f) < 0.0002f);
        QVERIFY(std::abs(dev.panSpread() - 0.8575f) < 0.0002f);
    }
}

void StringVoiceV4Test::test_presets_everyOne_shouldPlayWithoutClipping()
{
    const auto & presets = StringVoiceV4Presets::presets();
    QVERIFY(presets.size() >= 2);
    QCOMPARE(presets.front().name, std::string { "Init" });

    for (int i = 0; i < static_cast<int>(presets.size()); i++) {
        StringVoiceV4Device dev { "PresetTest" };
        dev.loadPreset(i);
        dev.setSampleRate(44100);
        dev.processMidiNoteOn(48, 100);
        dev.processMidiNoteOn(60, 100);
        dev.processMidiNoteOn(67, 100);

        std::vector<double> buffer(22050 * 2, 0.0);
        auto ctx = makeContext(buffer, 22050, 44100);
        dev.processAudio(ctx);

        const double peak = peakLevel(buffer);
        const double rms = rmsLevel(buffer);
        const auto label = QString { "%1: peak=%2, rms=%3" }.arg(QString::fromStdString(presets.at(static_cast<size_t>(i)).name)).arg(peak).arg(rms);
        QVERIFY2(std::isfinite(peak) && peak < 0.9, qPrintable(label));
        QVERIFY2(rms > 0.005, qPrintable(label));
    }
}

void StringVoiceV4Test::test_voiceStealing_oneEnvelopeIdleWhileOtherReleasing_shouldStealReleasingVoice()
{
    StringVoiceV4Device dev { "Test Steal" };
    dev.setSampleRate(44100);
    dev.setStringsAttack(0.0f);
    dev.setVoiceAttack(0.0f);
    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.9f);
    dev.setEnsembleEnabled(false);

    dev.processMidiNoteOn(36, 100);
    renderFrames(dev, 128);
    dev.processMidiNoteOff(36);

    for (uint8_t note = 40; note < 71; note++) {
        dev.processMidiNoteOn(note, 100);
    }
    renderFrames(dev, 4096);

    dev.processMidiNoteOn(80, 100);
    dev.processMidiNoteOff(80);
    dev.setStringsRelease(0.0f);
    dev.setVoiceRelease(0.0f);

    for (uint8_t note = 40; note < 71; note++) {
        dev.processMidiNoteOff(note);
    }
    renderFrames(dev, 44100);
    QVERIFY(!dev.hasActiveAudio());
}

void StringVoiceV4Test::test_retrigger_shouldNotPopToZero()
{
    StringVoiceV4Device dev { "Test Retrigger" };
    dev.setSampleRate(44100);
    dev.setStringsUpper(false);
    dev.setStringsLower(false);
    dev.setVoiceBalance(1.0f);
    dev.setVoiceUpperMale8(1.0f);
    dev.setVoiceAttack(0.0f);
    dev.setVoiceRelease(0.5f);
    dev.setEnsembleEnabled(false);

    dev.processMidiNoteOn(60, 127);
    renderFrames(dev, 2048);

    // Release briefly so voice stays loud, then retrigger the same note with a longer attack.
    dev.processMidiNoteOff(60);
    renderFrames(dev, 256);

    dev.setVoiceAttack(0.6f);
    dev.processMidiNoteOn(60, 127);

    std::vector<double> afterRetrigger(256 * 2, 0.0);
    auto ctx = makeContext(afterRetrigger, 256);
    dev.processAudio(ctx);

    // If retrigger had reset the envelope to 0 with a slow 0.6 attack, the first frames would be near silence.
    QVERIFY(rmsLevel(afterRetrigger) > 0.02);
}

void StringVoiceV4Test::test_strings_withEnsembleOff_shouldShimmerViaOwnBbdChorus()
{
    StringVoiceV4Device dev { "Test Strings BBD" };
    dev.setSampleRate(44100);
    dev.setStringsBalance(1.0f);
    dev.setVoiceBalance(0.0f);
    dev.setStringsAttack(0.0f);
    dev.setEnsembleEnabled(false);
    dev.setPanSpread(0.0f);
    dev.processMidiNoteOn(60, 100);

    std::vector<double> buffer(8192 * 2, 0.0);
    auto ctx = makeContext(buffer, 8192);
    dev.processAudio(ctx);

    // Dedicated stereo Strings BBD chorus widens even when Voice Ensemble is off and Pan Spread is 0.
    double maxDiff { 0.0 };
    for (size_t i = 0; i < 8192; i++) {
        maxDiff = std::max(maxDiff, std::abs(buffer[i * 2] - buffer[i * 2 + 1]));
    }
    QVERIFY(maxDiff > 0.01);
}

void StringVoiceV4Test::test_stringsAndVoice_shouldBeTimeAligned()
{
    const auto onsetFrame = [](bool stringsOnly) {
        StringVoiceV4Device dev { "Latency" };
        dev.setSampleRate(44100);
        dev.setStringsBalance(stringsOnly ? 1.0f : 0.0f);
        dev.setVoiceBalance(stringsOnly ? 0.0f : 1.0f);
        dev.setStringsAttack(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(true);
        dev.processMidiNoteOn(60, 127);

        std::vector<double> buffer(2048 * 2, 0.0);
        auto ctx = makeContext(buffer, 2048);
        dev.processAudio(ctx);

        for (uint32_t i = 0; i < 2048; i++) {
            if (std::abs(buffer[i * 2]) > 0.005) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };

    const int stringsOnset = onsetFrame(true);
    const int voiceOnset = onsetFrame(false);
    QVERIFY(stringsOnset >= 0 && voiceOnset >= 0);
    // Both sections sit on short ~4.5-5 ms BBD lines, so onset skew is under 3 ms (~132 frames).
    QVERIFY2(std::abs(stringsOnset - voiceOnset) < 132, qPrintable(QString { "strings=%1 voice=%2" }.arg(stringsOnset).arg(voiceOnset)));
}

void StringVoiceV4Test::test_voiceEnsemble_shouldPreservePanSpread()
{
    StringVoiceV4Device dev { "Test Ensemble Pan" };
    dev.setSampleRate(44100);
    dev.setStringsBalance(0.0f);
    dev.setVoiceBalance(1.0f);
    dev.setVoiceUpperMale8(1.0f);
    dev.setVoiceAttack(0.0f);
    dev.setVelocitySensitivity(1.0f);
    dev.setEnsembleEnabled(true);
    dev.setPanSpread(1.0f);

    // Two-note chord: 60 pans left (-0.6), 67 pans right (+0.6). Mute 67 after triggering so 60 stays left.
    dev.processMidiNoteOn(60, 127);
    dev.processMidiNoteOn(67, 0);

    std::vector<double> buffer(8192 * 2, 0.0);
    auto ctx = makeContext(buffer, 8192);
    dev.processAudio(ctx);

    double energyL { 0.0 };
    double energyR { 0.0 };
    for (size_t i = 2048; i < 8192; i++) {
        energyL += buffer[i * 2] * buffer[i * 2];
        energyR += buffer[i * 2 + 1] * buffer[i * 2 + 1];
    }
    QVERIFY2(energyL > energyR * 1.4, qPrintable(QString { "L=%1 R=%2" }.arg(energyL).arg(energyR)));
}

void StringVoiceV4Test::test_globalVibrato_andPitchBend_shouldShiftAndModulatePitch()
{
    const auto renderNoteAtBend = [](uint16_t bend, int range, uint32_t frames = 4096) {
        StringVoiceV4Device dev { "Test Pitch" };
        dev.setSampleRate(44100);
        dev.setStringsBalance(0.0f);
        dev.setVoiceBalance(1.0f);
        dev.setVoiceUpperMale8(1.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setPitchBendRange(range);
        dev.processMidiPitchBend(bend, 0);
        dev.processMidiNoteOn(69, 100);

        std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
        auto ctx = makeContext(buffer, frames);
        dev.processAudio(ctx);
        return buffer;
    };

    const auto centerBuf = renderNoteAtBend(8192, 12);
    const auto upBuf = renderNoteAtBend(16383, 12);
    const auto downBuf = renderNoteAtBend(0, 12);

    const double centerMag440 { dftMagnitude(centerBuf, 512, 4096, 440.0) };
    const double centerMag220 { dftMagnitude(centerBuf, 512, 4096, 220.0) };
    const double upMag440 { dftMagnitude(upBuf, 512, 4096, 440.0) };
    const double upMag880 { dftMagnitude(upBuf, 512, 4096, 880.0) };
    const double downMag220 { dftMagnitude(downBuf, 512, 4096, 220.0) };

    QVERIFY2(centerMag440 > 0.003, qPrintable(QString::number(centerMag440)));
    QVERIFY2(upMag440 < centerMag440 * 0.1, qPrintable(QString { "up440=%1 center440=%2" }.arg(upMag440).arg(centerMag440)));
    QVERIFY2(upMag880 > 0.005, qPrintable(QString::number(upMag880)));
    QVERIFY2(downMag220 > 0.002 && downMag220 > centerMag220 * 5.0, qPrintable(QString { "down220=%1 center220=%2" }.arg(downMag220).arg(centerMag220)));

    // Global vibrato spreads energy out of the static 440 Hz carrier into vibrato sidebands.
    const auto renderVib = [](float depth) {
        StringVoiceV4Device vibDev { "Test Vibrato" };
        vibDev.setSampleRate(44100);
        vibDev.setStringsBalance(0.0f);
        vibDev.setVoiceBalance(1.0f);
        vibDev.setVoiceUpperMale8(1.0f);
        vibDev.setVoiceAttack(0.0f);
        vibDev.setEnsembleEnabled(false);
        vibDev.setVibratoRate(0.5f);
        vibDev.setVibratoDepth(depth);
        vibDev.processMidiNoteOn(69, 100);

        std::vector<double> vibBuf(8820 * 2, 0.0);
        auto ctx = makeContext(vibBuf, 8820);
        vibDev.processAudio(ctx);
        return vibBuf;
    };

    const auto staticBuf = renderVib(0.0f);
    const auto vibBuf = renderVib(1.0f);
    const double staticMag440 { dftMagnitude(staticBuf, 500, 8820, 440.0) };
    const double vibMag440 { dftMagnitude(vibBuf, 500, 8820, 440.0) };
    QVERIFY2(std::abs(vibMag440 - staticMag440) > staticMag440 * 0.2,
             qPrintable(QString { "static440=%1 vib440=%2" }.arg(staticMag440).arg(vibMag440)));
}

void StringVoiceV4Test::test_vocoder_shouldHaveCleanHeadroomSampleRateInvarianceAndSibilance()
{
    const auto renderVocoderAtRate = [](uint32_t rate, float sibilance, double modFreqHz) {
        StringVoiceV4Device dev { "Test Vocoder" };
        dev.setSampleRate(rate);
        dev.setStringsAttack(0.0f);
        dev.setVoiceAttack(0.0f);
        dev.setEnsembleEnabled(false);
        dev.setVocoderEnabled(true);
        dev.setVocoderSidechain(0);
        dev.setVocoderSibilance(sibilance);
        dev.processMidiNoteOn(48, 127);
        dev.processMidiNoteOn(60, 127);

        const uint32_t frames = rate / 4;
        std::vector<double> modBuffer(static_cast<size_t>(frames) * 2, 0.0);
        for (uint32_t i = 0; i < frames; i++) {
            const double val = 0.7 * std::sin(2.0 * std::numbers::pi * modFreqHz * i / rate);
            modBuffer[i * 2] = val;
            modBuffer[i * 2 + 1] = val;
        }

        std::vector<double> out(static_cast<size_t>(frames) * 2, 0.0);
        AudioContext ctx { std::span(out.data(), out.size()), frames, rate };
        std::vector<std::span<const double>> sidechains { std::span<const double>(modBuffer.data(), modBuffer.size()) };
        ctx.deviceOutputBuffers = sidechains;
        dev.processAudio(ctx);
        return out;
    };

    // 1. Clean headroom (no slamming into tanh clip).
    const auto out44 = renderVocoderAtRate(44100, 0.0f, 800.0);
    QVERIFY(rmsLevel(out44) > 0.01);
    QVERIFY(peakLevel(out44) < 0.95);

    // 2. Sample-rate invariance between 44.1 kHz and 96 kHz.
    const auto out96 = renderVocoderAtRate(96000, 0.0f, 800.0);
    const double ratio = rmsLevel(out96) / rmsLevel(out44);
    QVERIFY2(ratio > 0.6 && ratio < 1.6, qPrintable(QString { "Vocoder 96k/44.1k RMS ratio=%1" }.arg(ratio)));

    // 3. Direct Mic sibilance HPF passes high-frequency consonants (~7 kHz) cleanly when enabled.
    const auto noSib = renderVocoderAtRate(44100, 0.0f, 7500.0);
    const auto withSib = renderVocoderAtRate(44100, 1.0f, 7500.0);
    QVERIFY(rmsLevel(withSib) > rmsLevel(noSib) * 3.0);
}

void StringVoiceV4Test::test_reset_shouldReplayPolyChordDeterministically()
{
    StringVoiceV4Device dev { "Test V4 Det" };
    dev.setSampleRate(44100);
    dev.setVoiceMale8(0.8f);
    dev.setVoiceMale4(0.5f);
    dev.setVoiceUpperMale8(0.7f);
    dev.setVoiceFemale4(0.6f);
    dev.setVibratoDepth(0.45f);
    dev.setVibratoRate(0.5f);
    dev.setVibratoDelay(0.1f);
    dev.setPanSpread(0.75f);

    const auto renderChord = [&dev]() {
        dev.reset();
        for (const uint8_t note : { uint8_t { 48 }, uint8_t { 52 }, uint8_t { 60 }, uint8_t { 67 } }) {
            dev.processMidiNoteOn(note, 110);
        }
        std::vector<double> out(4096 * 2, 0.0);
        auto ctx = makeContext(out, 4096, 44100);
        dev.processAudio(ctx);
        return out;
    };

    const auto first = renderChord();
    QVERIFY(rmsLevel(first) > 0.01);
    const auto second = renderChord();
    QCOMPARE(first.size(), second.size());
    double maxDiff { 0.0 };
    for (size_t i = 0; i < first.size(); i++) {
        maxDiff = std::max(maxDiff, std::abs(first[i] - second[i]));
    }
    QVERIFY2(maxDiff < 1.0e-12, qPrintable(QString::number(maxDiff)));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(string_voice_v4_test, noteahead::StringVoiceV4Test)
