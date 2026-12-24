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

#include "compressor_test.hpp"

#include "../../../../../application/service/device_service.hpp"
#include "../../../../../application/service/editor_service.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/parameter_mapper.hpp"
#include "../../../../../common/utils.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/effects/effect_factory.hpp"
#include "../../../../../infra/audio/audio_engine.hpp"
#include "../../../../../infra/data_service.hpp"
#include "../../../../../view/controllers/effect_rack_controller.hpp"
#include "../../compressor.hpp"
#include "../../compressor_dialog_model.hpp"
#include "../../compressor_keys.hpp"
#include "../../compressor_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <span>
#include <vector>

namespace noteahead {

namespace {

constexpr double sampleRate = 44100.0;

//! Threshold parameter value that lands on exactly -20dB within the -60..0dB range. The default
//! sits at -20.4dB, which is too coarse to place a signal exactly on the knee.
constexpr float thresholdMinus20Db = 40.0f / 60.0f;

void setParameter(Compressor & effect, const QString & key, float value)
{
    if (auto p = effect.parameter(key.toStdString()); p) {
        p->get().setValue(value);
    }
    effect.sync();
}

//! Applies the built-in patch called @p name.
void applyPreset(Compressor & effect, const std::string & name)
{
    const auto & presets = CompressorPresets::presets();
    const auto it = std::ranges::find_if(presets, [&name](const auto & preset) { return preset.name == name; });
    QVERIFY(it != presets.end());
    QVERIFY(effect.applyFactoryPreset(static_cast<size_t>(std::distance(presets.begin(), it))));
}

//! Feeds a steady stereo level for the given number of frames and returns the last output frame.
double feed(Compressor & effect, double level, int frameCount)
{
    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < frameCount; i++) {
        left = level;
        right = level;
        effect.process(left, right);
    }
    return left;
}

} // namespace

void CompressorTest::test_presets_shouldMapToTheirAuthoredValues()
{
    // The presets are authored in dB and milliseconds and stored normalized, so the conversion is
    // what can silently drift. Glue is checked end to end; the rest only have to stay in range.
    Compressor effect;
    effect.setSampleRate(sampleRate);
    applyPreset(effect, "Glue");

    const auto valueOf = [&](const QString & key) {
        const auto p = effect.parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };

    // -22dB over the -60..0dB range.
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyThreshold()) - 38.0f / 60.0f) < 1e-5f);
    // 2:1 over the 1..20 range.
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyRatio()) - 1.0f / 19.0f) < 1e-5f);
    // 30ms and 120ms through the exponential maps they are read back with.
    QVERIFY(std::abs(ParameterMapper::mapExponential(valueOf(Constants::NahdXml::xmlKeyAttack()), 0.1, 500.0) - 30.0) < 0.01);
    QVERIFY(std::abs(ParameterMapper::mapExponential(valueOf(Constants::NahdXml::xmlKeyRelease()), 1.0, 2000.0) - 120.0) < 0.01);
    // 6dB knee, +2dB makeup, RMS detection.
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyKnee()) - 0.25f) < 1e-5f);
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyMakeup()) - 14.0f / 24.0f) < 1e-5f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyMode()), 1.0f);

    // Every preset has to land inside the parameter ranges, or it would be silently clamped.
    for (const auto & preset : CompressorPresets::presets()) {
        Compressor other;
        other.setSampleRate(sampleRate);
        applyPreset(other, preset.name);
        for (const auto & key : { Constants::NahdXml::xmlKeyThreshold(), Constants::NahdXml::xmlKeyRatio(),
                                  Constants::NahdXml::xmlKeyAttack(), Constants::NahdXml::xmlKeyRelease(),
                                  Constants::NahdXml::xmlKeyKnee(), Constants::NahdXml::xmlKeyMakeup(),
                                  Constants::NahdXml::xmlKeyLookahead() }) {
            const auto p = other.parameter(key.toStdString());
            QVERIFY(p.has_value());
            QVERIFY(p->get().value() >= 0.0f);
            QVERIFY(p->get().value() <= 1.0f);
        }
    }
}

void CompressorTest::test_presets_glue_shouldReduceGentlyAtProgramLevel()
{
    // Glue is calibrated against Noteahead's own levels: a master bus sits around -17dB on the
    // detector, and the preset is meant to take 2-3dB off that -- enough to hear, not enough to
    // squash. A threshold ported from a tool with hotter signals would do nothing here.
    Compressor effect;
    effect.setSampleRate(sampleRate);
    applyPreset(effect, "Glue");

    feed(effect, Utils::Dsp::dbToLinear(-17.0f), 20000);
    QVERIFY(effect.reductionDb() < -1.5f);
    QVERIFY(effect.reductionDb() > -4.0f);

    // And it has to leave quiet passages alone, or it is not glue but levelling.
    Compressor quiet;
    quiet.setSampleRate(sampleRate);
    applyPreset(quiet, "Glue");
    feed(quiet, Utils::Dsp::dbToLinear(-30.0f), 20000);
    QVERIFY(quiet.reductionDb() > -0.5f);
}

void CompressorTest::test_presets_names_shouldBeUnique()
{
    const auto & presets = CompressorPresets::presets();
    QCOMPARE(presets.size(), static_cast<size_t>(8));
    for (const auto & preset : presets) {
        QCOMPARE(std::ranges::count_if(presets, [&preset](const auto & other) { return other.name == preset.name; }), 1);
    }
}

void CompressorTest::test_presets_shouldKeepTheSideChainSource()
{
    Compressor effect;
    setParameter(effect, Constants::NahdXml::xmlKeySideChainSourceDevice(), 2.0f);
    QCOMPARE(effect.sidechainSourceDeviceIndex().value(), size_t { 2 });

    applyPreset(effect, "Pump");

    // The patch is a sound; the source is the wiring, and loading a patch may not pull the plug.
    QCOMPARE(effect.sidechainSourceDeviceIndex().value(), size_t { 2 });
}

void CompressorTest::test_gain_belowThreshold_shouldPassThroughUnchanged()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    // Defaults: threshold -20dB, ratio 4:1, attack 10ms, release 100ms, makeup 0dB, lookahead 0ms.
    const double level = Utils::Dsp::dbToLinear(-30.0);
    double left = level;
    double right = level;
    effect.process(left, right);

    QCOMPARE(left, level);
    QCOMPARE(right, level);
    QCOMPARE(effect.reductionDb(), 0.0f);
}

void CompressorTest::test_gain_aboveThreshold_shouldSettleToRatioReduction()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    // 0dB into a -20dB threshold at 4:1 overshoots by 20dB, so it settles 20 * (1 - 1/4) = 15dB down.
    feed(effect, 1.0, 5000);

    QVERIFY(effect.reductionDb() < -14.0f);
    QVERIFY(effect.reductionDb() > -16.0f);

    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);
    QVERIFY(left < Utils::Dsp::dbToLinear(-14.0f));
}

void CompressorTest::test_gain_higherRatio_shouldReduceMore()
{
    const auto settledReductionDb = [](float ratioValue) {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        setParameter(effect, Constants::NahdXml::xmlKeyRatio(), ratioValue);
        feed(effect, 1.0, 5000);
        return effect.reductionDb();
    };

    // Internal 0 is 1:1, which cannot reduce at all, and the ratio only climbs from there.
    QCOMPARE(settledReductionDb(0.0f), 0.0f);
    QVERIFY(settledReductionDb(1.0f) < settledReductionDb(0.5f));
    QVERIFY(settledReductionDb(0.5f) < 0.0f);
}

void CompressorTest::test_gain_makeup_shouldLiftOutput()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    const double level = Utils::Dsp::dbToLinear(-30.0);

    // Internal 0.75 of a -12..+12dB range is +6dB, and below the threshold it is the only gain applied.
    setParameter(effect, Constants::NahdXml::xmlKeyMakeup(), 0.75f);
    const double output = feed(effect, level, 16);

    QCOMPARE(effect.reductionDb(), 0.0f);
    QVERIFY(std::abs(output - level * Utils::Dsp::dbToLinear(6.0f)) < 1.0e-6);
}

void CompressorTest::test_knee_zero_shouldNotReduceAtThreshold()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    // The default threshold is -20.4dB, so pin it to a round number the signal can sit exactly on.
    setParameter(effect, Constants::NahdXml::xmlKeyThreshold(), thresholdMinus20Db);
    feed(effect, Utils::Dsp::dbToLinear(-20.0), 5000);

    QCOMPARE(effect.reductionDb(), 0.0f);
}

void CompressorTest::test_knee_soft_shouldReduceBelowThreshold()
{
    const auto reductionBelowThresholdDb = [](float kneeValue) {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        setParameter(effect, Constants::NahdXml::xmlKeyThreshold(), thresholdMinus20Db);
        setParameter(effect, Constants::NahdXml::xmlKeyKnee(), kneeValue);
        feed(effect, Utils::Dsp::dbToLinear(-24.0), 5000);
        return effect.reductionDb();
    };

    // 4dB under the threshold a hard knee has nothing to do at all.
    QCOMPARE(reductionBelowThresholdDb(0.0f), 0.0f);

    // A 12dB knee (internal 0.5 of 0..24dB) reaches 6dB below the threshold, so it is already
    // bending here, gently: the full-ratio curve would be 3dB down by this point.
    const float softKneeReduction = reductionBelowThresholdDb(0.5f);
    QVERIFY(softKneeReduction < 0.0f);
    QVERIFY(softKneeReduction > -3.0f);
}

void CompressorTest::test_attack_slow_shouldReachReductionLater()
{
    const auto reductionAfter = [](float attackValue, int frameCount) {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        setParameter(effect, Constants::NahdXml::xmlKeyAttack(), attackValue);
        feed(effect, 1.0, frameCount);
        return effect.reductionDb();
    };

    const float fastAttack = static_cast<float>(ParameterMapper::unmapExponential(1.0, 0.1, 500.0));
    const float slowAttack = static_cast<float>(ParameterMapper::unmapExponential(200.0, 0.1, 500.0));

    // Half a millisecond in, the 1ms attack is well under way and the 200ms one has barely moved.
    const int frames = static_cast<int>(sampleRate * 0.0005);
    QVERIFY(reductionAfter(fastAttack, frames) < reductionAfter(slowAttack, frames));

    // Given long enough both arrive at the same place.
    QVERIFY(std::abs(reductionAfter(fastAttack, 200000) - reductionAfter(slowAttack, 200000)) < 0.5f);
}

void CompressorTest::test_release_afterSignalStops_shouldReturnTowardsUnity()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    setParameter(effect, Constants::NahdXml::xmlKeyRelease(), static_cast<float>(ParameterMapper::unmapExponential(50.0, 1.0, 2000.0)));
    feed(effect, 1.0, 5000);
    const float compressed = effect.reductionDb();
    QVERIFY(compressed < -14.0f);

    // One release time constant of silence recovers most of the way back, but not all of it.
    feed(effect, 0.0, static_cast<int>(sampleRate * 0.05));
    QVERIFY(effect.reductionDb() > compressed);
    QVERIFY(effect.reductionDb() < 0.0f);

    feed(effect, 0.0, static_cast<int>(sampleRate * 0.5));
    QVERIFY(effect.reductionDb() > -0.1f);
}

void CompressorTest::test_lookahead_shouldDelayOutputButNotDetection()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    setParameter(effect, Constants::NahdXml::xmlKeyLookahead(), 1.0f); // 100% is 10ms

    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);

    // The delay line is still full of the silence it started with.
    QCOMPARE(left, 0.0);
    QCOMPARE(right, 0.0);

    // The detector, however, sees the input as it arrives, which is the point of lookahead.
    QVERIFY(effect.reductionDb() < 0.0f);
}

void CompressorTest::test_detectorMode_default_shouldBePeak()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    const auto mode = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString());
    QVERIFY(mode.has_value());
    QCOMPARE(mode->get().value(), 0.0f);

    // A single full-scale sample is already above the -20dB threshold, so a peak detector must react to it.
    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);
    QVERIFY(effect.reductionDb() < 0.0f);
}

void CompressorTest::test_detectorMode_rms_shouldIgnoreShortTransients()
{
    const auto burstReductionDb = [](Compressor::DetectorMode mode, int frameCount) {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        setParameter(effect, Constants::NahdXml::xmlKeyMode(), mode == Compressor::DetectorMode::Rms ? 1.0f : 0.0f);
        feed(effect, 1.0, frameCount);
        return effect.reductionDb();
    };

    // A ~0.5ms burst is far shorter than the RMS window, so the RMS detector must stay closer to unity gain.
    const int burstFrames = 20;
    QVERIFY(burstReductionDb(Compressor::DetectorMode::Rms, burstFrames) > burstReductionDb(Compressor::DetectorMode::Peak, burstFrames));
}

void CompressorTest::test_detectorMode_rms_shouldSettleToSameReduction()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);
    setParameter(effect, Constants::NahdXml::xmlKeyMode(), 1.0f);

    // On a steady full-scale signal both detectors end up in the same place: 20dB over the
    // threshold at 4:1 means 15dB down.
    feed(effect, 1.0, 20000);

    QVERIFY(effect.reductionDb() < -14.0f);
    QVERIFY(effect.reductionDb() > -16.0f);
}

void CompressorTest::test_reset_afterCompressing_shouldReturnToUnity()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    feed(effect, 1.0, 5000);
    QVERIFY(effect.reductionDb() < -14.0f);

    effect.reset();
    QCOMPARE(effect.reductionDb(), 0.0f);

    // The delay line has been cleared too, so a quiet signal passes straight through again.
    const double level = Utils::Dsp::dbToLinear(-30.0);
    double left = level;
    double right = level;
    effect.process(left, right);
    QCOMPARE(left, level);
}

void CompressorTest::test_sidechainSourceDeviceIndex_unset_shouldBeEmpty()
{
    Compressor effect;

    QVERIFY(!effect.sidechainSourceDeviceIndex());
}

void CompressorTest::test_sideChainHpf_bypass_shouldPreserveGainReduction()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);

    const auto hpf { effect.parameter(Constants::NahdXml::xmlKeySideChainHpf().toStdString()) };
    QVERIFY(hpf.has_value());
    QCOMPARE(hpf->get().value(), 0.0f);

    for (int i = 0; i < 8192; i++) {
        double left { 0.8 * std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / sampleRate) };
        double right { left };
        effect.process(left, right);
    }

    QVERIFY(effect.reductionDb() < -10.0f);
}

void CompressorTest::test_sideChainHpf_highCutoff_shouldIgnoreLowFrequencyBass()
{
    const auto makeFiltered = [] {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        setParameter(effect, Constants::NahdXml::xmlKeySideChainHpf(), 0.5f); // ~632 Hz
        return effect;
    };

    // 1. Single-sample path
    auto sampleComp { makeFiltered() };
    for (int i = 0; i < 8192; i++) {
        double left { 0.8 * std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / sampleRate) };
        double right { left };
        sampleComp.process(left, right);
    }
    QVERIFY(sampleComp.reductionDb() > -0.5f);

    sampleComp.reset();
    for (int i = 0; i < 8192; i++) {
        double left { 0.8 * std::sin(2.0 * std::numbers::pi * 2000.0 * static_cast<double>(i) / sampleRate) };
        double right { left };
        sampleComp.process(left, right);
    }
    QVERIFY(sampleComp.reductionDb() < -10.0f);

    // 2. Block path
    auto blockComp { makeFiltered() };
    const size_t frames { 8192 };
    std::vector<double> lowBuf(frames * 2, 0.0);
    std::vector<double> highBuf(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double lo { 0.8 * std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / sampleRate) };
        const double hi { 0.8 * std::sin(2.0 * std::numbers::pi * 2000.0 * static_cast<double>(i) / sampleRate) };
        lowBuf[i * 2] = lo;
        lowBuf[i * 2 + 1] = lo;
        highBuf[i * 2] = hi;
        highBuf[i * 2 + 1] = hi;
    }

    AudioContext lowCtx { .buffer = lowBuf, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(sampleRate) };
    blockComp.process(lowCtx);
    QVERIFY(blockComp.reductionDb() > -0.5f);

    blockComp.reset();
    AudioContext highCtx { .buffer = highBuf, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(sampleRate) };
    blockComp.process(highCtx);
    QVERIFY(blockComp.reductionDb() < -10.0f);
}

void CompressorTest::test_autoRelease_shortBurst_shouldRecoverFasterThanSustainedSignal()
{
    const auto runRecovery = [](int burstFrames, float & hotGr) {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        effect.setBpm(120.0f);
        setParameter(effect, Constants::NahdXml::xmlKeyThreshold(), thresholdMinus20Db);
        setParameter(effect, Constants::NahdXml::xmlKeyAttack(), 0.0f); // 0.1 ms
        setParameter(effect, Constants::NahdXml::xmlKeyRelease(), 1.0f); // 2000 ms manual (must be ignored by auto-release)
        setParameter(effect, Constants::NahdXml::xmlKeyAutoRelease(), 1.0f);

        feed(effect, 1.0, burstFrames);
        hotGr = effect.reductionDb();

        feed(effect, 0.0, static_cast<int>(sampleRate * 0.075));
        return effect.reductionDb();
    };

    float burstHotGr { 0.0f };
    float sustainedHotGr { 0.0f };
    const float burstRemainingGr { runRecovery(static_cast<int>(sampleRate * 0.005), burstHotGr) };
    const float sustainedRemainingGr { runRecovery(static_cast<int>(sampleRate * 0.400), sustainedHotGr) };
    QVERIFY(burstHotGr < -13.0f);
    QVERIFY(sustainedHotGr < -13.0f);
    QVERIFY2(burstRemainingGr > sustainedRemainingGr + 4.0f,
             qPrintable(QString { "burstRemainingGr=%1 vs sustainedRemainingGr=%2" }.arg(burstRemainingGr).arg(sustainedRemainingGr)));
}

void CompressorTest::test_autoRelease_shouldRecoverFasterAtHigherBpm()
{
    const auto measureAfterSilence = [](float bpmValue, float & hotGr) {
        Compressor effect;
        effect.setSampleRate(sampleRate);
        effect.setBpm(bpmValue);
        setParameter(effect, Constants::NahdXml::xmlKeyThreshold(), thresholdMinus20Db);
        setParameter(effect, Constants::NahdXml::xmlKeyAttack(), 0.0f);
        setParameter(effect, Constants::NahdXml::xmlKeyAutoRelease(), 1.0f);

        feed(effect, 1.0, static_cast<int>(sampleRate * 0.500));
        hotGr = effect.reductionDb();

        feed(effect, 0.0, static_cast<int>(sampleRate * 0.150));
        return effect.reductionDb();
    };

    float slowHotGr { 0.0f };
    float fastHotGr { 0.0f };
    const float slowBpmGr { measureAfterSilence(60.0f, slowHotGr) };
    const float fastBpmGr { measureAfterSilence(200.0f, fastHotGr) };
    QVERIFY(slowHotGr < -14.0f);
    QVERIFY(fastHotGr < -14.0f);
    QVERIFY2(fastBpmGr > slowBpmGr + 2.0f, qPrintable(QString { "200 BPM=%1 vs 60 BPM=%2" }.arg(fastBpmGr).arg(slowBpmGr)));
}

void CompressorTest::test_autoRelease_steadySignal_shouldSettleToRatioReduction()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);
    setParameter(effect, Constants::NahdXml::xmlKeyAutoRelease(), 1.0f);

    feed(effect, 1.0, 24000);
    QVERIFY(effect.reductionDb() < -14.0f);
    QVERIFY(effect.reductionDb() > -16.0f);

    effect.reset();
    QCOMPARE(effect.reductionDb(), 0.0f);
}

void CompressorTest::test_averageReductionDb_steadyTone_shouldMatchTheReductionAndHoldInSilence()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);
    // A 1 kHz tone through the block path; returns the output's level against the input's over the
    // last half second, in dB
    const auto runTone = [&effect](double amplitude, double seconds) {
        constexpr uint32_t blockFrames { 512 };
        const auto blockCount { static_cast<size_t>(seconds * sampleRate) / blockFrames };
        const size_t measureFrom { blockCount * blockFrames - static_cast<size_t>(sampleRate / 2) };
        std::vector<double> buffer(blockFrames * 2);
        double inputSum { 0.0 };
        double outputSum { 0.0 };
        for (size_t block = 0; block < blockCount; block++) {
            const size_t first { block * blockFrames };
            for (uint32_t i = 0; i < blockFrames; i++) {
                const double sample { amplitude * std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(first + i) / sampleRate) };
                buffer[i * 2] = buffer[i * 2 + 1] = sample;
                inputSum += first + i >= measureFrom ? sample * sample : 0.0;
            }
            AudioContext context { std::span(buffer.data(), buffer.size()), blockFrames, static_cast<uint32_t>(sampleRate) };
            effect.process(context);
            for (uint32_t i = 0; i < blockFrames; i++) {
                outputSum += first + i >= measureFrom ? buffer[i * 2] * buffer[i * 2] : 0.0;
            }
        }
        return inputSum > 0.0 ? 10.0 * std::log10(outputSum / inputSum) : 0.0;
    };

    runTone(0.5, 2.0);
    const float averageDb { effect.averageReductionDb() };
    QVERIFY2(averageDb < -3.0f, qPrintable(QString::number(averageDb)));
    QVERIFY2(std::abs(averageDb - effect.reductionDb()) < 1.0f, qPrintable(QString::number(averageDb) + " " + QString::number(effect.reductionDb())));

    // The release after the music stops is not what the makeup has to put back
    runTone(0.0, 2.0);
    QCOMPARE(effect.averageReductionDb(), averageDb);
}

void CompressorTest::test_makeupMatchPosition_shouldPutTheAverageReductionBack()
{
    Compressor effect;
    effect.setSampleRate(sampleRate);
    // A 1 kHz tone through the block path; returns the output's level against the input's over the
    // last half second, in dB
    const auto runTone = [&effect](double amplitude, double seconds) {
        constexpr uint32_t blockFrames { 512 };
        const auto blockCount { static_cast<size_t>(seconds * sampleRate) / blockFrames };
        const size_t measureFrom { blockCount * blockFrames - static_cast<size_t>(sampleRate / 2) };
        std::vector<double> buffer(blockFrames * 2);
        double inputSum { 0.0 };
        double outputSum { 0.0 };
        for (size_t block = 0; block < blockCount; block++) {
            const size_t first { block * blockFrames };
            for (uint32_t i = 0; i < blockFrames; i++) {
                const double sample { amplitude * std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(first + i) / sampleRate) };
                buffer[i * 2] = buffer[i * 2 + 1] = sample;
                inputSum += first + i >= measureFrom ? sample * sample : 0.0;
            }
            AudioContext context { std::span(buffer.data(), buffer.size()), blockFrames, static_cast<uint32_t>(sampleRate) };
            effect.process(context);
            for (uint32_t i = 0; i < blockFrames; i++) {
                outputSum += first + i >= measureFrom ? buffer[i * 2] * buffer[i * 2] : 0.0;
            }
        }
        return inputSum > 0.0 ? 10.0 * std::log10(outputSum / inputSum) : 0.0;
    };

    const double beforeDb { runTone(0.5, 2.0) };
    QVERIFY2(std::abs(beforeDb) > 2.0, qPrintable(QString::number(beforeDb)));
    setParameter(effect, Constants::NahdXml::xmlKeyMakeup(), effect.makeupMatchPosition());
    const double afterDb { runTone(0.5, 2.0) };
    QVERIFY2(std::abs(afterDb) < 0.5, qPrintable(QString::number(afterDb)));
}

void CompressorTest::test_dialogModel_matchMakeup_shouldSetTheMakeupToTheMatch()
{
    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(Compressor::typeIdString()));
    CompressorDialogModel model;
    model.setRack(&controller);
    model.setEffectIndex(0);

    const auto effect { std::dynamic_pointer_cast<Compressor>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(effect);
    effect->setSampleRate(48000.0);
    std::vector<double> buffer(512 * 2);
    for (uint32_t block = 0; block < 200; block++) {
        for (uint32_t i = 0; i < 512; i++) {
            buffer[i * 2] = buffer[i * 2 + 1] = 0.5 * std::sin(2.0 * std::numbers::pi * 1000.0 * (block * 512 + i) / 48000.0);
        }
        AudioContext context { std::span(buffer.data(), buffer.size()), 512, 48000 };
        effect->process(context);
    }
    QVERIFY(model.averageReductionDb() < -1.0f);
    QCOMPARE(model.averageReductionDb(), effect->averageReductionDb());

    editorService->setIsModified(false);
    model.matchMakeup();
    const auto makeup { effect->parameter(Constants::NahdXml::xmlKeyMakeup().toStdString()) };
    QVERIFY(makeup);
    QCOMPARE(makeup->get().value(), effect->makeupMatchPosition());
    QVERIFY(makeup->get().value() != 0.5f);
    QVERIFY(editorService->isModified());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(compressor_test, noteahead::CompressorTest)
