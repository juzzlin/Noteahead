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

#include "drum_synth_v2_test.hpp"

#include "../../../../../application/note_tuning.hpp"
#include "../../../../../application/service/device_service.hpp"
#include "../../../../../application/service/drum_voice_preview.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/plugin_type_keys.hpp"
#include "../../../../../common/constants/ui_keys.hpp"
#include "../../../../../common/parameter_mapper.hpp"
#include "../../../../../domain/dsp/drum/crash_engine.hpp"
#include "../../../../../domain/dsp/drum/kick_engine.hpp"
#include "../../../../../domain/dsp/drum/tom_engine.hpp"
#include "../../../../../domain/dsp/fft.hpp"
#include "../../../../../domain/dsp/low_pass_filter.hpp"
#include "../../../../../domain/effects/effect_factory.hpp"
#include "../../../../../infra/audio/audio_engine.hpp"
#include "../../../../../infra/data_service.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../../drum_synth/drum_synth_device.hpp"
#include "../../drum_synth_v2_constants.hpp"
#include "../../drum_synth_v2_device.hpp"
#include "../../drum_synth_v2_dialog_model.hpp"
#include "../../drum_synth_v2_keys.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QRegularExpression>
#include <QTest>

#include <algorithm>
#include <array>
#include <set>
#include <span>
#include <type_traits>

#include <cmath>

namespace noteahead {

namespace {

constexpr uint32_t frameCount = 4096;
constexpr uint32_t sampleRate = 44100;

//! Triggers one note on a freshly built device and hands back the interleaved output. Templated over
//! the device so that V1 and V2 are driven through exactly the same steps, which is the whole point
//! of the comparison below.
//! Welch-averaged power spectrum of the left channel over the first @p seconds.
//!
//! The averaging is not an optimisation. A single frame's flatness collapses for noise -- its bin
//! magnitudes are Rayleigh distributed, so the geometric mean falls far under the arithmetic one
//! and white noise scores about 0.6 rather than 1.0. Measured that way these cymbals looked like
//! they were matching the hardware while they were nothing like it.
std::vector<double> spectrumBetween(const std::vector<double> & frames, double from, double to)
{
    constexpr int size = 2048;
    std::vector<double> acc(size / 2, 0.0);
    const auto limit = std::min(frames.size() / 2, static_cast<size_t>(to * sampleRate));
    int windows = 0;
    for (auto start = static_cast<size_t>(from * sampleRate); start + size <= limit; start += size / 2) {
        std::vector<double> re(size), im(size, 0.0);
        for (int i = 0; i < size; i++) {
            re[static_cast<size_t>(i)] = frames.at((start + static_cast<size_t>(i)) * 2) * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1)));
        }
        Fft::forward(re.data(), im.data(), size);
        for (size_t k = 0; k < acc.size(); k++) {
            acc[k] += re[k] * re[k] + im[k] * im[k];
        }
        windows++;
    }
    for (auto && value : acc) {
        value /= std::max(1, windows);
    }
    return acc;
}

std::vector<double> spectrum(const std::vector<double> & frames, double seconds)
{
    return spectrumBetween(frames, 0.0, seconds);
}

size_t binOf(double hz)
{
    return static_cast<size_t>(hz * 2048 / sampleRate);
}

double bandPower(const std::vector<double> & ps, double lowHz, double highHz)
{
    double sum = 0.0;
    for (auto k = binOf(lowHz); k < std::min(ps.size(), binOf(highHz)); k++) {
        sum += ps.at(k);
    }
    return sum;
}

//! How noisy a band is: 0 for a pure tone, and for noise as much as the band's own tilt allows.
//!
//! Only ever asked about one octave at a time. Over a wider band this mostly reports the spectral
//! slope rather than the noisiness, because a sound that falls steeply across the band is far from
//! flat however noisy it is.
double bandFlatness(const std::vector<double> & ps, double lowHz, double highHz)
{
    double logSum = 0.0;
    double sum = 0.0;
    size_t count = 0;
    for (auto k = binOf(lowHz); k < std::min(ps.size(), binOf(highHz)); k++) {
        const double power = std::max(ps.at(k), 1.0e-20);
        logSum += std::log(power);
        sum += power;
        count++;
    }
    return count ? std::exp(logSum / count) / (sum / count) : 0.0;
}

//! Spectral centroid over a window, in Hz: where the weight of the sound sits.
double centroidBetween(const std::vector<double> & frames, double from, double to)
{
    constexpr int size = 2048;
    std::vector<double> acc(size / 2, 0.0);
    const auto start = static_cast<size_t>(from * sampleRate);
    const auto limit = std::min(frames.size() / 2, static_cast<size_t>(to * sampleRate));
    int windows = 0;
    for (auto at = start; at + size <= limit; at += size / 4) {
        std::vector<double> re(size), im(size, 0.0);
        for (int i = 0; i < size; i++) {
            re[static_cast<size_t>(i)] = frames.at((at + static_cast<size_t>(i)) * 2) * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1)));
        }
        Fft::forward(re.data(), im.data(), size);
        for (size_t k = 0; k < acc.size(); k++) {
            acc[k] += re[k] * re[k] + im[k] * im[k];
        }
        windows++;
    }
    double num = 0.0;
    double den = 0.0;
    for (auto k = binOf(500.0); k < std::min(acc.size(), binOf(16000.0)); k++) {
        num += static_cast<double>(k) * sampleRate / size * acc.at(k);
        den += acc.at(k);
    }
    return num / std::max(den, 1.0e-20);
}

//! The strongest frequency between 40 and 400 Hz, which for a tom is the drum's pitch.
double fundamentalOf(const std::vector<double> & frames, double from, double to)
{
    constexpr int size = 8192;
    std::vector<double> re(size, 0.0), im(size, 0.0);
    const auto start = static_cast<size_t>(from * sampleRate);
    const auto limit = std::min(frames.size() / 2, static_cast<size_t>(to * sampleRate));
    for (int i = 0; i < size && start + static_cast<size_t>(i) < limit; i++) {
        re[static_cast<size_t>(i)] = frames.at((start + static_cast<size_t>(i)) * 2) * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1)));
    }
    Fft::forward(re.data(), im.data(), size);
    size_t best = 0;
    double loudest = 0.0;
    for (auto k = static_cast<size_t>(40.0 * size / sampleRate); k < static_cast<size_t>(400.0 * size / sampleRate); k++) {
        if (const auto magnitude = re[k] * re[k] + im[k] * im[k]; magnitude > loudest) {
            loudest = magnitude;
            best = k;
        }
    }
    return static_cast<double>(best) * sampleRate / size;
}

//! Whether a voice is one V2 plays with a voicing of its own.
//!
//! These are fitted to recordings of the hardware, and each was a different sort of wrong: V1's
//! crash was a wash of noise with no body under 600 Hz, its toms were single sine waves with no
//! stick and no partials at all, and its snare put three times as much noise as drum into a kit
//! piece that is meant to be a drum with snares on it. V1 keeps what it always played, so these
//! are the voices the two devices no longer share.
bool isFittedVoice(int voice)
{
    using enum DrumSynthV2::VoiceIndex;
    const auto index = static_cast<DrumSynthV2::VoiceIndex>(voice);
    // Rim is here for a different reason from the rest: V1 has no rim at all, so there is nothing
    // to hold it against rather than a voicing that deliberately drifted.
    return index == Snare || index == ClosedHiHat || index == Clap || index == OpenHiHat
      || index == LowTom || index == MidTom || index == HighTom
      || index == Crash || index == Ride || index == ReverseCrash || index == Rim;
}

//! Puts every voice of a V2 at V1's level and pan: V1's level is a linear gain at 80 % with every
//! pad centred, where V2 mixes its kit.
void matchV1Mix(DrumSynthV2Device & device)
{
    for (int voice = 0; voice < DrumSynthV2::NumVoices; voice++) {
        device.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyFader().toStdString(), static_cast<float>(ParameterMapper::unmapFader(0.8)));
        device.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyPan().toStdString(), 0.5f);
    }
}

template<typename DeviceT>
std::vector<double> renderNote(uint8_t note, uint32_t blocks = 1)
{
    DeviceT device { "Drum Synth" };
    if constexpr (std::is_same_v<DeviceT, DrumSynthV2Device>) {
        matchV1Mix(device);
    }
    device.processMidiNoteOn(note, 100);
    std::vector<double> rendered;
    rendered.reserve(static_cast<size_t>(blocks) * frameCount * 2);
    std::vector<double> buffer(frameCount * 2, 0.0);
    for (uint32_t block = 0; block < blocks; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
        device.processAudio(context);
        rendered.insert(rendered.end(), buffer.begin(), buffer.end());
    }
    return rendered;
}

//! Long enough for every voice to have run out, cymbals included: the amp envelope's defaults sit at
//! the far end of the tail, so a short render would compare the two devices where they cannot yet
//! differ.
constexpr uint32_t fullTailBlocks = 80; // ~7.4 s

} // namespace

// THROWAWAY probe: how loud each voice is, so the fitted cymbals can be checked against the kit.
void DrumSynthV2Test::test_noteSoundName_shouldNameTheDrumOnEveryVoiceNote()
{
    const DrumSynthV2Device device { "Drum Synth V2" };
    for (int voice = 0; voice < DrumSynthV2::NumVoices; voice++) {
        QCOMPARE(device.noteSoundName(device.voiceNote(voice)), std::optional<std::string> { device.voiceName(voice) });
    }
    QVERIFY(!device.noteSoundName(100).has_value());
}

void DrumSynthV2Test::test_voiceSend_shouldReachTheBusOnItsOwn()
{
    // A snare in the plate while the rest of the kit stays dry: the case a per-device send cannot
    // express, and the reason for all of this.
    DrumSynthV2Device device { "Drum Synth V2" };
    device.setSendSourceLevel(0, 0, 1.0f);
    device.processMidiNoteOn(36, 100);

    std::vector<std::vector<double>> buses(2, std::vector<double>(4096 * 2, 0.0));
    std::vector<std::span<double>> busSpans;
    for (auto & bus : buses) {
        busSpans.emplace_back(bus.data(), bus.size());
    }
    std::vector<double> buffer(4096 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 4096, 44100 };
    context.sendBuses = std::span<const std::span<double>>(busSpans);
    device.processAudio(context);

    const auto peak = [](const std::vector<double> & samples) {
        double result = 0.0;
        for (const double sample : samples) {
            result = std::max(result, std::abs(sample));
        }
        return result;
    };

    QCOMPARE(device.reverbSend(0), 0.0f);
    QVERIFY2(peak(buses.at(0)) > 0.01, qPrintable(QString { "the bus got %1" }.arg(peak(buses.at(0)))));
    QVERIFY2(peak(buses.at(1)) < 1.0e-9, qPrintable(QString { "the unused bus got %1" }.arg(peak(buses.at(1)))));
}

void DrumSynthV2Test::test_voiceSend_unrouted_shouldSendNothing()
{
    // The compatibility case: every kit in every project saved until now.
    DrumSynthV2Device device { "Drum Synth V2" };
    device.processMidiNoteOn(36, 100);

    std::vector<double> bus(4096 * 2, 0.0);
    std::vector<std::span<double>> busSpans { std::span<double>(bus.data(), bus.size()) };
    std::vector<double> buffer(4096 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 4096, 44100 };
    context.sendBuses = std::span<const std::span<double>>(busSpans);
    device.processAudio(context);

    double busPeak = 0.0;
    double outputPeak = 0.0;
    for (size_t i = 0; i < bus.size(); i++) {
        busPeak = std::max(busPeak, std::abs(bus[i]));
        outputPeak = std::max(outputPeak, std::abs(buffer[i]));
    }
    QVERIFY2(outputPeak > 0.01, "the kick was not heard at all");
    QVERIFY2(busPeak < 1.0e-12, qPrintable(QString { "the bus got %1" }.arg(busPeak)));
}

void DrumSynthV2Test::test_drumSynthV2Device_typeId_shouldDifferFromV1()
{
    // A shared type id would have the factory hand back whichever device was registered last, and
    // every V2 in every project would silently load as a V1.
    QVERIFY(DrumSynthV2Device::typeIdString() != DrumSynthDevice::typeIdString());
    QVERIFY(DrumSynthV2Device { "Test" }.typeName() != DrumSynthDevice { "Test" }.typeName());
}

void DrumSynthV2Test::test_drumSynthV2Device_everyVoice_shouldStayCloseToV1()
{
    // V2 shares V1's drum engines and adds an amp envelope whose defaults are parked just past each
    // voice's own tail, so the two are meant to be the same kit with V2 a touch tighter -- not the
    // same waveform. What is asserted is therefore a distance rather than equality: the difference
    // has to stay far enough below the voice itself that nobody would call it a different drum.
    const DrumSynthV2Device notes { "Notes" };
    for (int voice = 0; voice < DrumSynthV2::NumVoices; voice++) {
        if (isFittedVoice(voice)) {
            continue;
        }
        const auto note = notes.voiceNote(voice);
        const auto v1 = renderNote<DrumSynthDevice>(note, fullTailBlocks);
        const auto v2 = renderNote<DrumSynthV2Device>(note, fullTailBlocks);
        QCOMPARE(v1.size(), v2.size());

        double signal = 0.0;
        double difference = 0.0;
        double peak1 = 0.0;
        double peak2 = 0.0;
        for (size_t i = 0; i < v1.size(); i++) {
            signal += v1.at(i) * v1.at(i);
            difference += (v2.at(i) - v1.at(i)) * (v2.at(i) - v1.at(i));
            peak1 = std::max(peak1, std::abs(v1.at(i)));
            peak2 = std::max(peak2, std::abs(v2.at(i)));
        }
        const auto db = [](double power) { return 10.0 * std::log10(std::max(power, 1.0e-30)); };
        const double differenceDb = db(difference) - db(signal);

        qInfo("%-14s difference %6.1f dB below the voice, peak %.4f vs %.4f",
              qPrintable(DrumSynthV2::voiceName(voice)), -differenceDb, peak1, peak2);

        QVERIFY2(differenceDb < -20.0,
                 qPrintable(QString { "%1 drifted too far from V1: %2 dB" }.arg(DrumSynthV2::voiceName(voice)).arg(differenceDb)));
        // The transient is what names a drum, and the envelope opens instantly by default, so the
        // peak must not move at all.
        QVERIFY2(std::abs(peak1 - peak2) < 1.0e-9,
                 qPrintable(QString { "%1 changed peak: %2 vs %3" }.arg(DrumSynthV2::voiceName(voice)).arg(peak1).arg(peak2)));
    }
}

void DrumSynthV2Test::test_drumSynthV2Device_midiNoteOn_shouldTriggerVoice()
{
    DrumSynthV2Device device { "Test" };
    QVERIFY(!device.hasActiveAudio());
    device.processMidiNoteOn(static_cast<uint8_t>(DrumSynthV2::MidiNote::Kick), 100);
    QVERIFY(device.hasActiveAudio());
}

//! Where the rendered signal last rises above -60 dBFS, in seconds.
namespace {

double tailLength(const std::vector<double> & rendered, uint32_t rate)
{
    double last = 0.0;
    for (size_t frame = 0; frame * 2 + 1 < rendered.size(); frame++) {
        const auto level = std::max(std::abs(rendered.at(frame * 2)), std::abs(rendered.at(frame * 2 + 1)));
        if (level > 0.001) {
            last = static_cast<double>(frame) / rate;
        }
    }
    return last;
}

} // namespace

void DrumSynthV2Test::test_ampEnvelope_shortHold_shouldTightenTheVoice()
{
    // The point of the stage: the kick's own engine still rings for well over a second, and pulling
    // Hold down has to cut that short rather than merely turn it down.
    const DrumSynthV2Device notes { "Notes" };
    const auto kickNote = notes.voiceNote(static_cast<int>(DrumSynthV2::VoiceIndex::Kick));

    DrumSynthV2Device device { "Test" };
    const auto asRendered = [&](uint32_t blocks) {
        device.resetAudio();
        device.processMidiNoteOn(kickNote, 100);
        std::vector<double> rendered;
        std::vector<double> buffer(frameCount * 2, 0.0);
        for (uint32_t block = 0; block < blocks; block++) {
            std::fill(buffer.begin(), buffer.end(), 0.0);
            AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
            device.processAudio(context);
            rendered.insert(rendered.end(), buffer.begin(), buffer.end());
        }
        return rendered;
    };

    const auto asShipped = tailLength(asRendered(fullTailBlocks), sampleRate);
    QVERIFY2(asShipped > 0.9, qPrintable(QString { "the kick is already short: %1 s" }.arg(asShipped)));

    // Hold is mapped cubically over eight seconds, so this is 64 ms.
    // The envelope ships transparent -- sustain at full -- so shaping a voice means pulling the
    // sustain down first. Without that the stage below has nothing to shape: the level never leaves
    // the top.
    device.updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), Constants::NahdXml::xmlKeyAmpSustain().toStdString(), 0.0f);
    const std::string holdKey { Constants::NahdXml::xmlKeyAmpHold().toStdString() };
    device.updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), holdKey, 0.2f);
    const std::string decayKey { Constants::NahdXml::xmlKeyAmpDecay().toStdString() };
    device.updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), decayKey, 0.2f);

    const auto tightened = tailLength(asRendered(fullTailBlocks), sampleRate);
    QVERIFY2(tightened < 0.2, qPrintable(QString { "Hold did not tighten the kick: %1 s, was %2 s" }.arg(tightened).arg(asShipped)));
}

void DrumSynthV2Test::test_ampEnvelope_fullSustain_shouldMatchV1Exactly()
{
    // What the sustain stage is for. Without one the envelope always decays to silence, so the
    // closest V2 could come to V1 was its defaults parked just past each voice's own tail -- which
    // measures thirty-odd decibels down rather than nothing at all. With the sustain at full and
    // the attack, hold and release at zero the envelope is a constant one, and the voice is V1's.
    const DrumSynthV2Device notes { "Notes" };
    for (int voice = 0; voice < DrumSynthV2::NumVoices; voice++) {
        if (isFittedVoice(voice)) {
            continue;
        }
        const auto note = notes.voiceNote(voice);

        DrumSynthV2Device v2 { "V2" };
        matchV1Mix(v2);
        v2.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyAmpAttack().toStdString(), 0.0f);
        v2.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyAmpHold().toStdString(), 0.0f);
        v2.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyAmpRelease().toStdString(), 0.0f);
        v2.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyAmpSustain().toStdString(), 1.0f);

        v2.processMidiNoteOn(note, 100);
        std::vector<double> rendered;
        std::vector<double> buffer(frameCount * 2, 0.0);
        for (uint32_t block = 0; block < fullTailBlocks; block++) {
            std::fill(buffer.begin(), buffer.end(), 0.0);
            AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
            v2.processAudio(context);
            rendered.insert(rendered.end(), buffer.begin(), buffer.end());
        }

        const auto v1 = renderNote<DrumSynthDevice>(note, fullTailBlocks);
        QCOMPARE(rendered.size(), v1.size());

        double largest = 0.0;
        for (size_t i = 0; i < v1.size(); i++) {
            largest = std::max(largest, std::abs(rendered.at(i) - v1.at(i)));
        }
        QVERIFY2(largest < 1.0e-12,
                 qPrintable(QString { "%1 differs from V1 by %2" }.arg(DrumSynthV2::voiceName(voice)).arg(largest)));
    }
}

void DrumSynthV2Test::test_ampEnvelope_closed_shouldStopTheVoiceRendering()
{
    // A closed envelope has to take the voice out of hasActiveAudio(), or the device keeps being
    // rendered for the whole of an engine tail nobody can hear any more.
    const DrumSynthV2Device notes { "Notes" };
    DrumSynthV2Device device { "Test" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    // The envelope ships transparent -- sustain at full -- so shaping a voice means pulling the
    // sustain down first. Without that the stage below has nothing to shape: the level never leaves
    // the top.
    device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpSustain().toStdString(), 0.0f);
    device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpHold().toStdString(), 0.1f);
    device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpDecay().toStdString(), 0.1f);

    device.processMidiNoteOn(notes.voiceNote(kick), 100);
    QVERIFY(device.hasActiveAudio());

    std::vector<double> buffer(frameCount * 2, 0.0);
    for (int block = 0; block < 10; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
        device.processAudio(context);
    }

    QVERIFY2(!device.hasActiveAudio(), "the voice kept rendering after its envelope had closed");
}

void DrumSynthV2Test::test_ampEnvelope_curve_shouldBendTheVoicesDecay()
{
    // The envelope's own curve is covered in drum_amp_envelope_test. What this covers is the wiring:
    // that the per-voice parameter actually reaches the envelope the voice is played through, which
    // no amount of the DSP being correct would tell us.
    const DrumSynthV2Device notes { "Notes" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    const auto kickNote = notes.voiceNote(kick);

    const auto levelPartWayIntoTheDecay = [&](float curve) {
        DrumSynthV2Device device { "Test" };
        // A hold short enough that the decay is under way well inside the render, and a decay long
        // enough that a straight one is still going at the end of it.
        device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpSustain().toStdString(), 0.0f);
        device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpHold().toStdString(), 0.05f);
        device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpDecay().toStdString(), 0.75f);
        device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpCurve().toStdString(), curve);
        device.processMidiNoteOn(kickNote, 100);

        std::vector<double> buffer(frameCount * 2, 0.0);
        double peak = 0.0;
        for (int block = 0; block < 4; block++) {
            std::fill(buffer.begin(), buffer.end(), 0.0);
            AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
            device.processAudio(context);
        }
        // The last block, by which point the decay has had a while to separate the two shapes.
        for (uint32_t i = 0; i < frameCount; i++) {
            peak = std::max(peak, std::max(std::abs(buffer[i * 2]), std::abs(buffer[i * 2 + 1])));
        }
        return peak;
    };

    const auto straight = levelPartWayIntoTheDecay(0.0f);
    const auto bent = levelPartWayIntoTheDecay(1.0f);

    QVERIFY2(straight > 0.0, "the straight decay had already finished, so there is nothing to compare");
    QVERIFY2(bent < straight * 0.5,
             qPrintable(QString { "the voice's curve did not reach its envelope: %1 vs %2" }.arg(bent).arg(straight)));
}

void DrumSynthV2Test::test_renderVoiceAlone_shouldStopWhenTheVoiceDoes()
{
    DrumSynthV2Device device { "Preview" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);

    const auto rendered = device.renderVoiceAlone(kick, sampleRate, 8.0);
    QVERIFY2(!rendered.empty(), "nothing was rendered");

    const auto seconds = static_cast<double>(rendered.size() / 2) / sampleRate;
    // The kick rings for well over a second and nothing like the eight it was allowed, so the stop
    // condition is doing the work rather than the ceiling.
    QVERIFY2(seconds > 0.2 && seconds < 7.0, qPrintable(QString::number(seconds)));

    double peak = 0.0;
    for (auto && sample : rendered) {
        peak = std::max(peak, std::abs(sample));
    }
    QVERIFY2(peak > 0.01, qPrintable(QString::number(peak)));
}

void DrumSynthV2Test::test_renderVoiceAlone_shouldBeDeterministic()
{
    // The picture must not flicker between repaints, and a drum has no pitch to follow: the same
    // voice has to render the same frames every time, noise-based voices included.
    DrumSynthV2Device device { "Preview" };
    const auto hat = static_cast<int>(DrumSynthV2::VoiceIndex::ClosedHiHat);

    const auto first = device.renderVoiceAlone(hat, sampleRate, 4.0);
    const auto second = device.renderVoiceAlone(hat, sampleRate, 4.0);
    QCOMPARE(first.size(), second.size());
    for (size_t i = 0; i < first.size(); i++) {
        QCOMPARE(first.at(i), second.at(i));
    }
}

void DrumSynthV2Test::test_renderVoiceAlone_shouldRenderOnlyThatVoice()
{
    // One voice alone, so the picture is of the drum that is selected and not of whatever else the
    // kit happens to have sounding.
    DrumSynthV2Device device { "Preview" };
    const auto crash = static_cast<int>(DrumSynthV2::VoiceIndex::Crash);
    device.processMidiNoteOn(device.voiceNote(static_cast<int>(DrumSynthV2::VoiceIndex::Kick)), 127);

    const auto rendered = device.renderVoiceAlone(crash, sampleRate, 6.0);
    const auto onlyCrash = DrumSynthV2Device { "Clean" }.renderVoiceAlone(crash, sampleRate, 6.0);
    QCOMPARE(rendered.size(), onlyCrash.size());
    for (size_t i = 0; i < rendered.size(); i++) {
        QCOMPARE(rendered.at(i), onlyCrash.at(i));
    }
}

void DrumSynthV2Test::test_voicePreview_shouldPictureTheVoiceAndMeasureWhatIsHeard()
{
    DrumSynthV2Device device { "Preview" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);

    const auto preview = DrumVoicePreview::render(device, kick, 128, sampleRate);
    QCOMPARE(preview.peaks.size(), 128);
    QVERIFY2(preview.durationSeconds > 0.2, qPrintable(QString::number(preview.durationSeconds)));
    QVERIFY2(preview.audibleSeconds > 0.2, qPrintable(QString::number(preview.audibleSeconds)));

    // Something was drawn rather than a row of zeroes.
    double tallest = 0.0;
    for (auto && point : preview.peaks) {
        tallest = std::max(tallest, point.toDouble());
    }
    QVERIFY2(tallest > 0.01, qPrintable(QString::number(tallest)));
}

void DrumSynthV2Test::test_voicePreview_shouldNotDisturbTheDeviceItPictures()
{
    // The device being pictured is the one in the rack, and it may well be playing: rendering has
    // to happen on a copy or the preview would strike a voice the song is in the middle of.
    DrumSynthV2Device device { "Live" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    device.processMidiNoteOn(device.voiceNote(kick), 100);

    // Part way into the kick, where a preview landing on the same voice would be obvious.
    std::vector<double> before;
    std::vector<double> buffer(frameCount * 2, 0.0);
    for (uint32_t block = 0; block < 2; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
        device.processAudio(context);
    }

    DrumVoicePreview::render(device, kick, 64, sampleRate);

    // What the live device plays next has to be what it would have played anyway.
    DrumSynthV2Device untouched { "Live" };
    untouched.processMidiNoteOn(untouched.voiceNote(kick), 100);
    for (uint32_t block = 0; block < 2; block++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
        untouched.processAudio(context);
    }

    std::vector<double> afterPreview(frameCount * 2, 0.0);
    {
        AudioContext context { std::span(afterPreview.data(), afterPreview.size()), frameCount, sampleRate };
        device.processAudio(context);
    }
    std::vector<double> afterNothing(frameCount * 2, 0.0);
    {
        AudioContext context { std::span(afterNothing.data(), afterNothing.size()), frameCount, sampleRate };
        untouched.processAudio(context);
    }

    for (size_t i = 0; i < afterPreview.size(); i++) {
        QCOMPARE(afterPreview.at(i), afterNothing.at(i));
    }
}

void DrumSynthV2Test::test_voicePreview_shortEnvelope_shouldShortenOnlyWhatIsHeard()
{
    // The two figures part company as soon as the envelope does anything: the picture still shows
    // the whole drum, and the readout says how much of it is left.
    DrumSynthV2Device device { "Preview" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);

    const auto full = DrumVoicePreview::render(device, kick, 64, sampleRate);

    device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpSustain().toStdString(), 0.0f);
    device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpHold().toStdString(), 0.0f);
    device.updateVoiceParameter(kick, Constants::NahdXml::xmlKeyAmpDecay().toStdString(), 0.05f);
    const auto tightened = DrumVoicePreview::render(device, kick, 64, sampleRate);

    QVERIFY2(tightened.audibleSeconds < full.audibleSeconds * 0.5,
             qPrintable(QString::number(tightened.audibleSeconds) + " vs " + QString::number(full.audibleSeconds)));
    QVERIFY2(std::abs(tightened.durationSeconds - full.durationSeconds) < 1.0e-9,
             qPrintable(QString::number(tightened.durationSeconds) + " vs " + QString::number(full.durationSeconds)));
}

void DrumSynthV2Test::test_voicePreview_cancelled_shouldReturnEmpty()
{
    DrumSynthV2Device device { "Preview" };
    const auto crash = static_cast<int>(DrumSynthV2::VoiceIndex::Crash);

    const auto preview = DrumVoicePreview::render(device, crash, 128, sampleRate, []() { return true; });
    QVERIFY(preview.peaks.isEmpty());
    QCOMPARE(preview.durationSeconds, 0.0);
    QCOMPARE(preview.audibleSeconds, 0.0);

    int calls = 0;
    const auto midCancelled = DrumVoicePreview::render(device, crash, 128, sampleRate, [&calls]() { return ++calls > 3; });
    QVERIFY(midCancelled.peaks.isEmpty());
    QCOMPARE(midCancelled.durationSeconds, 0.0);
    QCOMPARE(midCancelled.audibleSeconds, 0.0);
}

void DrumSynthV2Test::test_voicePreview_bypassedEnvelope_shouldMatchExplicitBareRender()
{
    DrumSynthV2Device device { "Preview" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);

    const auto singlePass = DrumVoicePreview::render(device, kick, 64, sampleRate);
    const auto bare = device.renderVoiceAlone(kick, sampleRate, 8.0);
    QCOMPARE(singlePass.peaks.size(), 64);
    QVERIFY(std::abs(singlePass.durationSeconds - static_cast<double>(bare.size() / 2) / sampleRate) < 1.0e-9);
    QVERIFY(singlePass.audibleSeconds > 0.2);
}

void DrumSynthV2Test::test_voicePreview_unrelatedRack_shouldNotAffectSelectedVoicePreview()
{
    EffectFactory::init();
    DrumSynthV2Device plain { "Plain" };
    DrumSynthV2Device withSnareFx { "WithSnareFx" };
    const auto snare = static_cast<int>(DrumSynthV2::VoiceIndex::Snare);
    const auto crash = static_cast<int>(DrumSynthV2::VoiceIndex::Crash);

    const auto lpf = std::make_shared<LowPassFilter>();
    lpf->setCutoff(0.1);
    withSnareFx.voiceEffectRack(snare).setEffect(0, lpf);

    const auto plainPreview = DrumVoicePreview::render(plain, crash, 64, sampleRate);
    const auto fxPreview = DrumVoicePreview::render(withSnareFx, crash, 64, sampleRate);
    EffectFactory::clear();

    QCOMPARE(fxPreview.peaks, plainPreview.peaks);
    QCOMPARE(fxPreview.durationSeconds, plainPreview.durationSeconds);
    QCOMPARE(fxPreview.audibleSeconds, plainPreview.audibleSeconds);
}

void DrumSynthV2Test::test_voiceElapsedSeconds_shouldFollowTheVoice()
{
    // What the waveform view's playhead runs on: nothing before the strike, climbing with the
    // audio while the voice sounds, and nothing again once it has gone.
    DrumSynthV2Device device { "Playhead" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    device.setSampleRate(sampleRate);

    QVERIFY(!device.voiceElapsedSeconds(kick).has_value());

    device.processMidiNoteOn(device.voiceNote(kick), 127);
    const auto render = [&](uint32_t blocks) {
        std::vector<double> buffer(frameCount * 2, 0.0);
        for (uint32_t block = 0; block < blocks; block++) {
            std::fill(buffer.begin(), buffer.end(), 0.0);
            AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
            device.processAudio(context);
        }
    };

    render(2);
    const auto early = device.voiceElapsedSeconds(kick);
    QVERIFY(early.has_value());
    // Two blocks of 4096 at 44.1 kHz is a little under two tenths of a second.
    QVERIFY2(std::abs(*early - 2.0 * frameCount / sampleRate) < 0.01, qPrintable(QString::number(*early)));

    render(2);
    const auto later = device.voiceElapsedSeconds(kick);
    QVERIFY(later.has_value());
    QVERIFY2(*later > *early, "the playhead did not advance");

    // And gone once the voice has run out.
    render(fullTailBlocks);
    QVERIFY(!device.voiceElapsedSeconds(kick).has_value());
}

void DrumSynthV2Test::test_toms_shouldBeStruckNotJustPitched()
{
    // V1's tom is one sine wave. It has no stick and no modes above the fundamental, so it measured
    // ninety decibels down where the recordings carry real energy and showed no spectral peaks at
    // all against their nine to eleven -- a pitched thump rather than a drum being hit.
    DrumSynthV2Device v2 { "V2" };
    for (auto voice : { static_cast<int>(DrumSynthV2::VoiceIndex::LowTom),
                        static_cast<int>(DrumSynthV2::VoiceIndex::MidTom),
                        static_cast<int>(DrumSynthV2::VoiceIndex::HighTom) }) {
        const auto ps = spectrum(v2.renderVoiceAlone(voice, sampleRate, 2.0), 0.3);
        const auto whole = bandPower(ps, 20.0, 20000.0);
        const auto struck = bandPower(ps, 2000.0, 4000.0);
        const auto ratio = 10.0 * std::log10(std::max(struck, 1.0e-30) / std::max(whole, 1.0e-30));
        QVERIFY2(ratio > -45.0,
                 qPrintable(QString { "%1 has no stick in it: 2-4 kHz is %2 dB under the whole" }
                              .arg(DrumSynthV2::voiceName(voice))
                              .arg(ratio)));
    }
}

void DrumSynthV2Test::test_toms_shouldBePitchedLikeTheRecordings()
{
    // Measured off the hardware: 71, 124 and 170 Hz once the pitch sweep has settled. Worth pinning
    // because the fit kept wanting to move them -- a deep sweep smears energy across the bands and
    // scores like a broadband drum, so left to itself it put the toms an octave and a half low and
    // matched the recording's spectrum with something that was not the same drum.
    const std::array<std::pair<DrumSynthV2::VoiceIndex, double>, 3> wanted { { { DrumSynthV2::VoiceIndex::LowTom, 71.0 },
                                                                               { DrumSynthV2::VoiceIndex::MidTom, 124.0 },
                                                                               { DrumSynthV2::VoiceIndex::HighTom, 170.0 } } };

    DrumSynthV2Device v2 { "V2" };
    for (const auto & [voice, expected] : wanted) {
        const auto index = static_cast<int>(voice);
        const auto pitch = fundamentalOf(v2.renderVoiceAlone(index, sampleRate, 2.0), 0.02, 0.2);
        QVERIFY2(std::abs(pitch - expected) < expected * 0.12,
                 qPrintable(QString { "%1 is at %2 Hz, not near the recording's %3" }
                              .arg(DrumSynthV2::voiceName(index))
                              .arg(pitch)
                              .arg(expected)));
    }
}

void DrumSynthV2Test::test_snare_shouldBeADrumRatherThanASizzle()
{
    // V1's snare puts three times as much noise as drum into the mix at the default Snappy, and its
    // body dies in forty milliseconds. Measured against the recording it was twenty-six decibels
    // short below 200 Hz and thirteen to nineteen too loud above four kilohertz. The recording has
    // far more of the drum than of the snares, and that is the way round this asserts.
    DrumSynthV2Device v2 { "V2" };
    const auto ps = spectrum(v2.renderVoiceAlone(static_cast<int>(DrumSynthV2::VoiceIndex::Snare), sampleRate, 2.0), 0.3);
    const auto body = 10.0 * std::log10(std::max(bandPower(ps, 60.0, 200.0), 1.0e-30));
    const auto sizzle = 10.0 * std::log10(std::max(bandPower(ps, 4000.0, 8000.0), 1.0e-30));
    QVERIFY2(body > sizzle,
             qPrintable(QString { "the snare is a sizzle: body %1 dB, 4-8 kHz %2 dB" }.arg(body).arg(sizzle)));
}

void DrumSynthV2Test::test_hiHats_shouldRollOffAboveTenKilohertz()
{
    // V1's hi-hats high-pass white noise with no low-pass shaping, so their spectrum ramps upward
    // all the way to 20 kHz, especially in the tail once the short body fades. V2's RD-9 voicing
    // peaks around 6-10 kHz and rolls off cleanly above 10 kHz both overall and in the tail.
    DrumSynthV2Device v2 { "V2" };
    for (const auto voice : { DrumSynthV2::VoiceIndex::ClosedHiHat, DrumSynthV2::VoiceIndex::OpenHiHat }) {
        const auto index = static_cast<int>(voice);
        const auto rendered = v2.renderVoiceAlone(index, sampleRate, 1.0);
        const double tailFrom = voice == DrumSynthV2::VoiceIndex::ClosedHiHat ? 0.04 : 0.15;
        const double tailTo = voice == DrumSynthV2::VoiceIndex::ClosedHiHat ? 0.12 : 0.35;

        for (const auto [from, to, label] : { std::tuple { 0.0, tailTo, "overall" }, std::tuple { tailFrom, tailTo, "tail" } }) {
            const auto ps = spectrumBetween(rendered, from, to);
            const auto presence = 10.0 * std::log10(std::max(bandPower(ps, 5000.0, 10000.0), 1.0e-30));
            const auto top = 10.0 * std::log10(std::max(bandPower(ps, 14000.0, 20000.0), 1.0e-30));
            QVERIFY2(presence - top > 6.0,
                     qPrintable(QString { "%1 (%2) ramps into the top end: 5-10 kHz %3 dB, 14-20 kHz %4 dB" }
                                  .arg(DrumSynthV2::voiceName(index))
                                  .arg(label)
                                  .arg(presence)
                                  .arg(top)));
        }
    }

    // V1 keeps its Classic voicing untouched.
    const DrumSynthV2Device notes { "Notes" };
    const auto v1Chh = spectrum(renderNote<DrumSynthDevice>(notes.voiceNote(static_cast<int>(DrumSynthV2::VoiceIndex::ClosedHiHat)), fullTailBlocks), 0.15);
    QVERIFY(bandPower(v1Chh, 14000.0, 20000.0) > bandPower(v1Chh, 5000.0, 10000.0));
}

void DrumSynthV2Test::test_clap_shouldPeakInTheMidbandAndRollOff()
{
    // V2's clap is voiced like the RD-8: band-passed around 1.6 kHz and low-passed around 6.7 kHz,
    // so its energy sits in the 1-3 kHz snap band and falls off cleanly above 6 kHz.
    DrumSynthV2Device v2 { "V2" };
    const auto clap = static_cast<int>(DrumSynthV2::VoiceIndex::Clap);
    const auto ps = spectrum(v2.renderVoiceAlone(clap, sampleRate, 0.5), 0.25);
    const auto snap = 10.0 * std::log10(std::max(bandPower(ps, 1000.0, 3000.0), 1.0e-30));
    const auto high = 10.0 * std::log10(std::max(bandPower(ps, 6000.0, 16000.0), 1.0e-30));
    const auto low = 10.0 * std::log10(std::max(bandPower(ps, 100.0, 500.0), 1.0e-30));
    QVERIFY2(snap - high > 10.0,
             qPrintable(QString { "clap does not roll off above 6 kHz: 1-3 kHz %1 dB, 6-16 kHz %2 dB" }.arg(snap).arg(high)));
    QVERIFY2(snap - low > 10.0,
             qPrintable(QString { "clap is too muddy below 500 Hz: 1-3 kHz %1 dB, 100-500 Hz %2 dB" }.arg(snap).arg(low)));
}

void DrumSynthV2Test::test_reverseCrash_shouldBeTheCrashRunBackwards()
{
    // It used to ramp the level up while everything that shapes the crash still ran forwards, so
    // what swelled was a cymbal already fully open -- the one thing the forward voice is careful
    // not to be. A reverse has to arrive at its own strike: the wash closes down into the hit
    // rather than opening out of it, so the sound is darkest at the end where the crash is
    // darkest at the beginning.
    DrumSynthV2Device v2 { "V2" };
    const auto reverse = static_cast<int>(DrumSynthV2::VoiceIndex::ReverseCrash);
    const auto rendered = v2.renderVoiceAlone(reverse, sampleRate, 8.0);
    const auto seconds = static_cast<double>(rendered.size() / 2) / sampleRate;
    QVERIFY(seconds > 0.5);

    const auto middle = centroidBetween(rendered, seconds * 0.5, seconds * 0.5 + 0.06);
    const auto atTheStrike = centroidBetween(rendered, seconds - 0.06, seconds);
    QVERIFY2(middle - atTheStrike > 1000.0,
             qPrintable(QString { "the reverse does not close into its strike: %1 Hz in the middle, %2 Hz at the end" }
                          .arg(middle)
                          .arg(atTheStrike)));

    // And it swells rather than decaying, which is the part that was already right.
    const auto levelOf = [&](double from, double to) {
        double sum = 0.0;
        size_t counted = 0;
        for (auto i = static_cast<size_t>(from * sampleRate); i < static_cast<size_t>(to * sampleRate) && i * 2 < rendered.size(); i++) {
            sum += rendered.at(i * 2) * rendered.at(i * 2);
            counted++;
        }
        return counted ? sum / static_cast<double>(counted) : 0.0;
    };
    QVERIFY(levelOf(seconds - 0.1, seconds) > levelOf(0.0, 0.1));
}

void DrumSynthV2Test::test_cymbals_v1_shouldNotTakeTheFit()
{
    // The fit belongs to V2 alone. The engines are shared, so the constants it is made of sit
    // behind a voicing the original device does not select -- and every kit written against V1 has
    // to keep sounding the way it did. Asserted through what the two disagree about: V1's crash
    // peaks an octave below the splash band, and its ride is hiss where V2's is metal.
    const DrumSynthV2Device notes { "Notes" };
    const auto v1Crash = spectrum(renderNote<DrumSynthDevice>(notes.voiceNote(static_cast<int>(DrumSynthV2::VoiceIndex::Crash)), fullTailBlocks), 0.35);
    QVERIFY(bandPower(v1Crash, 2000.0, 4000.0) > bandPower(v1Crash, 4000.0, 8000.0));

    const auto v1Ride = spectrum(renderNote<DrumSynthDevice>(notes.voiceNote(static_cast<int>(DrumSynthV2::VoiceIndex::Ride)), fullTailBlocks), 0.35);
    QVERIFY(bandFlatness(v1Ride, 5000.0, 16000.0) > 0.6);
}

void DrumSynthV2Test::test_cymbals_ride_shouldBeAsNoisyAsRealMetal()
{
    // A ride's shimmer *is* noise, and this is the regression that matters: fitted once against a
    // flatness measured across a wide band -- which reports tilt rather than noisiness -- the ride
    // came out four times more tonal than the recording and was heard as a dry bell. The recording
    // measures about 0.36 here. V1 sits at roughly 0.78, which is hiss laid over a cymbal, so the
    // cymbal has to be between the two rather than merely under V1.
    DrumSynthV2Device v2 { "V2" };
    const auto ride = static_cast<int>(DrumSynthV2::VoiceIndex::Ride);
    const auto ps = spectrum(v2.renderVoiceAlone(ride, sampleRate, 4.0), 0.35);
    const auto flatness = bandFlatness(ps, 5000.0, 16000.0);
    QVERIFY2(flatness > 0.15, qPrintable(QString { "ride is a bell, not a cymbal: flatness %1" }.arg(flatness)));
    QVERIFY2(flatness < 0.55, qPrintable(QString { "ride is hiss, not a cymbal: flatness %1" }.arg(flatness)));
}

void DrumSynthV2Test::test_cymbals_tune_shouldOnlyEverBrighten()
{
    // Tune used to raise the source band against a fixed output filter, which then took away what
    // it had raised: the crash brightened to 6.2 kHz by seventy per cent and fell back to 3.6 at
    // full, as dark there as at none, and the ride wandered up and down with no direction at all.
    // A Tune control that reverses on itself is worse than one with a small range, so what is
    // asserted is the direction rather than any particular brightness.
    for (auto voice : { static_cast<int>(DrumSynthV2::VoiceIndex::Crash), static_cast<int>(DrumSynthV2::VoiceIndex::Ride) }) {
        std::vector<double> centroids;
        for (int step = 0; step <= 4; step++) {
            DrumSynthV2Device v2 { "V2" };
            v2.updateVoiceParameter(voice, Constants::NahdXml::xmlKeyTune().toStdString(), step / 4.0f);
            centroids.push_back(centroidBetween(v2.renderVoiceAlone(voice, sampleRate, 2.0), 0.05, 0.25));
        }
        for (size_t i = 1; i < centroids.size(); i++) {
            QVERIFY2(centroids.at(i) > centroids.at(i - 1),
                     qPrintable(QString { "%1 gets darker as Tune rises: %2 Hz at %3%%, %4 Hz at %5%%" }
                                  .arg(DrumSynthV2::voiceName(voice))
                                  .arg(centroids.at(i - 1))
                                  .arg((i - 1) * 25)
                                  .arg(centroids.at(i))
                                  .arg(i * 25)));
        }
    }
}

void DrumSynthV2Test::test_cymbals_crash_shouldBloom()
{
    // The difference between a crash and a ride, and the one an average over the whole sound cannot
    // see. The recording is dark at the strike -- a centroid of 2.2 kHz over its first sixty
    // milliseconds -- and opens out to 4.6 kHz over the next hundred. That spreading wash is what
    // "crash" means. Struck fully open and left to decay, which is what this did while its averaged
    // spectrum matched the recording closely, the same voice is heard as a ride.
    DrumSynthV2Device v2 { "V2" };
    const auto crash = static_cast<int>(DrumSynthV2::VoiceIndex::Crash);
    const auto rendered = v2.renderVoiceAlone(crash, sampleRate, 4.0);
    const auto struck = centroidBetween(rendered, 0.0, 0.06);
    const auto open = centroidBetween(rendered, 0.12, 0.18);
    // Both halves are asserted because either alone lets the bloom be defeated: measured here, the
    // strike reads 2820 Hz and opens to 5080. Letting the metal through at full from the strike and
    // keeping only the filter sweep still rises by 1830 Hz, and the behaviour this replaced -- open
    // from the first sample -- starts at 4550 and rises by 600.
    QVERIFY2(struck < 3100.0,
             qPrintable(QString { "the crash is not dark at the strike: %1 Hz" }.arg(struck)));
    QVERIFY2(open - struck > 2000.0,
             qPrintable(QString { "the crash does not open out: %1 Hz at the strike, %2 Hz after it" }.arg(struck).arg(open)));
}

void DrumSynthV2Test::test_cymbals_crashTail_shouldDarken()
{
    // The partials from eight to eleven kilohertz used to ring on unchanged for as long as the pad
    // held, so the tail was a high whine with the same balance as the splash. Metal loses its top
    // first. Measured here, the top falls 2.5 dB against the middle and undamped 0.1: the band is
    // mostly the steady wash, so the partials going quiet moves its level little.
    DrumSynthV2Device v2 { "V2" };
    const auto rendered = v2.renderVoiceAlone(static_cast<int>(DrumSynthV2::VoiceIndex::Crash), sampleRate, 4.0);
    const auto topOverMiddle = [&](double from, double to) {
        const auto ps = spectrumBetween(rendered, from, to);
        return 10.0 * std::log10(bandPower(ps, 8000.0, 12000.0) / bandPower(ps, 2000.0, 4000.0));
    };
    const auto splash = topOverMiddle(0.3, 0.6);
    const auto tail = topOverMiddle(2.0, 3.0);
    QVERIFY2(splash - tail > 1.5,
             qPrintable(QString { "the crash tail does not darken: the top is %1 dB under the middle in the splash, %2 dB in the tail" }.arg(-splash).arg(-tail)));
}

void DrumSynthV2Test::test_cymbals_crashBody_shouldLast()
{
    // The recording keeps its 400 Hz to 1.3 kHz for the whole sound, about ten decibels under the
    // splash. The body used to be gone in eighty milliseconds, so that by half a second this was
    // twenty-six under and the crash was all top: heard as breaking glass. Measured here, 10.3.
    DrumSynthV2Device v2 { "V2" };
    const auto rendered = v2.renderVoiceAlone(static_cast<int>(DrumSynthV2::VoiceIndex::Crash), sampleRate, 2.0);
    const auto ps = spectrumBetween(rendered, 0.5, 0.9);
    const auto body = 10.0 * std::log10(bandPower(ps, 400.0, 1300.0) / bandPower(ps, 3000.0, 6000.0));
    QVERIFY2(body > -14.0,
             qPrintable(QString { "the crash body does not last: %1 dB under the splash at half a second" }.arg(-body)));
}

void DrumSynthV2Test::test_cymbals_crashWobble_default_shouldKeepTheSound()
{
    // The knob's middle is the wobble the crash had before there was a knob, so a project saved
    // without it plays exactly as it did.
    CrashEngine untouched;
    CrashEngine centred;
    for (auto * engine : { &untouched, &centred }) {
        engine->setSampleRate(sampleRate);
        engine->setVoicing(CrashEngine::Voicing::Rd9);
    }
    centred.setWobble(0.5f);
    untouched.trigger(1.0f);
    centred.trigger(1.0f);
    for (uint32_t i = 0; i < sampleRate; i++) {
        QCOMPARE(centred.nextSample(), untouched.nextSample());
    }

    DrumSynthV2Device device { "V2" };
    const auto wobbleKey = DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Crash)) + "_" + Constants::NahdXml::xmlKeyWobble().toStdString();
    const auto wobble = device.parameter(wobbleKey);
    QVERIFY(wobble.has_value());
    QCOMPARE(wobble->get().value(), 0.5f);
}

void DrumSynthV2Test::test_cymbals_crashWobble_shouldReachBothCrashes()
{
    for (const auto voice : { DrumSynthV2::VoiceIndex::Crash, DrumSynthV2::VoiceIndex::ReverseCrash }) {
        const auto index = static_cast<int>(voice);
        DrumSynthV2Device reference { "Reference" };
        const auto centred = reference.renderVoiceAlone(index, sampleRate, 1.0);
        for (const float wobble : { 0.0f, 1.0f }) {
            DrumSynthV2Device device { "V2" };
            device.updateVoiceParameter(index, Constants::NahdXml::xmlKeyWobble().toStdString(), wobble);
            QVERIFY2(device.renderVoiceAlone(index, sampleRate, 1.0) != centred,
                     qPrintable(QString { "wobble %1 does not reach voice %2" }.arg(wobble).arg(index)));
        }
    }

    // The ride has no wobble to set.
    DrumSynthV2Device device { "V2" };
    const auto rideKey = DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Ride)) + "_" + Constants::NahdXml::xmlKeyWobble().toStdString();
    QVERIFY(!device.parameter(rideKey).has_value());
}

void DrumSynthV2Test::test_cymbals_crash_shouldPeakInTheSplashBand()
{
    // What makes a crash splash is where its weight sits: the recording peaks between four and
    // eight kilohertz and falls away above and below. V1 peaks at two to four and is nine decibels
    // down in the splash band, which is heard as a wash rather than as a cymbal being hit.
    DrumSynthV2Device v2 { "V2" };
    const auto crash = static_cast<int>(DrumSynthV2::VoiceIndex::Crash);
    const auto ps = spectrum(v2.renderVoiceAlone(crash, sampleRate, 4.0), 0.35);
    const auto splash = bandPower(ps, 4000.0, 8000.0);
    for (const auto band : { std::pair { 1000.0, 2000.0 }, std::pair { 2000.0, 4000.0 }, std::pair { 8000.0, 16000.0 } }) {
        const auto other = bandPower(ps, band.first, band.second);
        QVERIFY2(splash > other,
                 qPrintable(QString { "crash does not peak in the splash band: %1-%2 Hz is louder" }.arg(band.first).arg(band.second)));
    }
}

void DrumSynthV2Test::test_cymbals_shouldHaveABody()
{
    // Neither cymbal had anything below 600 Hz worth measuring: V1's ride high-passed it all away,
    // and the crash's body envelope lasted twenty milliseconds. The recordings carry that band for
    // the whole of the sound, within about twelve decibels of their own total.
    DrumSynthV2Device v2 { "V2" };
    for (auto voice : { static_cast<int>(DrumSynthV2::VoiceIndex::Crash), static_cast<int>(DrumSynthV2::VoiceIndex::Ride) }) {
        const auto ps = spectrum(v2.renderVoiceAlone(voice, sampleRate, 4.0), 0.35);
        const auto body = 10.0 * std::log10(std::max(bandPower(ps, 200.0, 600.0), 1.0e-30));
        const auto whole = 10.0 * std::log10(std::max(bandPower(ps, 20.0, 20000.0), 1.0e-30));
        QVERIFY2(body - whole > -30.0,
                 qPrintable(QString { "%1 has no body: %2 dB under the whole" }
                              .arg(DrumSynthV2::voiceName(voice))
                              .arg(body - whole)));
    }
}

void DrumSynthV2Test::test_everyVoice_shouldHaveANameAndANoteOfItsOwn()
{
    // The pad grid used to be built from a list of labels written out in the QML, so adding the rim
    // in the domain left it with no pad at all: eleven labels, twelve voices, and the twelfth
    // simply never drawn. The grid counts the device's voices now, and this is the other half of
    // that -- every voice reachable, named, and on a note nothing else answers to.
    const DrumSynthV2Device device { "V2" };
    std::set<uint8_t> notes;
    std::set<QString> names;
    for (int voice = 0; voice < DrumSynthV2::NumVoices; voice++) {
        const auto name = DrumSynthV2::voiceName(voice);
        QVERIFY2(name != "Undefined", qPrintable(QString { "voice %1 has no name" }.arg(voice)));
        QVERIFY2(names.insert(name).second, qPrintable(QString { "%1 is used twice" }.arg(name)));
        QVERIFY2(notes.insert(device.voiceNote(voice)).second,
                 qPrintable(QString { "%1 shares a note with another voice" }.arg(name)));
        QVERIFY2(DrumSynthV2::voiceId(voice) != "Undefined",
                 qPrintable(QString { "%1 has no id to serialize under" }.arg(name)));
    }
}

void DrumSynthV2Test::test_rim_shouldBeAShortPitchedClick()
{
    // Not the crack the name suggests. Measured off the hardware it is a woody click: everything
    // above 600 Hz is twenty to sixty decibels down, the weight is all in the 200 to 600 Hz band,
    // and it is over in eighty-five milliseconds.
    DrumSynthV2Device v2 { "V2" };
    const auto rim = static_cast<int>(DrumSynthV2::VoiceIndex::Rim);
    QCOMPARE(v2.voiceNote(rim), static_cast<uint8_t>(DrumSynthV2::MidiNote::Rim));

    const auto rendered = v2.renderVoiceAlone(rim, sampleRate, 2.0);
    const auto seconds = static_cast<double>(rendered.size() / 2) / sampleRate;
    QVERIFY2(seconds < 0.25, qPrintable(QString { "the rim rings for %1 s" }.arg(seconds)));

    const auto ps = spectrum(rendered, 0.09);
    const auto body = bandPower(ps, 200.0, 600.0);
    for (const auto band : { std::pair { 60.0, 200.0 }, std::pair { 600.0, 1000.0 }, std::pair { 1000.0, 2000.0 } }) {
        QVERIFY2(body > bandPower(ps, band.first, band.second),
                 qPrintable(QString { "the rim's weight is not in the low mids: %1-%2 Hz is louder" }.arg(band.first).arg(band.second)));
    }

    // And tonal up where it lives: the recording measures a spectral flatness of 0.11 over one to
    // four kilohertz, so what is there is partials rather than a burst of stick.
    QVERIFY2(bandFlatness(ps, 1000.0, 4000.0) < 0.5,
             qPrintable(QString { "the rim is noise, not struck wood: flatness %1" }.arg(bandFlatness(ps, 1000.0, 4000.0))));
}

void DrumSynthV2Test::test_rim_shouldNotDisturbAProjectSavedWithoutIt()
{
    // The rim is the twelfth voice, and it was appended rather than slotted into its General MIDI
    // place so that every voice before it keeps the index it has always had. A project written
    // before there was a rim simply has no Rim_ parameters in it, and has to read back with all of
    // its own voices untouched and the rim at its defaults.
    DrumSynthV2Device device { "Test" };
    const std::string tuneKey { DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyTune().toStdString() };
    if (auto p = device.parameter(tuneKey); p) {
        p->get().setValue(0.75f);
    }

    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }
    // Every trace of the rim taken out again, which is exactly what an older file looks like.
    const auto rimPrefix = QString::fromStdString(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Rim)) + "_");
    QVERIFY(xml.contains(rimPrefix));
    static const QRegularExpression rimParameter { R"(<Parameter name=")" + rimPrefix + R"([^"]*"[^>]*/>)" };
    xml.remove(rimParameter);
    QVERIFY2(!xml.contains(rimPrefix), "the rim was not fully stripped, so this proves nothing");

    DrumSynthV2Device restored { "Restored" };
    NahdXmlReader reader { xml };
    while (!reader.atEnd() && !reader.isStartElement()) {
        reader.readNext();
    }
    restored.deserializeFromXml(reader);

    const auto tune = restored.parameter(tuneKey);
    QVERIFY(tune.has_value());
    QCOMPARE(tune->get().value(), 0.75f);

    // The rim is still there, at the value it is born with, and still sounds.
    const auto click = restored.parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Rim)) + "_" + Constants::NahdXml::xmlKeyClick().toStdString());
    QVERIFY(click.has_value());
    QCOMPARE(click->get().value(), 0.5f);
    QVERIFY(!restored.renderVoiceAlone(static_cast<int>(DrumSynthV2::VoiceIndex::Rim), sampleRate, 2.0).empty());
}

void DrumSynthV2Test::test_drumSynthV2Device_xmlSerialization_shouldRestoreParameters()
{
    DrumSynthV2Device device { "Test" };

    const std::string tuneKey { DrumSynthV2::voiceId(0) + "_" + Constants::NahdXml::xmlKeyTune().toStdString() };
    const std::string snappyKey { DrumSynthV2::voiceId(1) + "_" + Constants::NahdXml::xmlKeySnappy().toStdString() };
    const std::string wobbleKey { DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Crash)) + "_" + Constants::NahdXml::xmlKeyWobble().toStdString() };
    if (auto p = device.parameter(wobbleKey); p) {
        p->get().setValue(0.85f);
    }
    if (auto p = device.parameter(tuneKey); p) {
        p->get().setValue(0.75f);
    }
    if (auto p = device.parameter(snappyKey); p) {
        p->get().setValue(0.25f);
    }

    QString xml;
    NahdXmlWriter writer { xml };
    device.serializeToXml(writer);

    DrumSynthV2Device restored { "Restored" };
    NahdXmlReader reader { xml };
    while (!reader.atEnd() && !reader.isStartElement()) {
        reader.readNext();
    }
    restored.deserializeFromXml(reader);

    const auto tune = restored.parameter(tuneKey);
    QVERIFY(tune.has_value());
    QCOMPARE(tune->get().value(), 0.75f);
    const auto snappy = restored.parameter(snappyKey);
    QVERIFY(snappy.has_value());
    QCOMPARE(snappy->get().value(), 0.25f);
    const auto wobble = restored.parameter(wobbleKey);
    QVERIFY(wobble.has_value());
    QCOMPARE(wobble->get().value(), 0.85f);
}

void DrumSynthV2Test::test_applyParameterAutomation_voiceKey_shouldReachOnlyThatVoice()
{
    // An automation step syncs only the drum it belongs to, so it has to land there and nowhere else
    const auto peakOf = [](const std::vector<double> & frames) {
        double result = 0.0;
        for (const double sample : frames) {
            result = std::max(result, std::abs(sample));
        }
        return result;
    };
    const int kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    const int snare = static_cast<int>(DrumSynthV2::VoiceIndex::Snare);
    DrumSynthV2Device device { "Drum Synth V2" };
    const double kickBefore = peakOf(device.renderVoiceAlone(kick, 48000, 2.0));
    const auto snareBefore = device.renderVoiceAlone(snare, 48000, 2.0);

    const auto levelKey = DrumSynthV2::voiceId(kick) + "_" + Constants::NahdXml::xmlKeyFader().toStdString();
    QVERIFY(device.applyParameterAutomation(levelKey, ParameterAutomation::Mode::Absolute, 0.2));

    QVERIFY(peakOf(device.renderVoiceAlone(kick, 48000, 2.0)) < kickBefore * 0.5);
    QCOMPARE(device.renderVoiceAlone(snare, 48000, 2.0), snareBefore);

    // And the channel strip, which a kit syncs on its own
    QVERIFY(device.applyParameterAutomation(Constants::NahdXml::xmlKeyFader().toStdString(), ParameterAutomation::Mode::Absolute, 0.25));
    QVERIFY(std::abs(device.faderGain() - ParameterMapper::mapFader(0.25)) < 1.0e-6);
}

namespace {
//! Each pad's peak against the kick's, in dB, as the pads render alone at their own fader and pan
std::array<double, DrumSynthV2::NumVoices> peaksAgainstKick(DrumSynthV2Device & device)
{
    std::array<double, DrumSynthV2::NumVoices> peaks {};
    for (int voice = 0; voice < DrumSynthV2::NumVoices; voice++) {
        const auto rendered = device.renderVoiceAlone(voice, 48000.0, 3.0);
        double peak = 0.0;
        for (size_t i = 0; i + 1 < rendered.size(); i += 2) {
            peak = std::max(peak, std::abs((rendered.at(i) + rendered.at(i + 1)) * 0.5));
        }
        peaks.at(static_cast<size_t>(voice)) = 20.0 * std::log10(peak);
    }
    const auto kick = peaks.front();
    for (auto && peak : peaks) {
        peak -= kick;
    }
    return peaks;
}

//! Where a kit is usually mixed against its kick, in dB, in pad order
constexpr std::array<double, DrumSynthV2::NumVoices> mixTargets { 0.0, -2.5, -8.0, -3.0, -7.0, -4.0, -4.0, -4.0, -14.0, -10.0, -10.0, -6.0 };
} // namespace

void DrumSynthV2Test::test_voiceMix_default_shouldMixTheKitAroundTheKick()
{
    // Twelve pads at unity were twelve different levels, the hats as loud as the kick: the faders
    // have to land the peaks where a kit is mixed rather than where the engines happen to put them
    DrumSynthV2Device device { "Drum Synth V2" };
    QCOMPARE(ParameterMapper::mapFader(static_cast<double>(device.voiceParameterValue(0, Constants::NahdXml::xmlKeyFader().toStdString()))), 1.0);
    QCOMPARE(device.voiceParameterValue(0, Constants::NahdXml::xmlKeyPan().toStdString()), 0.5f);

    const auto peaks = peaksAgainstKick(device);
    for (int voice = 1; voice < DrumSynthV2::NumVoices; voice++) {
        const auto target = mixTargets.at(static_cast<size_t>(voice));
        QVERIFY2(std::abs(peaks.at(static_cast<size_t>(voice)) - target) < 0.5,
                 qPrintable(QString { "%1: %2 dB, wanted %3" }.arg(DrumSynthV2::voiceName(voice)).arg(peaks.at(static_cast<size_t>(voice))).arg(target)));
    }
    // Hats and snare left, cymbals right, as the pads are usually spread
    QVERIFY(device.voiceParameterValue(static_cast<int>(DrumSynthV2::VoiceIndex::Snare), Constants::NahdXml::xmlKeyPan().toStdString()) < 0.5f);
    QVERIFY(device.voiceParameterValue(static_cast<int>(DrumSynthV2::VoiceIndex::OpenHiHat), Constants::NahdXml::xmlKeyPan().toStdString()) < 0.5f);
    QVERIFY(device.voiceParameterValue(static_cast<int>(DrumSynthV2::VoiceIndex::Crash), Constants::NahdXml::xmlKeyPan().toStdString()) > 0.5f);
}

void DrumSynthV2Test::test_applyParameterAutomation_legacyLevelKey_shouldMoveTheFaderToTheSameGain()
{
    // An absolute automation saved against "level" carries a linear gain, not a fader position
    DrumSynthV2Device device { "Test" };
    const auto legacyKey = DrumSynthV2::voiceId(0) + "_" + Constants::NahdXml::xmlKeyLevel().toStdString();

    QVERIFY(device.applyParameterAutomation(legacyKey, ParameterAutomation::Mode::Absolute, 0.5));

    const auto level = device.voiceParameterValue(0, Constants::NahdXml::xmlKeyFader().toStdString());
    QVERIFY(std::abs(ParameterMapper::mapFader(static_cast<double>(level)) - 0.5) < 1.0e-3);
}

namespace {

//! An open hat, choked by a closed one, struck open again, and then the closed one's note ends:
//! whether that note-off is sent or not must make no difference
template<typename DeviceT>
std::vector<double> renderHatsWithClosedNoteOff(bool sendNoteOff)
{
    DeviceT device { "Drum Synth" };
    std::vector<double> rendered;
    std::vector<double> buffer(frameCount * 2, 0.0);
    const auto run = [&](uint32_t blocks) {
        for (uint32_t block = 0; block < blocks; block++) {
            std::fill(buffer.begin(), buffer.end(), 0.0);
            AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, sampleRate };
            device.processAudio(context);
            rendered.insert(rendered.end(), buffer.begin(), buffer.end());
        }
    };
    device.processMidiNoteOn(46, 100);
    run(2);
    device.processMidiNoteOn(42, 100);
    run(2);
    device.processMidiNoteOn(46, 100);
    run(1);
    if (sendNoteOff) {
        device.processMidiNoteOff(42);
    }
    run(20);
    return rendered;
}

} // namespace

void DrumSynthV2Test::test_closedHatNoteOff_shouldNotChokeALaterOpenHat()
{
    QCOMPARE(renderHatsWithClosedNoteOff<DrumSynthV2Device>(true), renderHatsWithClosedNoteOff<DrumSynthV2Device>(false));
    QCOMPARE(renderHatsWithClosedNoteOff<DrumSynthDevice>(true), renderHatsWithClosedNoteOff<DrumSynthDevice>(false));
}

namespace {

double zeroCrossingHz(const std::vector<double> & frames, double fromSeconds, double toSeconds)
{
    const auto start = static_cast<size_t>(fromSeconds * sampleRate);
    const auto end = std::min(frames.size() / 2, static_cast<size_t>(toSeconds * sampleRate));
    std::vector<double> crossings;
    for (size_t i = start + 1; i < end; i++) {
        const double prev = frames.at((i - 1) * 2);
        const double curr = frames.at(i * 2);
        if (prev < 0.0 && curr >= 0.0) {
            const double frac = -prev / (curr - prev);
            crossings.push_back((static_cast<double>(i - 1) + frac) / sampleRate);
        }
    }
    if (crossings.size() < 2) {
        return 0.0;
    }
    return static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
}

} // namespace

void DrumSynthV2Test::test_engines_tuneForHz_shouldInvertSettledHz()
{
    for (const float tune : { 0.0f, 0.1f, 0.35f, 0.5f, 0.65f, 0.9f, 1.0f }) {
        const auto kickInverted = KickEngine::tuneForHz(KickEngine::settledHz(tune));
        QVERIFY(kickInverted);
        QVERIFY2(std::abs(*kickInverted - tune) < 1.0e-5f, qPrintable(QString::number(*kickInverted)));

        for (const auto voicing : { TomEngine::Voicing::Rd9, TomEngine::Voicing::Classic }) {
            const auto tomInverted = TomEngine::tuneForHz(TomEngine::settledHz(tune, voicing), voicing);
            QVERIFY(tomInverted);
            QVERIFY2(std::abs(*tomInverted - tune) < 1.0e-5f, qPrintable(QString::number(*tomInverted)));
        }
    }

    QVERIFY(!KickEngine::tuneForHz(39.5));
    QVERIFY(!KickEngine::tuneForHz(100.5));
    QVERIFY(!TomEngine::tuneForHz(38.5, TomEngine::Voicing::Rd9));
    QVERIFY(!TomEngine::tuneForHz(204.5, TomEngine::Voicing::Rd9));
    QVERIFY(!TomEngine::tuneForHz(79.5, TomEngine::Voicing::Classic));
    QVERIFY(!TomEngine::tuneForHz(230.5, TomEngine::Voicing::Classic));
}

void DrumSynthV2Test::test_dialogModel_noteTuning_shouldTuneKickAndTomsToTheNote()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    DrumSynthV2DialogModel model { deviceService };

    const auto device = std::make_shared<DrumSynthV2Device>(Constants::drumSynthV2DeviceName().toStdString());
    deviceService->setDevice(0, device);
    model.setDevice(Constants::drumSynthV2DeviceName());

    // Kick (40..100 Hz -> 16 notes: MIDI 28..43)
    const int kickVoice = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    model.setSelectedVoice(kickVoice);
    QVERIFY(model.hasNoteTuning());
    const auto kickChoices = model.voiceNoteChoices();
    QCOMPARE(kickChoices.size(), 16);
    QCOMPARE(kickChoices.first().toMap().value("midiNote").toInt(), 28);
    QCOMPARE(kickChoices.last().toMap().value("midiNote").toInt(), 43);

    model.setVoiceNote(36); // C-3 (65.41 Hz)
    QCOMPARE(kickChoices.at(model.voiceNoteIndex()).toMap().value("midiNote").toInt(), 36);
    const std::string kickTuneKey { DrumSynthV2::voiceId(kickVoice) + "_" + Constants::NahdXml::xmlKeyTune().toStdString() };
    const float tunedKickValue { device->parameter(kickTuneKey)->get().value() };
    QVERIFY(std::abs(KickEngine::settledHz(tunedKickValue) - NoteTuning::midiNoteToHz(36)) < 0.01);

    // Measure settled fundamental of rendered kick without pitch sweep
    device->updateVoiceParameter(kickVoice, Constants::NahdXml::xmlKeyPitchDepth().toStdString(), 0.0f);
    device->updateVoiceParameter(kickVoice, Constants::NahdXml::xmlKeyAttack().toStdString(), 0.0f);
    device->updateVoiceParameter(kickVoice, Constants::NahdXml::xmlKeyDecay().toStdString(), 1.0f);
    const auto kickAudio = device->renderVoiceAlone(kickVoice, sampleRate, 1.0);
    const double measuredKickHz = zeroCrossingHz(kickAudio, 0.10, 0.25);
    QVERIFY2(std::abs(measuredKickHz - NoteTuning::midiNoteToHz(36)) < 1.0,
             qPrintable(QString::number(measuredKickHz) + " vs " + QString::number(NoteTuning::midiNoteToHz(36))));

    // Moving Tune manually off the note clears the matched note, and out-of-range notes do not move Tune
    model.setVoiceTune(model.voiceTune() + 100);
    QCOMPARE(model.voiceNoteIndex(), -1);
    const float kickBeforeOob { device->parameter(kickTuneKey)->get().value() };
    model.setVoiceNote(27);
    model.setVoiceNote(44);
    QCOMPARE(device->parameter(kickTuneKey)->get().value(), kickBeforeOob);

    // Restore C-3 on Kick for serialization check
    model.setVoiceNote(36);

    // Toms (39..204.2 Hz -> 28 notes: MIDI 28..55)
    const std::array<std::pair<DrumSynthV2::VoiceIndex, int>, 3> tomTargets { {
      { DrumSynthV2::VoiceIndex::LowTom, 38 }, // D-3
      { DrumSynthV2::VoiceIndex::MidTom, 45 }, // A-3
      { DrumSynthV2::VoiceIndex::HighTom, 52 }, // E-4
    } };
    for (const auto & [voice, targetNote] : tomTargets) {
        const int voiceIndex = static_cast<int>(voice);
        model.setSelectedVoice(voiceIndex);
        QVERIFY(model.hasNoteTuning());
        const auto tomChoices = model.voiceNoteChoices();
        QCOMPARE(tomChoices.size(), 28);
        QCOMPARE(tomChoices.first().toMap().value("midiNote").toInt(), 28);
        QCOMPARE(tomChoices.last().toMap().value("midiNote").toInt(), 55);

        model.setVoiceNote(targetNote);
        QCOMPARE(tomChoices.at(model.voiceNoteIndex()).toMap().value("midiNote").toInt(), targetNote);
        const std::string tomTuneKey { DrumSynthV2::voiceId(voiceIndex) + "_" + Constants::NahdXml::xmlKeyTune().toStdString() };
        const float tunedTomValue { device->parameter(tomTuneKey)->get().value() };
        QVERIFY(std::abs(TomEngine::settledHz(tunedTomValue, TomEngine::Voicing::Rd9) - NoteTuning::midiNoteToHz(targetNote)) < 0.01);

        const auto pitch = fundamentalOf(device->renderVoiceAlone(voiceIndex, sampleRate, 2.0), 0.02, 0.2);
        QVERIFY2(std::abs(pitch - NoteTuning::midiNoteToHz(targetNote)) < 6.0,
                 qPrintable(QString::number(pitch) + " vs " + QString::number(NoteTuning::midiNoteToHz(targetNote))));

        model.setVoiceTune(model.voiceTune() + 100);
        QCOMPARE(model.voiceNoteIndex(), -1);
        const float tomBeforeOob { device->parameter(tomTuneKey)->get().value() };
        model.setVoiceNote(27);
        model.setVoiceNote(56);
        QCOMPARE(device->parameter(tomTuneKey)->get().value(), tomBeforeOob);

        if (voice == DrumSynthV2::VoiceIndex::LowTom) {
            model.setVoiceNote(38);
        }
    }

    // Unsupported voices (Snare, Crash, Rim) have no note tuning
    for (const auto voice : { DrumSynthV2::VoiceIndex::Snare, DrumSynthV2::VoiceIndex::Crash, DrumSynthV2::VoiceIndex::Rim }) {
        const int voiceIndex = static_cast<int>(voice);
        model.setSelectedVoice(voiceIndex);
        QVERIFY(!model.hasNoteTuning());
        QVERIFY(model.voiceNoteChoices().isEmpty());
        QCOMPARE(model.voiceNoteIndex(), -1);
        const int tuneBefore { model.voiceTune() };
        model.setVoiceNote(36);
        QCOMPARE(model.voiceTune(), tuneBefore);
    }

    // XML backwards compatibility: no new XML parameters added, and round-trip preserves tuned notes
    const DrumSynthV2Device baseline { "Baseline" };
    QString baselineXml;
    {
        NahdXmlWriter writer { baselineXml };
        baseline.serializeToXml(writer);
    }
    QString tunedXml;
    {
        NahdXmlWriter writer { tunedXml };
        device->serializeToXml(writer);
    }
    const auto extractParamNames = [](const QString & xmlText) {
        std::set<QString> names;
        static const QRegularExpression re { R"re(<Parameter name="([^"]+)")re" };
        auto it = re.globalMatch(xmlText);
        while (it.hasNext()) {
            names.insert(it.next().captured(1));
        }
        return names;
    };
    QCOMPARE(extractParamNames(tunedXml), extractParamNames(baselineXml));

    const auto restored = std::make_shared<DrumSynthV2Device>("Restored");
    {
        NahdXmlReader reader { tunedXml };
        while (!reader.atEnd() && !reader.isStartElement()) {
            reader.readNext();
        }
        restored->deserializeFromXml(reader);
    }
    const auto restoredService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    restoredService->setDevice(0, restored);
    DrumSynthV2DialogModel restoredModel { restoredService };
    restoredModel.setDevice(QString::fromStdString(restored->name()));

    restoredModel.setSelectedVoice(kickVoice);
    QCOMPARE(restoredModel.voiceNoteChoices().at(restoredModel.voiceNoteIndex()).toMap().value("midiNote").toInt(), 36);
    restoredModel.setSelectedVoice(static_cast<int>(DrumSynthV2::VoiceIndex::LowTom));
    QCOMPARE(restoredModel.voiceNoteChoices().at(restoredModel.voiceNoteIndex()).toMap().value("midiNote").toInt(), 38);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(drum_synth_v2_test, noteahead::DrumSynthV2Test)
