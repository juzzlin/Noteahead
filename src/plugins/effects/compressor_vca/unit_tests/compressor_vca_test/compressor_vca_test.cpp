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

#include "compressor_vca_test.hpp"

#include "../../../../../application/service/device_service.hpp"
#include "../../../../../application/service/editor_service.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/vca_compressor_core.hpp"
#include "../../../../../domain/effects/effect_factory.hpp"
#include "../../../../../infra/audio/audio_engine.hpp"
#include "../../../../../infra/data_service.hpp"
#include "../../../../../view/controllers/effect_rack_controller.hpp"
#include "../../compressor_vca.hpp"
#include "../../compressor_vca_dialog_model.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <set>
#include <span>
#include <vector>

namespace noteahead {

namespace {

namespace C = Constants::NahdXml;

constexpr double Rate { 48000.0 };
constexpr double DeviceLevel { 0.05 };

void setParameter(CompressorVca & effect, const QString & key, float value)
{
    if (const auto p { effect.parameter(key.toStdString()) }; p) {
        p->get().update(value);
    }
    effect.sync();
}

std::unique_ptr<CompressorVca> makeCompressor(double thresholdDb = -18.0, CompressorVca::Ratio ratio = CompressorVca::Ratio::FourToOne)
{
    auto effect { std::make_unique<CompressorVca>() };
    effect->setSampleRate(Rate);
    setParameter(*effect, C::xmlKeyThreshold(), CompressorVca::thresholdPosition(thresholdDb));
    setParameter(*effect, C::xmlKeyRatio(), static_cast<float>(ratio));
    return effect;
}

std::vector<double> sine(double hz, double amplitude, size_t frames, double sampleRate = Rate)
{
    std::vector<double> stereo(frames * 2);
    for (size_t i = 0; i < frames; i++) {
        stereo[i * 2] = stereo[i * 2 + 1] = amplitude * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sampleRate);
    }
    return stereo;
}

std::vector<double> process(CompressorVca & effect, std::vector<double> stereo, uint32_t sampleRate = static_cast<uint32_t>(Rate), uint8_t oversampleFactor = 1, double bpm = 120.0)
{
    const auto frames { static_cast<uint32_t>(stereo.size() / 2) };
    AudioContext context { std::span(stereo.data(), stereo.size()), frames, sampleRate };
    context.oversampleFactor = oversampleFactor;
    context.bpm = bpm;
    effect.process(context);
    return stereo;
}

double rms(const std::vector<double> & stereo, size_t fromFrame)
{
    double sum { 0.0 };
    size_t count { 0 };
    for (size_t i = fromFrame; i < stereo.size() / 2; i++) {
        sum += stereo[i * 2] * stereo[i * 2];
        count++;
    }
    return std::sqrt(sum / static_cast<double>(std::max<size_t>(1, count)));
}

double db(double ratio)
{
    return 20.0 * std::log10(ratio);
}

VcaCompressorCore makeCore(VcaCompressorCore::Ratio ratio, VcaCompressorCore::Attack attack = VcaCompressorCore::Attack::Ms0_1, VcaCompressorCore::ReleaseMode mode = VcaCompressorCore::ReleaseMode::Manual, VcaCompressorCore::Release release = VcaCompressorCore::Release::Ms300)
{
    VcaCompressorCore core;
    core.setSampleRate(Rate);
    core.setThresholdDb(-24.0);
    core.setRatio(ratio);
    core.setAttack(attack);
    core.setReleaseMode(mode);
    core.setRelease(release);
    return core;
}

double burstStep(VcaCompressorCore & core, double amplitude, double seconds)
{
    const auto frames { static_cast<size_t>(seconds * Rate) };
    for (size_t i = 0; i < frames; i++) {
        core.processGainDb(amplitude, amplitude);
    }
    return -core.reductionDb();
}

std::pair<double, double> harmonicDb(const std::vector<double> & stereo, size_t fromFrame, double fundamentalHz, double sampleRate = Rate)
{
    double re1 { 0.0 };
    double im1 { 0.0 };
    double re2 { 0.0 };
    double im2 { 0.0 };
    double re3 { 0.0 };
    double im3 { 0.0 };
    for (size_t i = fromFrame; i < stereo.size() / 2; i++) {
        const double phase { 2.0 * std::numbers::pi * fundamentalHz * static_cast<double>(i) / sampleRate };
        const double x { stereo[i * 2] };
        re1 += x * std::cos(phase);
        im1 += x * std::sin(phase);
        re2 += x * std::cos(2.0 * phase);
        im2 += x * std::sin(2.0 * phase);
        re3 += x * std::cos(3.0 * phase);
        im3 += x * std::sin(3.0 * phase);
    }
    const double fund { std::hypot(re1, im1) };
    return { db(std::hypot(re2, im2) / fund), db(std::hypot(re3, im3) / fund) };
}

} // namespace

void CompressorVcaTest::test_threshold_high_shouldPassWithoutReduction()
{
    auto effect { makeCompressor(0.0, CompressorVca::Ratio::FourToOne) };
    setParameter(*effect, C::xmlKeyDrive(), 0.0f);
    const auto input { sine(1000.0, DeviceLevel, 48000) };
    const auto output { process(*effect, input) };
    const double changeDb { db(rms(output, 24000) / rms(input, 24000)) };
    QCOMPARE(effect->reductionDb(), 0.0f);
    QVERIFY2(std::abs(changeDb) < 0.05, qPrintable(QString::number(changeDb)));
}

void CompressorVcaTest::test_staticCurve_ratiosAndSoftKnee_shouldMatchSpecification()
{
    const std::array<std::pair<VcaCompressorCore::Ratio, double>, 3> expectedSlopes { {
      { VcaCompressorCore::Ratio::TwoToOne, 1.0 - 1.0 / 2.0 },
      { VcaCompressorCore::Ratio::FourToOne, 1.0 - 1.0 / 4.0 },
      { VcaCompressorCore::Ratio::TenToOne, 1.0 - 1.0 / 10.0 },
    } };

    for (auto && [ratio, expected] : expectedSlopes) {
        const auto core { makeCore(ratio) };
        const double slope { (core.targetReductionDb(-2.0) - core.targetReductionDb(-12.0)) / 10.0 };
        QVERIFY2(std::abs(slope - expected) < 0.005, qPrintable(QString::number(slope)));
    }

    // Soft knee at 2:1 (6 dB) reaches further below threshold than at 10:1 (2 dB)
    const auto two { makeCore(VcaCompressorCore::Ratio::TwoToOne) };
    const auto ten { makeCore(VcaCompressorCore::Ratio::TenToOne) };
    QVERIFY(two.targetReductionDb(-26.0) > 0.0);
    QCOMPARE(ten.targetReductionDb(-26.0), 0.0);

    double prevSlope { 0.0 };
    for (double level = -34.0; level < -10.0; level += 0.25) {
        const double slope { (two.targetReductionDb(level + 0.25) - two.targetReductionDb(level)) / 0.25 };
        QVERIFY2(slope >= prevSlope - 1.0e-9, qPrintable(QString::number(level)));
        prevSlope = slope;
    }
}

void CompressorVcaTest::test_attack_steppedTimes_shouldClampFasterAtShorterSteps()
{
    const auto measureAfterFiveMs = [](CompressorVca::Attack attack) {
        auto core { makeCore(VcaCompressorCore::Ratio::FourToOne, attack) };
        return burstStep(core, 0.5, 0.005);
    };

    const double fast { measureAfterFiveMs(CompressorVca::Attack::Ms0_1) };
    const double mid { measureAfterFiveMs(CompressorVca::Attack::Ms3) };
    const double slow { measureAfterFiveMs(CompressorVca::Attack::Ms30) };

    QVERIFY2(fast > mid + 2.0, qPrintable(QString { "fast=%1 mid=%2" }.arg(fast).arg(mid)));
    QVERIFY2(mid > slow + 2.0, qPrintable(QString { "mid=%1 slow=%2" }.arg(mid).arg(slow)));
}

void CompressorVcaTest::test_release_manualSteppedTimes_shouldRecoverFasterAtShorterSteps()
{
    const auto measureAfterSilence = [](CompressorVca::Release release) {
        auto core { makeCore(VcaCompressorCore::Ratio::FourToOne, VcaCompressorCore::Attack::Ms0_1, VcaCompressorCore::ReleaseMode::Manual, release) };
        burstStep(core, 0.5, 0.500);
        for (size_t i = 0; i < static_cast<size_t>(0.250 * Rate); i++) {
            core.processGainDb(0.0, 0.0);
        }
        return core.reductionDb();
    };

    const double rel100 { measureAfterSilence(CompressorVca::Release::Ms100) };
    const double rel300 { measureAfterSilence(CompressorVca::Release::Ms300) };
    const double rel1200 { measureAfterSilence(CompressorVca::Release::Ms1200) };

    QVERIFY2(rel100 > rel300 + 2.0, qPrintable(QString { "rel100=%1 rel300=%2" }.arg(rel100).arg(rel300)));
    QVERIFY2(rel300 > rel1200 + 2.0, qPrintable(QString { "rel300=%1 rel1200=%2" }.arg(rel300).arg(rel1200)));
}

void CompressorVcaTest::test_release_classicAuto_shouldBeProgramDependentAndBpmIndependent()
{
    const auto measureSilence = [](double burstSeconds, double bpm) {
        auto core { makeCore(VcaCompressorCore::Ratio::FourToOne, VcaCompressorCore::Attack::Ms0_1, VcaCompressorCore::ReleaseMode::ClassicAuto) };
        core.setBpm(bpm);
        burstStep(core, 0.5, burstSeconds);
        for (size_t i = 0; i < static_cast<size_t>(0.150 * Rate); i++) {
            core.processGainDb(0.0, 0.0);
        }
        return core.reductionDb();
    };

    const double afterShort { measureSilence(0.025, 120.0) };
    const double afterLongSlow { measureSilence(1.500, 60.0) };
    const double afterLongFast { measureSilence(1.500, 200.0) };

    QVERIFY2(afterShort > afterLongSlow + 2.0, qPrintable(QString { "short=%1 long=%2" }.arg(afterShort).arg(afterLongSlow)));
    QVERIFY2(std::abs(afterLongSlow - afterLongFast) < 1.0e-5, qPrintable(QString { "60bpm=%1 200bpm=%2" }.arg(afterLongSlow).arg(afterLongFast)));
}

void CompressorVcaTest::test_release_bpmAuto_shouldRecoverFasterAtHigherBpmAndBeProgramDependent()
{
    const auto measureSilence = [](double burstSeconds, float bpm) {
        auto effect { makeCompressor(-24.0, CompressorVca::Ratio::FourToOne) };
        setParameter(*effect, C::xmlKeyAttack(), static_cast<float>(CompressorVca::Attack::Ms0_1));
        setParameter(*effect, C::xmlKeyMode(), static_cast<float>(CompressorVca::ReleaseMode::BpmAuto));
        effect->setBpm(bpm);

        const size_t burstFrames { static_cast<size_t>(burstSeconds * Rate) };
        process(*effect, std::vector<double>(burstFrames * 2, 0.5), static_cast<uint32_t>(Rate), 1, static_cast<double>(bpm));

        const size_t silenceFrames { static_cast<size_t>(0.200 * Rate) };
        process(*effect, std::vector<double>(silenceFrames * 2, 0.0), static_cast<uint32_t>(Rate), 1, static_cast<double>(bpm));
        return effect->reductionDb();
    };

    const float afterShort { measureSilence(0.025, 120.0f) };
    const float afterLong120 { measureSilence(1.500, 120.0f) };
    const float slowBpm { measureSilence(1.500, 60.0f) };
    const float fastBpm { measureSilence(1.500, 200.0f) };

    QVERIFY2(afterShort > afterLong120 + 2.0f, qPrintable(QString { "short=%1 long=%2" }.arg(afterShort).arg(afterLong120)));
    QVERIFY2(fastBpm > slowBpm + 2.0f, qPrintable(QString { "200bpm=%1 60bpm=%2" }.arg(fastBpm).arg(slowBpm)));
}

void CompressorVcaTest::test_sideChainHpf_shouldKeepSubBassOutOfDetector()
{
    auto effect { makeCompressor(-26.0, CompressorVca::Ratio::FourToOne) };
    setParameter(*effect, C::xmlKeyHpfCutoff(), CompressorVca::lowCutPosition(180.0));
    setParameter(*effect, C::xmlKeyDrive(), 0.0f);

    const auto subInput { sine(45.0, 0.20, 48000) };
    const auto subOutput { process(*effect, subInput) };
    const float subGr { effect->reductionDb() };

    effect->reset();
    const auto midInput { sine(1000.0, 0.20, 48000) };
    process(*effect, midInput);
    const float midGr { effect->reductionDb() };

    QVERIFY2(std::abs(subGr) < 0.5f, qPrintable(QString::number(subGr)));
    QVERIFY2(midGr < -5.0f, qPrintable(QString::number(midGr)));

    // Verify audio path itself is unfiltered below compression
    const double subGainDb { db(rms(subOutput, 24000) / rms(subInput, 24000)) };
    QVERIFY2(std::abs(subGainDb) < 0.5, qPrintable(QString::number(subGainDb)));
}

void CompressorVcaTest::test_stereoLink_unlinked_shouldCompressChannelsIndependently()
{
    const size_t frames { 48000 };
    std::vector<double> stereo(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double s { std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(i) / Rate) };
        stereo[i * 2] = 0.5 * s;
        stereo[i * 2 + 1] = 0.01 * s;
    }

    auto linked { makeCompressor(-28.0, CompressorVca::Ratio::FourToOne) };
    const auto defaultLink { linked->parameter(C::xmlKeyStereoLink().toStdString()) };
    QVERIFY(defaultLink.has_value());
    QCOMPARE(defaultLink->get().value(), 1.0f);

    process(*linked, stereo);
    QVERIFY(linked->reductionDbL() < -10.0f);
    QVERIFY(std::abs(linked->reductionDbL() - linked->reductionDbR()) < 1.0e-6f);

    auto unlinked { makeCompressor(-28.0, CompressorVca::Ratio::FourToOne) };
    setParameter(*unlinked, C::xmlKeyStereoLink(), 0.0f);
    const auto unlinkedOut { process(*unlinked, stereo) };

    QVERIFY(unlinked->reductionDbL() < -10.0f);
    QVERIFY(std::abs(unlinked->reductionDbR()) < 0.05f);

    double rInRms { 0.0 };
    double rOutRms { 0.0 };
    for (size_t i = 24000; i < frames; i++) {
        rInRms += stereo[i * 2 + 1] * stereo[i * 2 + 1];
        rOutRms += unlinkedOut[i * 2 + 1] * unlinkedOut[i * 2 + 1];
    }
    const double rChangeDb { db(std::sqrt(rOutRms / 24000.0) / std::sqrt(rInRms / 24000.0)) };
    QVERIFY2(std::abs(rChangeDb) < 0.3, qPrintable(QString::number(rChangeDb)));
}

void CompressorVcaTest::test_drive_zeroShouldStayCleanAndRaisedShouldAddHarmonics()
{
    auto clean { makeCompressor(0.0, CompressorVca::Ratio::FourToOne) };
    setParameter(*clean, C::xmlKeyDrive(), 0.0f);
    const auto cleanOut { process(*clean, sine(1000.0, 0.4, 48000), 48000, 4) };
    const auto [cleanH2, cleanH3] { harmonicDb(cleanOut, 24000, 1000.0) };
    QVERIFY2(cleanH2 < -100.0 && cleanH3 < -100.0, qPrintable(QString { "clean=(%1,%2)" }.arg(cleanH2).arg(cleanH3)));

    auto driven { makeCompressor(-12.0, CompressorVca::Ratio::FourToOne) };
    setParameter(*driven, C::xmlKeyDrive(), 1.0f);
    setParameter(*driven, C::xmlKeyMakeup(), CompressorVca::makeupPosition(6.0));
    const auto drivenOut { process(*driven, sine(1000.0, 0.4, 48000), 48000, 4) };
    const auto [drivenH2, drivenH3] { harmonicDb(drivenOut, 24000, 1000.0) };
    QVERIFY2(drivenH2 > -45.0, qPrintable(QString::number(drivenH2)));
    QVERIFY2(drivenH3 > -35.0, qPrintable(QString::number(drivenH3)));

    // DC blocker removes even-harmonic DC offset
    double sum { 0.0 };
    for (size_t i = 24000; i < drivenOut.size() / 2; i++) {
        sum += drivenOut[i * 2];
    }
    QVERIFY(std::abs(sum / 24000.0) < 1.0e-4);

    // 4x oversampling suppresses 15 kHz 3rd-harmonic alias at 3 kHz compared to 1x
    const auto measureAlias3k = [](uint8_t factor) {
        auto effect { makeCompressor(-12.0, CompressorVca::Ratio::TenToOne) };
        setParameter(*effect, C::xmlKeyDrive(), 1.0f);
        setParameter(*effect, C::xmlKeyMakeup(), CompressorVca::makeupPosition(12.0));
        const auto out { process(*effect, sine(15000.0, 0.4, 48000), 48000, factor) };
        double reFund { 0.0 }, imFund { 0.0 }, reAlias { 0.0 }, imAlias { 0.0 };
        for (size_t i = 24000; i < 48000; i++) {
            const double pFund { 2.0 * std::numbers::pi * 15000.0 * static_cast<double>(i) / 48000.0 };
            const double pAlias { 2.0 * std::numbers::pi * 3000.0 * static_cast<double>(i) / 48000.0 };
            reFund += out[i * 2] * std::cos(pFund);
            imFund += out[i * 2] * std::sin(pFund);
            reAlias += out[i * 2] * std::cos(pAlias);
            imAlias += out[i * 2] * std::sin(pAlias);
        }
        return db(std::hypot(reAlias, imAlias) / std::hypot(reFund, imFund));
    };
    const double alias1x { measureAlias3k(1) };
    const double alias4x { measureAlias3k(4) };
    QVERIFY2(alias4x < alias1x - 20.0, qPrintable(QString { "1x=%1 4x=%2" }.arg(alias1x).arg(alias4x)));
}

void CompressorVcaTest::test_mix_zeroAndParallel_andOversampledPhaseCoherence()
{
    auto effect { makeCompressor(-30.0, CompressorVca::Ratio::TenToOne) };
    setParameter(*effect, C::xmlKeyMix(), 0.0f);
    const auto input { sine(1000.0, DeviceLevel, 4800) };
    QCOMPARE(process(*effect, input, 48000, 1), input);

    // Parallel Mix=0.5 under 4x oversampling must remain phase-aligned at high frequencies (no comb notch)
    for (const double hz : { 8000.0, 14000.0 }) {
        auto halfMix { makeCompressor(0.0, CompressorVca::Ratio::FourToOne) };
        setParameter(*halfMix, C::xmlKeyDrive(), 0.0f);
        setParameter(*halfMix, C::xmlKeyMix(), 0.5f);
        const auto highTone { sine(hz, DeviceLevel, 24000) };
        const double halfRms { rms(process(*halfMix, highTone, 48000, 4), 12000) };
        const double diffDb { db(halfRms / rms(highTone, 12000)) };
        QVERIFY2(std::abs(diffDb) < 0.2, qPrintable(QString { "hz=%1 diffDb=%2" }.arg(hz).arg(diffDb)));
    }
}

void CompressorVcaTest::test_isSettled_andReset_shouldSettleAndRenderIdentically()
{
    auto effect { makeCompressor(-24.0, CompressorVca::Ratio::FourToOne) };
    QVERIFY(effect->isSettled());
    const auto input { sine(1000.0, 0.25, 24000) };
    const auto firstRender { process(*effect, input, 48000, 2) };
    QVERIFY(!effect->isSettled());

    process(*effect, std::vector<double>(static_cast<size_t>(Rate) * 2 * 12, 0.0), 48000, 2);
    QVERIFY(effect->isSettled());

    effect->reset();
    QVERIFY(effect->isSettled());
    const auto secondRender { process(*effect, input, 48000, 2) };
    QCOMPARE(secondRender, firstRender);
}

void CompressorVcaTest::test_factoryPresets_shouldBeUniqueAlphabeticalAndRenderCleanly()
{
    CompressorVca effect;
    effect.setSampleRate(Rate);
    const auto & presets { effect.factoryPresets() };
    QVERIFY(presets.size() >= 6);
    QCOMPARE(presets.front().name, std::string { "Init" });

    std::set<std::string> names;
    const auto input { sine(1000.0, 0.16, 24000) };
    for (size_t i = 0; i < presets.size(); i++) {
        QVERIFY2(names.insert(presets[i].name).second, presets[i].name.c_str());
        if (i > 1) {
            QVERIFY2(presets[i - 1].name < presets[i].name, presets[i].name.c_str());
        }
        for (const auto & [k, v] : presets[i].parameters) {
            QVERIFY2(effect.parameter(k).has_value(), k.c_str());
            QVERIFY(std::isfinite(v));
        }
        QVERIFY(effect.applyFactoryPreset(i));
        effect.reset();
        const auto out { process(effect, input, 48000, 2) };
        for (const double s : out) {
            QVERIFY(std::isfinite(s));
        }
    }
}

void CompressorVcaTest::test_averageReductionDb_steadyTone_shouldMatchTheReductionAndHoldInSilence()
{
    const auto compressor { makeCompressor(-40.0) };
    auto & effect { *compressor };
    // A 1 kHz tone through the block path; returns the output's level against the input's over the
    // last half second, in dB
    const auto runTone = [&effect](double amplitude, double seconds) {
        constexpr uint32_t blockFrames { 512 };
        const auto blockCount { static_cast<size_t>(seconds * Rate) / blockFrames };
        const size_t measureFrom { blockCount * blockFrames - static_cast<size_t>(Rate / 2) };
        std::vector<double> buffer(blockFrames * 2);
        double inputSum { 0.0 };
        double outputSum { 0.0 };
        for (size_t block = 0; block < blockCount; block++) {
            const size_t first { block * blockFrames };
            for (uint32_t i = 0; i < blockFrames; i++) {
                const double sample { amplitude * std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(first + i) / Rate) };
                buffer[i * 2] = buffer[i * 2 + 1] = sample;
                inputSum += first + i >= measureFrom ? sample * sample : 0.0;
            }
            AudioContext context { std::span(buffer.data(), buffer.size()), blockFrames, static_cast<uint32_t>(Rate) };
            effect.process(context);
            for (uint32_t i = 0; i < blockFrames; i++) {
                outputSum += first + i >= measureFrom ? buffer[i * 2] * buffer[i * 2] : 0.0;
            }
        }
        return inputSum > 0.0 ? 10.0 * std::log10(outputSum / inputSum) : 0.0;
    };

    runTone(DeviceLevel, 2.0);
    const float averageDb { effect.averageReductionDb() };
    QVERIFY2(averageDb < -3.0f, qPrintable(QString::number(averageDb)));
    QVERIFY2(std::abs(averageDb - effect.reductionDb()) < 1.0f, qPrintable(QString::number(averageDb) + " " + QString::number(effect.reductionDb())));

    // The release after the music stops is not what the makeup has to put back
    runTone(0.0, 2.0);
    QCOMPARE(effect.averageReductionDb(), averageDb);
}

void CompressorVcaTest::test_makeupMatchPosition_shouldPutTheAverageReductionBack()
{
    const auto compressor { makeCompressor(-40.0) };
    auto & effect { *compressor };
    // A 1 kHz tone through the block path; returns the output's level against the input's over the
    // last half second, in dB
    const auto runTone = [&effect](double amplitude, double seconds) {
        constexpr uint32_t blockFrames { 512 };
        const auto blockCount { static_cast<size_t>(seconds * Rate) / blockFrames };
        const size_t measureFrom { blockCount * blockFrames - static_cast<size_t>(Rate / 2) };
        std::vector<double> buffer(blockFrames * 2);
        double inputSum { 0.0 };
        double outputSum { 0.0 };
        for (size_t block = 0; block < blockCount; block++) {
            const size_t first { block * blockFrames };
            for (uint32_t i = 0; i < blockFrames; i++) {
                const double sample { amplitude * std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(first + i) / Rate) };
                buffer[i * 2] = buffer[i * 2 + 1] = sample;
                inputSum += first + i >= measureFrom ? sample * sample : 0.0;
            }
            AudioContext context { std::span(buffer.data(), buffer.size()), blockFrames, static_cast<uint32_t>(Rate) };
            effect.process(context);
            for (uint32_t i = 0; i < blockFrames; i++) {
                outputSum += first + i >= measureFrom ? buffer[i * 2] * buffer[i * 2] : 0.0;
            }
        }
        return inputSum > 0.0 ? 10.0 * std::log10(outputSum / inputSum) : 0.0;
    };

    const double beforeDb { runTone(DeviceLevel, 2.0) };
    QVERIFY2(std::abs(beforeDb) > 2.0, qPrintable(QString::number(beforeDb)));
    setParameter(effect, C::xmlKeyMakeup(), effect.makeupMatchPosition());
    const double afterDb { runTone(DeviceLevel, 2.0) };
    QVERIFY2(std::abs(afterDb) < 0.5, qPrintable(QString::number(afterDb)));
}

void CompressorVcaTest::test_dialogModel_matchMakeup_shouldSetTheMakeupToTheMatch()
{
    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(CompressorVca::typeIdString()));
    CompressorVcaDialogModel model;
    model.setRack(&controller);
    model.setEffectIndex(0);

    const auto effect { std::dynamic_pointer_cast<CompressorVca>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(effect);
    effect->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString())->get().update(CompressorVca::thresholdPosition(-40.0));
    effect->sync();
    effect->setSampleRate(48000.0);
    std::vector<double> buffer(512 * 2);
    for (uint32_t block = 0; block < 200; block++) {
        for (uint32_t i = 0; i < 512; i++) {
            buffer[i * 2] = buffer[i * 2 + 1] = 0.05 * std::sin(2.0 * std::numbers::pi * 1000.0 * (block * 512 + i) / 48000.0);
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

NOTEAHEAD_GUILESS_TEST_MAIN(compressor_vca_test, noteahead::CompressorVcaTest)
