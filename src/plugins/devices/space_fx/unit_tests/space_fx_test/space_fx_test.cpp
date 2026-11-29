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

#include "space_fx_test.hpp"

#include "../../../../../common/constants.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../space_fx_device.hpp"
#include "../../space_fx_presets.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>
#include <vector>

namespace noteahead {

namespace {

constexpr uint32_t SampleRate { 48000 };
constexpr uint32_t BlockSize { 512 };

std::vector<double> render(SpaceFxDevice & device, uint32_t frames, double bpm = 128.0)
{
    std::vector<double> buffer(frames * 2, 0.0);
    for (uint32_t offset = 0; offset < frames; offset += BlockSize) {
        const uint32_t count = std::min(BlockSize, frames - offset);
        AudioContext context {
            .buffer = std::span<double>(buffer).subspan(offset * 2, count * 2),
            .frameCount = count,
            .sampleRate = SampleRate,
            .bpm = bpm
        };
        device.processAudio(context);
    }
    return buffer;
}

double rmsLeft(const std::vector<double> & buffer, size_t firstFrame, size_t frameCount)
{
    double sum { 0.0 };
    for (size_t frame = firstFrame; frame < firstFrame + frameCount; frame++) {
        sum += buffer.at(frame * 2) * buffer.at(frame * 2);
    }
    return std::sqrt(sum / static_cast<double>(frameCount));
}

double peakAbs(const std::vector<double> & buffer)
{
    double peak { 0.0 };
    for (const double s : buffer) {
        peak = std::max(peak, std::abs(s));
    }
    return peak;
}

double spectralCentroidProxy(const std::vector<double> & buffer, size_t firstFrame, size_t frameCount)
{
    double num { 0.0 };
    double den { 0.0 };
    for (size_t frame = firstFrame + 1; frame < firstFrame + frameCount; frame++) {
        const double diff = buffer.at(frame * 2) - buffer.at((frame - 1) * 2);
        const double val = buffer.at(frame * 2);
        num += diff * diff;
        den += val * val;
    }
    return den > 1.0e-12 ? std::sqrt(num / den) : 0.0;
}

double zeroCrossingHz(const std::vector<double> & buffer, size_t firstFrame, size_t frameCount)
{
    int crossings { 0 };
    for (size_t frame = firstFrame + 1; frame < firstFrame + frameCount; frame++) {
        if (buffer.at((frame - 1) * 2) < 0.0 && buffer.at(frame * 2) >= 0.0) {
            crossings++;
        }
    }
    return static_cast<double>(crossings) * static_cast<double>(SampleRate) / static_cast<double>(frameCount);
}

void makeDry(SpaceFxDevice & device)
{
    device.setPlayToEnd(false);
    device.setSweepTarget(0, 0, SpaceFxDevice::Destination::None);
    device.setCutoff(1.0f);
    device.setResonance(0.0f);
    device.setModFxMode(SpaceModulator::Mode::Off);
    device.setDelayMix(0.0f);
    device.setReverbMix(0.0f);
    device.setAmpAttack(0.0f);
    device.setAmpRelease(0.0f);
    device.setVelocitySensitivity(0.0f);
}

} // namespace

void SpaceFxTest::test_spaceFx_noteOn_shouldProduceAudioAndReturnToSilence()
{
    SpaceFxDevice device { "Space FX" };
    QVERIFY(!device.hasActiveAudio());

    device.setPlayToEnd(false);
    device.setDelayMix(0.0f);
    device.setReverbMix(0.15f);
    device.setReverbDecay(0.2f);
    device.setReverbSize(0.25f);
    device.setAmpRelease(0.0f);

    device.processDeviceMidiNoteOn(60, 110);
    QVERIFY(device.hasActiveAudio());
    const auto activeBuf = render(device, SampleRate / 2);
    QVERIFY(rmsLeft(activeBuf, 0, SampleRate / 2) > 1.0e-3);

    device.processDeviceMidiNoteOff(60);
    bool settled = false;
    for (int i = 0; i < 400; i++) {
        render(device, BlockSize);
        if (!device.hasActiveAudio()) {
            settled = true;
            break;
        }
    }
    QVERIFY(settled);
}

void SpaceFxTest::test_spaceFx_untriggered_shouldBeSilent()
{
    SpaceFxDevice device { "Space FX" };
    const auto buffer = render(device, 4096);
    for (const double s : buffer) {
        QCOMPARE(s, 0.0);
    }
}

void SpaceFxTest::test_spaceFx_initPeak_shouldStayReasonable()
{
    SpaceFxDevice device { "Space FX" };
    device.processDeviceMidiNoteOn(60, 127);
    // Cover the full 4-bar Init Sweep A riser (7.5 s at 128 BPM)
    const auto buffer = render(device, SampleRate * 8, 128.0);
    const double peak = peakAbs(buffer);
    const double peakDb = 20.0 * std::log10(std::max(1.0e-9, peak));
    QVERIFY2(peakDb > -15.0 && peakDb < -0.5, qPrintable(QString { "Init peak %1 dBFS" }.arg(peakDb)));
}

void SpaceFxTest::test_spaceFx_allEngines_shouldProduceDistinctAudio()
{
    std::vector<double> signatures;
    for (int e = 0; e < SpaceFxDevice::EngineCount; e++) {
        SpaceFxDevice device { "Space FX" };
        makeDry(device);
        device.setEngine(static_cast<SpaceFxDevice::Engine>(e));
        device.setAirBlend(0.0f);
        device.processDeviceMidiNoteOn(60, 120);
        const auto buf = render(device, SampleRate / 2);
        const double level = rmsLeft(buf, 0, SampleRate / 2);
        QVERIFY2(level > 1.0e-3, qPrintable(QString { "Engine %1 silent: %2" }.arg(e).arg(level)));
        signatures.push_back(spectralCentroidProxy(buf, 2048, SampleRate / 2 - 2048));
    }
    for (size_t i = 0; i < signatures.size(); i++) {
        for (size_t j = i + 1; j < signatures.size(); j++) {
            QVERIFY2(std::abs(signatures[i] - signatures[j]) > 1.0e-3,
                     qPrintable(QString { "Engines %1 and %2 too similar: %3 vs %4" }.arg(i).arg(j).arg(signatures[i]).arg(signatures[j])));
        }
    }
}

void SpaceFxTest::test_spaceFx_formantFilter_shouldShiftVowelSpectrum()
{
    const auto centroidForVowel = [](float vowel) {
        SpaceFxDevice device { "Space FX" };
        makeDry(device);
        device.setEngine(SpaceFxDevice::Engine::Cluster);
        device.setWaveform(PolyBlepOscillator::Waveform::Saw);
        device.setAirBlend(0.0f);
        device.setFilterType(SpaceFxDevice::FilterType::Formant);
        device.setCutoff(vowel);
        device.setResonance(0.7f);
        device.processDeviceMidiNoteOn(48, 120);
        const auto buf = render(device, SampleRate / 2);
        return spectralCentroidProxy(buf, 4096, SampleRate / 2 - 4096);
    };

    const double uCentroid { centroidForVowel(0.0f) }; // /u/ low formants
    const double iCentroid { centroidForVowel(1.0f) }; // /i/ high F2/F3
    QVERIFY2(iCentroid > uCentroid * 1.4, qPrintable(QString { "/u/=%1 vs /i/=%2" }.arg(uCentroid).arg(iCentroid)));
}

void SpaceFxTest::test_spaceFx_playToEnd_reverseCrash_shouldBuildAndRelease()
{
    const auto & presets = SpaceFxPresets::presets();
    const auto it = std::ranges::find_if(presets, [](const auto & p) { return p.name == "Reverse Crash 8 Bars"; });
    QVERIFY(it != presets.end());

    SpaceFxDevice device { "Space FX" };
    device.loadPreset(static_cast<int>(std::distance(presets.begin(), it)));
    device.setDelayMix(0.0f);
    device.setReverbMix(0.0f);

    // At 240 BPM, 8 bars = 32 beats = 8.0 seconds
    device.processDeviceMidiNoteOn(60, 127);
    const auto early = render(device, SampleRate, 240.0); // t = 0..1s
    render(device, SampleRate * 6, 240.0); // t = 1..7s
    const auto climax = render(device, SampleRate, 240.0); // t = 7..8s
    const auto postDrop = render(device, SampleRate / 2, 240.0); // t = 8..8.5s

    const double earlyRms { rmsLeft(early, 0, SampleRate) };
    const double climaxRms { rmsLeft(climax, 0, SampleRate) };
    const double postRms { rmsLeft(postDrop, SampleRate / 4, SampleRate / 4) };

    QVERIFY2(climaxRms > earlyRms * 5.0, qPrintable(QString { "climax=%1 early=%2" }.arg(climaxRms).arg(earlyRms)));
    QVERIFY2(postRms < climaxRms * 0.05, qPrintable(QString { "post=%1 climax=%2" }.arg(postRms).arg(climaxRms)));
}

void SpaceFxTest::test_spaceFx_keyTrack_shouldScalePitch()
{
    const auto pitchFor = [](bool keyTrack, uint8_t note) {
        SpaceFxDevice device { "Space FX" };
        makeDry(device);
        device.setEngine(SpaceFxDevice::Engine::Cluster);
        device.setWaveform(PolyBlepOscillator::Waveform::Sine);
        device.setDetune(0.0f);
        device.setModDepth(0.0f);
        device.setAirBlend(0.0f);
        device.setKeyTrack(keyTrack);
        device.processDeviceMidiNoteOn(note, 120);
        const auto buf = render(device, SampleRate);
        return zeroCrossingHz(buf, 4096, SampleRate - 4096);
    };

    const double c4 { pitchFor(true, 60) };
    const double c5 { pitchFor(true, 72) };
    const double lockedC5 { pitchFor(false, 72) };
    QVERIFY2(std::abs(c5 / c4 - 2.0) < 0.05, qPrintable(QString { "c4=%1 c5=%2" }.arg(c4).arg(c5)));
    QVERIFY2(std::abs(lockedC5 - c4) < 5.0, qPrintable(QString { "locked=%1 c4=%2" }.arg(lockedC5).arg(c4)));
}

void SpaceFxTest::test_spaceFx_velocitySensitivity_shouldScaleLevel()
{
    const auto renderVel = [](uint8_t velocity) {
        SpaceFxDevice device { "Space FX" };
        makeDry(device);
        device.setVelocitySensitivity(1.0f);
        device.processDeviceMidiNoteOn(60, velocity);
        return rmsLeft(render(device, SampleRate / 4), 0, SampleRate / 4);
    };

    const double loud { renderVel(127) };
    const double soft { renderVel(32) };
    QVERIFY(loud > soft * 3.0);
}

void SpaceFxTest::test_spaceFx_shimmerAndDelay_shouldExtendStereoTail()
{
    SpaceFxDevice device { "Space FX" };
    makeDry(device);
    device.setDelayDivision(2); // 1/8 note
    device.setDelayFeedback(0.6f);
    device.setDelayMix(0.7f);
    device.setReverbSize(0.8f);
    device.setReverbDecay(0.85f);
    device.setReverbShimmer(0.75f);
    device.setReverbMix(0.65f);

    device.processDeviceMidiNoteOn(60, 127);
    render(device, SampleRate / 4, 120.0);
    device.processDeviceMidiNoteOff(60);

    const auto tail = render(device, SampleRate * 2, 120.0);
    QVERIFY(rmsLeft(tail, SampleRate, SampleRate / 2) > 1.0e-3);
    QVERIFY(device.hasActiveAudio());
}

void SpaceFxTest::test_spaceFx_presets_shouldAllLoadAndBeUniqueAndAudible()
{
    const auto & presets = SpaceFxPresets::presets();
    QVERIFY(presets.size() >= 21);
    QCOMPARE(presets.front().name, std::string { "Init" });

    std::set<std::string> names;
    for (int i = 0; i < static_cast<int>(presets.size()); i++) {
        const auto & preset = presets.at(static_cast<size_t>(i));
        QVERIFY2(names.insert(preset.name).second, preset.name.c_str());

        SpaceFxDevice device { "Space FX" };
        device.loadPreset(i);
        for (auto && [k, val] : preset.parameters) {
            const auto p = device.parameter(k);
            QVERIFY2(p.has_value(), (preset.name + ": " + k).c_str());
            QVERIFY2(std::abs(p->get().value() - val) < 1.0e-4f, (preset.name + ": " + k).c_str());
        }

        device.processDeviceMidiNoteOn(60, 110);
        double energy { 0.0 };
        for (int sec = 0; sec < 16; sec++) {
            const auto buf = render(device, SampleRate, 240.0);
            for (const double s : buf) {
                QVERIFY2(std::isfinite(s), preset.name.c_str());
                energy += s * s;
            }
            if (energy > 1.0e-2 || !device.hasActiveAudio()) {
                break;
            }
        }
        QVERIFY2(energy > 1.0e-4, preset.name.c_str());
    }
}

void SpaceFxTest::test_spaceFx_programChangeAndMidiCc_shouldUpdateDevice()
{
    using namespace MidiCcMapping;
    const auto & presets = SpaceFxPresets::presets();
    const auto sonar = std::ranges::find_if(presets, [](const auto & p) { return p.name == "Sonar Ping"; });
    QVERIFY(sonar != presets.end());
    const int sonarIndex = static_cast<int>(std::distance(presets.begin(), sonar));

    SpaceFxDevice device { "Space FX" };
    device.processMidiProgramChange(static_cast<uint8_t>(sonarIndex), 0);
    QCOMPARE(device.engine(), SpaceFxDevice::Engine::FmSpace);
    QVERIFY(!device.playToEnd());

    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::Effects1Depth), 127, 0);
    QVERIFY(device.reverbMix() > 0.99f);
    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::Effects2Depth), 0, 0);
    QVERIFY(device.reverbShimmer() < 0.01f);
    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::SoundController5), 64, 0);
    QVERIFY(std::abs(device.cutoff() - 64.0f / 127.0f) < 0.01f);

    // ResetAllControllers clears transient Program Change + CC automation back to authored state
    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::ResetAllControllers), 0, 0);
    QCOMPARE(device.engine(), SpaceFxDevice::Engine::Cluster);

    // When loaded as authored preset, ResetAllControllers restores Sonar Ping's authored reverb mix (0.48)
    device.loadPreset(sonarIndex);
    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::Effects1Depth), 127, 0);
    QVERIFY(device.reverbMix() > 0.99f);
    device.processDeviceMidiCc(static_cast<uint8_t>(Controller::ResetAllControllers), 0, 0);
    QVERIFY(device.reverbMix() > 0.4f && device.reverbMix() < 0.6f);
}

void SpaceFxTest::test_spaceFx_resetAudio_shouldBeDeterministic()
{
    SpaceFxDevice device { "Space FX" };
    const auto capture = [&device]() {
        device.processDeviceMidiNoteOn(60, 120);
        auto out = render(device, 4096, 138.0);
        device.processDeviceMidiNoteOff(60);
        return out;
    };

    render(device, 0);
    device.resetAudio();
    const auto first = capture();
    render(device, 2048, 138.0);
    device.resetAudio();
    const auto second = capture();
    QCOMPARE(second, first);
}

} // namespace noteahead

QTEST_GUILESS_MAIN(noteahead::SpaceFxTest)
