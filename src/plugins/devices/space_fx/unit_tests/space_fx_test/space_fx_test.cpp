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

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../space_fx_device.hpp"
#include "../../space_fx_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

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

void SpaceFxTest::test_spaceFx_lp24AndBp24_shouldProduceDistinctSteeperFiltering()
{
    const auto renderAirWithFilter = [](SpaceFxDevice::FilterType type, float cutoff, float resonance) {
        SpaceFxDevice device { "Space FX" };
        makeDry(device);
        device.setAirBlend(1.0f);
        device.setAirColour(1.0f);
        device.setFilterType(type);
        device.setCutoff(cutoff);
        device.setResonance(resonance);
        device.processDeviceMidiNoteOn(60, 127);
        return render(device, SampleRate / 2);
    };

    const auto lp12Buf = renderAirWithFilter(SpaceFxDevice::FilterType::LowPass, 0.48f, 0.0f);
    const auto lp24Buf = renderAirWithFilter(SpaceFxDevice::FilterType::LowPass24, 0.48f, 0.0f);
    const double lp12Centroid { spectralCentroidProxy(lp12Buf, 4096, SampleRate / 2 - 4096) };
    const double lp24Centroid { spectralCentroidProxy(lp24Buf, 4096, SampleRate / 2 - 4096) };
    QVERIFY2(lp24Centroid < lp12Centroid * 0.85, qPrintable(QString { "lp24=%1 lp12=%2" }.arg(lp24Centroid).arg(lp12Centroid)));

    const auto lp24ResBuf = renderAirWithFilter(SpaceFxDevice::FilterType::LowPass24, 0.50f, 0.90f);
    for (const double s : lp24ResBuf) {
        QVERIFY(std::isfinite(s));
    }
    QVERIFY(rmsLeft(lp24ResBuf, 4096, SampleRate / 2 - 4096) > 1.0e-3);

    const auto bp12Buf = renderAirWithFilter(SpaceFxDevice::FilterType::BandPass, 0.45f, 0.65f);
    const auto bp24Buf = renderAirWithFilter(SpaceFxDevice::FilterType::BandPass24, 0.45f, 0.65f);
    const double bp12Centroid { spectralCentroidProxy(bp12Buf, 4096, SampleRate / 2 - 4096) };
    const double bp24Centroid { spectralCentroidProxy(bp24Buf, 4096, SampleRate / 2 - 4096) };
    QVERIFY2(bp24Centroid < bp12Centroid, qPrintable(QString { "bp24=%1 bp12=%2" }.arg(bp24Centroid).arg(bp12Centroid)));
    QVERIFY(rmsLeft(bp24Buf, 4096, SampleRate / 2 - 4096) > 1.0e-3);

    const auto bp24ResBuf = renderAirWithFilter(SpaceFxDevice::FilterType::BandPass24, 0.50f, 0.95f);
    for (const double s : bp24ResBuf) {
        QVERIFY(std::isfinite(s));
    }
    QVERIFY(rmsLeft(bp24ResBuf, 4096, SampleRate / 2 - 4096) > 1.0e-3);
}

void SpaceFxTest::test_spaceFx_sawLfoLevelModulation_shouldPumpWithoutClicks()
{
    SpaceFxDevice device { "Space FX" };
    makeDry(device);
    device.setEngine(SpaceFxDevice::Engine::Cluster);
    device.setWaveform(PolyBlepOscillator::Waveform::Sine);
    device.setDetune(0.0f);
    device.setModDepth(0.0f);
    device.setAirBlend(0.0f);

    const auto & lfoBars = SpaceFxDevice::lfoSyncBars();
    const auto quarterIt = std::ranges::find(lfoBars, 0.25);
    QVERIFY(quarterIt != lfoBars.end());
    const float quarterRate = static_cast<float>(std::distance(lfoBars.begin(), quarterIt)) / static_cast<float>(lfoBars.size() - 1);

    device.setLfoParameterValue(Constants::NahdXml::xmlKeyWaveform(), static_cast<float>(Lfo::Waveform::Saw));
    device.setLfoParameterValue(Constants::NahdXml::xmlKeySync(), 1.0f);
    device.setLfoParameterValue(Constants::NahdXml::xmlKeyRate(), quarterRate);
    device.setLfoTarget(0, SpaceFxDevice::Destination::Level);
    device.setLfoDepth(0, 0.90f); // +0.80 depth -> duck on beat start, swell toward offbeat

    device.processDeviceMidiNoteOn(60, 127);
    // At 120 BPM, 1/4 beat = 0.5 s = 24000 frames; render 2 full beats
    const auto buf = render(device, SampleRate, 120.0);

    // Beat 2 starts at frame 24000 (LFO saw wraps +1 -> -1)
    const double earlyBeat2Rms { rmsLeft(buf, 24150, 3000) };
    const double lateBeat2Rms { rmsLeft(buf, 42000, 5000) };
    QVERIFY2(lateBeat2Rms > earlyBeat2Rms * 2.5, qPrintable(QString { "late=%1 early=%2" }.arg(lateBeat2Rms).arg(earlyBeat2Rms)));

    // Verify the 3 ms smoother prevents a step click across the beat-2 wrap
    double maxStepNearWrap { 0.0 };
    for (size_t frame = 23950; frame < 24150; frame++) {
        maxStepNearWrap = std::max(maxStepNearWrap, std::abs(buf.at(frame * 2) - buf.at((frame - 1) * 2)));
    }
    QVERIFY2(maxStepNearWrap < 0.04, qPrintable(QString { "maxStep=%1" }.arg(maxStepNearWrap)));
}

void SpaceFxTest::test_spaceFx_resonantTranceSweeps_shouldStayWithinHeadroomAndBreathe()
{
    const std::vector<std::string> trancePresets {
        "Trance Chorus Sweep 4B",
        "Chorus Resonance Breath",
        "Pumping Reso Wash",
        "Liquid Chorus Whistle",
        "Classic White Reso Up 4B",
        "Classic White Reso Up 8B",
        "Classic Reso Down 4B"
    };

    const auto & presets = SpaceFxPresets::presets();
    for (const auto & presetName : trancePresets) {
        const auto it = std::ranges::find_if(presets, [&presetName](const auto & p) { return p.name == presetName; });
        QVERIFY2(it != presets.end(), presetName.c_str());

        SpaceFxDevice device { "Space FX" };
        device.loadPreset(static_cast<int>(std::distance(presets.begin(), it)));
        device.processDeviceMidiNoteOn(60, 110);

        // At 138 BPM, 8 bars = 13.91 s; render 15 s so even 8-bar Hold sweeps complete their swell
        const auto buf = render(device, SampleRate * 15, 138.0);
        for (const double s : buf) {
            QVERIFY2(std::isfinite(s), presetName.c_str());
        }
        const double peakDb { 20.0 * std::log10(std::max(1.0e-9, peakAbs(buf))) };
        QVERIFY2(peakDb > -24.0 && peakDb < -0.5, qPrintable(QString { "%1 peak %2 dBFS" }.arg(QString::fromStdString(presetName)).arg(peakDb)));
    }

    // Verify Trance Chorus Sweep 4B breathes up to its 4-bar apex and falls back while held
    const auto chorusIt = std::ranges::find_if(presets, [](const auto & p) { return p.name == "Trance Chorus Sweep 4B"; });
    QVERIFY(chorusIt != presets.end());
    SpaceFxDevice chorusDevice { "Space FX" };
    chorusDevice.loadPreset(static_cast<int>(std::distance(presets.begin(), chorusIt)));
    chorusDevice.processDeviceMidiNoteOn(60, 110);

    // At 240 BPM, 1 bar = 1.0 s, 4 bars = 4.0 s apex, 8 bars = 8.0 s return
    const auto fullBuf = render(chorusDevice, SampleRate * 8, 240.0);
    QVERIFY(chorusDevice.hasActiveAudio());

    const double earlyCentroid { spectralCentroidProxy(fullBuf, SampleRate / 2, SampleRate / 2) };
    const double apexCentroid { spectralCentroidProxy(fullBuf, SampleRate * 3 + SampleRate / 2, SampleRate / 2) };
    const double returnCentroid { spectralCentroidProxy(fullBuf, SampleRate * 7 + SampleRate / 4, SampleRate / 2) };
    QVERIFY2(apexCentroid > earlyCentroid * 1.4, qPrintable(QString { "early=%1 apex=%2" }.arg(earlyCentroid).arg(apexCentroid)));
    QVERIFY2(returnCentroid < apexCentroid * 0.75, qPrintable(QString { "apex=%1 return=%2" }.arg(apexCentroid).arg(returnCentroid)));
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

NOTEAHEAD_GUILESS_TEST_MAIN(space_fx_test, noteahead::SpaceFxTest)
