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

#include "synth_5_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/fft.hpp"
#include "../../../../../domain/dsp/synth_5_voice.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../synth_5_device.hpp"
#include "../../synth_5_keys.hpp"
#include "../../synth_5_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <numeric>
#include <ranges>
#include <set>
#include <utility>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

constexpr double SampleRate { 48000.0 };

struct Stereo
{
    std::vector<double> left;
    std::vector<double> right;

    std::vector<double> mono() const
    {
        std::vector<double> out(left.size());
        for (size_t i { 0 }; i < left.size(); i++) {
            out.at(i) = 0.5 * (left.at(i) + right.at(i));
        }
        return out;
    }
};

void render(Synth5Device & device, double seconds, Stereo & out, uint8_t oversampleFactor = 2)
{
    constexpr uint32_t BlockSize { 512 };
    const auto blocks = static_cast<int>(std::round(seconds * SampleRate / static_cast<double>(BlockSize)));
    std::vector<double> block(BlockSize * 2);
    for (int b { 0 }; b < blocks; b++) {
        std::ranges::fill(block, 0.0);
        AudioContext context {
            .buffer = block,
            .frameCount = BlockSize,
            .sampleRate = static_cast<uint32_t>(SampleRate),
            .oversampleFactor = oversampleFactor,
        };
        device.processAudio(context);
        for (size_t i { 0 }; i < BlockSize; i++) {
            out.left.push_back(block.at(i * 2));
            out.right.push_back(block.at(i * 2 + 1));
        }
    }
}

std::unique_ptr<Synth5Device> exactDevice()
{
    auto device = std::make_unique<Synth5Device>("Synth 5");
    device->setKnob(Xml::xmlKeyVintage(), 0.0f);
    return device;
}

double rms(const std::vector<double> & x, double from, double to)
{
    const auto a = static_cast<size_t>(std::max(0.0, from) * SampleRate);
    const auto b = std::min(x.size(), static_cast<size_t>(std::max(from, to) * SampleRate));
    double sum { 0.0 };
    for (size_t i { a }; i < b; i++) {
        sum += x.at(i) * x.at(i);
    }
    return b > a ? std::sqrt(sum / static_cast<double>(b - a)) : 0.0;
}

double rmsDiff(const std::vector<double> & a, const std::vector<double> & b)
{
    const auto count = std::min(a.size(), b.size());
    double sum { 0.0 };
    for (size_t i { 0 }; i < count; i++) {
        const double d { a.at(i) - b.at(i) };
        sum += d * d;
    }
    return count > 0 ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
}

bool allFinite(const Stereo & s)
{
    const auto finiteSample = [](double v) { return std::isfinite(v); };
    return std::ranges::all_of(s.left, finiteSample) && std::ranges::all_of(s.right, finiteSample);
}

double peakHz(const std::vector<double> & x, double lowHz, double highHz, double from, double to)
{
    const auto a = static_cast<size_t>(from * SampleRate);
    const auto b = std::min(x.size(), static_cast<size_t>(to * SampleRate));
    const auto n = b - a;
    if (n == 0) {
        return 0.0;
    }
    double bestHz { lowHz };
    double best { 0.0 };
    const double step { std::max(0.25, (highHz - lowHz) / 300.0) };
    for (double hz { lowHz }; hz <= highHz; hz += step) {
        std::complex<double> sum {};
        const double w { 2.0 * std::numbers::pi * hz / SampleRate };
        for (size_t i { 0 }; i < n; i += 2) {
            const double window { 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)) };
            sum += x.at(a + i) * window * std::polar(1.0, -w * static_cast<double>(i));
        }
        if (const double mag = std::abs(sum); mag > best) {
            best = mag;
            bestHz = hz;
        }
    }
    return bestHz;
}

double spectralCentroid(const std::vector<double> & x, double from, double to)
{
    constexpr int N { 4096 };
    const auto a = static_cast<size_t>(std::max(0.0, from) * SampleRate);
    const auto b = std::min(x.size(), static_cast<size_t>(std::max(from, to) * SampleRate));
    if (b <= a) {
        return 0.0;
    }
    const size_t len { std::min<size_t>(b - a, N) };
    std::vector<double> windowed(N, 0.0);
    for (size_t i { 0 }; i < len; i++) {
        const double w { 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(len)) };
        windowed.at(i) = x.at(a + i) * w;
    }
    std::vector<double> re(N / 2 + 1, 0.0);
    std::vector<double> im(N / 2 + 1, 0.0);
    Fft::forwardReal(windowed.data(), re.data(), im.data(), N);

    double weighted { 0.0 };
    double totalMag { 0.0 };
    for (int k { 1 }; k <= N / 2; k++) {
        const double hz { static_cast<double>(k) * SampleRate / static_cast<double>(N) };
        if (hz < 50.0 || hz > 16000.0) {
            continue;
        }
        const double mag { std::hypot(re.at(static_cast<size_t>(k)), im.at(static_cast<size_t>(k))) };
        weighted += hz * mag;
        totalMag += mag;
    }
    return totalMag > 0.0 ? weighted / totalMag : 0.0;
}

double halvesDifference(const std::vector<float> & preview)
{
    const size_t half { preview.size() / 2 };
    double largest { 0.0 };
    for (size_t i { 2 }; i + 2 < half; i++) {
        largest = std::max(largest, static_cast<double>(std::abs(preview.at(i) - preview.at(i + half))));
    }
    return largest;
}

double maxPreviewDiff(const std::vector<float> & a, const std::vector<float> & b)
{
    double largest { 0.0 };
    for (size_t i { 0 }; i < std::min(a.size(), b.size()); i++) {
        largest = std::max(largest, static_cast<double>(std::abs(a.at(i) - b.at(i))));
    }
    return largest;
}

} // namespace

void Synth5Test::test_noteOnAndNoteOff_shouldPlayAndSilence()
{
    auto device = exactDevice();
    device->processDeviceMidiNoteOn(60, 100);
    QVERIFY(device->hasActiveAudio());
    QCOMPARE(device->activeVoiceCount(), size_t { 1 });

    Stereo active;
    render(*device, 0.2, active);
    QVERIFY(allFinite(active));
    QVERIFY(rms(active.mono(), 0.01, 0.19) > 1.0e-3);

    device->processDeviceMidiNoteOff(60);
    Stereo release;
    render(*device, 1.5, release);
    QVERIFY(allFinite(release));
    QVERIFY(!device->hasActiveAudio());
    QCOMPARE(device->activeVoiceCount(), size_t { 0 });
    QVERIFY(rms(release.mono(), 1.2, 1.49) < 1.0e-4);
}

void Synth5Test::test_pitchAccuracy_a4_andOctaveShift()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 1.0f);

    device->processMidiNoteOn(69, 100);
    Stereo a4;
    render(*device, 0.4, a4);
    const double f440 { peakHz(a4.mono(), 420.0, 460.0, 0.05, 0.39) };
    QVERIFY2(std::abs(f440 - 440.0) < 2.0, qPrintable(QString("Expected ~440 Hz, got %1").arg(f440)));

    device->setOctave(1);
    device->resetDeviceAudio();
    device->processMidiNoteOn(69, 100);
    Stereo a5;
    render(*device, 0.4, a5);
    const double f880 { peakHz(a5.mono(), 850.0, 910.0, 0.05, 0.39) };
    QVERIFY2(std::abs(f880 - 880.0) < 4.0, qPrintable(QString("Expected ~880 Hz, got %1").arg(f880)));

    device->setOctave(-1);
    device->resetDeviceAudio();
    device->processMidiNoteOn(69, 100);
    Stereo a3;
    render(*device, 0.4, a3);
    const double f220 { peakHz(a3.mono(), 205.0, 235.0, 0.05, 0.39) };
    QVERIFY2(std::abs(f220 - 220.0) < 2.0, qPrintable(QString("Expected ~220 Hz, got %1").arg(f220)));
}

void Synth5Test::test_polyphony_fiveVoicesAndVoiceStealing()
{
    auto device = exactDevice();
    const std::vector<uint8_t> fiveNotes { 60, 62, 64, 65, 67 };
    for (uint8_t note : fiveNotes) {
        device->processDeviceMidiNoteOn(note, 100);
        Stereo step;
        render(*device, 0.02, step);
    }

    QCOMPARE(device->activeVoiceCount(), Synth5Device::MaxVoices);
    const auto notesBefore = device->soundingNotes();
    for (uint8_t note : fiveNotes) {
        QVERIFY(std::ranges::find(notesBefore, note) != notesBefore.end());
    }

    device->processDeviceMidiNoteOn(69, 100);
    Stereo afterSteal;
    render(*device, 0.02, afterSteal);

    QCOMPARE(device->activeVoiceCount(), Synth5Device::MaxVoices);
    const auto notesAfter = device->soundingNotes();
    QVERIFY(std::ranges::find(notesAfter, uint8_t { 69 }) != notesAfter.end());
    QVERIFY(std::ranges::find(notesAfter, uint8_t { 60 }) == notesAfter.end());
}

void Synth5Test::test_unison_detuneAndNotePriority()
{
    auto device = exactDevice();
    device->setChoice(Xml::xmlKeyUnison(), 1);
    device->setKnob(Xml::xmlKeyCutoff(), 0.9f);
    device->setKnob(Xml::xmlKeyUnisonDetune(), 0.0f);

    device->processDeviceMidiNoteOn(60, 100);
    QCOMPARE(device->activeVoiceCount(), Synth5Device::MaxVoices);
    Stereo tight;
    render(*device, 0.3, tight);

    device->resetDeviceAudio();
    device->setKnob(Xml::xmlKeyUnisonDetune(), 0.85f);
    device->processDeviceMidiNoteOn(60, 100);
    Stereo detuned;
    render(*device, 0.3, detuned);
    QVERIFY(rmsDiff(tight.mono(), detuned.mono()) > 1.0e-3);

    // Note priority: Low
    device->resetDeviceAudio();
    device->setChoice(Xml::xmlKeyNotePriority(), static_cast<int>(Synth5Device::NotePriority::Low));
    device->processDeviceMidiNoteOn(60, 100);
    device->processDeviceMidiNoteOn(64, 100);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 60 });
    device->processDeviceMidiNoteOn(57, 100);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 57 });
    device->processDeviceMidiNoteOff(57);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 60 });
    device->processDeviceMidiNoteOff(60);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 64 });

    // Note priority: High
    device->resetDeviceAudio();
    device->setChoice(Xml::xmlKeyNotePriority(), static_cast<int>(Synth5Device::NotePriority::High));
    device->processDeviceMidiNoteOn(60, 100);
    device->processDeviceMidiNoteOn(64, 100);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 64 });
    device->processDeviceMidiNoteOn(57, 100);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 64 });
    device->processDeviceMidiNoteOff(64);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 60 });

    // Note priority: Last
    device->resetDeviceAudio();
    device->setChoice(Xml::xmlKeyNotePriority(), static_cast<int>(Synth5Device::NotePriority::Last));
    device->processDeviceMidiNoteOn(60, 100);
    device->processDeviceMidiNoteOn(64, 100);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 64 });
    device->processDeviceMidiNoteOn(57, 100);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 57 });
    device->processDeviceMidiNoteOff(57);
    QCOMPARE(device->soundingNotes().front(), uint8_t { 64 });
}

void Synth5Test::test_glide_polyAndUnison_shouldSweepSmoothly()
{
    for (int unisonMode : { 0, 1 }) {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyCutoff(), 1.0f);
        device->setKnob(Xml::xmlKeyGlide(), 0.85f);
        device->setKnob(Xml::xmlKeyUnisonDetune(), 0.0f);
        device->setChoice(Xml::xmlKeyUnison(), unisonMode);

        device->processDeviceMidiNoteOn(57, 100); // A3 = 220 Hz
        Stereo initial;
        render(*device, 0.25, initial);
        device->processDeviceMidiNoteOff(57);

        device->processDeviceMidiNoteOn(69, 100); // A4 = 440 Hz
        Stereo earlyGlide;
        render(*device, 0.25, earlyGlide);
        const double midHz { peakHz(earlyGlide.mono(), 220.0, 440.0, 0.02, 0.2) };
        QVERIFY2(midHz > 230.0 && midHz < 420.0, qPrintable(QString("Expected mid-glide pitch between 230 and 420 Hz, got %1").arg(midHz)));

        Stereo settled;
        render(*device, 3.0, settled);
        const double settledHz { peakHz(settled.mono(), 420.0, 460.0, 2.5, 2.95) };
        QVERIFY2(std::abs(settledHz - 440.0) < 5.0, qPrintable(QString("Expected settled pitch ~440 Hz, got %1").arg(settledHz)));
    }
}

void Synth5Test::test_hardSync_oscBToOscA_shouldShapeOscA()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 1.0f);
    device->setKnob(Xml::xmlKeyVco1Level(), 1.0f);
    device->setKnob(Xml::xmlKeyVco2Level(), 0.0f);
    device->setChoice(Xml::xmlKeyVco1Pitch(), 7);
    device->setChoice(Xml::xmlKeyVco2CoarseTune(), 0);
    device->setChoice(Xml::xmlKeyVco1Sync(), 0);

    device->processDeviceMidiNoteOn(60, 100);
    Stereo unsynced;
    render(*device, 0.2, unsynced);

    device->resetDeviceAudio();
    device->setChoice(Xml::xmlKeyVco1Sync(), 1);
    device->processDeviceMidiNoteOn(60, 100);
    Stereo synced;
    render(*device, 0.2, synced);

    QVERIFY(rmsDiff(unsynced.mono(), synced.mono()) > 1.0e-3);
}

void Synth5Test::test_polyMod_filterEnvAndOscB_shouldModulateTargets()
{
    // Filter Env -> Freq A, PW A, Filter
    {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyVco1Level(), 1.0f);
        device->setKnob(Xml::xmlKeyVco2Level(), 0.0f);
        device->setChoice(Xml::xmlKeySawEnabled(), 0);
        device->setChoice(Xml::xmlKeyPulseEnabled(), 1);
        device->setKnob(Xml::xmlKeyPulseWidth(), 0.5f);
        device->setKnob(Xml::xmlKeyCutoff(), 0.45f);
        device->setKnob(Xml::xmlKeyEnvMod(), 0.0f);
        device->setKnob(Xml::xmlKeyEnv1Attack(), 0.0f);
        device->setKnob(Xml::xmlKeyEnv1Decay(), 0.3f);
        device->setKnob(Xml::xmlKeyEnv1Sustain(), 0.1f);
        device->setKnob(Xml::xmlKeyPolyModFilterEnv(), 0.9f);
        device->setKnob(Xml::xmlKeyPolyModOscB(), 0.5f); // bipolar 0

        device->processDeviceMidiNoteOn(60, 100);
        Stereo baseline;
        render(*device, 0.25, baseline);

        for (const auto & destKey : { Xml::xmlKeyPolyModFreqA(), Xml::xmlKeyPolyModPwA(), Xml::xmlKeyPolyModFilter() }) {
            device->resetDeviceAudio();
            device->setChoice(Xml::xmlKeyPolyModFreqA(), 0);
            device->setChoice(Xml::xmlKeyPolyModPwA(), 0);
            device->setChoice(Xml::xmlKeyPolyModFilter(), 0);
            device->setChoice(destKey, 1);

            device->processDeviceMidiNoteOn(60, 100);
            Stereo modulated;
            render(*device, 0.25, modulated);
            QVERIFY2(rmsDiff(baseline.mono(), modulated.mono()) > 1.0e-3, qPrintable(destKey));
        }
    }

    // Osc B (audio-rate and Low Freq) -> Freq A, PW A, Filter
    for (int lowFreq : { 0, 1 }) {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyVco1Level(), 1.0f);
        device->setKnob(Xml::xmlKeyVco2Level(), 0.0f);
        device->setChoice(Xml::xmlKeySawEnabled(), 0);
        device->setChoice(Xml::xmlKeyPulseEnabled(), 1);
        device->setKnob(Xml::xmlKeyPulseWidth(), 0.5f);
        device->setChoice(Xml::xmlKeyVco2SawEnabled(), 1);
        device->setChoice(Xml::xmlKeyVco2CoarseTune(), lowFreq ? 8 : -12);
        device->setChoice(Xml::xmlKeyLowFreq(), lowFreq);
        device->setKnob(Xml::xmlKeyCutoff(), 0.45f);
        device->setKnob(Xml::xmlKeyPolyModFilterEnv(), 0.5f); // bipolar 0
        device->setKnob(Xml::xmlKeyPolyModOscB(), 0.9f);

        device->processDeviceMidiNoteOn(60, 100);
        Stereo baseline;
        render(*device, 0.25, baseline);

        for (const auto & destKey : { Xml::xmlKeyPolyModFreqA(), Xml::xmlKeyPolyModPwA(), Xml::xmlKeyPolyModFilter() }) {
            device->resetDeviceAudio();
            device->setChoice(Xml::xmlKeyPolyModFreqA(), 0);
            device->setChoice(Xml::xmlKeyPolyModPwA(), 0);
            device->setChoice(Xml::xmlKeyPolyModFilter(), 0);
            device->setChoice(destKey, 1);

            device->processDeviceMidiNoteOn(60, 100);
            Stereo modulated;
            render(*device, 0.25, modulated);
            QVERIFY2(rmsDiff(baseline.mono(), modulated.mono()) > 1.0e-3, qPrintable(destKey));
        }
    }
}

void Synth5Test::test_filterRevision_rev3VsRev2_shouldSoundDistinct()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 0.35f);
    device->setKnob(Xml::xmlKeyResonance(), 0.7f);
    device->setChoice(Xml::xmlKeyFilterType(), 0); // Rev 3 (CEM3320)

    device->processDeviceMidiNoteOn(55, 100);
    Stereo rev3;
    render(*device, 0.25, rev3);

    device->resetDeviceAudio();
    device->setChoice(Xml::xmlKeyFilterType(), 1); // Rev 2 (SSM2040)
    device->processDeviceMidiNoteOn(55, 100);
    Stereo rev2;
    render(*device, 0.25, rev2);

    QVERIFY(rmsDiff(rev3.mono(), rev2.mono()) > 1.0e-3);
}

void Synth5Test::test_vintage_shouldCreatePerVoiceDivergence()
{
    auto device = exactDevice();
    device->setChoice(Xml::xmlKeyUnison(), 1);
    device->setKnob(Xml::xmlKeyUnisonDetune(), 0.0f);
    device->setKnob(Xml::xmlKeyVintage(), 0.0f);

    device->processDeviceMidiNoteOn(60, 100);
    Stereo clean;
    render(*device, 0.4, clean);

    device->resetDeviceAudio();
    device->setKnob(Xml::xmlKeyVintage(), 1.0f);
    device->processDeviceMidiNoteOn(60, 100);
    Stereo vintage;
    render(*device, 0.4, vintage);

    QVERIFY(rmsDiff(clean.mono(), vintage.mono()) > 1.0e-3);
}

void Synth5Test::test_wheelMod_midiCc1_shouldModulateTarget()
{
    using Controller = MidiCcMapping::Controller;

    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyCutoff(), 0.5f);
    device->setKnob(Xml::xmlKeyLfoRate(), 0.65f);
    device->setChoice(Xml::xmlKeyFilterModulation(), 1);
    device->setChoice(Xml::xmlKeyWheelModFreqA(), 1);

    device->processDeviceMidiNoteOn(60, 100);
    Stereo dry;
    render(*device, 0.3, dry);

    device->resetDeviceAudio();
    device->processMidiCc(static_cast<uint8_t>(Controller::ModulationWheelMSB), 127, 0);
    device->processDeviceMidiNoteOn(60, 100);
    Stereo modulated;
    render(*device, 0.3, modulated);

    QVERIFY(rmsDiff(dry.mono(), modulated.mono()) > 1.0e-3);
}

void Synth5Test::test_velocitySensitivity_shouldScaleAmplitude()
{
    auto device = exactDevice();
    device->setKnob(Xml::xmlKeyVelocitySensitivity(), 1.0f);

    device->processDeviceMidiNoteOn(60, 127);
    Stereo loud;
    render(*device, 0.2, loud);

    device->resetDeviceAudio();
    device->processDeviceMidiNoteOn(60, 32);
    Stereo soft;
    render(*device, 0.2, soft);

    const double loudRms { rms(loud.mono(), 0.02, 0.18) };
    const double softRms { rms(soft.mono(), 0.02, 0.18) };
    QVERIFY2(loudRms > softRms * 2.5, qPrintable(QString("loud=%1 soft=%2").arg(loudRms).arg(softRms)));
}

void Synth5Test::test_presets_allUniqueAndPlayable()
{
    const auto & presets = Synth5Presets::presets();
    QCOMPARE(presets.size(), size_t { 22 });

    std::set<std::string> names;
    Synth5Device device { "Synth 5" };
    for (size_t i { 0 }; i < presets.size(); i++) {
        QVERIFY(!presets[i].name.empty());
        QVERIFY2(names.insert(presets[i].name).second, presets[i].name.c_str());

        device.loadPreset(static_cast<int>(i));
        device.processDeviceMidiNoteOn(60, 100);
        Stereo s;
        render(device, 0.25, s);
        QVERIFY2(allFinite(s), presets[i].name.c_str());
        QVERIFY2(rms(s.mono(), 0.0, 0.24) > 1.0e-4, presets[i].name.c_str());
        device.resetDeviceAudio();
    }
}

void Synth5Test::test_fittedPresets_shouldMatchKeyAcousticTraits()
{
    const auto renderHeldC4 = [](int presetIndex, double seconds) {
        Synth5Device device { "Synth 5" };
        device.loadPreset(presetIndex);
        device.processMidiNoteOn(60, 100);
        Stereo s;
        render(device, seconds, s);
        return s;
    };

    // Brass (1) & Warm Rev 2 Brass (2): bright attack flare settling darker, with Rev 2 filter distinct
    const Stereo brassRev3 { renderHeldC4(1, 0.9) };
    const Stereo brassRev2 { renderHeldC4(2, 0.9) };
    QVERIFY(spectralCentroid(brassRev3.mono(), 0.0, 0.12) > spectralCentroid(brassRev3.mono(), 0.5, 0.85));
    QVERIFY(spectralCentroid(brassRev2.mono(), 0.02, 0.14) > spectralCentroid(brassRev2.mono(), 0.5, 0.85));
    {
        Synth5Device d1 { "Synth 5" };
        d1.loadPreset(1);
        Synth5Device d2 { "Synth 5" };
        d2.loadPreset(2);
        QCOMPARE(d1.choice(Xml::xmlKeyFilterType()), 0);
        QCOMPARE(d2.choice(Xml::xmlKeyFilterType()), 1);
        QCOMPARE(d1.choice(Xml::xmlKeyPolyModFreqA()), 0);
        QVERIFY(rmsDiff(brassRev3.mono(), brassRev2.mono()) > 1.0e-3);

        d1.setKnob(Xml::xmlKeyVintage(), 0.0f);
        d1.processMidiNoteOn(69, 100);
        Stereo brassA4;
        render(d1, 0.9, brassA4);
        const auto brassA4Mono = brassA4.mono();
        const double attackHz { peakHz(brassA4Mono, 390.0, 510.0, 0.02, 0.16) };
        const double sustainHz { peakHz(brassA4Mono, 390.0, 510.0, 0.35, 0.85) };
        QVERIFY2(std::abs(attackHz - 440.0) < 3.0, qPrintable(QString("attackHz=%1").arg(attackHz)));
        QVERIFY2(std::abs(sustainHz - 440.0) < 3.0, qPrintable(QString("sustainHz=%1").arg(sustainHz)));
    }

    // Clavinet Pluck (5): clear percussive decay on a held note
    const Stereo clav { renderHeldC4(5, 1.3) };
    QVERIFY(rms(clav.mono(), 0.8, 1.2) < rms(clav.mono(), 0.0, 0.15) * 0.55);

    // Analog Strings (6): swells slower than Clavinet Pluck
    const Stereo strings { renderHeldC4(6, 1.2) };
    const double clavEarlyRatio { rms(clav.mono(), 0.0, 0.12) / std::max(rms(clav.mono(), 0.5, 1.0), 1.0e-9) };
    const double stringsEarlyRatio { rms(strings.mono(), 0.0, 0.12) / std::max(rms(strings.mono(), 0.5, 1.0), 1.0e-9) };
    QVERIFY2(stringsEarlyRatio < clavEarlyRatio * 0.5, qPrintable(QString("strings=%1 clav=%2").arg(stringsEarlyRatio).arg(clavEarlyRatio)));

    // PWM Hollow Pad (9): measurable PWM spectral movement across sustain
    const Stereo pwm { renderHeldC4(9, 1.5) };
    const auto pwmMono = pwm.mono();
    double minCent { 1.0e9 };
    double maxCent { 0.0 };
    for (double t { 0.2 }; t <= 1.2; t += 0.1) {
        const double c { spectralCentroid(pwmMono, t, t + 0.1) };
        minCent = std::min(minCent, c);
        maxCent = std::max(maxCent, c);
    }
    QVERIFY2(maxCent - minCent > 25.0, qPrintable(QString("minCent=%1 maxCent=%2").arg(minCent).arg(maxCent)));

    // Sync Sweep Lead (11): downward sync formant sweep from early attack to body
    const Stereo syncLead { renderHeldC4(11, 1.0) };
    QVERIFY(spectralCentroid(syncLead.mono(), 0.0, 0.12) > spectralCentroid(syncLead.mono(), 0.55, 0.95));

    // Metallic FM Bell (12): decays over a held note
    const Stereo bell { renderHeldC4(12, 2.0) };
    QVERIFY(rms(bell.mono(), 1.3, 1.9) < rms(bell.mono(), 0.05, 0.4) * 0.7);

    // All 22 presets remain balanced in peak-hit loudness relative to Init and never clip
    const auto loudestDb = [](const std::vector<double> & x, double seconds) {
        double loudest { 0.0 };
        for (double t { 0.0 }; t + 0.05 <= seconds; t += 0.025) {
            loudest = std::max(loudest, rms(x, t, t + 0.05));
        }
        return 20.0 * std::log10(std::max(loudest, 1.0e-12));
    };
    const double initDb { loudestDb(renderHeldC4(0, 0.6).mono(), 0.6) };
    const auto & presets = Synth5Presets::presets();
    for (size_t i { 0 }; i < presets.size(); i++) {
        const Stereo s { renderHeldC4(static_cast<int>(i), 0.6) };
        QVERIFY2(allFinite(s), presets[i].name.c_str());
        const double peak { std::max(*std::ranges::max_element(s.left, {}, [](double v) { return std::abs(v); }),
                                     *std::ranges::max_element(s.right, {}, [](double v) { return std::abs(v); })) };
        QVERIFY2(peak <= 1.0, presets[i].name.c_str());
        const double diffDb { loudestDb(s.mono(), 0.6) - initDb };
        QVERIFY2(diffDb > -10.0 && diffDb < 8.0, qPrintable(QString("%1: %2 dB").arg(presets[i].name.c_str()).arg(diffDb)));
    }
}

void Synth5Test::test_resetAudio_shouldRenderIdentically()
{
    Synth5Device device { "Synth 5" };
    device.loadPreset(1);

    const auto renderPass = [&device]() {
        device.processDeviceMidiNoteOn(60, 100);
        device.processDeviceMidiNoteOn(64, 90);
        device.processMidiPitchBend(12000, 0);
        Stereo s;
        render(device, 0.2, s);
        device.processDeviceMidiNoteOff(60);
        render(device, 0.1, s);
        return s;
    };

    const Stereo first { renderPass() };
    device.resetAudio();
    const Stereo second { renderPass() };

    QCOMPARE(first.left.size(), second.left.size());
    QCOMPARE(rmsDiff(first.left, second.left), 0.0);
    QCOMPARE(rmsDiff(first.right, second.right), 0.0);
}

void Synth5Test::test_unisonSawLead_firstAndRepeatedNotes_shouldKeepConsistentLevel()
{
    const auto & presets = Synth5Presets::presets();
    const auto it = std::ranges::find_if(presets, [](const auto & preset) { return preset.name == "Unison Saw Lead"; });
    QVERIFY(it != presets.end());
    const int presetIndex { static_cast<int>(std::distance(presets.begin(), it)) };

    const auto renderFrames = [](Synth5Device & device, size_t totalFrames, Stereo & out) {
        constexpr size_t MaxBlock { 512 };
        std::vector<double> block(MaxBlock * 2);
        size_t remaining { totalFrames };
        while (remaining > 0) {
            const uint32_t frames { static_cast<uint32_t>(std::min(MaxBlock, remaining)) };
            std::ranges::fill_n(block.begin(), static_cast<ptrdiff_t>(frames * 2), 0.0);
            AudioContext context {
                .buffer = block,
                .frameCount = frames,
                .sampleRate = static_cast<uint32_t>(SampleRate),
                .oversampleFactor = 2,
            };
            device.processAudio(context);
            for (size_t i { 0 }; i < frames; i++) {
                out.left.push_back(block.at(i * 2));
                out.right.push_back(block.at(i * 2 + 1));
            }
            remaining -= frames;
        }
    };

    const auto dbFromRms = [](double r) {
        return 20.0 * std::log10(std::max(r, 1.0e-12));
    };

    // 1. Held first note (1.0 s at C3 and C4): no coherent attack spike or deep comb dip
    for (uint8_t note : { uint8_t { 48 }, uint8_t { 60 } }) {
        Synth5Device device { "Synth 5" };
        device.loadPreset(presetIndex);
        device.processMidiNoteOn(note, 100);
        Stereo s;
        renderFrames(device, static_cast<size_t>(SampleRate), s);
        QVERIFY(allFinite(s));

        const double stereoPeak { std::max(*std::ranges::max_element(s.left, {}, [](double v) { return std::abs(v); }),
                                           *std::ranges::max_element(s.right, {}, [](double v) { return std::abs(v); })) };
        QVERIFY2(stereoPeak <= 1.0, qPrintable(QString("note=%1 peak=%2").arg(note).arg(stereoPeak)));

        const auto mono = s.mono();
        const double monoPeak { *std::ranges::max_element(mono, {}, [](double v) { return std::abs(v); }) };
        const double sustainedRms { rms(mono, 0.5, 1.0) };
        const double crest { monoPeak / std::max(sustainedRms, 1.0e-12) };
        QVERIFY2(crest < 4.0, qPrintable(QString("note=%1 crest=%2").arg(note).arg(crest)));

        const double first50MsDb { dbFromRms(rms(mono, 0.0, 0.05)) };
        const double steadyDb { dbFromRms(rms(mono, 0.3, 0.95)) };
        const double diffDb { std::abs(first50MsDb - steadyDb) };
        QVERIFY2(diffDb < 2.5, qPrintable(QString("note=%1 first50=%2 dB steady=%3 dB diff=%4 dB").arg(note).arg(first50MsDb).arg(steadyDb).arg(diffDb)));
    }

    // 2. Repeated notes while voices stay active (8 x C4, 0.18 s gate + 0.07 s release)
    {
        Synth5Device device { "Synth 5" };
        device.loadPreset(presetIndex);
        constexpr int NoteCount { 8 };
        const size_t gateFrames { static_cast<size_t>(std::llround(0.18 * SampleRate)) };
        const size_t releaseFrames { static_cast<size_t>(std::llround(0.07 * SampleRate)) };

        std::vector<double> attackDbs;
        std::vector<double> gateDbs;
        for (int n { 0 }; n < NoteCount; n++) {
            Stereo gateOut;
            device.processMidiNoteOn(60, 100);
            renderFrames(device, gateFrames, gateOut);
            QVERIFY(allFinite(gateOut));

            const auto gateMono = gateOut.mono();
            attackDbs.push_back(dbFromRms(rms(gateMono, 0.0, 0.04)));
            gateDbs.push_back(dbFromRms(rms(gateMono, 0.0, 0.18)));

            Stereo relOut;
            device.processMidiNoteOff(60);
            renderFrames(device, releaseFrames, relOut);
            QVERIFY(allFinite(relOut));
            QVERIFY(device.activeVoiceCount() > 0);
        }

        const double restAttackMean { std::accumulate(attackDbs.begin() + 1, attackDbs.end(), 0.0) / static_cast<double>(NoteCount - 1) };
        const double restGateMean { std::accumulate(gateDbs.begin() + 1, gateDbs.end(), 0.0) / static_cast<double>(NoteCount - 1) };
        const double firstAttackDiff { std::abs(attackDbs.front() - restAttackMean) };
        const double firstGateDiff { std::abs(gateDbs.front() - restGateMean) };
        QVERIFY2(firstAttackDiff < 3.0, qPrintable(QString("firstAttack=%1 restMean=%2 diff=%3").arg(attackDbs.front()).arg(restAttackMean).arg(firstAttackDiff)));
        QVERIFY2(firstGateDiff < 2.5, qPrintable(QString("firstGate=%1 restMean=%2 diff=%3").arg(gateDbs.front()).arg(restGateMean).arg(firstGateDiff)));
    }

    // 3. Detached repeated notes after full release (4 x C4, 0.20 s gate + 0.35 s release)
    {
        Synth5Device device { "Synth 5" };
        device.loadPreset(presetIndex);
        constexpr int NoteCount { 4 };
        const size_t gateFrames { static_cast<size_t>(std::llround(0.20 * SampleRate)) };
        const size_t releaseFrames { static_cast<size_t>(std::llround(0.35 * SampleRate)) };

        std::vector<double> attackDbs;
        std::vector<double> gateDbs;
        for (int n { 0 }; n < NoteCount; n++) {
            Stereo gateOut;
            device.processMidiNoteOn(60, 100);
            renderFrames(device, gateFrames, gateOut);
            QVERIFY(allFinite(gateOut));

            const auto gateMono = gateOut.mono();
            const double gateRms { rms(gateMono, 0.0, 0.20) };
            const double monoPeak { *std::ranges::max_element(gateMono, {}, [](double v) { return std::abs(v); }) };
            const double crest { monoPeak / std::max(gateRms, 1.0e-12) };
            QVERIFY2(crest < 4.0, qPrintable(QString("detached note=%1 crest=%2").arg(n).arg(crest)));

            attackDbs.push_back(dbFromRms(rms(gateMono, 0.0, 0.04)));
            gateDbs.push_back(dbFromRms(gateRms));

            Stereo relOut;
            device.processMidiNoteOff(60);
            renderFrames(device, releaseFrames, relOut);
            QVERIFY(allFinite(relOut));
            QCOMPARE(device.activeVoiceCount(), size_t { 0 });
        }

        const auto [attMin, attMax] = std::ranges::minmax_element(attackDbs);
        const auto [gateMin, gateMax] = std::ranges::minmax_element(gateDbs);
        QVERIFY2(*attMax - *attMin < 0.5, qPrintable(QString("detached attack range=%1 dB").arg(*attMax - *attMin)));
        QVERIFY2(*gateMax - *gateMin < 0.5, qPrintable(QString("detached gate range=%1 dB").arg(*gateMax - *gateMin)));
    }
}

void Synth5Test::test_panSpread_poly_shouldAlternateSidesAndCenterAtZero()
{
    const auto sideRms = [](const Stereo & s) {
        return std::pair { rms(s.left, 0.0, 0.08), rms(s.right, 0.0, 0.08) };
    };

    const auto playDetachedNote = [](Synth5Device & device, uint8_t note) {
        device.processMidiNoteOn(note, 100);
        Stereo onOut;
        render(device, 0.1, onOut);
        device.processMidiNoteOff(note);
        Stereo relOut;
        render(device, 0.25, relOut);
        return onOut;
    };

    // panSpread = 0.0: every note is centered (L == R)
    {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyEnv2Release(), 0.0f);
        device->setKnob(Xml::xmlKeyPanSpread(), 0.0f);
        for (uint8_t note : { uint8_t { 60 }, uint8_t { 62 }, uint8_t { 64 } }) {
            const auto [left, right] = sideRms(playDetachedNote(*device, note));
            QCOMPARE(device->activeVoiceCount(), size_t { 0 });
            QVERIFY(left > 0.0);
            QVERIFY2(std::abs(left - right) < 1.0e-6 * left, qPrintable(QString("note=%1 L=%2 R=%3").arg(note).arg(left).arg(right)));
        }
    }

    // panSpread = 1.0: successive voices alternate sides and step inward toward center (-1, +1, -0.6, +0.6, 0)
    {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyEnv2Release(), 0.0f);
        device->setKnob(Xml::xmlKeyPanSpread(), 1.0f);

        const std::array<uint8_t, 5> notes { 60, 62, 64, 65, 67 };
        std::array<double, 5> lefts {};
        std::array<double, 5> rights {};
        for (size_t i { 0 }; i < notes.size(); i++) {
            const auto [left, right] = sideRms(playDetachedNote(*device, notes[i]));
            QCOMPARE(device->activeVoiceCount(), size_t { 0 });
            lefts[i] = left;
            rights[i] = right;
        }

        QVERIFY2(lefts[0] > 4.0 * rights[0], qPrintable(QString("slot0 L=%1 R=%2").arg(lefts[0]).arg(rights[0])));
        QVERIFY2(rights[1] > 4.0 * lefts[1], qPrintable(QString("slot1 L=%1 R=%2").arg(lefts[1]).arg(rights[1])));
        QVERIFY2(lefts[2] > 1.5 * rights[2], qPrintable(QString("slot2 L=%1 R=%2").arg(lefts[2]).arg(rights[2])));
        QVERIFY2(rights[3] > 1.5 * lefts[3], qPrintable(QString("slot3 L=%1 R=%2").arg(lefts[3]).arg(rights[3])));
        QVERIFY2(std::abs(lefts[4] - rights[4]) < 1.0e-4 * lefts[4], qPrintable(QString("slot4 L=%1 R=%2").arg(lefts[4]).arg(rights[4])));
    }

    // Moving panSpread from 0.0 to 1.0 while holding a note pans it to slot 0's side (left)
    {
        auto device = exactDevice();
        device->setKnob(Xml::xmlKeyPanSpread(), 0.0f);
        device->processMidiNoteOn(60, 100);
        Stereo centered;
        render(*device, 0.1, centered);
        device->setKnob(Xml::xmlKeyPanSpread(), 1.0f);
        Stereo spreadOut;
        render(*device, 0.15, spreadOut);
        const double left { rms(spreadOut.left, 0.02, 0.14) };
        const double right { rms(spreadOut.right, 0.02, 0.14) };
        QVERIFY2(left > 4.0 * right, qPrintable(QString("held L=%1 R=%2").arg(left).arg(right)));
    }
}

void Synth5Test::test_panSpread_unison_shouldWidenStack()
{
    const auto stereoMetrics = [](const Stereo & s) {
        double midSq { 0.0 };
        double sideSq { 0.0 };
        double leftSq { 0.0 };
        double rightSq { 0.0 };
        for (size_t i { 0 }; i < s.left.size(); i++) {
            const double l { s.left.at(i) };
            const double r { s.right.at(i) };
            const double mid { l + r };
            const double side { l - r };
            midSq += mid * mid;
            sideSq += side * side;
            leftSq += l * l;
            rightSq += r * r;
        }
        const double sideOverMid { std::sqrt(sideSq / std::max(midSq, 1.0e-18)) };
        const double balanceDb { 10.0 * std::log10(std::max(leftSq, 1.0e-18) / std::max(rightSq, 1.0e-18)) };
        return std::pair { sideOverMid, balanceDb };
    };

    // 1. Init + Unison
    {
        const auto renderInitUnison = [](float panSpread) {
            Synth5Device device { "Synth 5" };
            device.setChoice(Xml::xmlKeyUnison(), 1);
            device.setKnob(Xml::xmlKeyUnisonDetune(), 0.5f);
            device.setKnob(Xml::xmlKeyPanSpread(), panSpread);
            device.processMidiNoteOn(60, 100);
            Stereo s;
            render(device, 0.5, s);
            return s;
        };

        const auto [width0, bal0] = stereoMetrics(renderInitUnison(0.0f));
        const auto [width04, bal04] = stereoMetrics(renderInitUnison(0.4f));
        const auto [width1, bal1] = stereoMetrics(renderInitUnison(1.0f));
        QVERIFY2(width0 < 1.0e-6, qPrintable(QString("init width(0)=%1").arg(width0)));
        QVERIFY2(width1 > 0.35, qPrintable(QString("init width(1)=%1").arg(width1)));
        QVERIFY2(width1 > width04, qPrintable(QString("init width(1)=%1 width(0.4)=%2").arg(width1).arg(width04)));
        QVERIFY2(std::abs(bal04) < 2.5 && std::abs(bal1) < 2.5, qPrintable(QString("init bal04=%1 bal1=%2").arg(bal04).arg(bal1)));
        (void)bal0;
    }

    // 2. Unison Saw Lead
    {
        const auto & presets = Synth5Presets::presets();
        const auto it = std::ranges::find_if(presets, [](const auto & preset) { return preset.name == "Unison Saw Lead"; });
        QVERIFY(it != presets.end());
        const int presetIndex { static_cast<int>(std::distance(presets.begin(), it)) };

        const auto renderSawLead = [presetIndex](float panSpread) {
            Synth5Device device { "Synth 5" };
            device.loadPreset(presetIndex);
            device.setKnob(Xml::xmlKeyPanSpread(), panSpread);
            device.processMidiNoteOn(60, 100);
            Stereo s;
            render(device, 0.5, s);
            return s;
        };

        const auto [width0, bal0] = stereoMetrics(renderSawLead(0.0f));
        const auto [width04, bal04] = stereoMetrics(renderSawLead(0.4f));
        const auto [width1, bal1] = stereoMetrics(renderSawLead(1.0f));
        QVERIFY2(width0 < 1.0e-6, qPrintable(QString("sawLead width(0)=%1").arg(width0)));
        QVERIFY2(width1 > 0.35, qPrintable(QString("sawLead width(1)=%1").arg(width1)));
        QVERIFY2(width1 > width04, qPrintable(QString("sawLead width(1)=%1 width(0.4)=%2").arg(width1).arg(width04)));
        QVERIFY2(std::abs(bal04) < 2.5 && std::abs(bal1) < 2.5, qPrintable(QString("sawLead bal04=%1 bal1=%2").arg(bal04).arg(bal1)));
        (void)bal0;
    }

    // 3. Moving panSpread live on a held Unison note widens immediately
    {
        Synth5Device device { "Synth 5" };
        device.setChoice(Xml::xmlKeyUnison(), 1);
        device.setKnob(Xml::xmlKeyUnisonDetune(), 0.5f);
        device.setKnob(Xml::xmlKeyPanSpread(), 0.0f);
        device.processMidiNoteOn(60, 100);
        Stereo narrow;
        render(device, 0.15, narrow);
        const auto [widthBefore, _] = stereoMetrics(narrow);
        QVERIFY2(widthBefore < 1.0e-6, qPrintable(QString("widthBefore=%1").arg(widthBefore)));

        device.setKnob(Xml::xmlKeyPanSpread(), 1.0f);
        Stereo widened;
        render(device, 0.35, widened);
        const auto [widthAfter, balAfter] = stereoMetrics(widened);
        QVERIFY2(widthAfter > 0.35, qPrintable(QString("widthAfter=%1").arg(widthAfter)));
        QVERIFY2(std::abs(balAfter) < 2.5, qPrintable(QString("balAfter=%1").arg(balAfter)));
    }
}

void Synth5Test::test_oscillatorPreview_waveformsAndPulseWidth()
{
    // Saw on Osc A ramps upward and drops cleanly across 2 cycles within [-1, 1]
    {
        Synth5Device device { "Synth 5" };
        const auto saw = device.oscillatorPreview(0, 400);
        QCOMPARE(saw.size(), size_t { 400 });
        QVERIFY2(halvesDifference(saw) < 0.05, qPrintable(QString::number(halvesDifference(saw))));

        size_t rises { 0 };
        size_t drops { 0 };
        for (size_t i { 1 }; i < saw.size(); i++) {
            QVERIFY(std::abs(saw.at(i)) <= 1.0f);
            rises += saw.at(i) > saw.at(i - 1) ? 1 : 0;
            drops += saw.at(i) < saw.at(i - 1) - 0.5f ? 1 : 0;
        }
        QVERIFY2(drops >= 1 && drops <= 2, qPrintable(QString::number(drops)));
        QVERIFY(rises > saw.size() * 9 / 10);
    }

    // Pulse on Osc A & B narrows duty cycle cleanly without exceeding [-1, 1]
    {
        const auto highFraction = [](Synth5Device & device, size_t osc, const QString & pwKey, float pw, bool & inBounds) {
            device.setKnob(pwKey, pw);
            const auto preview = device.oscillatorPreview(osc, 400);
            inBounds = std::ranges::all_of(preview, [](float v) { return std::abs(v) <= 1.0f; });
            return static_cast<double>(std::ranges::count_if(preview, [](float v) { return v > 0.0f; })) / static_cast<double>(preview.size());
        };

        Synth5Device device { "Synth 5" };
        device.setChoice(Xml::xmlKeySawEnabled(), 0);
        device.setChoice(Xml::xmlKeyPulseEnabled(), 1);
        bool inBounds { false };
        const double wideA { highFraction(device, 0, Xml::xmlKeyPulseWidth(), 0.5f, inBounds) };
        QVERIFY(inBounds);
        const double narrowA { highFraction(device, 0, Xml::xmlKeyPulseWidth(), 0.15f, inBounds) };
        QVERIFY(inBounds);
        QVERIFY2(std::abs(wideA - 0.5) < 0.05, qPrintable(QString::number(wideA)));
        QVERIFY2(narrowA < 0.22, qPrintable(QString::number(narrowA)));

        device.setChoice(Xml::xmlKeyVco2SawEnabled(), 0);
        device.setChoice(Xml::xmlKeyVco2TriangleEnabled(), 0);
        device.setChoice(Xml::xmlKeyVco2PulseEnabled(), 1);
        const double wideB { highFraction(device, 1, Xml::xmlKeyVco2PulseWidth(), 0.5f, inBounds) };
        QVERIFY(inBounds);
        const double narrowB { highFraction(device, 1, Xml::xmlKeyVco2PulseWidth(), 0.15f, inBounds) };
        QVERIFY(inBounds);
        QVERIFY2(std::abs(wideB - 0.5) < 0.05, qPrintable(QString::number(wideB)));
        QVERIFY2(narrowB < 0.22, qPrintable(QString::number(narrowB)));
    }

    // Additive waveforms combine distinctly and normalize within [-1, 1]
    {
        Synth5Device device { "Synth 5" };
        const auto sawOnly = device.oscillatorPreview(0, 400);
        device.setChoice(Xml::xmlKeyPulseEnabled(), 1);
        const auto sawPlusPulse = device.oscillatorPreview(0, 400);
        QCOMPARE(sawPlusPulse.size(), size_t { 400 });
        QVERIFY(maxPreviewDiff(sawOnly, sawPlusPulse) > 0.2);
        for (const float v : sawPlusPulse) {
            QVERIFY(std::abs(v) <= 1.0f);
        }

        device.setChoice(Xml::xmlKeyVco2SawEnabled(), 1);
        const auto oscBSaw = device.oscillatorPreview(1, 400);
        device.setChoice(Xml::xmlKeyVco2TriangleEnabled(), 1);
        device.setChoice(Xml::xmlKeyVco2PulseEnabled(), 1);
        const auto oscBAll = device.oscillatorPreview(1, 400);
        QCOMPARE(oscBAll.size(), size_t { 400 });
        QVERIFY(maxPreviewDiff(oscBSaw, oscBAll) > 0.2);
        for (const float v : oscBAll) {
            QVERIFY(std::abs(v) <= 1.0f);
        }
    }

    // Unchecked waveforms render flat zeros; invalid index or points < 2 return empty
    {
        Synth5Device device { "Synth 5" };
        device.setChoice(Xml::xmlKeySawEnabled(), 0);
        device.setChoice(Xml::xmlKeyPulseEnabled(), 0);
        device.setChoice(Xml::xmlKeyVco2SawEnabled(), 0);
        device.setChoice(Xml::xmlKeyVco2TriangleEnabled(), 0);
        device.setChoice(Xml::xmlKeyVco2PulseEnabled(), 0);

        for (size_t osc : { size_t { 0 }, size_t { 1 } }) {
            const auto flat = device.oscillatorPreview(osc, 64);
            QCOMPARE(flat.size(), size_t { 64 });
            QVERIFY(std::ranges::all_of(flat, [](float v) { return v == 0.0f; }));
        }
        QVERIFY(device.oscillatorPreview(2, 64).empty());
        QVERIFY(device.oscillatorPreview(0, 1).empty());
    }
}

void Synth5Test::test_oscillatorPreview_syncAndPolyMod()
{
    // Hard Sync repeats at Osc B's master cycle even when Osc B level is muted in the mixer
    {
        Synth5Device device { "Synth 5" };
        device.setKnob(Xml::xmlKeyVco2Level(), 0.0f);
        device.setChoice(Xml::xmlKeyVco1Pitch(), 7);
        const auto freeOscA = device.oscillatorPreview(0, 401);

        device.setChoice(Xml::xmlKeyVco1Sync(), 1);
        const auto syncedOscA = device.oscillatorPreview(0, 401);
        QVERIFY2(halvesDifference(syncedOscA) < 0.05, qPrintable(QString::number(halvesDifference(syncedOscA))));
        QVERIFY2(maxPreviewDiff(freeOscA, syncedOscA) > 0.5, qPrintable(QString::number(maxPreviewDiff(freeOscA, syncedOscA))));
    }

    // Audio-rate Poly-Mod (Osc B -> Freq A and PW A) reshapes Osc A; Low Freq ignores sub-audio coupling
    {
        Synth5Device device { "Synth 5" };
        device.setChoice(Xml::xmlKeySawEnabled(), 0);
        device.setChoice(Xml::xmlKeyPulseEnabled(), 1);
        device.setChoice(Xml::xmlKeyVco2TriangleEnabled(), 1);
        const auto unmodulated = device.oscillatorPreview(0, 400);

        device.setKnob(Xml::xmlKeyPolyModOscB(), 0.85f);
        device.setChoice(Xml::xmlKeyPolyModFreqA(), 1);
        device.setChoice(Xml::xmlKeyPolyModPwA(), 1);
        const auto modulated = device.oscillatorPreview(0, 400);
        QVERIFY2(maxPreviewDiff(unmodulated, modulated) > 0.1, qPrintable(QString::number(maxPreviewDiff(unmodulated, modulated))));

        device.setChoice(Xml::xmlKeyLowFreq(), 1);
        const auto lowFreqIgnored = device.oscillatorPreview(0, 400);
        QVERIFY2(maxPreviewDiff(unmodulated, lowFreqIgnored) < 1.0e-5, qPrintable(QString::number(maxPreviewDiff(unmodulated, lowFreqIgnored))));
    }
}

void Synth5Test::test_envLink_shouldInitializeMirrorRenderAndSerialize()
{
    namespace Xml = Constants::NahdXml;

    Synth5Device synth { "Synth 5" };
    synth.setSampleRate(48000);
    QCOMPARE(synth.envLink(), false);

    synth.setKnob(Xml::xmlKeyEnv2Attack(), 0.12f);
    synth.setKnob(Xml::xmlKeyEnv2Decay(), 0.44f);
    synth.setKnob(Xml::xmlKeyEnv2Sustain(), 0.62f);
    synth.setKnob(Xml::xmlKeyEnv2Release(), 0.31f);
    synth.setKnob(Xml::xmlKeyEnv1Attack(), 0.80f);
    synth.setKnob(Xml::xmlKeyEnv1Decay(), 0.10f);
    synth.setKnob(Xml::xmlKeyEnv1Sustain(), 0.05f);
    synth.setKnob(Xml::xmlKeyEnv1Release(), 0.90f);

    synth.setEnvLink(true);
    QCOMPARE(synth.envLink(), true);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Attack()) - 0.12f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.44f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Sustain()) - 0.62f) < 0.001f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Release()) - 0.31f) < 0.001f);

    synth.setKnob(Xml::xmlKeyEnv2Decay(), 0.25f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.25f) < 0.001f);

    Synth5Device ref { "Ref" };
    ref.setSampleRate(48000);
    ref.setKnob(Xml::xmlKeyEnv2Attack(), 0.12f);
    ref.setKnob(Xml::xmlKeyEnv2Decay(), 0.25f);
    ref.setKnob(Xml::xmlKeyEnv2Sustain(), 0.62f);
    ref.setKnob(Xml::xmlKeyEnv2Release(), 0.31f);
    ref.setKnob(Xml::xmlKeyEnv1Attack(), 0.12f);
    ref.setKnob(Xml::xmlKeyEnv1Decay(), 0.25f);
    ref.setKnob(Xml::xmlKeyEnv1Sustain(), 0.62f);
    ref.setKnob(Xml::xmlKeyEnv1Release(), 0.31f);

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
    while (reader.readNextStartElement() && reader.name() != Xml::xmlKeyDevice()) {
    }
    Synth5Device restored { "Restored" };
    restored.deserializeFromXml(reader);
    QCOMPARE(restored.envLink(), true);

    QString legacyXml { xml };
    legacyXml.remove(QRegularExpression { R"(\s*<Parameter\s+name="envLink"[^>]*/>\s*\n?)" });
    NahdXmlReader legacyReader { legacyXml };
    while (legacyReader.readNextStartElement() && legacyReader.name() != Xml::xmlKeyDevice()) {
    }
    Synth5Device legacy { "Legacy" };
    legacy.deserializeFromXml(legacyReader);
    QCOMPARE(legacy.envLink(), false);

    synth.setEnvLink(false);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.25f) < 0.001f);
    synth.setKnob(Xml::xmlKeyEnv2Decay(), 0.88f);
    QVERIFY(std::abs(synth.knob(Xml::xmlKeyEnv1Decay()) - 0.25f) < 0.001f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(synth_5_test, noteahead::Synth5Test)
