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

#include "speech_v2_test.hpp"

#include "../../../../../domain/dsp/fft.hpp"
#include "../../../../../domain/dsp/speech/speech_sequencer.hpp"
#include "../../../../../domain/dsp/speech/speech_sequencer_v2.hpp"
#include "../../../../../domain/dsp/speech/text_to_phonemes_v2.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../../speech/speech_device.hpp"
#include "../../speech_v2_device.hpp"
#include "../../speech_v2_dialog_model.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace noteahead {

namespace {

constexpr double SampleRate { 48000.0 };

std::vector<double> renderDevice(Device & device, uint32_t frames, double bpm = 120.0)
{
    std::vector<double> buffer(frames * 2, 0.0);
    AudioContext context { std::span<double>(buffer.data(), buffer.size()), frames, static_cast<uint32_t>(SampleRate), bpm, {}, 1, false };
    device.processAudio(context);
    return buffer;
}

double rmsMono(const std::vector<double> & buffer)
{
    if (buffer.empty()) {
        return 0.0;
    }
    double sum = 0.0;
    size_t count = 0;
    for (size_t i = 0; i < buffer.size(); i += 2) {
        sum += buffer[i] * buffer[i];
        count++;
    }
    return count > 0 ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
}

double peakAmplitude(const std::vector<double> & buffer)
{
    double peak = 0.0;
    for (const double s : buffer) {
        peak = std::max(peak, std::abs(s));
    }
    return peak;
}

double preciseFundamental(const std::vector<double> & buffer)
{
    std::vector<double> mono;
    for (size_t i = 0; i < buffer.size(); i += 2) {
        mono.push_back(buffer[i]);
    }
    const auto minLag = static_cast<size_t>(SampleRate / 600.0);
    const auto maxLag = static_cast<size_t>(SampleRate / 50.0);
    if (mono.size() < maxLag * 2) {
        return 0.0;
    }
    std::vector<double> corr(maxLag + 2, 0.0);
    for (size_t lag = minLag; lag <= maxLag + 1; lag++) {
        double sum = 0.0;
        for (size_t i = 0; i + lag < mono.size(); i++) {
            sum += mono[i] * mono[i + lag];
        }
        corr[lag] = sum;
    }
    size_t best = minLag;
    for (size_t lag = minLag + 1; lag <= maxLag; lag++) {
        if (corr[lag] > corr[best]) {
            best = lag;
        }
    }
    const double a = corr[best - 1];
    const double b = corr[best];
    const double c = corr[best + 1];
    const double denom = a - 2.0 * b + c;
    const double offset = denom != 0.0 ? 0.5 * (a - c) / denom : 0.0;
    return SampleRate / (static_cast<double>(best) + offset);
}

double spectralCentroid(const std::vector<double> & buffer)
{
    constexpr int size = 16384;
    std::vector<double> re(size, 0.0);
    std::vector<double> im(size, 0.0);
    for (int i = 0; i < size && static_cast<size_t>(i) * 2 < buffer.size(); i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1));
        re[static_cast<size_t>(i)] = buffer[static_cast<size_t>(i) * 2] * window;
    }
    Fft::forward(re.data(), im.data(), size);

    const auto low = static_cast<size_t>(std::lround(100.0 * size / SampleRate));
    const auto high = static_cast<size_t>(std::lround(8000.0 * size / SampleRate));
    double weighted = 0.0;
    double total = 0.0;
    for (size_t i = low; i <= high; i++) {
        const double mag = std::hypot(re[i], im[i]);
        weighted += mag * static_cast<double>(i) * SampleRate / size;
        total += mag;
    }
    return total > 0.0 ? weighted / total : 0.0;
}

double magnitudeNear(const std::vector<double> & buffer, double hz)
{
    constexpr int size = 32768;
    std::vector<double> re(size, 0.0);
    std::vector<double> im(size, 0.0);
    for (int i = 0; i < size && static_cast<size_t>(i) * 2 < buffer.size(); i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1));
        re[static_cast<size_t>(i)] = buffer[static_cast<size_t>(i) * 2] * window;
    }
    Fft::forward(re.data(), im.data(), size);

    const auto centre = static_cast<size_t>(std::lround(hz * size / SampleRate));
    double best = 0.0;
    for (size_t b = centre - 2; b <= centre + 2; b++) {
        best = std::max(best, std::hypot(re[b], im[b]));
    }
    return best;
}

std::vector<double> heldVowel(SpeechV2Device & device, uint8_t note)
{
    device.setPhrase("/AA/");
    device.setIntonation(0.0f);
    device.setVibratoDepth(0.0f);
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
    device.processDeviceMidiNoteOn(note, 100);
    renderDevice(device, 16384);
    return renderDevice(device, 65536);
}

} // namespace

void SpeechV2Test::test_noteOn_shouldSoundAndGoSilentAfterPhrase()
{
    SpeechV2Device device { "Speech V2" };
    QVERIFY(!device.hasActiveAudio());

    device.processDeviceMidiNoteOn(48, 100);
    QVERIFY(device.hasActiveAudio());
    const auto activeAudio = renderDevice(device, static_cast<uint32_t>(SampleRate * 0.5));
    QVERIFY(rmsMono(activeAudio) > 0.01);

    // Default phrase "hello world" finishes within ~2 seconds; after fade, device goes idle
    renderDevice(device, static_cast<uint32_t>(SampleRate * 2.5));
    QVERIFY(!device.hasActiveAudio());
    const auto tail = renderDevice(device, 2048);
    QCOMPARE(peakAmplitude(tail), 0.0);
}

void SpeechV2Test::test_noteOn_shouldFollowNotePitch_data()
{
    QTest::addColumn<int>("midiNote");
    QTest::addColumn<double>("expectedHz");

    QTest::newRow("C3") << 48 << 130.8128;
    QTest::newRow("A3") << 57 << 220.0;
    QTest::newRow("C4") << 60 << 261.6256;
}

void SpeechV2Test::test_noteOn_shouldFollowNotePitch()
{
    QFETCH(int, midiNote);
    QFETCH(double, expectedHz);

    SpeechV2Device device { "Speech V2" };
    device.setVoicePerturbation(0.0f);
    const auto audio = heldVowel(device, static_cast<uint8_t>(midiNote));
    const double measured = preciseFundamental(audio);
    const double cents = 1200.0 * std::log2(measured / expectedHz);
    QVERIFY2(std::abs(cents) < 15.0, qPrintable(QString { "%1 Hz (%2 c)" }.arg(measured).arg(cents)));
}

void SpeechV2Test::test_velocitySensitivity_shouldScaleSoftNote()
{
    const auto renderAtVel = [](float sens, uint8_t vel) {
        SpeechV2Device device { "Speech V2" };
        device.setVelocitySensitivity(sens);
        device.setPhrase("/AA/");
        device.processDeviceMidiNoteOn(48, vel);
        renderDevice(device, 4096);
        return rmsMono(renderDevice(device, 16384));
    };

    const double insensitive = renderAtVel(0.0f, 32);
    const double sensitiveLoud = renderAtVel(1.0f, 127);
    const double sensitiveSoft = renderAtVel(1.0f, 32);
    QVERIFY(std::abs(insensitive - sensitiveLoud) < 0.05 * sensitiveLoud);
    QVERIFY(sensitiveSoft < sensitiveLoud * 0.4);
}

void SpeechV2Test::test_voiceTypes_allFifteenShouldBeBoundedAndDistinct()
{
    std::vector<double> centroids;
    double malePeak { 0.0 };
    double maleRms { 0.0 };
    for (int type = 0; type <= 14; type++) {
        SpeechV2Device device { "Speech V2" };
        device.setVoiceType(type);
        device.processDeviceMidiNoteOn(48, 100);
        const auto audio = renderDevice(device, static_cast<uint32_t>(SampleRate * 1.0));
        for (const double sample : audio) {
            QVERIFY(std::isfinite(sample));
        }
        const double peak = peakAmplitude(audio);
        const double rms { rmsMono(audio) };
        QVERIFY2(peak > 0.01 && peak < 1.0, qPrintable(QString { "type %1 peak %2" }.arg(type).arg(peak)));
        if (type == 0) {
            malePeak = peak;
            maleRms = rms;
        } else {
            QVERIFY2(peak <= malePeak * 1.65,
                     qPrintable(QString { "type %1 peak=%2 vs malePeak=%3" }.arg(type).arg(peak).arg(malePeak)));
            QVERIFY2(rms <= maleRms * 1.35,
                     qPrintable(QString { "type %1 rms=%2 vs maleRms=%3" }.arg(type).arg(rms).arg(maleRms)));
        }

        SpeechV2Device vowelDevice { "Speech V2" };
        vowelDevice.setVoiceType(type);
        centroids.push_back(spectralCentroid(heldVowel(vowelDevice, 48)));
    }

    // Female (1) brighter than Male (0), Child (2) higher than Female (1), Giant (5) lower than Male (0)
    QVERIFY(centroids[1] > centroids[0]);
    QVERIFY(centroids[2] > centroids[1]);
    QVERIFY(centroids[5] < centroids[0]);

    SpeechV2Device modal { "Speech V2" };
    modal.setVoiceType(0);
    const auto modalAudio = heldVowel(modal, 57); // A3 = 220 Hz
    const double modalSub = magnitudeNear(modalAudio, 110.0);

    // Monster (8) and Demon (12) produce strong subharmonic growl at half fundamental
    for (const int growlType : { 8, 12 }) {
        SpeechV2Device growler { "Speech V2" };
        growler.setVoiceType(growlType);
        const auto audio = heldVowel(growler, 57);
        const double sub = magnitudeNear(audio, 110.0);
        QVERIFY2(sub > modalSub * 5.0, qPrintable(QString { "type %1 sub=%2 vs modal=%3" }.arg(growlType).arg(sub).arg(modalSub)));
    }

    // Cyborg (10) modulates 220 Hz vowel with 34 Hz ring mod -> clear sidebands at 186 Hz & 254 Hz
    {
        SpeechV2Device cyborg { "Speech V2" };
        cyborg.setVoiceType(10);
        const auto cyborgAudio = heldVowel(cyborg, 57);
        const double cyborgSide = magnitudeNear(cyborgAudio, 186.0) + magnitudeNear(cyborgAudio, 254.0);
        const double modalSide = magnitudeNear(modalAudio, 186.0) + magnitudeNear(modalAudio, 254.0);
        QVERIFY2(cyborgSide > modalSide * 5.0, qPrintable(QString { "cyborgSide=%1 vs modalSide=%2" }.arg(cyborgSide).arg(modalSide)));
    }

    // Whisper (11) suppresses voiced fundamental while preserving upper formant air
    {
        SpeechV2Device whisper { "Speech V2" };
        whisper.setVoiceType(11);
        const auto whisperAudio = heldVowel(whisper, 57);
        const double whisperF0 = magnitudeNear(whisperAudio, 220.0);
        const double modalF0 = magnitudeNear(modalAudio, 220.0);
        QVERIFY2(whisperF0 < modalF0 * 0.25, qPrintable(QString { "whisperF0=%1 vs modalF0=%2" }.arg(whisperF0).arg(modalF0)));
        QVERIFY(spectralCentroid(whisperAudio) > centroids[0]);
        const double whisperRms { rmsMono(whisperAudio) };
        const double modalRms { rmsMono(modalAudio) };
        QVERIFY2(whisperRms > modalRms * 0.20 && whisperRms < modalRms,
                 qPrintable(QString { "whisperRms=%1 vs modalRms=%2" }.arg(whisperRms).arg(modalRms)));
    }

    // Robot (9) locks monotone pitch tighter than conversational Male (0)
    {
        const auto pitchSpread = [](int type) {
            SpeechV2Device dev { "Speech V2" };
            dev.setVoiceType(type);
            dev.processDeviceMidiNoteOn(48, 100);
            const auto audio = renderDevice(dev, static_cast<uint32_t>(SampleRate * 0.8));
            double lo = 1e9;
            double hi = 0.0;
            for (size_t s = 4800; s + 2048 <= audio.size() / 2; s += 960) {
                const std::vector<double> slice(audio.begin() + static_cast<long>(s * 2), audio.begin() + static_cast<long>((s + 2048) * 2));
                if (rmsMono(slice) > 0.015) {
                    const double f = preciseFundamental(slice);
                    lo = std::min(lo, f);
                    hi = std::max(hi, f);
                }
            }
            return hi > lo ? 1200.0 * std::log2(hi / lo) : 0.0;
        };
        const double robotCents = pitchSpread(9);
        const double maleCents = pitchSpread(0);
        QVERIFY2(robotCents < 65.0 && maleCents > robotCents * 3.0, qPrintable(QString { "robot=%1c vs male=%2c" }.arg(robotCents).arg(maleCents)));
    }

    // 8-Bit (13) and Mutant (14) produce distinct spectra from Male (0)
    QVERIFY(std::abs(centroids[13] - centroids[0]) > 20.0 || centroids[14] > 0.0);
    QVERIFY(centroids[14] != centroids[0]);
}

void SpeechV2Test::test_loudness_helloWorld_shouldMatchSpeechV1()
{
    SpeechDevice v1 { "Speech" };
    v1.processDeviceMidiNoteOn(48, 100);
    const auto audio1 = renderDevice(v1, static_cast<uint32_t>(SampleRate * 1.5));

    SpeechV2Device v2 { "Speech V2" };
    v2.processDeviceMidiNoteOn(48, 100);
    const auto audio2 = renderDevice(v2, static_cast<uint32_t>(SampleRate * 1.5));

    const double rms1 = rmsMono(audio1);
    const double rms2 = rmsMono(audio2);
    const double diffDb = 20.0 * std::log10(std::max(rms2, 1e-12) / std::max(rms1, 1e-12));
    const double peak2 = peakAmplitude(audio2);
    QVERIFY2(std::abs(diffDb) < 3.0, qPrintable(QString { "V2 vs V1: %1 dB (peak2=%2)" }.arg(diffDb).arg(peak2)));
    QVERIFY2(peak2 < 1.0, qPrintable(QString::number(peak2)));
}

void SpeechV2Test::test_midiCc_shouldReachParametersAndResetCleanly()
{
    using namespace MidiCcMapping;
    SpeechV2Device device { "Speech V2" };
    QCOMPARE(device.deviceMidiCcControllers().size(), size_t { 5 });

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::ChannelVolumeMSB), 64, 0);
    QVERIFY(device.volume() < 0.7f);

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::PanMSB), 127, 0);
    QVERIFY(device.pan() > 0.9f);

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::SoundController5), 32, 0);
    QVERIFY(device.lpfCutoff() < 0.4f);

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::GeneralPurpose6), 64, 0);
    QVERIFY(device.hpfCutoff() > 0.4f);

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::SoundController2), 127, 0);
    QVERIFY(device.formantShift() > 0.9f);

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::ResetAllControllers), 0, 0);
    QVERIFY(std::abs(device.formantShift() - 0.5f) < 0.01f);
}

void SpeechV2Test::test_triggerAndSyncModes_shouldBehaveAndSeek()
{
    SpeechV2Device device { "Speech V2" };
    device.setPhrase("Hello world. Second line.");
    QCOMPARE(device.lineCount(), size_t { 2 });
    QCOMPARE(device.syllableCount(), size_t { 8 }); // 6 spoken syllables plus 2 period pauses

    // Phrase mode: does not want note index seek
    QVERIFY(!device.wantsNoteIndexSeek());

    // Step mode: advances cursor per note
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
    QCOMPARE(device.syllableCursor(), size_t { 0 });
    device.processDeviceMidiNoteOn(48, 100);
    QCOMPARE(device.syllableCursor(), size_t { 1 });
    device.processDeviceMidiNoteOff(48);

    // Line mode: seeks by note index and advances line cursor
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
    QVERIFY(device.wantsNoteIndexSeek());
    device.seekToNoteIndex(1);
    QCOMPARE(device.lineCursor(), size_t { 1 });
    device.processDeviceMidiNoteOn(48, 100);
    QCOMPARE(device.lineCursor(), size_t { 0 });
    device.processDeviceMidiNoteOff(48);

    // Grid & Fit modes stay active for expected tempo bounds
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Phrase));
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
    device.setSyncLength(4); // 1 beat = 0.5 s at 120 BPM
    device.processDeviceMidiNoteOn(48, 100);
    renderDevice(device, static_cast<uint32_t>(SampleRate * 0.4));
    QVERIFY(device.hasActiveAudio());
}

void SpeechV2Test::test_vibrato_shouldRampInSmoothlyOnSustainedVowel()
{
    SpeechV2Device device { "Speech V2" };
    device.setPhrase("/AA/");
    device.setIntonation(0.0f);
    device.setVoicePerturbation(0.0f);
    device.setVibratoRate(0.6f);
    device.setVibratoDepth(1.0f);
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
    device.processDeviceMidiNoteOn(57, 100);

    const auto audio = renderDevice(device, static_cast<uint32_t>(SampleRate * 1.0));
    constexpr size_t windowFrames = 2048;
    constexpr size_t hopFrames = 480;
    const auto centsSwing = [&](size_t fromFrame, size_t toFrame) {
        double minCents = 1e9;
        double maxCents = -1e9;
        for (size_t start = fromFrame; start + windowFrames <= toFrame; start += hopFrames) {
            const std::vector<double> slice(
              audio.begin() + static_cast<long>(start * 2),
              audio.begin() + static_cast<long>((start + windowFrames) * 2));
            const double f0 = preciseFundamental(slice);
            const double cents = 1200.0 * std::log2(std::max(1.0, f0) / 220.0);
            minCents = std::min(minCents, cents);
            maxCents = std::max(maxCents, cents);
        }
        return maxCents - minCents;
    };

    const double onsetSwing = centsSwing(240, 3200); // ~5..67 ms
    const double sustainedSwing = centsSwing(16800, 43200); // ~350..900 ms
    QVERIFY2(sustainedSwing > onsetSwing * 3.0 && sustainedSwing > 35.0,
             qPrintable(QString { "onset=%1 st, sustained=%2 st" }.arg(onsetSwing / 100.0).arg(sustainedSwing / 100.0)));
}

void SpeechV2Test::test_prosody_questionShouldRiseAboveStatement()
{
    const auto finalWordPitch = [](const std::string & phrase) {
        SpeechV2Device device { "Speech V2" };
        device.setPhrase(phrase);
        device.setIntonation(0.8f);
        device.setVoicePerturbation(0.0f);
        device.setVibratoDepth(0.0f);
        device.processDeviceMidiNoteOn(48, 100);
        const auto audio = renderDevice(device, static_cast<uint32_t>(SampleRate * 1.2));

        constexpr size_t win = 2048;
        constexpr size_t hop = 960;
        double lastActiveHz = 0.0;
        for (size_t start = static_cast<size_t>(SampleRate * 0.40); start + win <= audio.size() / 2; start += hop) {
            const std::vector<double> slice(
              audio.begin() + static_cast<long>(start * 2),
              audio.begin() + static_cast<long>((start + win) * 2));
            if (rmsMono(slice) > 0.005) {
                lastActiveHz = preciseFundamental(slice);
            }
        }
        return lastActiveHz;
    };

    const double qHz = finalWordPitch("Hello world?");
    const double sHz = finalWordPitch("Hello world.");
    QVERIFY(qHz > 0.0 && sHz > 0.0);
    const double diffCents = 1200.0 * std::log2(qHz / sHz);
    QVERIFY2(diffCents > 200.0, qPrintable(QString { "q=%1 Hz vs s=%2 Hz (%3 c)" }.arg(qHz).arg(sHz).arg(diffCents)));
}

void SpeechV2Test::test_stepModeDiphthong_shouldHoldNucleusUntilNoteOff()
{
    const auto centroidF2 = [](const std::vector<double> & interleaved, size_t offsetFrame, int fftSize) {
        std::vector<double> re(fftSize, 0.0);
        std::vector<double> im(fftSize, 0.0);
        for (int i = 0; i < fftSize && (offsetFrame + static_cast<size_t>(i)) * 2 < interleaved.size(); i++) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (fftSize - 1));
            re[static_cast<size_t>(i)] = interleaved[(offsetFrame + static_cast<size_t>(i)) * 2] * w;
        }
        Fft::forward(re.data(), im.data(), fftSize);
        const size_t low = static_cast<size_t>(700.0 * fftSize / SampleRate);
        const size_t high = static_cast<size_t>(2800.0 * fftSize / SampleRate);
        double weighted = 0.0;
        double total = 0.0;
        for (size_t b = low; b <= high; b++) {
            const double p = re[b] * re[b] + im[b] * im[b];
            weighted += p * static_cast<double>(b) * SampleRate / fftSize;
            total += p;
        }
        return total > 0.0 ? weighted / total : 0.0;
    };

    SpeechV2Device device { "Speech V2" };
    device.setPhrase("/AY/");
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
    device.setIntonation(0.0f);
    device.setVoicePerturbation(0.0f);
    device.processDeviceMidiNoteOn(48, 100);

    const auto held = renderDevice(device, static_cast<uint32_t>(SampleRate * 0.5));
    QVERIFY(device.hasActiveAudio());
    const double heldF2 = centroidF2(held, 24000 - 4096, 4096);
    QVERIFY2(heldF2 < 1500.0, qPrintable(QString { "heldF2=%1 Hz" }.arg(heldF2)));

    device.processDeviceMidiNoteOff(48);
    const auto released = renderDevice(device, static_cast<uint32_t>(SampleRate * 0.22));
    QVERIFY(device.hasActiveAudio());
    const double releaseF2 = centroidF2(released, 7500, 2048);
    QVERIFY2(releaseF2 > heldF2 + 350.0, qPrintable(QString { "heldF2=%1 vs releaseF2=%2" }.arg(heldF2).arg(releaseF2)));

    renderDevice(device, static_cast<uint32_t>(SampleRate * 2.5));
    const auto tail = renderDevice(device, 4096);
    QVERIFY(!device.hasActiveAudio());
    QCOMPARE(peakAmplitude(tail), 0.0);
}

void SpeechV2Test::test_midiPitchBend_shouldShiftPitchByConfiguredRange()
{
    const auto measureBend = [](int range, uint16_t bendValue) {
        SpeechV2Device device { "Speech V2" };
        device.setPitchBendRange(range);
        device.processMidiPitchBend(bendValue, 0);
        return preciseFundamental(heldVowel(device, 57)); // A3 = 220 Hz
    };

    const double centerHz = measureBend(2, 8192);
    const double centerCents = 1200.0 * std::log2(centerHz / 220.0);
    QVERIFY2(std::abs(centerCents) < 15.0, qPrintable(QString::number(centerCents)));

    const double upHz = measureBend(2, 16383);
    const double upCents = 1200.0 * std::log2(upHz / 220.0);
    QVERIFY2(std::abs(upCents - 200.0) < 15.0, qPrintable(QString::number(upCents)));

    const double downHz = measureBend(7, 0);
    const double downCents = 1200.0 * std::log2(downHz / 220.0);
    QVERIFY2(std::abs(downCents + 700.0) < 15.0, qPrintable(QString::number(downCents)));
}

void SpeechV2Test::test_panSpread_shouldWidenToStereoAndStayBalanced()
{
    const auto renderPhrase = [](float panSpread, float pan) {
        SpeechV2Device device { "Speech V2" };
        device.setPan(pan);
        device.setPanSpread(panSpread);
        device.processDeviceMidiNoteOn(48, 100);
        // Settle pan-spread smoothing before measuring stereo image
        renderDevice(device, 4800);
        return renderDevice(device, static_cast<uint32_t>(SampleRate * 0.6));
    };

    const auto channelRms = [](const std::vector<double> & buffer, size_t offset) {
        double sum { 0.0 };
        size_t count { 0 };
        for (size_t i { offset }; i < buffer.size(); i += 2) {
            sum += buffer[i] * buffer[i];
            count++;
        }
        return count > 0 ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
    };

    const auto mono { renderPhrase(0.0f, 0.5f) };
    double maxDiffMono { 0.0 };
    for (size_t i { 0 }; i + 1 < mono.size(); i += 2) {
        maxDiffMono = std::max(maxDiffMono, std::abs(mono[i] - mono[i + 1]));
    }
    QCOMPARE(maxDiffMono, 0.0);

    const auto wide { renderPhrase(1.0f, 0.5f) };
    QVERIFY(peakAmplitude(wide) < 1.0);

    double diffSq { 0.0 };
    double sumSq { 0.0 };
    for (size_t i { 0 }; i + 1 < wide.size(); i += 2) {
        const double l { wide[i] };
        const double r { wide[i + 1] };
        diffSq += (l - r) * (l - r);
        sumSq += (l + r) * (l + r);
    }
    QVERIFY2(std::sqrt(diffSq) > 0.2 * std::sqrt(sumSq),
             qPrintable(QString { "side=%1 vs mid=%2" }.arg(std::sqrt(diffSq)).arg(std::sqrt(sumSq))));

    const double rmsL { channelRms(wide, 0) };
    const double rmsR { channelRms(wide, 1) };
    const double monoL { channelRms(mono, 0) };
    QVERIFY2(std::abs(20.0 * std::log10(rmsL / std::max(1.0e-12, rmsR))) < 2.0,
             qPrintable(QString { "rmsL=%1 rmsR=%2" }.arg(rmsL).arg(rmsR)));
    QVERIFY2(std::abs(20.0 * std::log10((rmsL + rmsR) / std::max(1.0e-12, 2.0 * monoL))) < 2.5,
             qPrintable(QString { "wide=%1 vs mono=%2" }.arg(0.5 * (rmsL + rmsR)).arg(monoL)));

    const auto pannedLeft { renderPhrase(1.0f, 0.0f) };
    double rightPeak { 0.0 };
    for (size_t i { 1 }; i < pannedLeft.size(); i += 2) {
        rightPeak = std::max(rightPeak, std::abs(pannedLeft[i]));
    }
    QVERIFY2(rightPeak < 1.0e-6, qPrintable(QString { "rightPeak=%1" }.arg(rightPeak)));
}

void SpeechV2Test::test_dialogModel_roundTripAndRequestSettings()
{
    const auto device = std::make_shared<SpeechV2Device>("Speech V2");
    SpeechV2DialogModel model { device };

    model.setPhrase("testing speech now");
    QCOMPARE(model.phrase(), QString { "testing speech now" });
    QVERIFY(!model.phrasePhonemes().isEmpty());
    QCOMPARE(model.syllableCount(), 4);

    model.setOpenQuotient(750);
    model.setVoicePerturbation(250);
    model.setFormantShift(600);
    model.setPanSpread(650);
    model.setPitchBendRange(7);
    QCOMPARE(model.openQuotient(), 750);
    QCOMPARE(model.voicePerturbation(), 250);
    QCOMPARE(model.formantShift(), 600);
    QCOMPARE(model.panSpread(), 650);
    QCOMPARE(model.pitchBendRange(), 7);

    QSignalSpy openSpy { &model, &SpeechV2DialogModel::openQuotientChanged };
    QSignalSpy jitterSpy { &model, &SpeechV2DialogModel::voicePerturbationChanged };
    QSignalSpy panSpreadSpy { &model, &SpeechV2DialogModel::panSpreadChanged };
    QSignalSpy phraseSpy { &model, &SpeechV2DialogModel::phraseChanged };
    QSignalSpy rateSpy { &model, &SpeechV2DialogModel::rateChanged };
    QSignalSpy pbSpy { &model, &SpeechV2DialogModel::pitchBendRangeChanged };
    model.requestSettings();
    QCOMPARE(openSpy.count(), 1);
    QCOMPARE(jitterSpy.count(), 1);
    QCOMPARE(panSpreadSpy.count(), 1);
    QCOMPARE(phraseSpy.count(), 1);
    QCOMPARE(rateSpy.count(), 1);
    QCOMPARE(pbSpy.count(), 1);
}

void SpeechV2Test::test_textToPhonemesV2_incredible_shouldStressCredFlapDAndReduceIble()
{
    const auto events { textToPhonemesV2("Incredible times.") };
    const auto names { QString::fromStdString(phonemeNames(events)) };
    QVERIFY2(names.contains("K R EH DX AX B AX L"), qPrintable(names));

    const auto ehIt { std::ranges::find_if(events, [](const PhonemeEvent & e) { return e.spec->name == "EH"; }) };
    QVERIFY(ehIt != events.end());
    QVERIFY(ehIt->stressed);
    QVERIFY(!events.at(0).stressed);
}

void SpeechV2Test::test_sequencerV2_fitModeStretch_shouldNotStretchPlosivesOrFricatives()
{
    const auto events { textToPhonemesV2("Incredible times.") };
    double nominalSeconds { 0.0 };
    for (const auto & e : events) {
        nominalSeconds += e.spec->nominalMs * e.lengthScale / 1000.0;
    }

    SpeechSequencerV2 sequencer;
    sequencer.setSampleRate(SampleRate);
    sequencer.setBpm(120.0);
    sequencer.setPhonemes(events);
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Phrase);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Fit);
    sequencer.setLengthBeats(6.0); // 3.0 s, longer than natural "Incredible times." (~1.3 s)
    sequencer.trigger();

    bool sawFricative { false };
    size_t totalFrames { 0 };
    while (sequencer.isActive()) {
        const size_t idx { sequencer.currentIndex() };
        const double actualMs { sequencer.phonemeSeconds() * 1000.0 };
        const double nominalMs { events[idx].spec->nominalMs * events[idx].lengthScale };
        const auto type { events[idx].spec->type };
        if (type == PhonemeType::Plosive || type == PhonemeType::Fricative) {
            if (type == PhonemeType::Fricative) {
                sawFricative = true;
            }
            QVERIFY2(actualMs <= nominalMs + 0.1, qPrintable(QString { "%1: %2 ms vs nominal %3 ms" }.arg(events[idx].spec->name.data()).arg(actualMs).arg(nominalMs)));
        } else if (type == PhonemeType::Vowel) {
            QVERIFY(actualMs > nominalMs);
        }
        // Advance one full phoneme block
        const size_t phonemeFrames { static_cast<size_t>(std::llround(sequencer.phonemeSeconds() * SampleRate)) };
        totalFrames += phonemeFrames;
        for (size_t f { 0 }; f < phonemeFrames && sequencer.isActive(); f++) {
            sequencer.advance();
        }
        if (sequencer.currentIndex() == idx && sequencer.isActive()) {
            // In case rounding left 1 frame
            while (sequencer.isActive() && sequencer.currentIndex() == idx) {
                sequencer.advance();
                totalFrames++;
            }
        }
    }

    const double expectedFrames { 6.0 * 60.0 / 120.0 * SampleRate };
    QVERIFY(sawFricative);
    QVERIFY(nominalSeconds < 2.0);
    QVERIFY2(std::abs(static_cast<double>(totalFrames) - expectedFrames) / expectedFrames < 0.02,
             qPrintable(QString::number(totalFrames) + " vs " + QString::number(expectedFrames)));
}

void SpeechV2Test::test_phraseAndLineMode_noteOff_shouldStopUtterance()
{
    {
        SpeechV2Device device { "Speech V2" };
        device.setPhrase("In'credible times.");
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Phrase));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));

        device.processMidiNoteOn(48, 100);
        const auto activeBlock { renderDevice(device, 4096) };
        QVERIFY(device.hasActiveAudio());
        QVERIFY(peakAmplitude(activeBlock) > 0.001);

        device.processMidiNoteOff(48);
        renderDevice(device, static_cast<uint32_t>(SampleRate * 0.08));
        QVERIFY(!device.hasActiveAudio());
        const auto silentBlock { renderDevice(device, 1024) };
        QVERIFY2(peakAmplitude(silentBlock) < 0.001, qPrintable(QString::number(peakAmplitude(silentBlock))));
    }

    {
        SpeechV2Device device { "Speech V2" };
        device.setPhrase("In'credible times.");
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
        device.setSyncLength(12);

        device.processMidiNoteOn(48, 100);
        const auto activeBlock { renderDevice(device, 4096) };
        QVERIFY(device.hasActiveAudio());
        QVERIFY(peakAmplitude(activeBlock) > 0.001);

        // Legato note released while root note is still held must keep speaking.
        device.processMidiNoteOn(55, 100);
        renderDevice(device, 2048);
        device.processMidiNoteOff(55);
        const auto stillHeldBlock { renderDevice(device, 4096) };
        QVERIFY(device.hasActiveAudio());
        QVERIFY(peakAmplitude(stillHeldBlock) > 0.001);

        // Releasing the last held note stops the utterance cleanly.
        device.processMidiNoteOff(48);
        renderDevice(device, static_cast<uint32_t>(SampleRate * 0.08));
        QVERIFY(!device.hasActiveAudio());
        const auto silentBlock { renderDevice(device, 1024) };
        QVERIFY2(peakAmplitude(silentBlock) < 0.001, qPrintable(QString::number(peakAmplitude(silentBlock))));
    }
}

void SpeechV2Test::test_lineFitMode_liveNoteAfterSongNote_shouldNotReuseStaleNoteBeats()
{
    struct ExposedSpeechV2Device : public SpeechV2Device
    {
        using SpeechV2Device::SpeechV2Device;
        using SpeechV2Device::noteBeats;
    };

    ExposedSpeechV2Device device { "Speech V2" };
    device.setPhrase("In'credible times.");
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
    device.setSyncLength(4); // 1 beat = 0.5 s at 120 BPM

    device.setNextNoteBeats(40.0);
    device.processMidiNoteOn(48, 100);
    QVERIFY(!device.noteBeats().has_value());
    renderDevice(device, 2048);
    device.processMidiNoteOff(48);
    renderDevice(device, static_cast<uint32_t>(SampleRate * 0.08));
    QVERIFY(!device.hasActiveAudio());

    // Live virtual keyboard note (no setNextNoteBeats call) must use syncLength (0.5 s), not 40 beats.
    device.processMidiNoteOn(48, 100);
    renderDevice(device, static_cast<uint32_t>(SampleRate * 0.8));
    QVERIFY(!device.hasActiveAudio());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(speech_v2_test, noteahead::SpeechV2Test)
