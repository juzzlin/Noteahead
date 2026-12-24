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

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/ui_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/cascaded_svf.hpp"
#include "../../../../../domain/utility/spectrum_taps.hpp"
#include "../../../../../view/controllers/drum_hit_waveform_model.hpp"
#include "../../kick_edm_layer.hpp"
#include "../../kick_synth_edm_device.hpp"
#include "../../kick_synth_edm_dialog_model.hpp"
#include "../../kick_synth_edm_keys.hpp"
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

void KickSynthEdmTest::test_layer_clickTick_shouldStayCrispAtLongLengthAndAcrossSampleRates()
{
    auto settings { bodyOnly() };
    settings.bodyLevel = 0.0;
    settings.clickLevel = 1.0;
    settings.clickNoise = 0.0;
    settings.clickToneHz = 9500.0;
    settings.clickLengthSeconds = 0.018;

    KickEdmLayer layer {};
    layer.setSettings(settings);
    const auto longTick { render(layer, 0.03, 1.0, 0.0, 88200.0) };
    const double pk { peak(longTick) };
    QVERIFY2(pk >= 0.8 && pk <= 1.2, qPrintable(QString { "peak=%1" }.arg(pk)));

    const auto windowEnergy = [](const std::vector<double> & sig, double fromS, double toS, double sr) {
        double energy { 1.0e-20 };
        const auto from { static_cast<size_t>(fromS * sr) };
        const auto to { std::min(sig.size(), static_cast<size_t>(toS * sr)) };
        for (size_t i = from; i < to; i++) {
            energy += sig.at(i) * sig.at(i);
        }
        return 10.0 * std::log10(energy / sr);
    };
    const double earlyDb { windowEnergy(longTick, 0.0, 0.003, 88200.0) };
    const double tailDb { windowEnergy(longTick, 0.003, 0.015, 88200.0) };
    QVERIFY2(earlyDb - tailDb > 30.0, qPrintable(QString { "early=%1 tail=%2" }.arg(earlyDb).arg(tailDb)));

    settings.clickToneHz = 4000.0;
    settings.clickLengthSeconds = 0.003;
    KickEdmLayer l44 {};
    l44.setSettings(settings);
    const auto out44 { render(l44, 0.02, 1.0, 0.0, 44100.0) };

    KickEdmLayer l88 {};
    l88.setSettings(settings);
    const auto out88 { render(l88, 0.02, 1.0, 0.0, 88200.0) };

    const double e44 { windowEnergy(out44, 0.0, 0.02, 44100.0) };
    const double e88 { windowEnergy(out88, 0.0, 0.02, 88200.0) };
    QVERIFY2(std::abs(e44 - e88) < 0.5, qPrintable(QString { "e44=%1 e88=%2" }.arg(e44).arg(e88)));
}

void KickSynthEdmTest::test_layer_clickNoise_shouldStayBalancedAcrossClickToneAndBeDeterministic()
{
    auto settings { bodyOnly() };
    settings.bodyLevel = 0.0;
    settings.clickLevel = 1.0;
    settings.clickNoise = 1.0;
    settings.clickLengthSeconds = 0.02;

    double minRmsDb { 100.0 };
    double maxRmsDb { -100.0 };
    for (const double toneHz : { 1000.0, 4000.0, 12000.0 }) {
        settings.clickToneHz = toneHz;
        KickEdmLayer layer {};
        layer.setSettings(settings);
        const auto out { render(layer, 0.02, 1.0, 0.0, 88200.0) };
        const double pk { peak(out) };
        QVERIFY2(pk <= 1.5, qPrintable(QString { "tone=%1 peak=%2" }.arg(toneHz).arg(pk)));

        double sumSq { 0.0 };
        const size_t n { static_cast<size_t>(0.010 * 88200.0) };
        for (size_t i = 0; i < n; i++) {
            sumSq += out.at(i) * out.at(i);
        }
        const double rmsDb { 10.0 * std::log10(sumSq / static_cast<double>(n) + 1.0e-20) };
        minRmsDb = std::min(minRmsDb, rmsDb);
        maxRmsDb = std::max(maxRmsDb, rmsDb);
    }
    QVERIFY2(maxRmsDb - minRmsDb < 5.0, qPrintable(QString { "spread=%1dB" }.arg(maxRmsDb - minRmsDb)));

    // Two back-to-back hits must start with the exact same noise transient
    settings.clickToneHz = 4000.0;
    KickEdmLayer deterministic {};
    deterministic.setSettings(settings);
    const auto hit1 { render(deterministic, 0.06, 1.0, 0.0, 44100.0) };
    QVERIFY(!deterministic.isActive());
    const auto hit2 { render(deterministic, 0.06, 1.0, 0.0, 44100.0) };
    double maxDiff { 0.0 };
    for (size_t i = 0; i < 200; i++) {
        maxDiff = std::max(maxDiff, std::abs(hit1.at(i) - hit2.at(i)));
    }
    QVERIFY2(maxDiff < 1.0e-9, qPrintable(QString::number(maxDiff)));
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

void KickSynthEdmTest::test_device_tubeDrive_shouldPreservePositiveAttackHeadroom()
{
    KickSynthEdmDevice device { "Kick" };
    device.setDiscrete(Xml::xmlKeyDriveMode(), static_cast<int>(KickSynthEdmDevice::DriveMode::Tube));
    device.setKnob(Xml::xmlKeyDrive(), 0.45f);
    setLayerKnob(device, 0, Xml::xmlKeyClickLevel(), 60.0);
    setLayerKnob(device, 0, Xml::xmlKeyClickNoise(), 0.0);
    setLayerKnob(device, 0, Xml::xmlKeyClickTone(), 3000.0);
    setLayerKnob(device, 0, Xml::xmlKeyClickLength(), 3.0);
    const auto out { renderDevice(device, 0.25) };

    double posTransientPeak { 0.0 };
    const size_t transientSamples { static_cast<size_t>(0.008 * SampleRate) };
    for (size_t i = 0; i < transientSamples; i++) {
        posTransientPeak = std::max(posTransientPeak, out.at(i));
    }
    double maxNegBody { 0.0 };
    for (size_t i = 0; i < out.size(); i++) {
        maxNegBody = std::max(maxNegBody, -out.at(i));
    }
    QVERIFY(maxNegBody > 0.1);
    QVERIFY2(posTransientPeak >= 0.85 * maxNegBody, qPrintable(QString { "pos=%1 neg=%2" }.arg(posTransientPeak).arg(maxNegBody)));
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

void KickSynthEdmTest::test_presets_909_shouldHaveCrispClickNotMidrangeKnock()
{
    const auto & presets { KickSynthEdmPresets::presets() };
    const auto findPreset = [&](const std::string & name) {
        const auto it { std::ranges::find(presets, name, &SynthPreset::name) };
        return it != presets.end() ? static_cast<int>(std::distance(presets.begin(), it)) : -1;
    };
    const int shortIndex { findPreset("909 Short") };
    const int longIndex { findPreset("909 Long") };
    QVERIFY(shortIndex >= 0);
    QVERIFY(longIndex >= 0);

    const auto rmsDb = [](const std::vector<double> & sig, double fromS, double toS) {
        double sumSq { 0.0 };
        const size_t from { static_cast<size_t>(fromS * SampleRate) };
        const size_t to { std::min(sig.size(), static_cast<size_t>(toS * SampleRate)) };
        for (size_t i = from; i < to; i++) {
            sumSq += sig.at(i) * sig.at(i);
        }
        return 10.0 * std::log10(sumSq / std::max<size_t>(1, to - from) + 1.0e-20);
    };

    KickSynthEdmDevice initDevice { "Init" };
    const auto initOut { renderDevice(initDevice, 0.5) };
    const double initBodyRmsDb { rmsDb(initOut, 0.010, 0.150) };

    KickSynthEdmDevice shortDev { "Short" };
    shortDev.loadPreset(shortIndex);
    const auto shortOut { renderDevice(shortDev, 0.6) };

    KickSynthEdmDevice longDev { "Long" };
    longDev.loadPreset(longIndex);
    const auto longOut { renderDevice(longDev, 0.6) };

    for (const auto * out : { &shortOut, &longOut }) {
        const double clickHighDb { bandEnergyDb(*out, 2000.0, 8000.0, 0.0, 0.010) };
        const double midKnockDb { bandEnergyDb(*out, 450.0, 1200.0, 0.0, 0.010) };
        QVERIFY2(clickHighDb >= midKnockDb - 6.0, qPrintable(QString { "hi=%1 mid=%2" }.arg(clickHighDb).arg(midKnockDb)));
    }

    const double shortBodyRmsDb { rmsDb(shortOut, 0.010, 0.150) };
    QVERIFY2(std::abs(shortBodyRmsDb - initBodyRmsDb) < 3.0, qPrintable(QString { "shortBody=%1 initBody=%2" }.arg(shortBodyRmsDb).arg(initBodyRmsDb)));

    const double shortEarlyDb { rmsDb(shortOut, 0.010, 0.080) };
    const double shortLateDb { rmsDb(shortOut, 0.250, 0.350) };
    QVERIFY2(shortEarlyDb - shortLateDb > 20.0, qPrintable(QString { "early=%1 late=%2" }.arg(shortEarlyDb).arg(shortLateDb)));

    const double shortTailDb { rmsDb(shortOut, 0.300, 0.450) };
    const double longTailDb { rmsDb(longOut, 0.300, 0.450) };
    QVERIFY2(longTailDb - shortTailDb > 10.0, qPrintable(QString { "long=%1 short=%2" }.arg(longTailDb).arg(shortTailDb)));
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

void KickSynthEdmTest::test_device_copyLayer_shouldCopyAllParametersFromAToB()
{
    const auto device { std::make_shared<KickSynthEdmDevice>("Kick") };
    KickSynthEdmDialogModel model { device };

    const auto setLayerValue = [&](size_t layer, const QString & key, float val) {
        device->setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(layer, key)), val);
    };

    // Configure distinct non-default Layer A settings
    setLayerValue(0, Xml::xmlKeyTune(), 0.72f);
    setLayerValue(0, Xml::xmlKeyShape(), 0.44f);
    setLayerValue(0, Xml::xmlKeyPitchDepth(), 0.55f);
    setLayerValue(0, Xml::xmlKeyDecay(), 0.63f);
    setLayerValue(0, Xml::xmlKeyBeaterLevel(), 0.48f);
    setLayerValue(0, Xml::xmlKeyBeaterTune(), 0.37f);
    setLayerValue(0, Xml::xmlKeyClickLevel(), 0.61f);
    setLayerValue(0, Xml::xmlKeyDrive(), 0.35f);
    setLayerValue(0, Xml::xmlKeyLpfCutoff(), 0.52f);
    setLayerValue(0, Xml::xmlKeyHpfCutoff(), 0.18f);
    setLayerValue(0, Xml::xmlKeyLevel(), 0.81f);
    setLayerValue(0, Xml::xmlKeyOffset(), 0.25f);
    setLayerValue(0, Xml::xmlKeyEnabled(), 1.0f);
    setLayerValue(0, Xml::xmlKeyBodyEnabled(), 0.0f);
    setLayerValue(0, Xml::xmlKeyBeaterEnabled(), 1.0f);
    setLayerValue(0, Xml::xmlKeyClickEnabled(), 0.0f);
    setLayerValue(0, Xml::xmlKeyPolarity(), 1.0f);

    // Distinct Layer B settings and global settings that must not be touched
    setLayerValue(1, Xml::xmlKeyTune(), 0.15f);
    setLayerValue(1, Xml::xmlKeyDecay(), 0.10f);
    setLayerValue(1, Xml::xmlKeyEnabled(), 0.0f);
    setLayerValue(1, Xml::xmlKeyBodyEnabled(), 1.0f);
    setLayerValue(1, Xml::xmlKeyBeaterEnabled(), 0.0f);
    setLayerValue(1, Xml::xmlKeyClickEnabled(), 1.0f);
    setLayerValue(1, Xml::xmlKeyPolarity(), 0.0f);
    device->setKnob(Xml::xmlKeyDrive(), 0.42f);
    device->setKnob(Xml::xmlKeyLfoIntensity(), 0.33f);

    const int revBefore { model.knobRevision() };
    // Invalid / no-op copies should not crash or alter B
    model.copyLayer(0, 0);
    model.copyLayer(0, 5);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyTune()))), 0.15f);

    model.copyLayer(0, 1);
    QVERIFY(model.knobRevision() > revBefore);

    for (const auto & param : KickSynthEdmDevice::layerParameters()) {
        const auto keyA { QString::fromStdString(KickSynthEdmDevice::layerKey(0, param.key)) };
        const auto keyB { QString::fromStdString(KickSynthEdmDevice::layerKey(1, param.key)) };
        QVERIFY2(std::abs(device->knob(keyA) - device->knob(keyB)) < 1.0e-5f,
                 qPrintable(QString { "mismatch on %1: A=%2 B=%3" }.arg(param.key).arg(device->knob(keyA)).arg(device->knob(keyB))));
    }
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyEnabled()))), 1.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBodyEnabled()))), 0.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBeaterEnabled()))), 1.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyClickEnabled()))), 0.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyPolarity()))), 1.0f);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyDrive()) - 0.42f) < 1.0e-5f);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyLfoIntensity()) - 0.33f) < 1.0e-5f);

    // Rendering A solo vs B solo must produce identical audio
    const auto renderSoloLayer = [&](size_t activeLayer) {
        setLayerValue(0, Xml::xmlKeyEnabled(), activeLayer == 0 ? 1.0f : 0.0f);
        setLayerValue(1, Xml::xmlKeyEnabled(), activeLayer == 1 ? 1.0f : 0.0f);
        device->reset();
        device->setKnob(Xml::xmlKeyLfoIntensity(), 0.0f);
        device->processDeviceMidiNoteOn(KickSynthEdmDevice::RootNote, 100);
        constexpr uint32_t frames { 4096 };
        std::vector<double> buf(frames * 2, 0.0);
        AudioContext ctx { .buffer = buf, .frameCount = frames, .sampleRate = static_cast<uint32_t>(SampleRate) };
        device->processAudio(ctx);
        return buf;
    };
    const auto audioA { renderSoloLayer(0) };
    const auto audioB { renderSoloLayer(1) };
    for (size_t i = 0; i < audioA.size(); i++) {
        QVERIFY2(std::abs(audioA[i] - audioB[i]) < 1.0e-12,
                 qPrintable(QString { "audio mismatch at sample %1: A=%2 B=%3" }.arg(i).arg(audioA[i]).arg(audioB[i])));
    }

    // Symmetric copy: tweak Layer B and copy B -> A
    setLayerValue(1, Xml::xmlKeyTune(), 0.28f);
    setLayerValue(1, Xml::xmlKeyDecay(), 0.41f);
    setLayerValue(1, Xml::xmlKeyPolarity(), 0.0f);
    setLayerValue(1, Xml::xmlKeyBodyEnabled(), 1.0f);
    setLayerValue(1, Xml::xmlKeyBeaterEnabled(), 0.0f);
    setLayerValue(1, Xml::xmlKeyClickEnabled(), 1.0f);
    setLayerValue(1, Xml::xmlKeyEnabled(), 1.0f);
    model.copyLayer(1, 0);
    QVERIFY(std::abs(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyTune()))) - 0.28f) < 1.0e-5f);
    QVERIFY(std::abs(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyDecay()))) - 0.41f) < 1.0e-5f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyPolarity()))), 0.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyBodyEnabled()))), 1.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyBeaterEnabled()))), 0.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyClickEnabled()))), 1.0f);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyEnabled()))), 1.0f);
}

void KickSynthEdmTest::test_layer_sectionToggles_shouldMuteIndependentlyAndDeactivateCleanly()
{
    KickSynthEdmDevice defaults { "Defaults" };
    for (size_t layer = 0; layer < KickSynthEdmDevice::LayerCount; layer++) {
        QCOMPARE(defaults.knob(QString::fromStdString(KickSynthEdmDevice::layerKey(layer, Xml::xmlKeyBodyEnabled()))), 1.0f);
        QCOMPARE(defaults.knob(QString::fromStdString(KickSynthEdmDevice::layerKey(layer, Xml::xmlKeyBeaterEnabled()))), 1.0f);
        QCOMPARE(defaults.knob(QString::fromStdString(KickSynthEdmDevice::layerKey(layer, Xml::xmlKeyClickEnabled()))), 1.0f);
    }

    const auto renderSingleHit = [](bool bodyOn, double bodyLvl, bool beaterOn, double beaterLvl, bool clickOn, double clickLvl, bool & stillActiveAfter) {
        KickEdmLayer layer;
        layer.setSampleRate(SampleRate);
        auto settings { bodyOnly() };
        settings.bodyEnabled = bodyOn;
        settings.bodyLevel = bodyLvl;
        settings.decaySeconds = 1.0;
        settings.beaterEnabled = beaterOn;
        settings.beaterLevel = beaterLvl;
        settings.beaterDecaySeconds = 0.03;
        settings.clickEnabled = clickOn;
        settings.clickLevel = clickLvl;
        settings.clickLengthSeconds = 0.005;
        layer.setSettings(settings);
        layer.trigger(1.0, 0.0);
        const auto out { render(layer, 0.25) };
        stillActiveAfter = layer.isActive();
        return out;
    };

    bool activeBodyOff { true };
    const auto outBodyOff { renderSingleHit(false, 1.0, true, 0.8, true, 0.8, activeBodyOff) };
    bool activeBodyZero { true };
    const auto outBodyZero { renderSingleHit(true, 0.0, true, 0.8, true, 0.8, activeBodyZero) };
    QVERIFY(!activeBodyOff);
    QVERIFY(!activeBodyZero);
    QVERIFY(peak(outBodyOff) > 0.05);
    for (size_t i = 0; i < outBodyOff.size(); i++) {
        QVERIFY(std::abs(outBodyOff[i] - outBodyZero[i]) < 1.0e-12);
    }

    bool activeBeaterOff { true };
    const auto outBeaterOff { renderSingleHit(true, 1.0, false, 0.8, true, 0.8, activeBeaterOff) };
    bool activeBeaterZero { true };
    const auto outBeaterZero { renderSingleHit(true, 1.0, true, 0.0, true, 0.8, activeBeaterZero) };
    for (size_t i = 0; i < outBeaterOff.size(); i++) {
        QVERIFY(std::abs(outBeaterOff[i] - outBeaterZero[i]) < 1.0e-12);
    }

    bool activeClickOff { true };
    const auto outClickOff { renderSingleHit(true, 1.0, true, 0.8, false, 0.8, activeClickOff) };
    bool activeClickZero { true };
    const auto outClickZero { renderSingleHit(true, 1.0, true, 0.8, true, 0.0, activeClickZero) };
    for (size_t i = 0; i < outClickOff.size(); i++) {
        QVERIFY(std::abs(outClickOff[i] - outClickZero[i]) < 1.0e-12);
    }

    bool activeAllOff { true };
    const auto outAllOff { renderSingleHit(false, 1.0, false, 0.8, false, 0.8, activeAllOff) };
    QVERIFY(!activeAllOff);
    QCOMPARE(peak(outAllOff), 0.0);
}

void KickSynthEdmTest::test_dialogModel_noteTuning_shouldInitializeHzAndMatchNearestNote()
{
    const auto device { std::make_shared<KickSynthEdmDevice>("Kick") };
    KickSynthEdmDialogModel model { device };

    const auto findParam = [](const QString & key) -> const KickSynthEdmDevice::LayerParameter * {
        const auto & params { KickSynthEdmDevice::layerParameters() };
        const auto it { std::ranges::find(params, key, &KickSynthEdmDevice::LayerParameter::key) };
        return it != params.end() ? &(*it) : nullptr;
    };
    const auto * tuneParam { findParam(Xml::xmlKeyTune()) };
    const auto * beaterTuneParam { findParam(Xml::xmlKeyBeaterTune()) };
    const auto * decayParam { findParam(Xml::xmlKeyDecay()) };
    QVERIFY(tuneParam != nullptr);
    QVERIFY(beaterTuneParam != nullptr);
    QVERIFY(decayParam != nullptr);

    QVariantList bodyNotes {};
    QVariantList beaterNotes {};
    const auto sections = model.layerKnobs();
    for (const auto & secVar : sections) {
        for (const auto & knobVar : secVar.toList()) {
            const auto map { knobVar.toMap() };
            const auto key { map.value("key").toString() };
            const auto notes = map.value("noteChoices").toList();
            if (key == Xml::xmlKeyTune()) {
                bodyNotes = notes;
            } else if (key == Xml::xmlKeyBeaterTune()) {
                beaterNotes = notes;
            } else {
                QVERIFY2(notes.isEmpty(), qPrintable(key));
            }
        }
    }

    QCOMPARE(bodyNotes.size(), 40);
    QCOMPARE(bodyNotes.first().toMap().value("midiNote").toInt(), 16);
    QCOMPARE(bodyNotes.first().toMap().value("note").toString(), QString { "E-1" });
    QCOMPARE(bodyNotes.last().toMap().value("midiNote").toInt(), 55);
    QCOMPARE(bodyNotes.last().toMap().value("note").toString(), QString { "G-4" });

    QCOMPARE(beaterNotes.size(), 56);
    QCOMPARE(beaterNotes.first().toMap().value("midiNote").toInt(), 40);
    QCOMPARE(beaterNotes.first().toMap().value("note").toString(), QString { "E-3" });
    QCOMPARE(beaterNotes.last().toMap().value("midiNote").toInt(), 95);
    QCOMPARE(beaterNotes.last().toMap().value("note").toString(), QString { "B-7" });

    // Default Init is 50 Hz Body and 300 Hz Beater, both far enough from any 12-TET pitch to read unmatched
    QCOMPARE(model.layerNoteIndex(0, Xml::xmlKeyTune()), -1);
    QCOMPARE(model.layerNoteIndex(0, Xml::xmlKeyBeaterTune()), -1);

    // Initialize Body Tune to C-3 (MIDI 36, 65.406 Hz)
    model.setLayerNote(0, Xml::xmlKeyTune(), 36);
    const int c3Idx { model.layerNoteIndex(0, Xml::xmlKeyTune()) };
    QVERIFY(c3Idx >= 0);
    QCOMPARE(bodyNotes.at(c3Idx).toMap().value("midiNote").toInt(), 36);
    QCOMPARE(bodyNotes.at(c3Idx).toMap().value("note").toString(), QString { "C-3" });

    const double storedBodyHz { tuneParam->display.toUnits(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyTune())))) };
    QVERIFY2(std::abs(storedBodyHz - 65.406) < 0.05, qPrintable(QString::number(storedBodyHz)));

    setLayerKnob(*device, 0, Xml::xmlKeyDecay(), 1000.0);
    const auto c3Hit { renderDevice(*device, 0.65) };
    const double renderedHz { pitchHz(c3Hit, 0.25, 0.55) };
    QVERIFY2(std::abs(renderedHz - 65.41) < 0.5, qPrintable(QString::number(renderedHz)));

    // Initialize Beater Tune independently on Layer A (C-4 = MIDI 48) and Layer B (G-5 = MIDI 67)
    model.setLayerNote(0, Xml::xmlKeyBeaterTune(), 48);
    model.setLayerNote(1, Xml::xmlKeyBeaterTune(), 67);
    const int beaterAIdx { model.layerNoteIndex(0, Xml::xmlKeyBeaterTune()) };
    const int beaterBIdx { model.layerNoteIndex(1, Xml::xmlKeyBeaterTune()) };
    QVERIFY(beaterAIdx >= 0 && beaterBIdx >= 0);
    QCOMPARE(beaterNotes.at(beaterAIdx).toMap().value("midiNote").toInt(), 48);
    QCOMPARE(beaterNotes.at(beaterBIdx).toMap().value("midiNote").toInt(), 67);

    const double beaterAHz { beaterTuneParam->display.toUnits(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyBeaterTune())))) };
    const double beaterBHz { beaterTuneParam->display.toUnits(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBeaterTune())))) };
    QVERIFY2(std::abs(beaterAHz - 130.813) < 0.1, qPrintable(QString::number(beaterAHz)));
    QVERIFY2(std::abs(beaterBHz - 391.995) < 0.2, qPrintable(QString::number(beaterBHz)));

    // Nudging Body Tune halfway between C-3 and C#3 clears the note indicator
    const double midpointHz { 440.0 * std::exp2((36.5 - 69.0) / 12.0) };
    const int midpointUiValue { static_cast<int>(std::round(tuneParam->display.toPosition(midpointHz) * Constants::uiInternalScaling())) };
    model.setLayerKnob(0, Xml::xmlKeyTune(), midpointUiValue);
    QCOMPARE(model.layerNoteIndex(0, Xml::xmlKeyTune()), -1);

    // Invalid inputs are ignored safely without disturbing stored values
    const float decayBefore { device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyDecay()))) };
    const float bodyBefore { device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyTune()))) };
    model.setLayerNote(-1, Xml::xmlKeyTune(), 36);
    model.setLayerNote(2, Xml::xmlKeyTune(), 36);
    model.setLayerNote(0, Xml::xmlKeyDecay(), 36);
    model.setLayerNote(0, Xml::xmlKeyTune(), -1);
    model.setLayerNote(0, Xml::xmlKeyTune(), 128);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyDecay()))), decayBefore);
    QCOMPARE(device->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyTune()))), bodyBefore);
    QCOMPARE(model.layerNoteIndex(-1, Xml::xmlKeyTune()), -1);
    QCOMPARE(model.layerNoteIndex(2, Xml::xmlKeyTune()), -1);
    QCOMPARE(model.layerNoteIndex(0, Xml::xmlKeyDecay()), -1);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(kick_synth_edm_test, noteahead::KickSynthEdmTest)
