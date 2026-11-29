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

#include "kick_synth_edm_test.hpp"

#include "../../../../../common/constants.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/cascaded_svf.hpp"
#include "../../../../../domain/utility/spectrum_taps.hpp"
#include "../../../../../view/controllers/drum_hit_waveform_model.hpp"
#include "../../kick_edm_layer.hpp"
#include "../../kick_synth_edm_device.hpp"
#include "../../kick_synth_edm_dialog_model.hpp"
#include "../../kick_synth_edm_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

constexpr double SampleRate = 44100.0;

std::vector<double> render(KickEdmLayer & layer, double seconds, double velocity = 1.0, double transpose = 0.0, double sampleRate = SampleRate)
{
    layer.setSampleRate(sampleRate);
    layer.trigger(velocity, transpose);
    std::vector<double> out {};
    for (size_t i = 0; i < static_cast<size_t>(seconds * sampleRate); i++) {
        out.push_back(layer.nextSample());
    }
    return out;
}

//! A layer with only its body sounding, and the body a plain sine
KickEdmLayer::Settings bodyOnly()
{
    KickEdmLayer::Settings settings;
    settings.beaterLevel = 0.0;
    settings.clickLevel = 0.0;
    return settings;
}

double peak(const std::vector<double> & signal, size_t from = 0, size_t to = SIZE_MAX)
{
    double result = 0.0;
    for (size_t i = from; i < std::min(to, signal.size()); i++) {
        result = std::max(result, std::abs(signal.at(i)));
    }
    return result;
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
    if (crossings.size() < 2) {
        return 0.0;
    }
    return SampleRate * static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
}

double bandEnergyDb(const std::vector<double> & signal, double lowHz, double highHz, double fromSeconds, double toSeconds, double sampleRate = SampleRate)
{
    CascadedSvf highPass {};
    highPass.setMode(CascadedSvf::Mode::HighPass);
    CascadedSvf lowPass {};
    lowPass.setMode(CascadedSvf::Mode::LowPass);
    const auto cutoff = [](double hz) {
        return std::clamp(std::log2(hz / 20.0) / std::log2(1000.0), 0.0, 1.0);
    };
    for (auto * filter : { &highPass, &lowPass }) {
        filter->setSampleRate(sampleRate);
        filter->setOrder(4);
        filter->setResonance(0.29);
    }
    highPass.setCutoff(cutoff(lowHz));
    lowPass.setCutoff(cutoff(highHz));
    double energy { 1.0e-20 };
    const auto from { static_cast<size_t>(fromSeconds * sampleRate) };
    const auto to { std::min(signal.size(), static_cast<size_t>(toSeconds * sampleRate)) };
    for (size_t i = 0; i < signal.size(); i++) {
        const double filtered { lowPass.process(highPass.process(signal.at(i))) };
        if (i >= from && i < to) {
            energy += filtered * filtered;
        }
    }
    return 10.0 * std::log10(energy / sampleRate);
}

std::vector<double> renderDevice(KickSynthEdmDevice & device, double seconds, uint8_t note = 36, uint8_t velocity = 127, uint8_t oversampleFactor = 2, double bpm = 120.0)
{
    device.processDeviceMidiNoteOn(note, velocity);
    const auto frames { static_cast<uint32_t>(seconds * SampleRate) };
    std::vector<double> left {};
    std::vector<double> block(512 * 2);
    for (uint32_t done = 0; done < frames; done += 512) {
        std::ranges::fill(block, 0.0);
        AudioContext context { .buffer = block, .frameCount = 512, .sampleRate = static_cast<uint32_t>(SampleRate), .bpm = bpm, .oversampleFactor = oversampleFactor };
        device.processAudio(context);
        for (size_t i = 0; i < 512; i++) {
            left.push_back(block.at(i * 2));
        }
    }
    return left;
}

void setLayerKnob(KickSynthEdmDevice & device, size_t layer, const QString & key, double units)
{
    const auto & parameters = KickSynthEdmDevice::layerParameters();
    const auto it = std::ranges::find(parameters, key, &KickSynthEdmDevice::LayerParameter::key);
    QVERIFY(it != parameters.end());
    device.setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(layer, key)), static_cast<float>(it->display.toPosition(units)));
}

} // namespace

void KickSynthEdmTest::test_layer_trigger_shouldSoundAndFallSilent()
{
    KickEdmLayer layer;
    layer.setSettings(bodyOnly());
    const auto out = render(layer, 1.0);
    QVERIFY(peak(out, 0, 4410) > 0.5);
    QVERIFY(!layer.isActive());
    QVERIFY(peak(out, static_cast<size_t>(0.6 * SampleRate)) < 1.0e-6);
}

void KickSynthEdmTest::test_layer_pitchSweep_shouldSettleOnTune()
{
    KickEdmLayer layer;
    auto settings = bodyOnly();
    settings.tuneHz = 50.0;
    settings.pitchDepthSemitones = 24.0;
    settings.pitchTimeSeconds = 0.08;
    settings.decaySeconds = 1.0;
    layer.setSettings(settings);
    const auto out = render(layer, 0.6);
    // Well above Tune while it sweeps, and on Tune once the sweep is over
    QVERIFY2(pitchHz(out, 0.0, 0.03) > 75.0, qPrintable(QString::number(pitchHz(out, 0.0, 0.03))));
    QVERIFY2(std::abs(pitchHz(out, 0.15, 0.45) - 50.0) < 0.5, qPrintable(QString::number(pitchHz(out, 0.15, 0.45))));
}

void KickSynthEdmTest::test_layer_beater_shouldAddLowMidKnock()
{
    // A body that does not sweep, so that none of it passes through the knock's band
    auto settings = bodyOnly();
    settings.pitchDepthSemitones = 0.0;
    KickEdmLayer plain;
    plain.setSettings(settings);
    KickEdmLayer knocking;
    settings.beaterLevel = 0.7;
    settings.beaterTuneHz = 250.0;
    settings.beaterDecaySeconds = 0.06;
    knocking.setSettings(settings);
    const auto without = render(plain, 0.5);
    const auto with = render(knocking, 0.5);
    // The knock is in the low mids, early, and gone before the body is
    QVERIFY(bandEnergyDb(with, 180.0, 350.0, 0.005, 0.05) > bandEnergyDb(without, 180.0, 350.0, 0.005, 0.05) + 10.0);
    QVERIFY(std::abs(bandEnergyDb(with, 30.0, 80.0, 0.2, 0.4) - bandEnergyDb(without, 30.0, 80.0, 0.2, 0.4)) < 0.5);
}

void KickSynthEdmTest::test_layer_click_shouldAddHighs()
{
    KickEdmLayer plain;
    plain.setSettings(bodyOnly());
    KickEdmLayer clicking;
    auto settings = bodyOnly();
    settings.clickLevel = 0.5;
    settings.clickToneHz = 4000.0;
    clicking.setSettings(settings);
    QVERIFY(bandEnergyDb(render(clicking, 0.1), 2000.0, 10000.0, 0.0, 0.01) > bandEnergyDb(render(plain, 0.1), 2000.0, 10000.0, 0.0, 0.01) + 20.0);
}

void KickSynthEdmTest::test_layer_clickNoise_shouldBeSampleRateInvariant()
{
    auto settings { bodyOnly() };
    settings.bodyLevel = 0.0;
    settings.clickLevel = 1.0;
    settings.clickNoise = 1.0;
    settings.clickToneHz = 4000.0;
    settings.clickLengthSeconds = 0.04;

    KickEdmLayer lowRate {};
    lowRate.setSettings(settings);
    const auto at44k { render(lowRate, 0.1, 1.0, 0.0, 44100.0) };

    KickEdmLayer highRate {};
    highRate.setSettings(settings);
    const auto at96k { render(highRate, 0.1, 1.0, 0.0, 96000.0) };

    const double e44 { bandEnergyDb(at44k, 1000.0, 12000.0, 0.0, 0.06, 44100.0) };
    const double e96 { bandEnergyDb(at96k, 1000.0, 12000.0, 0.0, 0.06, 96000.0) };
    QVERIFY2(std::abs(e44 - e96) < 1.5, qPrintable(QString { "44k=%1 96k=%2" }.arg(e44).arg(e96)));
}

void KickSynthEdmTest::test_layer_zeroBodyLevel_shouldDeactivateAfterTransient()
{
    auto settings { bodyOnly() };
    settings.bodyLevel = 0.0;
    settings.decaySeconds = 2.0;
    settings.clickLevel = 0.8;
    settings.clickLengthSeconds = 0.01;

    KickEdmLayer layer {};
    layer.setSettings(settings);
    render(layer, 0.2);
    QVERIFY(!layer.isActive());
}

void KickSynthEdmTest::test_layer_retrigger_shouldNotJump()
{
    KickEdmLayer layer;
    auto settings = bodyOnly();
    settings.decaySeconds = 1.0;
    layer.setSettings(settings);
    layer.setSampleRate(SampleRate);
    layer.trigger(1.0, 0.0);
    double previous = 0.0;
    double largestStep = 0.0;
    for (size_t i = 0; i < static_cast<size_t>(0.3 * SampleRate); i++) {
        // Struck again mid-tail, where the old hit is near its peak
        if (i == static_cast<size_t>(0.1 * SampleRate)) {
            layer.trigger(1.0, 0.0);
        }
        const double sample = layer.nextSample();
        if (i > 0) {
            largestStep = std::max(largestStep, std::abs(sample - previous));
        }
        previous = sample;
    }
    // The steepest the sweep's own start moves a 0 dB sine at 200 Hz, with room to spare
    QVERIFY2(largestStep < 0.1, qPrintable(QString::number(largestStep)));
}

void KickSynthEdmTest::test_layer_offset_shouldDelayTheLayer()
{
    KickEdmLayer layer;
    auto settings = bodyOnly();
    settings.offsetSeconds = 0.01;
    layer.setSettings(settings);
    const auto out = render(layer, 0.05);
    QCOMPARE(peak(out, 0, static_cast<size_t>(0.0099 * SampleRate)), 0.0);
    QVERIFY(peak(out, static_cast<size_t>(0.01 * SampleRate)) > 0.3);
}

void KickSynthEdmTest::test_layer_polarity_inverted_shouldNegate()
{
    KickEdmLayer upright;
    upright.setSettings(bodyOnly());
    KickEdmLayer inverted;
    auto settings = bodyOnly();
    settings.polarityInverted = true;
    inverted.setSettings(settings);
    const auto a = render(upright, 0.1);
    const auto b = render(inverted, 0.1);
    for (size_t i = 0; i < a.size(); i++) {
        QCOMPARE(b.at(i), -a.at(i));
    }
}

void KickSynthEdmTest::test_layer_disabled_shouldStaySilent()
{
    KickEdmLayer layer;
    auto settings = bodyOnly();
    settings.enabled = false;
    layer.setSettings(settings);
    QCOMPARE(peak(render(layer, 0.1)), 0.0);
    QVERIFY(!layer.isActive());
}

void KickSynthEdmTest::test_device_init_shouldPlayLayerAOnly()
{
    KickSynthEdmDevice device { "Kick" };
    QCOMPARE(device.knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyEnabled()))), 1.0f);
    QCOMPARE(device.knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyEnabled()))), 0.0f);

    KickSynthEdmDevice both { "Kick" };
    both.setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyEnabled())), 1.0f);
    // Two layers alike in phase: twice the level
    const double single = peak(renderDevice(device, 0.2));
    const double doubled = peak(renderDevice(both, 0.2));
    QVERIFY2(std::abs(doubled / single - 2.0) < 0.05, qPrintable(QString::number(doubled / single)));
}

void KickSynthEdmTest::test_device_chromatic_shouldTransposeTheBody()
{
    KickSynthEdmDevice device { "Kick" };
    device.setKnob(Xml::xmlKeyChromaticMode(), 1.0f);
    setLayerKnob(device, 0, Xml::xmlKeyDecay(), 1000.0);
    const auto root = renderDevice(device, 0.5, 36);
    const auto octave = renderDevice(device, 0.5, 48);
    QVERIFY(std::abs(pitchHz(octave, 0.2, 0.45) / pitchHz(root, 0.2, 0.45) - 2.0) < 0.02);

    // Off, every note plays the kick as it is set
    device.setKnob(Xml::xmlKeyChromaticMode(), 0.0f);
    QVERIFY(std::abs(pitchHz(renderDevice(device, 0.5, 48), 0.2, 0.45) - pitchHz(root, 0.2, 0.45)) < 0.2);
}

void KickSynthEdmTest::test_device_driveModes_every_shouldStayBounded()
{
    for (int mode = 0; mode < static_cast<int>(KickSynthEdmDevice::DriveMode::Count); mode++) {
        KickSynthEdmDevice clean { "Kick" };
        KickSynthEdmDevice driven { "Kick" };
        driven.setKnob(Xml::xmlKeyDrive(), 1.0f);
        driven.setDiscrete(Xml::xmlKeyDriveMode(), mode);
        const auto cleanHit = renderDevice(clean, 0.3);
        const auto drivenHit = renderDevice(driven, 0.3);
        // Denser, never louder than the clean hit's peak by more than the filters' overshoot
        QVERIFY2(peak(drivenHit) < peak(cleanHit) * 1.3, qPrintable(QString::number(mode)));
        QVERIFY2(bandEnergyDb(drivenHit, 200.0, 2000.0, 0.05, 0.25) > bandEnergyDb(cleanHit, 200.0, 2000.0, 0.05, 0.25) + 6.0, qPrintable(QString::number(mode)));
    }
}

void KickSynthEdmTest::test_device_tubeDrive_shouldBeSmoothThroughZero()
{
    KickSynthEdmDevice device { "Kick" };
    device.setDiscrete(Xml::xmlKeyDriveMode(), static_cast<int>(KickSynthEdmDevice::DriveMode::Tube));
    device.setKnob(Xml::xmlKeyDrive(), 0.7f);
    setLayerKnob(device, 0, Xml::xmlKeyPitchDepth(), 0.0);
    setLayerKnob(device, 0, Xml::xmlKeyDecay(), 3000.0);
    setLayerKnob(device, 0, Xml::xmlKeyBodyLevel(), 4.0);
    const auto out { renderDevice(device, 0.6) };

    const size_t from { static_cast<size_t>(0.2 * SampleRate) };
    const size_t to { static_cast<size_t>(0.5 * SampleRate) };
    double maxPos { 0.0 };
    double maxNeg { 0.0 };
    for (size_t i = from; i < to && i < out.size(); i++) {
        maxPos = std::max(maxPos, out.at(i));
        maxNeg = std::max(maxNeg, -out.at(i));
    }
    QVERIFY(maxPos > 1.0e-3 && maxNeg > 1.0e-3);
    const double ratio { std::max(maxPos, maxNeg) / std::min(maxPos, maxNeg) };
    QVERIFY2(ratio < 1.1, qPrintable(QString::number(ratio)));
}

void KickSynthEdmTest::test_device_oversampling_shouldPreserveOffsetAndStayClean()
{
    for (const uint8_t factor : { uint8_t { 1 }, uint8_t { 2 }, uint8_t { 4 } }) {
        KickSynthEdmDevice device { "Kick" };
        device.setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyEnabled())), 0.0f);
        device.setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyEnabled())), 1.0f);
        setLayerKnob(device, 1, Xml::xmlKeyOffset(), 10.0);
        device.setDiscrete(Xml::xmlKeyDriveMode(), static_cast<int>(KickSynthEdmDevice::DriveMode::Fold));
        device.setKnob(Xml::xmlKeyDrive(), 0.8f);

        const auto out { renderDevice(device, 0.25, 36, 127, factor) };
        QVERIFY2(peak(out, 0, static_cast<size_t>(0.008 * SampleRate)) < 1.0e-4, qPrintable(QString::number(factor)));
        QVERIFY2(peak(out, static_cast<size_t>(0.012 * SampleRate), static_cast<size_t>(0.06 * SampleRate)) > 0.2, qPrintable(QString::number(factor)));
        QVERIFY2(peak(out) <= 1.2, qPrintable(QString::number(factor)));
    }
}

void KickSynthEdmTest::test_device_raveKnock_randomLfo_shouldVaryAcrossHits()
{
    const auto & presets { KickSynthEdmPresets::presets() };
    const auto it { std::ranges::find(presets, std::string { "Rave Knock" }, &SynthPreset::name) };
    QVERIFY(it != presets.end());

    KickSynthEdmDevice device { "Kick" };
    device.loadPreset(static_cast<int>(std::distance(presets.begin(), it)));

    std::vector<double> energies {};
    const size_t hitFrames { static_cast<size_t>((60.0 / 128.0) * SampleRate) };
    for (int hit = 0; hit < 4; hit++) {
        device.processDeviceMidiNoteOn(36, 127);
        double energy { 0.0 };
        size_t done { 0 };
        std::vector<double> block(512 * 2);
        while (done < hitFrames) {
            const uint32_t chunk { static_cast<uint32_t>(std::min<size_t>(512, hitFrames - done)) };
            std::ranges::fill(block, 0.0);
            AudioContext context { .buffer = block, .frameCount = chunk, .sampleRate = static_cast<uint32_t>(SampleRate), .bpm = 128.0 };
            device.processAudio(context);
            for (size_t i = 0; i < chunk; i++) {
                energy += block.at(i * 2) * block.at(i * 2);
            }
            done += chunk;
        }
        energies.push_back(energy);
    }

    const auto [minIt, maxIt] { std::ranges::minmax_element(energies) };
    QVERIFY2(*maxIt > *minIt * 1.01, qPrintable(QString { "min=%1 max=%2" }.arg(*minIt).arg(*maxIt)));
}

void KickSynthEdmTest::test_device_trap808_chromatic_shouldPlayConcertCAtRootNote()
{
    const auto & presets { KickSynthEdmPresets::presets() };
    const auto it { std::ranges::find(presets, std::string { "Trap 808" }, &SynthPreset::name) };
    QVERIFY(it != presets.end());

    KickSynthEdmDevice device { "Kick" };
    device.loadPreset(static_cast<int>(std::distance(presets.begin(), it)));
    const auto c2 { renderDevice(device, 0.8, KickSynthEdmDevice::RootNote) };
    device.resetDeviceAudio();
    const auto c3 { renderDevice(device, 0.8, KickSynthEdmDevice::RootNote + 12) };

    const double fRoot { pitchHz(c2, 0.35, 0.75) };
    const double fOct { pitchHz(c3, 0.35, 0.75) };
    QVERIFY2(std::abs(fRoot - 65.41) < 1.0, qPrintable(QString::number(fRoot)));
    QVERIFY2(std::abs(fOct - 130.81) < 1.5, qPrintable(QString::number(fOct)));
}

void KickSynthEdmTest::test_device_bpmLfo_preset_shouldFollowTempo()
{
    const auto & presets { KickSynthEdmPresets::presets() };
    const auto it { std::ranges::find(presets, std::string { "Warehouse Rumble" }, &SynthPreset::name) };
    QVERIFY(it != presets.end());
    const int presetIndex { static_cast<int>(std::distance(presets.begin(), it)) };

    KickSynthEdmDevice slow { "Kick" };
    slow.loadPreset(presetIndex);
    const auto outSlow { renderDevice(slow, 0.6, 36, 127, 2, 80.0) };

    KickSynthEdmDevice fast { "Kick" };
    fast.loadPreset(presetIndex);
    const auto outFast { renderDevice(fast, 0.6, 36, 127, 2, 160.0) };

    double maxDiff { 0.0 };
    for (size_t i = static_cast<size_t>(0.15 * SampleRate); i < outSlow.size(); i++) {
        maxDiff = std::max(maxDiff, std::abs(outSlow.at(i) - outFast.at(i)));
    }
    QVERIFY2(maxDiff > 0.05, qPrintable(QString::number(maxDiff)));
}

void KickSynthEdmTest::test_device_midiCcControllers_shouldExposeVolumeAndPan()
{
    const KickSynthEdmDevice device { "Kick" };
    const auto controllers { device.deviceMidiCcControllers() };
    QVERIFY(std::ranges::any_of(controllers, [](const auto & c) { return c.name == "Pan"; }));
    QVERIFY(std::ranges::any_of(controllers, [](const auto & c) { return c.number == 7; }));
}

void KickSynthEdmTest::test_device_lfo_tune_shouldMoveThePitch()
{
    KickSynthEdmDevice still { "Kick" };
    KickSynthEdmDevice wobbling { "Kick" };
    for (auto * device : { &still, &wobbling }) {
        setLayerKnob(*device, 0, Xml::xmlKeyDecay(), 2000.0);
    }
    wobbling.setDiscrete(Xml::xmlKeyLfoTarget(), static_cast<int>(KickSynthEdmDevice::LfoTarget::Tune));
    wobbling.setDiscrete(Xml::xmlKeyLfoWaveform(), static_cast<int>(Lfo::Waveform::Square));
    wobbling.setKnob(Xml::xmlKeyLfoIntensity(), 0.75f);
    const auto steady = renderDevice(still, 1.0);
    const auto moving = renderDevice(wobbling, 1.0);
    // The pitch is not where it is with the LFO at rest for the whole tail
    bool moved = false;
    for (double from = 0.2; from < 0.9; from += 0.1) {
        moved |= std::abs(pitchHz(moving, from, from + 0.1) - pitchHz(steady, from, from + 0.1)) > 2.0;
    }
    QVERIFY(moved);
}

void KickSynthEdmTest::test_device_automatableParameters_shouldGroupTheLayers()
{
    const KickSynthEdmDevice device { "Kick" };
    const auto list = device.automatableParameters();
    const auto groupOf = [&list](const std::string & key) -> std::string {
        const auto it = std::ranges::find(list, key, &AutomatableParameter::key);
        return it != list.end() ? it->groupName : std::string { "missing" };
    };
    QCOMPARE(groupOf(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyTune())), std::string { "Layer A" });
    QCOMPARE(groupOf(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyTune())), std::string { "Layer B" });
    QCOMPARE(groupOf(Xml::xmlKeyDrive().toStdString()), std::string {});
    // The device's own first, then layer A's, then layer B's
    QVERIFY(list.front().groupName.empty());
    QCOMPARE(list.back().groupName, std::string { "Layer B" });
}

void KickSynthEdmTest::test_presets_count_shouldBeThirtyAndInit()
{
    const auto & presets = KickSynthEdmPresets::presets();
    QCOMPARE(presets.size(), size_t { 31 });
    QCOMPARE(presets.front().name, std::string { "Init" });
}

void KickSynthEdmTest::test_presets_909ClickLength_shouldNotClampAt50Ms()
{
    const auto & presets { KickSynthEdmPresets::presets() };
    const auto it { std::ranges::find(presets, std::string { "909 Short" }, &SynthPreset::name) };
    QVERIFY(it != presets.end());

    KickSynthEdmDevice device { "Kick" };
    device.loadPreset(static_cast<int>(std::distance(presets.begin(), it)));
    const auto pos { device.knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyClickLength()))) };
    const auto & params { KickSynthEdmDevice::layerParameters() };
    const auto paramIt { std::ranges::find(params, Xml::xmlKeyClickLength(), &KickSynthEdmDevice::LayerParameter::key) };
    QVERIFY(paramIt != params.end());
    const double ms { paramIt->display.toUnits(pos) };
    QVERIFY2(std::abs(ms - 69.0) < 0.5, qPrintable(QString::number(ms)));
}

void KickSynthEdmTest::test_presets_every_shouldPeakNearInit()
{
    double initPeak { 0.0 };
    QStringList allPeaks {};
    QStringList outliers {};
    for (size_t i = 0; i < KickSynthEdmPresets::presets().size(); i++) {
        KickSynthEdmDevice device { "Kick" };
        device.loadPreset(static_cast<int>(i));
        const double level { 20.0 * std::log10(peak(renderDevice(device, 1.0))) };
        if (i == 0) {
            initPeak = level;
            // Where the other kicks put their own
            QVERIFY2(std::abs(level + 5.0) < 1.0, qPrintable(QString::number(level)));
        }
        const double diff { level - initPeak };
        allPeaks << QString { "%1:%2" }.arg(QString::fromStdString(KickSynthEdmPresets::presets().at(i).name)).arg(diff, 0, 'f', 2);
        if (std::abs(diff) >= 0.8) {
            outliers << allPeaks.back();
        }
    }
    QVERIFY2(outliers.isEmpty(), qPrintable(outliers.join("; ") + " | ALL: " + allPeaks.join("; ")));
}

void KickSynthEdmTest::test_presets_every_shouldFallSilent()
{
    for (size_t i = 0; i < KickSynthEdmPresets::presets().size(); i++) {
        KickSynthEdmDevice device { "Kick" };
        device.loadPreset(static_cast<int>(i));
        renderDevice(device, 5.0);
        QVERIFY2(!device.hasActiveAudio(), KickSynthEdmPresets::presets().at(i).name.c_str());
    }
}

void KickSynthEdmTest::test_preview_render_shouldDrawTheHit()
{
    const auto device = std::make_shared<KickSynthEdmDevice>("Kick");
    KickSynthEdmDialogModel model { device };
    const auto waveform = qobject_cast<DrumHitWaveformModel *>(model.waveform());
    QVERIFY(waveform);
    QSignalSpy spy { waveform, &DrumHitWaveformModel::waveformChanged };
    waveform->setRequest(200, true);
    QVERIFY(spy.wait(2000));
    QCOMPARE(waveform->waveformData().size(), 200);
    QVERIFY(waveform->waveformDuration() > 0.2);
    // Drawn on a copy: the device in the rack was never struck
    QVERIFY(!device->hasActiveAudio());
}

void KickSynthEdmTest::test_preview_envelope_shouldFollowTheSelectedLayer()
{
    const auto device = std::make_shared<KickSynthEdmDevice>("Kick");
    setLayerKnob(*device, 1, Xml::xmlKeyDecay(), 1500.0);
    KickSynthEdmDialogModel model { device };
    const auto waveform = qobject_cast<DrumHitWaveformModel *>(model.waveform());
    QSignalSpy spy { waveform, &DrumHitWaveformModel::waveformChanged };
    waveform->setRequest(200, true);
    QVERIFY(spy.wait(2000));
    QVERIFY(std::abs(waveform->envelopeDecay() - 0.45) < 0.01);

    model.setSelectedLayer(1);
    QVERIFY(spy.wait(2000));
    QVERIFY(std::abs(waveform->envelopeDecay() - 1.5) < 0.01);
}

void KickSynthEdmTest::test_preview_spectrum_mode_shouldStopTheWaveform()
{
    const auto device = std::make_shared<KickSynthEdmDevice>("Kick");
    KickSynthEdmDialogModel model { device };
    const auto waveform = qobject_cast<DrumHitWaveformModel *>(model.waveform());
    QVERIFY(waveform->hasSpectrum());
    waveform->setMode(static_cast<int>(DrumHitWaveformModel::Mode::Spectrum));
    QSignalSpy waveformSpy { waveform, &DrumHitWaveformModel::waveformChanged };
    waveform->setRequest(200, true);
    // Nothing is rendered for a picture that is not shown
    QVERIFY(!waveformSpy.wait(500));
    // Back to the waveform, which is drawn at once with what the knobs did meanwhile
    waveform->setMode(static_cast<int>(DrumHitWaveformModel::Mode::Waveform));
    QCOMPARE(waveformSpy.count(), 1);
}

void KickSynthEdmTest::test_preview_spectrum_shouldTapOnlyWhileShown()
{
    const auto device = std::make_shared<KickSynthEdmDevice>("Kick");
    {
        KickSynthEdmDialogModel model { device };
        const auto waveform = qobject_cast<DrumHitWaveformModel *>(model.waveform());
        waveform->setRequest(200, true);
        QVERIFY(!device->outputSpectrum().isEnabled());
        waveform->setMode(static_cast<int>(DrumHitWaveformModel::Mode::Spectrum));
        QVERIFY(device->outputSpectrum().isEnabled());
        // Shut with the dialog
        waveform->setRequest(200, false);
        QVERIFY(!device->outputSpectrum().isEnabled());
        waveform->setRequest(200, true);
        QVERIFY(device->outputSpectrum().isEnabled());
    }
    // And with the model
    QVERIFY(!device->outputSpectrum().isEnabled());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(kick_synth_edm_test, noteahead::KickSynthEdmTest)
