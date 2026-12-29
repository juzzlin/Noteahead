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

#include "magic_master_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/svf_filter.hpp"
#include "../../../../../domain/utility/loudness_analyzer.hpp"
#include "../../../../../domain/utility/mix_advisor.hpp"
#include "../../../../../domain/utility/spectrum_analyzer.hpp"
#include "../../magic_master.hpp"
#include "../../magic_master_calibrator.hpp"
#include "../../magic_master_keys.hpp"
#include "../../magic_master_profile_learner.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <numbers>
#include <random>
#include <set>
#include <span>
#include <vector>

namespace noteahead {

namespace {

constexpr double Rate { 48000.0 };
namespace C = Constants::NahdXml;

void setParam(MagicMaster & mm, const QString & key, float value)
{
    if (const auto p { mm.parameter(key.toStdString()) }; p) {
        p->get().setValue(value);
    }
    mm.sync();
}

void disableAllStages(MagicMaster & mm)
{
    setParam(mm, C::xmlKeySubCleanEnabled(), 0.0f);
    setParam(mm, C::xmlKeyEqEnabled(), 0.0f);
    setParam(mm, C::xmlKeyMultibandEnabled(), 0.0f);
    setParam(mm, C::xmlKeyStereoEnabled(), 0.0f);
    setParam(mm, C::xmlKeyClipperEnabled(), 0.0f);
    setParam(mm, C::xmlKeyLimiterEnabled(), 0.0f);
}

std::vector<double> makeEdmSignal(size_t frames, double amplitude)
{
    std::vector<double> buf(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double bass { std::sin(2.0 * std::numbers::pi * 55.0 * t) };
        const double lead { 0.45 * std::sin(2.0 * std::numbers::pi * 440.0 * t) + 0.25 * std::sin(2.0 * std::numbers::pi * 2200.0 * t) };
        // Beat transient every 0.5s (120 BPM)
        const double beatPhase { std::fmod(t, 0.5) };
        const double kickEnv { std::exp(-beatPhase * 28.0) };
        const double kick { 0.7 * kickEnv * std::sin(2.0 * std::numbers::pi * (50.0 + 120.0 * kickEnv) * beatPhase) };
        buf[i * 2] = amplitude * (bass + lead + kick);
        buf[i * 2 + 1] = amplitude * (bass + 0.9 * lead + kick + 0.1 * std::cos(2.0 * std::numbers::pi * 660.0 * t));
    }
    return buf;
}

double toneMagnitudeAt(std::span<const double> stereo, size_t startFrame, size_t frameCount, double hz)
{
    double sumCos { 0.0 };
    double sumSin { 0.0 };
    const double w { 2.0 * std::numbers::pi * hz / Rate };
    for (size_t i = 0; i < frameCount; i++) {
        const double mono { 0.5 * (stereo[(startFrame + i) * 2] + stereo[(startFrame + i) * 2 + 1]) };
        sumCos += mono * std::cos(w * static_cast<double>(i));
        sumSin += mono * std::sin(w * static_cast<double>(i));
    }
    return 2.0 * std::hypot(sumCos, sumSin) / static_cast<double>(frameCount);
}

size_t presetIndexByName(const MagicMaster & mm, const std::string & name)
{
    const auto & presets { mm.factoryPresets() };
    for (size_t i = 0; i < presets.size(); i++) {
        if (presets[i].name == name) {
            return i;
        }
    }
    return presets.size();
}

} // namespace

void MagicMasterTest::test_allOff_shouldPassAudioThroughUntouched()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);

    QCOMPARE(mm.latencyFrames(Rate), size_t { 0 });

    const size_t frames { 1024 };
    auto input { makeEdmSignal(frames, 0.4) };
    auto output { input };
    AudioContext ctx { .buffer = output, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(ctx);

    for (size_t i = 0; i < output.size(); i++) {
        QVERIFY(std::abs(output[i] - input[i]) < 1.0e-12);
    }
}

void MagicMasterTest::test_latencyFrames_shouldMatchImpulseResponseForAllCombos()
{
    const auto measureImpulseIndex = [](bool clipperOn, bool limiterOn) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeyClipperEnabled(), clipperOn ? 1.0f : 0.0f);
        setParam(mm, C::xmlKeyLimiterEnabled(), limiterOn ? 1.0f : 0.0f);

        const size_t reportedLatency { mm.latencyFrames(Rate) };
        const size_t totalFrames { reportedLatency + 128 };
        std::vector<double> buf(totalFrames * 2, 0.0);
        buf[0] = 0.25;
        buf[1] = 0.25;
        AudioContext ctx { .buffer = buf, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);

        size_t maxIdx { 0 };
        double maxVal { 0.0 };
        for (size_t i = 0; i < totalFrames; i++) {
            if (std::abs(buf[i * 2]) > maxVal) {
                maxVal = std::abs(buf[i * 2]);
                maxIdx = i;
            }
        }
        return std::pair<size_t, size_t> { maxIdx, reportedLatency };
    };

    const auto neither { measureImpulseIndex(false, false) };
    QCOMPARE(neither.second, size_t { 0 });
    QCOMPARE(neither.first, neither.second);

    const auto clipperOnly { measureImpulseIndex(true, false) };
    QCOMPARE(clipperOnly.second, MagicMaster::ClipperOversampleLatencyFrames);
    QCOMPARE(clipperOnly.first, clipperOnly.second);

    const auto limiterOnly { measureImpulseIndex(false, true) };
    QCOMPARE(limiterOnly.second, TruePeakLimiterCore::latencyFramesFor(Rate, 4.0));
    QCOMPARE(limiterOnly.first, limiterOnly.second);

    const auto both { measureImpulseIndex(true, true) };
    QCOMPARE(both.second, MagicMaster::ClipperOversampleLatencyFrames + TruePeakLimiterCore::latencyFramesFor(Rate, 4.0));
    QCOMPARE(both.first, both.second);
}

void MagicMasterTest::test_subCleanStage_shouldFilterSubsonicAndMonoLowEnd()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);
    setParam(mm, C::xmlKeySubCleanEnabled(), 1.0f);

    // 1. Subsonic 16 Hz stereo opposite-phase + DC offset should be heavily attenuated & monoed
    const size_t frames { 48000 };
    std::vector<double> subDiff(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double s { 0.4 * std::sin(2.0 * std::numbers::pi * 16.0 * static_cast<double>(i) / Rate) };
        subDiff[i * 2] = 0.2 + s;
        subDiff[i * 2 + 1] = 0.2 - s;
    }
    AudioContext ctx { .buffer = subDiff, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(ctx);

    double tailPeak { 0.0 };
    for (size_t i = frames / 2; i < frames; i++) {
        tailPeak = std::max(tailPeak, std::max(std::abs(subDiff[i * 2]), std::abs(subDiff[i * 2 + 1])));
    }
    QVERIFY2(tailPeak < 0.04, qPrintable(QString { "16 Hz + DC tailPeak=%1" }.arg(tailPeak)));

    // 2. 60 Hz opposite-phase stereo must collapse to mono (< 1e-4), while 600 Hz stereo diff survives
    mm.reset();
    std::vector<double> lowMidDiff(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double lo { 0.3 * std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / Rate) };
        lowMidDiff[i * 2] = lo;
        lowMidDiff[i * 2 + 1] = -lo;
    }
    AudioContext ctx2 { .buffer = lowMidDiff, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(ctx2);

    double lowTailRms { 0.0 };
    for (size_t i = frames / 2; i < frames; i++) {
        lowTailRms += lowMidDiff[i * 2] * lowMidDiff[i * 2];
    }
    lowTailRms = std::sqrt(lowTailRms / static_cast<double>(frames / 2));
    QVERIFY2(lowTailRms < 0.02, qPrintable(QString { "60 Hz mono collapsed RMS=%1" }.arg(lowTailRms)));
}

void MagicMasterTest::test_autoEqStage_shouldVisiblyShapeTiltedMixAndBypassCleanly()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);
    setParam(mm, C::xmlKeyEqEnabled(), 1.0f);

    // Construct a tilted, relatively quiet (~-20 dBFS) 7-band test mix heavy at 200 Hz (low-mid) & 13 kHz (air), light at 40 Hz (sub)
    const size_t totalFrames { static_cast<size_t>(Rate * 2.5) };
    std::vector<double> tilted(totalFrames * 2, 0.0);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s {
            0.015 * std::sin(2.0 * std::numbers::pi * 40.0 * t)
            + 0.030 * std::sin(2.0 * std::numbers::pi * 85.0 * t)
            + 0.140 * std::sin(2.0 * std::numbers::pi * 200.0 * t)
            + 0.035 * std::sin(2.0 * std::numbers::pi * 500.0 * t)
            + 0.030 * std::sin(2.0 * std::numbers::pi * 1400.0 * t)
            + 0.025 * std::sin(2.0 * std::numbers::pi * 4800.0 * t)
            + 0.090 * std::sin(2.0 * std::numbers::pi * 13000.0 * t)
        };
        tilted[i * 2] = s;
        tilted[i * 2 + 1] = s;
    }

    auto processed { tilted };
    for (size_t pos = 0; pos < totalFrames; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
        AudioContext ctx { .buffer = std::span<double> { processed.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }

    // Detectors should measure tilted 7-band spectrum accurately and react without stalling at zero-crossings
    QVERIFY2(std::abs(mm.autoEqMaxMoveDb()) > 1.0f, qPrintable(QString { "autoEqMaxMoveDb=%1" }.arg(mm.autoEqMaxMoveDb())));
    QVERIFY2(mm.autoEqBandDb(0) > 1.0f, qPrintable(QString { "band0(40Hz)=%1" }.arg(mm.autoEqBandDb(0))));
    QVERIFY2(mm.autoEqBandDb(2) < -1.0f, qPrintable(QString { "band2(200Hz)=%1" }.arg(mm.autoEqBandDb(2))));
    QVERIFY2(mm.autoEqBandDb(6) < -1.0f, qPrintable(QString { "band6(13kHz)=%1" }.arg(mm.autoEqBandDb(6))));

    // Switching EQ profile visibly alters target contour moves on an unclamped mix
    std::vector<double> balanced(totalFrames * 2, 0.0);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s {
            0.080 * std::sin(2.0 * std::numbers::pi * 40.0 * t)
            + 0.055 * std::sin(2.0 * std::numbers::pi * 85.0 * t)
            + 0.050 * std::sin(2.0 * std::numbers::pi * 200.0 * t)
            + 0.050 * std::sin(2.0 * std::numbers::pi * 500.0 * t)
            + 0.050 * std::sin(2.0 * std::numbers::pi * 1400.0 * t)
            + 0.050 * std::sin(2.0 * std::numbers::pi * 4800.0 * t)
            + 0.055 * std::sin(2.0 * std::numbers::pi * 13000.0 * t)
        };
        balanced[i * 2] = s;
        balanced[i * 2 + 1] = s;
    }

    mm.reset();
    setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::FlatPink));
    auto flatRun { balanced };
    for (size_t pos = 0; pos < totalFrames; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
        AudioContext ctx { .buffer = std::span<double> { flatRun.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }
    const float flatSub { mm.autoEqBandDb(0) };

    mm.reset();
    setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::ClubBass));
    auto clubRun { balanced };
    for (size_t pos = 0; pos < totalFrames; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
        AudioContext ctx { .buffer = std::span<double> { clubRun.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }
    const float clubSub { mm.autoEqBandDb(0) };
    QVERIFY2(clubSub > flatSub + 1.0f, qPrintable(QString { "clubSub=%1 flatSub=%2" }.arg(clubSub).arg(flatSub)));

    // Audible difference in processed tail relative to input
    double diffRms { 0.0 };
    for (size_t i = totalFrames / 2; i < totalFrames; i++) {
        const double d { processed[i * 2] - tilted[i * 2] };
        diffRms += d * d;
    }
    diffRms = std::sqrt(diffRms / static_cast<double>(totalFrames / 2));
    QVERIFY2(diffRms > 0.01, qPrintable(QString { "eq diffRms=%1" }.arg(diffRms)));

    // Disabling Stage 2 clears all 7 EQ band readouts and bypasses audio untouched
    setParam(mm, C::xmlKeyEqEnabled(), 0.0f);
    std::vector<double> bypassed(512 * 2, 0.0);
    std::copy_n(tilted.begin(), bypassed.size(), bypassed.begin());
    AudioContext bypassCtx { .buffer = bypassed, .frameCount = 512, .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(bypassCtx);

    QCOMPARE(mm.autoEqMaxMoveDb(), 0.0f);
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QCOMPARE(mm.autoEqBandDb(static_cast<int>(b)), 0.0f);
    }
    for (size_t i = 0; i < bypassed.size(); i++) {
        QVERIFY(std::abs(bypassed[i] - tilted[i]) < 1.0e-12);
    }
}

void MagicMasterTest::test_multibandStage_shouldPassQuietSignalAndCompressHotSignal()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);
    setParam(mm, C::xmlKeyMultibandEnabled(), 1.0f);

    // Quiet -30 dBFS 200 Hz sine must pass through cleanly without muting or gain blow-up
    const size_t quietFrames { 4096 };
    std::vector<double> quiet(quietFrames * 2, 0.0);
    for (size_t i = 0; i < quietFrames; i++) {
        const double s { 0.0316 * std::sin(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / Rate) };
        quiet[i * 2] = s;
        quiet[i * 2 + 1] = s;
    }
    const auto quietIn { quiet };
    AudioContext quietCtx { .buffer = quiet, .frameCount = static_cast<uint32_t>(quietFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(quietCtx);

    double inRms { 0.0 };
    double outRms { 0.0 };
    for (size_t i = quietFrames / 2; i < quietFrames; i++) {
        inRms += quietIn[i * 2] * quietIn[i * 2];
        outRms += quiet[i * 2] * quiet[i * 2];
    }
    inRms = std::sqrt(inRms / static_cast<double>(quietFrames / 2));
    outRms = std::sqrt(outRms / static_cast<double>(quietFrames / 2));
    QVERIFY2(outRms > inRms * 0.8 && outRms < inRms * 1.4, qPrintable(QString { "inRms=%1 outRms=%2" }.arg(inRms).arg(outRms)));

    // Hot EDM signal (-3 dBFS peak) should trigger finite negative multiband gain reduction
    mm.reset();
    const size_t hotFrames { 16384 };
    auto hot { makeEdmSignal(hotFrames, 0.45) };
    AudioContext hotCtx { .buffer = hot, .frameCount = static_cast<uint32_t>(hotFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(hotCtx);

    for (double sample : hot) {
        QVERIFY(std::isfinite(sample));
        QVERIFY(std::abs(sample) < 4.0);
    }
    const float minGr { std::min({ mm.multibandReductionDb(0), mm.multibandReductionDb(1), mm.multibandReductionDb(2) }) };
    QVERIFY2(minGr < -0.2f, qPrintable(QString { "minMbGr=%1" }.arg(minGr)));
}

void MagicMasterTest::test_multibandStage_shouldPreserveChorusDynamicsAfterQuietVerse()
{
    const size_t verseFrames { static_cast<size_t>(Rate * 8.0) };
    const size_t chorusFrames { static_cast<size_t>(Rate * 4.0) };
    const size_t totalFrames { verseFrames + chorusFrames };

    const auto verse { makeEdmSignal(verseFrames, 0.06) };
    const auto chorus { makeEdmSignal(chorusFrames, 0.24) };
    std::vector<double> song(totalFrames * 2, 0.0);
    std::copy(verse.begin(), verse.end(), song.begin());
    std::copy(chorus.begin(), chorus.end(), song.begin() + static_cast<std::ptrdiff_t>(verseFrames * 2));

    std::vector<float> floatSong(song.size(), 0.0f);
    for (size_t i = 0; i < song.size(); i++) {
        floatSong[i] = static_cast<float>(song[i]);
    }

    const auto measureLiftDb = [&](std::span<const double> buf) {
        const auto rmsRange = [&](size_t startFrame, size_t endFrame) {
            double sq { 0.0 };
            for (size_t f = startFrame; f < endFrame; f++) {
                sq += 0.5 * (buf[f * 2] * buf[f * 2] + buf[f * 2 + 1] * buf[f * 2 + 1]);
            }
            return std::sqrt(sq / static_cast<double>(endFrame - startFrame));
        };
        const double vRms { rmsRange(verseFrames / 4, verseFrames * 3 / 4) };
        const double cRms { rmsRange(verseFrames + chorusFrames / 4, totalFrames) };
        return 20.0 * std::log10(cRms / std::max(1.0e-12, vRms));
    };

    const double inputLiftDb { measureLiftDb(song) };
    QVERIFY(inputLiftDb > 11.5);

    const auto runScenario = [&](bool calibrated, float & outMinChorusGr, double & outLiftDb) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeyMultibandEnabled(), 1.0f);
        // Aggressive -10 dB threshold / -1 dB ceiling -> max multiband boost drive
        setParam(mm, C::xmlKeyThreshold(), 14.0f / 24.0f);
        setParam(mm, C::xmlKeyCeiling(), 5.0f / 6.0f);

        if (calibrated) {
            const auto cal { mm.calibrateFromStereo(floatSong, static_cast<uint32_t>(Rate)) };
            QVERIFY(cal.valid);
            mm.setCalibration(cal);
            mm.reset();
        }

        auto processed { song };
        outMinChorusGr = 0.0f;
        for (size_t pos = 0; pos < totalFrames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { processed.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
            if (pos >= verseFrames) {
                const float blockMinGr { std::min({ mm.multibandReductionDb(0), mm.multibandReductionDb(1), mm.multibandReductionDb(2) }) };
                outMinChorusGr = std::min(outMinChorusGr, blockMinGr);
            }
        }
        outLiftDb = measureLiftDb(processed);
    };

    float calMinGr { 0.0f };
    double calLiftDb { 0.0 };
    runScenario(true, calMinGr, calLiftDb);
    QVERIFY2(calMinGr < -0.3f && calMinGr > -3.05f, qPrintable(QString { "calibrated minChorusGr=%1" }.arg(calMinGr)));
    QVERIFY2(calLiftDb > 9.5, qPrintable(QString { "calibrated liftDb=%1 (input=%2)" }.arg(calLiftDb).arg(inputLiftDb)));

    float liveMinGr { 0.0f };
    double liveLiftDb { 0.0 };
    runScenario(false, liveMinGr, liveLiftDb);
    QVERIFY2(liveMinGr < -0.2f && liveMinGr > -3.05f, qPrintable(QString { "live minChorusGr=%1" }.arg(liveMinGr)));
    QVERIFY2(liveLiftDb > 9.5, qPrintable(QString { "live liftDb=%1 (input=%2)" }.arg(liveLiftDb).arg(inputLiftDb)));
}

void MagicMasterTest::test_multibandBeforeAutoEq_shouldStayIndependentOfAutoEqAndPreserveTilt()
{
    const size_t totalFrames { static_cast<size_t>(Rate * 4.0) };
    const size_t tailStartFrame { static_cast<size_t>(Rate * 1.5) };
    std::mt19937 rng { 42 };
    std::uniform_real_distribution<double> dist { -1.0, 1.0 };
    std::array<double, 7> bL {};
    std::array<double, 7> bR {};
    double lp1L { 0.0 };
    double lp1R { 0.0 };
    double lp2L { 0.0 };
    double lp2R { 0.0 };
    const double a1 { 1.0 - std::exp(-2.0 * std::numbers::pi * 5500.0 / Rate) };
    const double a2 { 1.0 - std::exp(-2.0 * std::numbers::pi * 10000.0 / Rate) };
    std::vector<double> input(totalFrames * 2, 0.0);
    for (size_t i = 0; i < totalFrames; i++) {
        const auto pink = [](double w, std::array<double, 7> & b) {
            b[0] = 0.99886 * b[0] + w * 0.0555179;
            b[1] = 0.99332 * b[1] + w * 0.0750759;
            b[2] = 0.96900 * b[2] + w * 0.1538520;
            b[3] = 0.86650 * b[3] + w * 0.3104856;
            b[4] = 0.55000 * b[4] + w * 0.5329522;
            b[5] = -0.7616 * b[5] - w * 0.0168980;
            const double out { b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362 };
            b[6] = w * 0.115926;
            return out * 0.035;
        };
        const double wC { dist(rng) };
        const double wS { dist(rng) };
        const double pL { pink(0.8 * wC + 0.6 * wS, bL) };
        const double pR { pink(0.8 * wC - 0.6 * wS, bR) };
        lp1L += a1 * (pL - lp1L);
        lp1R += a1 * (pR - lp1R);
        lp2L += a2 * (lp1L - lp2L);
        lp2R += a2 * (lp1R - lp2R);

        const double t { static_cast<double>(i) / Rate };
        const double beat { std::fmod(t, 60.0 / 128.0) };
        const double kick { 0.16 * std::exp(-beat * 20.0) * std::sin(2.0 * std::numbers::pi * (48.0 + 110.0 * std::exp(-beat * 35.0)) * beat) };
        const double sub { 0.08 * std::sin(2.0 * std::numbers::pi * 55.0 * t) };
        input[i * 2] = lp2L + kick + sub;
        input[i * 2 + 1] = lp2R + kick + sub;
    }

    std::vector<float> inputFloats(input.size());
    for (size_t i = 0; i < input.size(); i++) {
        inputFloats[i] = static_cast<float>(input[i]);
    }

    const auto runConfigured = [&](bool eqOn, std::array<float, 3> & outMbGr) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeySubCleanEnabled(), 1.0f);
        setParam(mm, C::xmlKeyMultibandEnabled(), 1.0f);
        setParam(mm, C::xmlKeyEqEnabled(), eqOn ? 1.0f : 0.0f);
        mm.setCalibration(mm.calibrateFromStereo(inputFloats, static_cast<uint32_t>(Rate)));

        auto processed { input };
        for (size_t pos = 0; pos < totalFrames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { processed.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }
        outMbGr = { mm.multibandReductionDb(0), mm.multibandReductionDb(1), mm.multibandReductionDb(2) };

        std::vector<float> tailFloats((totalFrames - tailStartFrame) * 2);
        for (size_t i = 0; i < tailFloats.size(); i++) {
            tailFloats[i] = static_cast<float>(processed[tailStartFrame * 2 + i]);
        }
        SpectrumAnalyzer sa { Rate, 2 };
        sa.process(tailFloats.data(), tailFloats.size());
        return sa.calculate();
    };

    const auto subCleanOnlySpec = [&] {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeySubCleanEnabled(), 1.0f);
        auto processed { input };
        for (size_t pos = 0; pos < totalFrames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { processed.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }
        std::vector<float> tailFloats((totalFrames - tailStartFrame) * 2);
        for (size_t i = 0; i < tailFloats.size(); i++) {
            tailFloats[i] = static_cast<float>(processed[tailStartFrame * 2 + i]);
        }
        SpectrumAnalyzer sa { Rate, 2 };
        sa.process(tailFloats.data(), tailFloats.size());
        return sa.calculate();
    }();

    std::array<float, 3> grEqOn {};
    std::array<float, 3> grEqOff {};
    std::ignore = runConfigured(true, grEqOn);
    const auto mbOnlySpec { runConfigured(false, grEqOff) };

    for (size_t b = 0; b < 3; b++) {
        QVERIFY2(std::abs(grEqOn[b] - grEqOff[b]) < 1.0e-5f,
                 qPrintable(QString { "band %1 eqOnGr=%2 eqOffGr=%3" }.arg(b).arg(grEqOn[b]).arg(grEqOff[b])));
    }

    const float tiltIn { MixAdvisor::fitTiltDbPerOctave(subCleanOnlySpec.bands) };
    const float tiltOut { MixAdvisor::fitTiltDbPerOctave(mbOnlySpec.bands) };
    QVERIFY2(std::abs(tiltOut - tiltIn) < 0.25f, qPrintable(QString { "tiltIn=%1 tiltOut=%2" }.arg(tiltIn).arg(tiltOut)));
    QVERIFY2(mbOnlySpec.bassDb > subCleanOnlySpec.bassDb - 0.8f,
             qPrintable(QString { "bassIn=%1 bassOut=%2" }.arg(subCleanOnlySpec.bassDb).arg(mbOnlySpec.bassDb)));
}

void MagicMasterTest::test_boostingLimiter_shouldHoldFixedBoostAndRespectTruePeakCeiling()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    // Default Threshold -6.0 dB, Ceiling -1.2 dBTP -> +4.8 dB fixed boost, all 6 stages enabled
    const size_t totalFrames { static_cast<size_t>(Rate * 4) };
    auto runSignal { makeEdmSignal(totalFrames, 0.14) };

    for (size_t pos = 0; pos < totalFrames; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
        AudioContext ctx { .buffer = std::span<double> { runSignal.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }

    QVERIFY2(std::abs(mm.limiterBoostDb() - 4.8f) < 0.05f, qPrintable(QString { "default boost=%1" }.arg(mm.limiterBoostDb())));
    const float defaultLufs { mm.integratedLufs() };
    QVERIFY2(defaultLufs > -22.0f && defaultLufs < -2.0f, qPrintable(QString { "default integratedLufs=%1" }.arg(defaultLufs)));

    // Silence must NOT cause gain boost to wander upward
    std::vector<double> silence(static_cast<size_t>(Rate * 2) * 2, 0.0);
    for (size_t pos = 0; pos < silence.size() / 2; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, silence.size() / 2 - pos)) };
        AudioContext ctx { .buffer = std::span<double> { silence.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }
    QVERIFY2(std::abs(mm.limiterBoostDb() - 4.8f) < 0.05f, qPrintable(QString { "post-silence boost=%1" }.arg(mm.limiterBoostDb())));

    // Lowering Threshold to -12.0 dB at -1.0 dBTP Ceiling raises fixed boost to +11.0 dB and increases output LUFS while holding ceiling
    mm.reset();
    setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-12.0));
    setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.0));
    auto hotRun { makeEdmSignal(totalFrames, 0.14) };
    for (size_t pos = 0; pos < totalFrames; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
        AudioContext ctx { .buffer = std::span<double> { hotRun.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }

    QVERIFY2(std::abs(mm.limiterBoostDb() - 11.0f) < 0.05f, qPrintable(QString { "pushed boost=%1" }.arg(mm.limiterBoostDb())));
    QVERIFY2(mm.integratedLufs() > defaultLufs + 3.0f, qPrintable(QString { "pushed=%1 default=%2" }.arg(mm.integratedLufs()).arg(defaultLufs)));

    LoudnessAnalyzer analyzer { Rate };
    std::vector<float> floats(totalFrames * 2, 0.0f);
    for (size_t i = 0; i < floats.size(); i++) {
        floats[i] = static_cast<float>(hotRun[i]);
    }
    analyzer.process(floats.data(), floats.size());
    const auto stats { analyzer.calculate() };
    QVERIFY2(stats.truePeak <= -1.0f + 0.05f, qPrintable(QString { "truePeak=%1" }.arg(stats.truePeak)));
}

void MagicMasterTest::test_truePeakToggle_shouldSwitchModeAndSurvivePresets()
{
    MagicMaster mmOn;
    mmOn.setSampleRate(Rate);
    QVERIFY(mmOn.truePeakEnabled());
    disableAllStages(mmOn);
    setParam(mmOn, C::xmlKeyLimiterEnabled(), 1.0f);
    setParam(mmOn, C::xmlKeyTruePeak(), 1.0f);

    MagicMaster mmOff;
    mmOff.setSampleRate(Rate);
    disableAllStages(mmOff);
    setParam(mmOff, C::xmlKeyLimiterEnabled(), 1.0f);
    setParam(mmOff, C::xmlKeyTruePeak(), 0.0f);
    QVERIFY(!mmOff.truePeakEnabled());
    QCOMPARE(mmOff.latencyFrames(Rate), mmOn.latencyFrames(Rate));

    const size_t frames { 24000 };
    std::vector<double> bufOn(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double s { 0.9 * std::sin(2.0 * std::numbers::pi * 0.25 * static_cast<double>(i) + std::numbers::pi * 0.25) };
        bufOn[i * 2] = s;
        bufOn[i * 2 + 1] = -s;
    }
    auto bufOff { bufOn };

    AudioContext ctxOn { .buffer = bufOn, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mmOn.process(ctxOn);

    AudioContext ctxOff { .buffer = bufOff, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mmOff.process(ctxOff);

    const double ceilLin { std::pow(10.0, -1.2 / 20.0) };
    double maxSampleOff { 0.0 };
    std::vector<float> floatsOff(frames * 2, 0.0f);
    for (size_t i = 0; i < frames * 2; i++) {
        maxSampleOff = std::max(maxSampleOff, std::abs(bufOff[i]));
        floatsOff[i] = static_cast<float>(bufOff[i]);
    }
    QVERIFY2(maxSampleOff <= ceilLin + 1.0e-5, qPrintable(QString { "maxSampleOff=%1 ceilLin=%2" }.arg(maxSampleOff).arg(ceilLin)));

    LoudnessAnalyzer analyzer { Rate };
    analyzer.process(floatsOff.data(), floatsOff.size());
    const auto statsOff { analyzer.calculate() };
    QVERIFY2(statsOff.truePeak > -1.2f + 1.0f, qPrintable(QString { "statsOff.truePeak=%1" }.arg(statsOff.truePeak)));
    QVERIFY2(mmOff.limiterReductionDb() > mmOn.limiterReductionDb() + 1.5f,
             qPrintable(QString { "mmOff GR=%1 vs mmOn GR=%2" }.arg(mmOff.limiterReductionDb()).arg(mmOn.limiterReductionDb())));

    // True-Peak setting must survive factory preset switching (exempt alongside Threshold & Ceiling)
    for (size_t i = 0; i < mmOff.factoryPresets().size(); i++) {
        QVERIFY(mmOff.applyFactoryPreset(i));
        QVERIFY2(!mmOff.truePeakEnabled(), qPrintable(QString { "preset=%1 overwrote truePeak" }.arg(i)));
    }
}

void MagicMasterTest::test_songContext_shouldAdaptSubHpfAndMonoBassAndBpm()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);

    SongContext sub808 {};
    sub808.hasSongData = true;
    sub808.bpm = 140.0;
    sub808.lowestBassHz = 32.7; // C1
    sub808.hasSubOr808 = true;
    mm.setSongContext(sub808);
    mm.sync();

    std::array<double, 2> dummy { 0.0, 0.0 };
    mm.process(dummy[0], dummy[1]);
    QVERIFY(mm.subHpfHz() <= 26.0f);
    QCOMPARE(mm.monoBassHz(), 115.0f);

    SongContext fastNoSub {};
    fastNoSub.hasSongData = true;
    fastNoSub.bpm = 172.0;
    fastNoSub.lowestBassHz = 65.4; // C2
    fastNoSub.hasSubOr808 = false;
    mm.setSongContext(fastNoSub);
    mm.sync();
    mm.process(dummy[0], dummy[1]);
    QCOMPARE(mm.subHpfHz(), 36.0f);
    QCOMPARE(mm.monoBassHz(), 135.0f);
}

void MagicMasterTest::test_calibration_shouldLockEqAndMultibandAndRespectCeiling()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);

    const size_t totalFrames { static_cast<size_t>(Rate * 4) };
    const auto doubleSignal { makeEdmSignal(totalFrames, 0.14) };
    std::vector<float> floatInput(doubleSignal.size(), 0.0f);
    for (size_t i = 0; i < doubleSignal.size(); i++) {
        floatInput[i] = static_cast<float>(doubleSignal[i]);
    }

    const auto cal { mm.calibrateFromStereo(floatInput, static_cast<uint32_t>(Rate)) };
    QVERIFY(cal.valid);
    QVERIFY(cal.hasMeasuredSpectrum);
    QVERIFY(cal.measuredInputLufs > -40.0);

    mm.setCalibration(cal);
    mm.reset();
    QVERIFY(mm.isCalibrated());

    // Process buffer through calibrated MagicMaster and verify locked 7-band Auto EQ + true-peak ceiling
    auto processed { doubleSignal };
    const size_t latency { mm.latencyFrames(Rate) };
    for (size_t pos = 0; pos < totalFrames; pos += 512) {
        const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
        AudioContext ctx { .buffer = std::span<double> { processed.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
        ctx.offline = true;
        mm.process(ctx);
    }
    std::vector<double> tail(latency * 2, 0.0);
    AudioContext tailCtx { .buffer = tail, .frameCount = static_cast<uint32_t>(latency), .sampleRate = static_cast<uint32_t>(Rate) };
    tailCtx.offline = true;
    mm.process(tailCtx);

    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY2(std::abs(mm.autoEqBandDb(static_cast<int>(b)) - static_cast<float>(cal.autoEqBandDb[b])) < 0.01f,
                 qPrintable(QString { "band %1 got=%2 cal=%3" }.arg(b).arg(mm.autoEqBandDb(static_cast<int>(b))).arg(cal.autoEqBandDb[b])));
    }

    // Switching EQ profile while calibrated should immediately retarget all 7 bands from stored spectrum without re-scanning
    setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::TranceAir));
    const auto expectedTrance { MagicMaster::computeAutoEqGains(cal.measuredBandRelDb, MagicMaster::EqProfile::TranceAir, mm.songContext(), MagicMaster::CalibratedEqSlope, 1.0) };
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY2(std::abs(mm.autoEqBandDb(static_cast<int>(b)) - static_cast<float>(expectedTrance[b])) < 0.01f,
                 qPrintable(QString { "trance band %1 got=%2 exp=%3" }.arg(b).arg(mm.autoEqBandDb(static_cast<int>(b))).arg(expectedTrance[b])));
    }

    std::vector<float> outFloats;
    outFloats.reserve(totalFrames * 2);
    for (size_t i = latency * 2; i < processed.size(); i++) {
        outFloats.push_back(static_cast<float>(processed[i]));
    }
    for (size_t i = 0; i < tail.size(); i++) {
        outFloats.push_back(static_cast<float>(tail[i]));
    }

    LoudnessAnalyzer outAnalyzer { Rate };
    outAnalyzer.process(outFloats.data(), outFloats.size());
    const auto outStats { outAnalyzer.calculate() };

    QVERIFY2(outStats.truePeak <= -1.2f + 0.05f, qPrintable(QString { "outTruePeak=%1" }.arg(outStats.truePeak)));
}

void MagicMasterTest::test_computeAutoEqGains_fullStrength_shouldMatchTheFormula()
{
    // EDM's contour is { 4.0, 3.5, 1.6, 0.2, -0.3, -1.7, -5.5 }; each difference past the 0.25 dB
    // dead zone is corrected by the slope, with Sub upward boost capped at SubMaxBoostDb (+3.0 dB),
    // LowMid downward cut capped at LowMidMaxCutDb (-3.0 dB), and Air upward boost capped at AirMaxBoostDb (+2.5 dB)
    SongContext context;
    context.arrangementDensity = 0.5;
    const std::array<double, MagicMaster::EqBandCount> measured { -6.0, 0.0, 0.0, 0.0, 0.0, 0.0, -12.0 };
    const auto gains { MagicMaster::computeAutoEqGains(measured, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    const std::array<double, MagicMaster::EqBandCount> expected { MagicMaster::SubMaxBoostDb, 2.4375, 1.0125, 0.0, -0.0375, -1.0875, MagicMaster::AirMaxBoostDb };
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY2(std::abs(gains[b] - expected[b]) < 1.0e-9, qPrintable(QString { "band %1 got=%2 exp=%3" }.arg(b).arg(gains[b]).arg(expected[b])));
    }

    // Middle bands still reach the full +6.0 dB upward boost cap
    const std::array<double, MagicMaster::EqBandCount> scoopedMid { 0.0, 0.0, -12.0, 0.0, 0.0, 0.0, 0.0 };
    const auto midBoostGains { MagicMaster::computeAutoEqGains(scoopedMid, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    QCOMPARE(midBoostGains[2], 6.0);

    // 200 Hz LowMid downward cut is capped at -LowMidMaxCutDb (-3.0 dB full, -1.5 dB Gentle)
    const std::array<double, MagicMaster::EqBandCount> muddyLowMid { 0.0, 0.0, 10.0, 0.0, 0.0, 0.0, 0.0 };
    const auto lowMidCutFull { MagicMaster::computeAutoEqGains(muddyLowMid, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    const auto lowMidCutGentle { MagicMaster::computeAutoEqGains(muddyLowMid, MagicMaster::EqProfile::Edm, context, 0.75, MagicMaster::GentleEqStrength) };
    QCOMPARE(lowMidCutFull[2], -MagicMaster::LowMidMaxCutDb);
    QCOMPARE(lowMidCutGentle[2], -MagicMaster::LowMidMaxCutDb * MagicMaster::GentleEqStrength);

    // Excess Sub & Air energy still receive full downward cut headroom (-6.0 dB max)
    const std::array<double, MagicMaster::EqBandCount> hotSub { 12.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const auto subCutGains { MagicMaster::computeAutoEqGains(hotSub, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    QVERIFY2(subCutGains[0] < -5.0, qPrintable(QString { "hotSub cut=%1" }.arg(subCutGains[0])));

    const std::array<double, MagicMaster::EqBandCount> hotAir { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 4.0 };
    const auto cutGains { MagicMaster::computeAutoEqGains(hotAir, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    QVERIFY2(cutGains[MagicMaster::EqBandCount - 1] < -5.0, qPrintable(QString { "hotAir cut=%1" }.arg(cutGains[MagicMaster::EqBandCount - 1])));

    // Bass-excess coupling: when 85 Hz Bass is already hot above TranceAir contour (3.5 dB), Sub upward boost tapers to zero
    const std::array<double, MagicMaster::EqBandCount> hotBassLowSub { -8.35, 7.92, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const auto hotBassGains { MagicMaster::computeAutoEqGains(hotBassLowSub, MagicMaster::EqProfile::TranceAir, context, MagicMaster::CalibratedEqSlope, 1.0) };
    QCOMPARE(hotBassGains[0], 0.0);
    QVERIFY2(hotBassGains[1] < -3.0, qPrintable(QString { "hotBass band1=%1" }.arg(hotBassGains[1])));

    // Moderate bass excess (1.5 dB over EDM's 3.5 dB bass target -> +5.0 dB) tapers Sub cap to SubMaxBoostDb - 1.5
    const std::array<double, MagicMaster::EqBandCount> modBassLowSub { -6.0, 5.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const auto modBassGains { MagicMaster::computeAutoEqGains(modBassLowSub, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    QVERIFY2(std::abs(modBassGains[0] - (MagicMaster::SubMaxBoostDb - 1.5)) < 1.0e-9,
             qPrintable(QString { "modBass band0=%1" }.arg(modBassGains[0])));

    // When both Sub and Bass are hot, downward Sub cut still applies in full
    const std::array<double, MagicMaster::EqBandCount> hotBoth { 12.0, 8.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const auto hotBothGains { MagicMaster::computeAutoEqGains(hotBoth, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    QVERIFY2(hotBothGains[0] < -5.0, qPrintable(QString { "hotBoth band0=%1" }.arg(hotBothGains[0])));
}

void MagicMasterTest::test_computeAutoEqGains_gentle_shouldHalveEveryBandIncludingTheCap()
{
    SongContext context;
    context.arrangementDensity = 0.5;
    // Bands are far enough off to hit the sub/air/full caps and bass-tapered cap at either strength
    const std::array<double, MagicMaster::EqBandCount> measured { -12.0, 3.0, -12.0, 1.5, 0.0, -4.0, -12.0 };
    const auto full { MagicMaster::computeAutoEqGains(measured, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    const auto gentle { MagicMaster::computeAutoEqGains(measured, MagicMaster::EqProfile::Edm, context, 0.75, MagicMaster::GentleEqStrength) };
    QCOMPARE(full[0], MagicMaster::SubMaxBoostDb);
    QCOMPARE(full[2], 6.0);
    QCOMPARE(full[MagicMaster::EqBandCount - 1], MagicMaster::AirMaxBoostDb);
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY2(std::abs(gentle[b] - full[b] * 0.5) < 1.0e-9, qPrintable(QString { "band %1 gentle=%2 full=%3" }.arg(b).arg(gentle[b]).arg(full[b])));
    }

    const std::array<double, MagicMaster::EqBandCount> taperedMeasured { -6.0, 5.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const auto taperedFull { MagicMaster::computeAutoEqGains(taperedMeasured, MagicMaster::EqProfile::Edm, context, 0.75, 1.0) };
    const auto taperedGentle { MagicMaster::computeAutoEqGains(taperedMeasured, MagicMaster::EqProfile::Edm, context, 0.75, MagicMaster::GentleEqStrength) };
    QVERIFY2(std::abs(taperedGentle[0] - taperedFull[0] * 0.5) < 1.0e-9,
             qPrintable(QString { "tapered gentle=%1 full=%2" }.arg(taperedGentle[0]).arg(taperedFull[0])));
}

void MagicMasterTest::test_autoEq_balancedEdmMix_shouldNotOverBrightenOrStripBass()
{
    const size_t totalFrames { static_cast<size_t>(Rate * 4.0) };
    const size_t tailStartFrame { static_cast<size_t>(Rate * 1.5) };
    std::mt19937 rng { 42 };
    std::uniform_real_distribution<double> dist { -1.0, 1.0 };
    std::array<double, 7> bL {};
    std::array<double, 7> bR {};
    double lp1L { 0.0 };
    double lp1R { 0.0 };
    double lp2L { 0.0 };
    double lp2R { 0.0 };
    const double a1 { 1.0 - std::exp(-2.0 * std::numbers::pi * 5500.0 / Rate) };
    const double a2 { 1.0 - std::exp(-2.0 * std::numbers::pi * 10000.0 / Rate) };
    std::vector<double> input(totalFrames * 2, 0.0);
    for (size_t i = 0; i < totalFrames; i++) {
        const auto pink = [](double w, std::array<double, 7> & b) {
            b[0] = 0.99886 * b[0] + w * 0.0555179;
            b[1] = 0.99332 * b[1] + w * 0.0750759;
            b[2] = 0.96900 * b[2] + w * 0.1538520;
            b[3] = 0.86650 * b[3] + w * 0.3104856;
            b[4] = 0.55000 * b[4] + w * 0.5329522;
            b[5] = -0.7616 * b[5] - w * 0.0168980;
            const double out { b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362 };
            b[6] = w * 0.115926;
            return out * 0.035;
        };
        const double wC { dist(rng) };
        const double wS { dist(rng) };
        const double pL { pink(0.8 * wC + 0.6 * wS, bL) };
        const double pR { pink(0.8 * wC - 0.6 * wS, bR) };
        lp1L += a1 * (pL - lp1L);
        lp1R += a1 * (pR - lp1R);
        lp2L += a2 * (lp1L - lp2L);
        lp2R += a2 * (lp1R - lp2R);

        const double t { static_cast<double>(i) / Rate };
        const double beat { std::fmod(t, 60.0 / 128.0) };
        const double kick { 0.16 * std::exp(-beat * 20.0) * std::sin(2.0 * std::numbers::pi * (48.0 + 110.0 * std::exp(-beat * 35.0)) * beat) };
        const double sub { 0.08 * std::sin(2.0 * std::numbers::pi * 55.0 * t) };
        input[i * 2] = lp2L + kick + sub;
        input[i * 2 + 1] = lp2R + kick + sub;
    }

    const auto analyzeTail = [&](std::span<const double> buf) {
        std::vector<float> floats(buf.size());
        for (size_t i = 0; i < buf.size(); i++) {
            floats[i] = static_cast<float>(buf[i]);
        }
        SpectrumAnalyzer analyzer { Rate, 2 };
        analyzer.process(floats.data(), floats.size());
        return analyzer.calculate();
    };

    std::vector<float> inputFloats(input.size());
    for (size_t i = 0; i < input.size(); i++) {
        inputFloats[i] = static_cast<float>(input[i]);
    }

    for (const bool calibrated : { true, false }) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeySubCleanEnabled(), 1.0f);
        setParam(mm, C::xmlKeyEqEnabled(), 1.0f);
        if (calibrated) {
            mm.setCalibration(mm.calibrateFromStereo(inputFloats, static_cast<uint32_t>(Rate)));
        }

        auto processed { input };
        for (size_t pos = 0; pos < totalFrames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { processed.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }

        const auto spec { analyzeTail(std::span<const double> { processed.data() + tailStartFrame * 2, (totalFrames - tailStartFrame) * 2 }) };
        QVERIFY(spec.isValid);
        const float tilt { MixAdvisor::fitTiltDbPerOctave(spec.bands) };

        QVERIFY2(mm.autoEqBandDb(6) <= static_cast<float>(MagicMaster::AirMaxBoostDb) + 0.05f,
                 qPrintable(QString { "calibrated=%1 airBand=%2" }.arg(calibrated).arg(mm.autoEqBandDb(6))));
        const float maxTilt { calibrated ? -0.35f : -0.25f };
        QVERIFY2(tilt < maxTilt, qPrintable(QString { "calibrated=%1 tilt=%2" }.arg(calibrated).arg(tilt)));
        QVERIFY2(spec.bassDb > spec.highDb + 3.0f,
                 qPrintable(QString { "calibrated=%1 bass=%2 high=%3" }.arg(calibrated).arg(spec.bassDb).arg(spec.highDb)));
    }
}

void MagicMasterTest::test_eqGentle_default_shouldBeOff()
{
    MagicMaster mm;
    QCOMPARE(mm.eqStrength(), 1.0);
    const auto p { mm.parameter(C::xmlKeyEqGentle().toStdString()) };
    QVERIFY(p);
    QCOMPARE(p->get().value(), 0.0f);
}

void MagicMasterTest::test_eqGentle_calibrated_shouldRecalculateWithoutRescan()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    MasterCalibration cal;
    cal.valid = true;
    cal.hasMeasuredSpectrum = true;
    cal.measuredBandRelDb = { -6.0, 3.0, -2.0, 1.5, 0.0, -4.0, 2.0 };
    // The meters are published as audio goes through
    const auto processSilence = [&mm] {
        std::vector<double> silence(512 * 2, 0.0);
        AudioContext context { .buffer = silence, .frameCount = 512, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(context);
    };
    mm.setCalibration(cal);
    mm.sync();
    processSilence();
    const auto full { MagicMaster::computeAutoEqGains(cal.measuredBandRelDb, mm.eqProfile(), mm.songContext(), MagicMaster::CalibratedEqSlope, 1.0) };
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY(std::abs(mm.autoEqBandDb(static_cast<int>(b)) - static_cast<float>(full[b])) < 0.01f);
    }

    setParam(mm, C::xmlKeyEqGentle(), 1.0f);
    processSilence();
    QCOMPARE(mm.eqStrength(), MagicMaster::GentleEqStrength);
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY2(std::abs(mm.autoEqBandDb(static_cast<int>(b)) - static_cast<float>(full[b] * 0.5)) < 0.01f,
                 qPrintable(QString { "band %1 got=%2 exp=%3" }.arg(b).arg(mm.autoEqBandDb(static_cast<int>(b))).arg(full[b] * 0.5)));
    }

    setParam(mm, C::xmlKeyEqGentle(), 0.0f);
    processSilence();
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY(std::abs(mm.autoEqBandDb(static_cast<int>(b)) - static_cast<float>(full[b])) < 0.01f);
    }
}

void MagicMasterTest::test_eqMode_wide_shouldOnlyRaiseTheCaps()
{
    const auto evaluate = [](const std::array<double, MagicMaster::EqBandCount> & measured, double density, const MagicMaster::EqCaps & caps) {
        SongContext context;
        context.arrangementDensity = density;
        return MagicMaster::computeAutoEqGains(measured, MagicMaster::EqProfile::FlatPink, context, MagicMaster::CalibratedEqSlope, 1.0, nullptr, caps);
    };
    SongContext context;
    context.arrangementDensity = 0.5;
    const auto contour { MagicMaster::eqProfileContour(MagicMaster::EqProfile::FlatPink, context) };

    // What stays within the default caps is corrected exactly as before
    auto close { contour };
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        close[b] += b % 2 ? -2.0 : 2.0;
    }
    QCOMPARE(evaluate(close, 0.5, MagicMaster::WideEqCaps), evaluate(close, 0.5, MagicMaster::DefaultEqCaps));

    // What does not goes up to the wide ones
    auto far { contour };
    far[0] -= 20.0;
    far[2] += 20.0;
    far[3] += 20.0;
    far[5] -= 20.0;
    far[6] -= 20.0;
    const auto byDefault { evaluate(far, 0.5, MagicMaster::DefaultEqCaps) };
    QCOMPARE(byDefault, (std::array<double, MagicMaster::EqBandCount> { 3.0, 0.0, -3.0, -6.0, 0.0, 6.0, 2.5 }));
    const auto wide { evaluate(far, 0.5, MagicMaster::WideEqCaps) };
    QCOMPARE(wide, (std::array<double, MagicMaster::EqBandCount> { 5.0, 0.0, -5.0, -9.0, 0.0, 9.0, 4.0 }));
    QCOMPARE(evaluate(far, 0.2, MagicMaster::DefaultEqCaps)[5], 4.5);
    QCOMPARE(evaluate(far, 0.2, MagicMaster::WideEqCaps)[5], 6.0);

    // Too much bass still takes its excess off the sub boost and flags bassExcessHeld
    far[1] += 2.0;
    const auto heldEval { MagicMaster::computeAutoEqEvaluation(far, MagicMaster::EqProfile::FlatPink, context, MagicMaster::CalibratedEqSlope, 1.0, nullptr, MagicMaster::WideEqCaps) };
    QVERIFY(std::abs(heldEval[0].appliedDb - 3.0) < 1.0e-9);
    QVERIFY(heldEval[0].limited);
    QVERIFY(heldEval[0].bassExcessHeld);
    QVERIFY(std::abs(heldEval[0].limitDb - 3.0) < 1.0e-9);
    far[1] += 2.0;
    QVERIFY(std::abs(evaluate(far, 0.5, MagicMaster::WideEqCaps)[0] - 1.0) < 1.0e-9);
}

void MagicMasterTest::test_eqMode_wide_calibrated_shouldRecalculateWithoutRescan()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    QCOMPARE(mm.eqMode(), MagicMaster::EqMode::Default);
    MasterCalibration cal;
    cal.valid = true;
    cal.hasMeasuredSpectrum = true;
    // Band 5 (-10.5 dB) wants ~+8.7 dB -> capped at +6.0 in Default, unclamped in Wide.
    // Band 6 (-25 dB) stays capped in both Default (+2.5) and Wide (+4.0).
    cal.measuredBandRelDb = { 0.0, 0.0, 0.0, 0.0, 0.0, -10.5, -25.0 };
    mm.setCalibration(cal);
    mm.sync();
    const auto process = [&mm] {
        std::vector<double> silence(512 * 2, 0.0);
        AudioContext context { .buffer = silence, .frameCount = 512, .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(context);
    };
    process();
    const float defaultAirDb { mm.autoEqBandDb(6) };
    QCOMPARE(defaultAirDb, static_cast<float>(MagicMaster::DefaultEqCaps.airBoostDb));
    QCOMPARE(mm.autoEqBandDb(5), static_cast<float>(MagicMaster::DefaultEqCaps.moveDb));
    QVERIFY(mm.autoEqBandLimited(5));

    setParam(mm, C::xmlKeyEqGentle(), 2.0f);
    process();
    QCOMPARE(mm.eqMode(), MagicMaster::EqMode::Wide);
    QCOMPARE(mm.eqStrength(), 1.0);
    QCOMPARE(mm.autoEqBandDb(6), static_cast<float>(MagicMaster::WideEqCaps.airBoostDb));
    QCOMPARE(mm.autoEqBandLimitDb(6), static_cast<float>(MagicMaster::WideEqCaps.airBoostDb));
    QVERIFY(mm.autoEqBandDb(5) > static_cast<float>(MagicMaster::DefaultEqCaps.moveDb));
    QVERIFY(!mm.autoEqBandLimited(5));

    // Wide mode is preset-exempt
    QVERIFY(mm.applyFactoryPreset(1));
    mm.sync();
    QCOMPARE(mm.eqMode(), MagicMaster::EqMode::Wide);

    // Calibrator uses WideEqCaps when EqMode::Wide is active
    const size_t frames { static_cast<size_t>(Rate * 2) };
    std::vector<float> lowMidTone(frames * 2, 0.0f);
    for (size_t i = 0; i < frames; i++) {
        const float s { static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / Rate)) };
        lowMidTone[i * 2] = s;
        lowMidTone[i * 2 + 1] = s;
    }
    const auto wideCal { mm.calibrateFromStereo(lowMidTone, static_cast<uint32_t>(Rate)) };
    QVERIFY(wideCal.valid && wideCal.hasMeasuredSpectrum);
    QCOMPARE(wideCal.autoEqBandDb[2], -MagicMaster::WideEqCaps.lowMidCutDb);

    setParam(mm, C::xmlKeyEqGentle(), 0.0f);
    process();
    QCOMPARE(mm.autoEqBandDb(6), defaultAirDb);
    const auto defaultCal { mm.calibrateFromStereo(lowMidTone, static_cast<uint32_t>(Rate)) };
    QVERIFY(defaultCal.valid && defaultCal.hasMeasuredSpectrum);
    QCOMPARE(defaultCal.autoEqBandDb[2], -MagicMaster::DefaultEqCaps.lowMidCutDb);
}

void MagicMasterTest::test_resonanceEnabled_defaultAndPresetExempt()
{
    MagicMaster mm;
    QCOMPARE(mm.tameMode(), MagicMaster::TameMode::Full);
    QVERIFY(mm.resonanceEnabled());
    const auto p { mm.parameter(C::xmlKeyResonanceEnabled().toStdString()) };
    QVERIFY(p);
    QCOMPARE(p->get().value(), 1.0f);

    setParam(mm, C::xmlKeyResonanceEnabled(), 2.0f);
    QCOMPARE(mm.tameMode(), MagicMaster::TameMode::Highs);
    QVERIFY(mm.resonanceEnabled());

    QVERIFY(mm.applyFactoryPreset(1));
    mm.sync();
    QCOMPARE(mm.tameMode(), MagicMaster::TameMode::Highs);
    QCOMPARE(p->get().value(), 2.0f);

    setParam(mm, C::xmlKeyResonanceEnabled(), 0.0f);
    QCOMPARE(mm.tameMode(), MagicMaster::TameMode::Off);
    QVERIFY(!mm.resonanceEnabled());

    QVERIFY(mm.applyFactoryPreset(0));
    mm.sync();
    QCOMPARE(mm.tameMode(), MagicMaster::TameMode::Off);
    QVERIFY(!mm.resonanceEnabled());
    QCOMPARE(p->get().value(), 0.0f);
}

void MagicMasterTest::test_resonanceTamer_retuned_shouldSpareLowMidLeadAndGentlyTameHighResonance()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);
    setParam(mm, C::xmlKeyEqEnabled(), 1.0f);

    // Zeroed valid calibration locks the 7-band Auto EQ flat so Stage 2 isolates the resonance tamer.
    MasterCalibration flatCal {};
    flatCal.valid = true;
    flatCal.hasMeasuredSpectrum = false;
    mm.setCalibration(flatCal);
    mm.sync();
    mm.reset();

    const auto runSignal = [&](std::vector<double> & buf) {
        const size_t total { buf.size() / 2 };
        for (size_t pos = 0; pos < total; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, total - pos)) };
            AudioContext ctx { .buffer = std::span<double> { buf.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }
    };

    // 1. Clean 440 Hz lead + 55 Hz bass sits below the 1200 Hz floor and must remain untouched
    const size_t leadFrames { static_cast<size_t>(Rate * 1.5) };
    std::vector<double> leadBuf(leadFrames * 2, 0.0);
    for (size_t i = 0; i < leadFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s { 0.45 * std::sin(2.0 * std::numbers::pi * 440.0 * t) + 0.50 * std::sin(2.0 * std::numbers::pi * 55.0 * t) };
        leadBuf[i * 2] = s;
        leadBuf[i * 2 + 1] = s;
    }
    runSignal(leadBuf);
    QCOMPARE(mm.resonanceCutDb(), 0.0f);

    // 2. Deterministic broadband noise + narrow 3.5 kHz resonance should trigger a gentle notch
    mm.reset();
    const auto makeResonantBlock = [&](size_t frames, uint32_t seed) {
        std::vector<double> buf(frames * 2, 0.0);
        uint32_t rng { seed };
        for (size_t i = 0; i < frames; i++) {
            rng = rng * 1664525u + 1013904223u;
            const double noise { (static_cast<double>(rng >> 16) / 32768.0 - 1.0) * 0.025 };
            const double t { static_cast<double>(i) / Rate };
            const double spike { 0.16 * std::sin(2.0 * std::numbers::pi * 3500.0 * t) };
            const double s { noise + spike };
            buf[i * 2] = s;
            buf[i * 2 + 1] = s;
        }
        return buf;
    };

    auto resBuf1 { makeResonantBlock(static_cast<size_t>(Rate * 1.5), 42u) };
    runSignal(resBuf1);
    const float fullCut { mm.resonanceCutDb() };
    QVERIFY2(fullCut < -0.3f && fullCut >= -2.1f, qPrintable(QString { "fullCut=%1" }.arg(fullCut)));

    // 3. Gentle halves max resonance taming depth too
    setParam(mm, C::xmlKeyEqGentle(), 1.0f);
    auto resBuf2 { makeResonantBlock(static_cast<size_t>(Rate * 1.5), 1337u) };
    runSignal(resBuf2);
    const float gentleCut { mm.resonanceCutDb() };
    QVERIFY2(gentleCut < -0.15f && gentleCut >= -1.1f && std::abs(gentleCut) < std::abs(fullCut) * 0.7f,
             qPrintable(QString { "gentleCut=%1 fullCut=%2" }.arg(gentleCut).arg(fullCut)));

    // 4. Switching Tame off resets state immediately, settles, and leaves flat EQ bit-exact
    setParam(mm, C::xmlKeyResonanceEnabled(), 0.0f);
    const auto dry { makeResonantBlock(512, 99u) };
    auto bypassRun { dry };
    AudioContext bypassCtx { .buffer = bypassRun, .frameCount = 512, .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(bypassCtx);
    QCOMPARE(mm.resonanceCutDb(), 0.0f);
    QVERIFY(mm.isSettled());
    QCOMPARE(bypassRun, dry);
}

void MagicMasterTest::test_factoryPresets_shouldPreserveThresholdAndCeilingAndBeValid()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);

    const auto & presets { mm.factoryPresets() };
    QCOMPARE(presets.size(), size_t { 23 });
    QCOMPARE(presets.front().name, std::string { "Init" });

    std::set<std::string> seen;
    for (size_t i = 0; i < presets.size(); i++) {
        QVERIFY2(seen.insert(presets[i].name).second, qPrintable(QString::fromStdString(presets[i].name)));
        if (i > 1) {
            QVERIFY2(presets[i - 1].name < presets[i].name,
                     qPrintable(QString { "%1 >= %2" }.arg(QString::fromStdString(presets[i - 1].name), QString::fromStdString(presets[i].name))));
        }
        for (const auto & [key, val] : presets[i].parameters) {
            QVERIFY2(mm.parameter(key).has_value(), qPrintable(QString::fromStdString(key)));
            QVERIFY(std::isfinite(val));
        }
    }

    // Set project-specific gain staging, then apply every preset and ensure Threshold & Ceiling remain intact
    setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-11.5));
    setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-0.8));

    const size_t frames { 4096 };
    for (size_t i = 0; i < presets.size(); i++) {
        QVERIFY(mm.applyFactoryPreset(i));
        QVERIFY2(std::abs(mm.thresholdDb() - (-11.5)) < 0.05, qPrintable(QString { "preset=%1 thresh=%2" }.arg(i).arg(mm.thresholdDb())));
        QVERIFY2(std::abs(mm.ceilingDb() - (-0.8)) < 0.05, qPrintable(QString { "preset=%1 ceil=%2" }.arg(i).arg(mm.ceilingDb())));

        mm.reset();
        auto audio { makeEdmSignal(frames, 0.25) };
        AudioContext ctx { .buffer = audio, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);

        const auto limParam { mm.parameter(C::xmlKeyLimiterEnabled().toStdString()) };
        const bool limOn { !limParam || limParam->get().value() > 0.5f };
        double maxSample { 0.0 };
        for (const double s : audio) {
            QVERIFY(std::isfinite(s));
            maxSample = std::max(maxSample, std::abs(s));
        }
        if (limOn) {
            const double ceilLin { std::pow(10.0, (-0.8 + 0.1) / 20.0) };
            QVERIFY2(maxSample <= ceilLin, qPrintable(QString { "preset=%1 peak=%2 ceil=%3" }.arg(i).arg(maxSample).arg(ceilLin)));
        }
    }
}

void MagicMasterTest::test_reset_shouldBeDeterministicWhilePreservingContextAndCalibration()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);

    SongContext ctx {};
    ctx.hasSongData = true;
    ctx.bpm = 142.0;
    ctx.lowestBassHz = 36.7;
    ctx.hasSubOr808 = true;
    ctx.summaryText = "142 BPM EDM";
    mm.setSongContext(ctx);

    MasterCalibration cal {};
    cal.valid = true;
    cal.autoEqBandDb = { 1.2, 0.8, -1.8, 0.0, 0.6, -1.0, 0.4 };
    cal.measuredInputLufs = -14.5;
    mm.setCalibration(cal);
    mm.sync();
    mm.reset();

    const size_t frames { 4096 };
    auto run1 { makeEdmSignal(frames, 0.35) };
    auto run2 { run1 };

    AudioContext c1 { .buffer = run1, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(c1);
    mm.reset();

    QCOMPARE(QString::fromStdString(mm.songContext().summaryText), QString { "142 BPM EDM" });
    QVERIFY(mm.calibration().valid);
    QCOMPARE(mm.calibration().measuredInputLufs, -14.5);
    QCOMPARE(mm.calibration().autoEqBandDb[2], -1.8);

    AudioContext c2 { .buffer = run2, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(c2);

    for (size_t i = 0; i < frames * 2; i++) {
        QCOMPARE(run2[i], run1[i]);
    }
}

void MagicMasterTest::test_setSampleRate_unchanged_shouldKeepStateBetweenBlocks()
{
    // A saw over a bass: harmonics the resonance tamer finds peaks in
    const size_t frames { static_cast<size_t>(Rate * 3) };
    std::vector<double> signal(frames * 2);
    for (size_t i = 0; i < frames; i++) {
        const double t { static_cast<double>(i) / Rate };
        double saw { 0.0 };
        for (int k = 1; k < 40; k++) {
            saw += std::sin(2.0 * std::numbers::pi * 220.0 * k * t) / k;
        }
        signal[i * 2] = signal[i * 2 + 1] = 0.15 * saw + 0.3 * std::sin(2.0 * std::numbers::pi * 55.0 * t);
    }

    // The racks set the rate before every block
    const auto run = [&](bool setRateEachBlock, float & resCut) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        auto output { signal };
        for (size_t pos = 0; pos < frames; pos += 2048) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(2048, frames - pos)) };
            if (setRateEachBlock) {
                mm.setSampleRate(Rate);
            }
            AudioContext ctx { .buffer = std::span<double> { output.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }
        resCut = mm.resonanceCutDb();
        return output;
    };

    float resCutWithSet { 0.0f };
    float resCutWithoutSet { 0.0f };
    const auto withSet { run(true, resCutWithSet) };
    const auto withoutSet { run(false, resCutWithoutSet) };
    QVERIFY2(resCutWithoutSet < -0.1f, qPrintable(QString { "resCut=%1" }.arg(resCutWithoutSet)));
    QCOMPARE(resCutWithSet, resCutWithoutSet);
    QCOMPARE(withSet, withoutSet);
}

void MagicMasterTest::test_toneEq_shouldShapePostCompressorAndBypassWhenFlat()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);

    QCOMPARE(mm.lowGainDb(), 0.0);
    QCOMPARE(mm.midGainDb(), 0.0);
    QCOMPARE(mm.highGainDb(), 0.0);

    // At 0 dB across all three bands, Tone EQ must bypass cleanly (bit-exact with all stages off)
    const auto flatInput { makeEdmSignal(1024, 0.35) };
    auto flatOut { flatInput };
    AudioContext flatCtx { .buffer = flatOut, .frameCount = 1024, .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(flatCtx);
    for (size_t i = 0; i < flatOut.size(); i++) {
        QCOMPARE(flatOut[i], flatInput[i]);
    }

    // Enable Multiband only, run a loud 3-tone test signal, and confirm Tone EQ shapes after Multiband
    // without changing Multiband's gain reduction.
    const size_t totalFrames { static_cast<size_t>(Rate * 2) };
    const size_t measureFrames { static_cast<size_t>(Rate) };
    const size_t measureStart { totalFrames - measureFrames };
    std::vector<double> testSignal(totalFrames * 2);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s {
            0.40 * std::sin(2.0 * std::numbers::pi * 55.0 * t)
            + 0.22 * std::sin(2.0 * std::numbers::pi * 1100.0 * t)
            + 0.18 * std::sin(2.0 * std::numbers::pi * 9000.0 * t)
        };
        testSignal[i * 2] = s;
        testSignal[i * 2 + 1] = s;
    }

    setParam(mm, C::xmlKeyMultibandEnabled(), 1.0f);
    setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-14.0));
    auto outNeutral { testSignal };
    AudioContext ctxNeutral { .buffer = outNeutral, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(ctxNeutral);
    const std::array<float, 3> neutralMbGr {
        mm.multibandReductionDb(0),
        mm.multibandReductionDb(1),
        mm.multibandReductionDb(2),
    };

    mm.reset();
    setParam(mm, C::xmlKeyLowGain(), MagicMaster::toneGainPosition(4.5));
    setParam(mm, C::xmlKeyMidGain(), MagicMaster::toneGainPosition(-4.0));
    setParam(mm, C::xmlKeyHighGain(), MagicMaster::toneGainPosition(4.5));
    auto outShaped { testSignal };
    AudioContext ctxShaped { .buffer = outShaped, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(ctxShaped);

    for (int b = 0; b < 3; b++) {
        QVERIFY2(std::abs(mm.multibandReductionDb(b) - neutralMbGr[static_cast<size_t>(b)]) < 1.0e-4f,
                 qPrintable(QString { "band=%1 neutralGr=%2 shapedGr=%3" }.arg(b).arg(neutralMbGr[static_cast<size_t>(b)]).arg(mm.multibandReductionDb(b))));
    }

    const auto dbDiff = [&](double hz) {
        const double refMag { toneMagnitudeAt(outNeutral, measureStart, measureFrames, hz) };
        const double shapedMag { toneMagnitudeAt(outShaped, measureStart, measureFrames, hz) };
        return 20.0 * std::log10(std::max(1.0e-9, shapedMag / std::max(1.0e-9, refMag)));
    };
    const double lowDiffDb { dbDiff(55.0) };
    const double midDiffDb { dbDiff(1100.0) };
    const double highDiffDb { dbDiff(9000.0) };
    QVERIFY2(lowDiffDb > 1.5, qPrintable(QString { "lowDiffDb=%1" }.arg(lowDiffDb)));
    QVERIFY2(midDiffDb < -3.0, qPrintable(QString { "midDiffDb=%1" }.arg(midDiffDb)));
    QVERIFY2(highDiffDb > 1.5, qPrintable(QString { "highDiffDb=%1" }.arg(highDiffDb)));
    QVERIFY2(lowDiffDb - midDiffDb > 6.5, qPrintable(QString { "low-mid=%1" }.arg(lowDiffDb - midDiffDb)));
    QVERIFY2(highDiffDb - midDiffDb > 6.0, qPrintable(QString { "high-mid=%1" }.arg(highDiffDb - midDiffDb)));
}

void MagicMasterTest::test_toneLow_pultecContour_shouldBoostSubWeightWhileClearing220HzMud()
{
    const size_t totalFrames { static_cast<size_t>(Rate * 1.5) };
    const size_t measureFrames { static_cast<size_t>(Rate) };
    const size_t measureStart { totalFrames - measureFrames };
    std::vector<double> testSignal(totalFrames * 2, 0.0);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s {
            0.25 * std::sin(2.0 * std::numbers::pi * 55.0 * t)
            + 0.25 * std::sin(2.0 * std::numbers::pi * 220.0 * t)
            + 0.25 * std::sin(2.0 * std::numbers::pi * 1000.0 * t)
        };
        testSignal[i * 2] = s;
        testSignal[i * 2 + 1] = s;
    }

    const auto measureRel1kDb = [&](double lowDb) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeyLowGain(), MagicMaster::toneGainPosition(lowDb));
        auto buf { testSignal };
        AudioContext ctx { .buffer = buf, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
        const double m55 { toneMagnitudeAt(buf, measureStart, measureFrames, 55.0) };
        const double m220 { toneMagnitudeAt(buf, measureStart, measureFrames, 220.0) };
        const double m1000 { toneMagnitudeAt(buf, measureStart, measureFrames, 1000.0) };
        return std::pair<double, double> {
            20.0 * std::log10(std::max(1.0e-9, m55 / std::max(1.0e-9, m1000))),
            20.0 * std::log10(std::max(1.0e-9, m220 / std::max(1.0e-9, m1000))),
        };
    };

    const auto [boost55Db, boost220Db] { measureRel1kDb(4.0) };
    QVERIFY2(boost55Db > 2.5, qPrintable(QString { "boost55Db=%1" }.arg(boost55Db)));
    QVERIFY2(boost220Db < -0.5, qPrintable(QString { "boost220Db=%1" }.arg(boost220Db)));

    const auto [cut55Db, cut220Db] { measureRel1kDb(-4.0) };
    QVERIFY2(cut55Db < -2.5, qPrintable(QString { "cut55Db=%1" }.arg(cut55Db)));
    QVERIFY2(cut220Db <= 0.1, qPrintable(QString { "cut220Db=%1" }.arg(cut220Db)));
}

void MagicMasterTest::test_presets_shouldProduceDistinctBassPunchAndTonalBalance()
{
    const size_t totalFrames { static_cast<size_t>(Rate * 2) };
    const size_t measureFrames { static_cast<size_t>(Rate) };
    const size_t measureStart { totalFrames - measureFrames };

    std::vector<double> mixSignal(totalFrames * 2);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double mono {
            0.18 * std::sin(2.0 * std::numbers::pi * 55.0 * t)
            + 0.16 * std::sin(2.0 * std::numbers::pi * 85.0 * t)
            + 0.18 * std::sin(2.0 * std::numbers::pi * 500.0 * t)
            + 0.14 * std::sin(2.0 * std::numbers::pi * 1200.0 * t)
            + 0.14 * std::sin(2.0 * std::numbers::pi * 6000.0 * t)
            + 0.12 * std::sin(2.0 * std::numbers::pi * 10000.0 * t)
        };
        mixSignal[i * 2] = mono;
        mixSignal[i * 2 + 1] = 0.9 * mono + 0.04 * std::cos(2.0 * std::numbers::pi * 1200.0 * t);
    }

    struct BandDb
    {
        double low;
        double mid;
        double high;
    };

    const auto measurePreset = [&](const std::string & name, BandDb & out) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-10.0));
        setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.0));
        const size_t idx { presetIndexByName(mm, name) };
        QVERIFY2(idx < mm.factoryPresets().size(), qPrintable(QString::fromStdString(name)));
        QVERIFY(mm.applyFactoryPreset(idx));
        mm.reset();

        auto audio { mixSignal };
        AudioContext ctx { .buffer = audio, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);

        const double lowMag { 0.5 * (toneMagnitudeAt(audio, measureStart, measureFrames, 55.0) + toneMagnitudeAt(audio, measureStart, measureFrames, 85.0)) };
        const double midMag { toneMagnitudeAt(audio, measureStart, measureFrames, 1200.0) };
        const double highMag { 0.5 * (toneMagnitudeAt(audio, measureStart, measureFrames, 6000.0) + toneMagnitudeAt(audio, measureStart, measureFrames, 10000.0)) };
        out = BandDb {
            20.0 * std::log10(std::max(1.0e-9, lowMag)),
            20.0 * std::log10(std::max(1.0e-9, midMag)),
            20.0 * std::log10(std::max(1.0e-9, highMag)),
        };
    };

    BandDb dnb {};
    BandDb festival {};
    BandDb techno {};
    BandDb brightAiry {};
    BandDb deepHouse {};
    BandDb transparent {};
    measurePreset("Drum & Bass", dnb);
    measurePreset("Festival Drop", festival);
    measurePreset("Techno Raw", techno);
    measurePreset("Bright & Airy", brightAiry);
    measurePreset("Deep House", deepHouse);
    measurePreset("Transparent", transparent);

    QVERIFY2(dnb.low - brightAiry.low > 2.5, qPrintable(QString { "dnb.low=%1 brightAiry.low=%2" }.arg(dnb.low).arg(brightAiry.low)));
    QVERIFY2(brightAiry.high - deepHouse.high > 3.0, qPrintable(QString { "brightAiry.high=%1 deepHouse.high=%2" }.arg(brightAiry.high).arg(deepHouse.high)));

    const double festivalScoop { 0.5 * (festival.low + festival.high) - festival.mid };
    const double transparentScoop { 0.5 * (transparent.low + transparent.high) - transparent.mid };
    QVERIFY2(festivalScoop - transparentScoop > 2.5, qPrintable(QString { "festivalScoop=%1 transparentScoop=%2" }.arg(festivalScoop).arg(transparentScoop)));

    const double technoTilt { techno.mid - techno.high };
    const double deepHouseTilt { deepHouse.mid - deepHouse.high };
    QVERIFY2(std::abs(techno.low - deepHouse.low) > 1.0 || std::abs(technoTilt - deepHouseTilt) > 1.5,
             qPrintable(QString { "techno=(%1,%2,%3) deepHouse=(%4,%5,%6)" }.arg(techno.low).arg(techno.mid).arg(techno.high).arg(deepHouse.low).arg(deepHouse.mid).arg(deepHouse.high)));
}

void MagicMasterTest::test_presets_shouldKeepLufsConsistentWhileShapingTone()
{
    const size_t totalFrames { static_cast<size_t>(Rate * 3) };

    const auto measureIntegratedLufs = [](std::span<const double> stereo) {
        std::vector<float> floats(stereo.size());
        for (size_t i = 0; i < stereo.size(); i++) {
            floats[i] = static_cast<float>(stereo[i]);
        }
        LoudnessAnalyzer analyzer { Rate };
        analyzer.process(floats.data(), floats.size());
        return static_cast<double>(analyzer.calculate().integratedLoudness);
    };

    // Part 1: Pink noise through Tone EQ alone should hold LUFS steady across preset tone shapes
    std::mt19937 rng { 42 };
    std::uniform_real_distribution<double> dist { -1.0, 1.0 };
    double b0 { 0.0 };
    double b1 { 0.0 };
    double b2 { 0.0 };
    std::vector<double> pinkSignal(totalFrames * 2);
    std::vector<double> edmPinkMix(totalFrames * 2);
    for (size_t i = 0; i < totalFrames; i++) {
        const double w { dist(rng) };
        b0 = 0.99765 * b0 + w * 0.0990460;
        b1 = 0.96300 * b1 + w * 0.2965164;
        b2 = 0.57000 * b2 + w * 1.0526913;
        const double pink { (b0 + b1 + b2 + w * 0.1848) * 0.055 };
        pinkSignal[i * 2] = pink;
        pinkSignal[i * 2 + 1] = pink;

        const double t { static_cast<double>(i) / Rate };
        const double beatPhase { std::fmod(t, 0.5) };
        const double kickEnv { std::exp(-beatPhase * 28.0) };
        const double kick { 0.28 * kickEnv * std::sin(2.0 * std::numbers::pi * (50.0 + 120.0 * kickEnv) * beatPhase) };
        edmPinkMix[i * 2] = pink * 0.85 + kick;
        edmPinkMix[i * 2 + 1] = pink * 0.78 + kick;
    }

    const auto runToneOnly = [&](double lowDb, double midDb, double highDb) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeyLowGain(), MagicMaster::toneGainPosition(lowDb));
        setParam(mm, C::xmlKeyMidGain(), MagicMaster::toneGainPosition(midDb));
        setParam(mm, C::xmlKeyHighGain(), MagicMaster::toneGainPosition(highDb));
        mm.reset();
        auto buf { pinkSignal };
        AudioContext ctx { .buffer = buf, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
        return measureIntegratedLufs(buf);
    };

    const double refToneLufs { runToneOnly(0.0, 0.0, 0.0) };

    struct ToneCase
    {
        const char * name;
        double low;
        double mid;
        double high;
    };

    const std::array<ToneCase, 5> toneCases { {
      { "Drum & Bass", 3.0, -1.5, 1.0 },
      { "Festival Drop", 3.0, -2.5, 1.5 },
      { "Techno Raw", 2.5, 1.0, -1.0 },
      { "Bright & Airy", 0.0, -1.0, 2.0 },
      { "Deep House", 2.0, -0.5, -2.0 },
    } };
    for (const auto & tc : toneCases) {
        const double lufs { runToneOnly(tc.low, tc.mid, tc.high) };
        QVERIFY2(std::abs(lufs - refToneLufs) <= 0.5,
                 qPrintable(QString { "tone=%1 lufs=%2 ref=%3" }.arg(tc.name).arg(lufs).arg(refToneLufs)));
    }

    // Part 2: Full-chain mastering presets on a wideband mix should stay close in LUFS
    const std::array<const char *, 16> presetNames {
        "90s Eurodance",
        "Acoustic & Ambient",
        "Bass Heavy",
        "Bright & Airy",
        "Classic Trance",
        "Deep House",
        "Drum & Bass",
        "Festival Drop",
        "Hip-Hop & Trap",
        "Lo-Fi Vintage",
        "Modern EDM",
        "Pop & Vocal",
        "Punchy",
        "Synthwave",
        "Techno Raw",
        "Transparent",
    };
    double minLufs { 100.0 };
    double maxLufs { -100.0 };
    QString summary;
    for (const char * name : presetNames) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-10.0));
        setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.0));
        const size_t idx { presetIndexByName(mm, name) };
        QVERIFY(idx < mm.factoryPresets().size());
        QVERIFY(mm.applyFactoryPreset(idx));
        mm.reset();
        auto buf { edmPinkMix };
        AudioContext ctx { .buffer = buf, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
        const double lufs { measureIntegratedLufs(buf) };
        minLufs = std::min(minLufs, lufs);
        maxLufs = std::max(maxLufs, lufs);
        summary += QString { "%1=%2 " }.arg(name).arg(lufs, 0, 'f', 2);
    }
    QVERIFY2(maxLufs - minLufs < 2.0, qPrintable(QString { "spread=%1 LU (%2)" }.arg(maxLufs - minLufs).arg(summary)));
}

void MagicMasterTest::test_newProfiles_shouldVoiceDistinctContoursAndDynamics()
{
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::Edm), 0);
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::FlatPink), 7);
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::PopVocal), 8);
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::AcousticAmbient), 9);
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::HipHopTrap), 10);
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::LoFiVintage), 11);
    QCOMPARE(static_cast<int>(MagicMaster::EqProfile::Custom), 12);
    QCOMPARE(MagicMaster::BuiltInProfileCount, size_t { 12 });
    QCOMPARE(MagicMaster::EqProfileCount, size_t { 13 });

    const size_t frames { 4096 };
    for (size_t i = 0; i < MagicMaster::BuiltInProfileCount; i++) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-10.0));
        setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.0));
        setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(i));
        QCOMPARE(mm.eqProfile(), static_cast<MagicMaster::EqProfile>(i));

        auto audio { makeEdmSignal(frames, 0.35) };
        AudioContext ctx { .buffer = audio, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);

        const double ceilLin { std::pow(10.0, (-1.0 + 0.1) / 20.0) };
        for (const double s : audio) {
            QVERIFY(std::isfinite(s));
            QVERIFY(std::abs(s) <= ceilLin);
        }
    }

    const SongContext emptyContext {};
    const auto edm { MagicMaster::eqProfileContour(MagicMaster::EqProfile::Edm, emptyContext) };
    const auto clubBass { MagicMaster::eqProfileContour(MagicMaster::EqProfile::ClubBass, emptyContext) };
    const auto houseWarm { MagicMaster::eqProfileContour(MagicMaster::EqProfile::HouseWarm, emptyContext) };
    const auto tranceAir { MagicMaster::eqProfileContour(MagicMaster::EqProfile::TranceAir, emptyContext) };
    const auto flatPink { MagicMaster::eqProfileContour(MagicMaster::EqProfile::FlatPink, emptyContext) };
    const auto popVocal { MagicMaster::eqProfileContour(MagicMaster::EqProfile::PopVocal, emptyContext) };
    const auto acoustic { MagicMaster::eqProfileContour(MagicMaster::EqProfile::AcousticAmbient, emptyContext) };
    const auto hipHop { MagicMaster::eqProfileContour(MagicMaster::EqProfile::HipHopTrap, emptyContext) };
    const auto lofi { MagicMaster::eqProfileContour(MagicMaster::EqProfile::LoFiVintage, emptyContext) };

    // Trance Air: brighter than EDM at 4.8 kHz & 13 kHz, while tamed below 0 dB at 4.8 kHz and <= -3.5 dB at 13 kHz
    QVERIFY(tranceAir[5] > edm[5]);
    QVERIFY(tranceAir[6] > edm[6]);
    QVERIFY(tranceAir[5] < 0.0);
    QVERIFY(tranceAir[6] <= -3.5);

    // Pop / Vocal: tighter 40 Hz sub than EDM, clearer 1.4 kHz & 4.8 kHz presence than Club Bass
    QVERIFY(popVocal[0] < edm[0]);
    QVERIFY(popVocal[4] > clubBass[4]);
    QVERIFY(popVocal[5] > clubBass[5]);

    // Acoustic / Ambient: gentle 85/200 Hz warmth and smoother 4.8 kHz rolloff vs Flat (Pink)
    QVERIFY(acoustic[1] > flatPink[1]);
    QVERIFY(acoustic[2] > flatPink[2]);
    QVERIFY(acoustic[5] < flatPink[5]);

    // Hip-Hop / Trap: deep 40 Hz sub, negative 200 Hz mud clearance, brighter top-end than Club Bass
    QVERIFY(hipHop[0] >= 6.0);
    QVERIFY(hipHop[2] < 0.0);
    QVERIFY(hipHop[4] > clubBass[4]);
    QVERIFY(hipHop[5] > clubBass[5]);
    QVERIFY(hipHop[6] > clubBass[6]);

    // Lo-Fi / Vintage: tamed 40 Hz sub, warmer 200/500 Hz body and stronger HF rolloff than House Warm
    QVERIFY(lofi[0] < 0.0);
    QVERIFY(lofi[2] > houseWarm[2]);
    QVERIFY(lofi[3] > houseWarm[3]);
    QVERIFY(lofi[5] < houseWarm[5]);
    QVERIFY(lofi[6] < houseWarm[6]);

    // Clipper headroom: Acoustic / Ambient shaves less than Hip-Hop / Trap on a hot mix
    const auto runProfileClipGr = [&](MagicMaster::EqProfile profile) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-10.0));
        setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.0));
        setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(profile));
        auto audio { makeEdmSignal(static_cast<size_t>(Rate), 0.75) };
        AudioContext ctx { .buffer = audio, .frameCount = static_cast<uint32_t>(Rate), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
        return std::abs(mm.clipperReductionDb());
    };
    const float acousticClipGr { runProfileClipGr(MagicMaster::EqProfile::AcousticAmbient) };
    const float trapClipGr { runProfileClipGr(MagicMaster::EqProfile::HipHopTrap) };
    QVERIFY2(acousticClipGr < trapClipGr, qPrintable(QString { "acousticClipGr=%1 trapClipGr=%2" }.arg(acousticClipGr).arg(trapClipGr)));

    // Stereo width: Lo-Fi / Vintage narrows relative to Trance Air on stereo material
    const auto runProfileWidth = [&](MagicMaster::EqProfile profile) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(profile));
        auto audio { makeEdmSignal(static_cast<size_t>(Rate / 2), 0.35) };
        AudioContext ctx { .buffer = audio, .frameCount = static_cast<uint32_t>(Rate / 2), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
        return mm.stereoWidthPercent();
    };
    const float lofiWidth { runProfileWidth(MagicMaster::EqProfile::LoFiVintage) };
    const float tranceWidth { runProfileWidth(MagicMaster::EqProfile::TranceAir) };
    QVERIFY2(lofiWidth < tranceWidth, qPrintable(QString { "lofiWidth=%1 tranceWidth=%2" }.arg(lofiWidth).arg(tranceWidth)));
}

void MagicMasterTest::test_calibrator_longBuffer_shouldMatchSerialAndHandleSilence()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);

    // 6 seconds triggers the parallel analyzer path (>= 5 s)
    const size_t totalFrames { static_cast<size_t>(Rate * 6.0) };
    const auto doubleStereo { makeEdmSignal(totalFrames, 0.25) };
    std::vector<float> stereo(doubleStereo.size(), 0.0f);
    for (size_t i = 0; i < doubleStereo.size(); i++) {
        stereo[i] = static_cast<float>(doubleStereo[i]);
    }

    const auto result { MagicMasterCalibrator::calibrate(mm, stereo, static_cast<uint32_t>(Rate)) };
    QVERIFY(result.valid);
    QVERIFY(result.hasMeasuredSpectrum);
    QVERIFY(std::isfinite(result.measuredInputLufs));
    QVERIFY(result.measuredInputLufs > -40.0);
    for (const double db : result.autoEqBandDb) {
        QVERIFY(std::isfinite(db));
    }
    for (const double db : result.multibandRefRmsDb) {
        QVERIFY(std::isfinite(db));
    }

    // Silent 6 s buffer must also join cleanly and return invalid calibration
    const std::vector<float> silent(totalFrames * 2, 0.0f);
    const auto silentResult { MagicMasterCalibrator::calibrate(mm, silent, static_cast<uint32_t>(Rate)) };
    QVERIFY(!silentResult.valid);
}

void MagicMasterTest::test_calibrator_highPassedBassHeavyMix_shouldNotBoostSubIntoSpike()
{
    const size_t totalFrames { static_cast<size_t>(Rate * 2.0) };

    const auto makePinkBed = [&](uint32_t seed) {
        std::mt19937 rng { seed };
        std::uniform_real_distribution<double> dist { -1.0, 1.0 };
        double b0 { 0.0 };
        double b1 { 0.0 };
        double b2 { 0.0 };
        std::vector<double> mono(totalFrames, 0.0);
        for (size_t i = 0; i < totalFrames; i++) {
            const double w { dist(rng) };
            b0 = 0.99765 * b0 + w * 0.0990460;
            b1 = 0.96300 * b1 + w * 0.2965164;
            b2 = 0.57000 * b2 + w * 1.0526913;
            mono[i] = (b0 + b1 + b2 + w * 0.1848) * 0.035;
        }
        return mono;
    };

    // 1. Cleanly high-passed (~35 Hz 4th-order) mix with strong 50-85 Hz bass (like "This Planet")
    const auto pinkHpf { makePinkBed(101u) };
    SvfFilter hpf1;
    SvfFilter hpf2;
    hpf1.calculateLowCut(35.0, Rate, 0.54119610);
    hpf2.calculateLowCut(35.0, Rate, 1.30656296);

    std::vector<float> hpMix(totalFrames * 2, 0.0f);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double raw { pinkHpf[i]
                           + 0.16 * std::sin(2.0 * std::numbers::pi * 50.0 * t)
                           + 0.22 * std::sin(2.0 * std::numbers::pi * 78.0 * t) };
        const float s { static_cast<float>(hpf2.process(hpf1.process(raw))) };
        hpMix[i * 2] = s;
        hpMix[i * 2 + 1] = s;
    }

    SpectrumAnalyzer specAnalyzer { Rate, 2 };
    specAnalyzer.process(hpMix.data(), hpMix.size());
    const auto specResult { specAnalyzer.calculate() };
    QVERIFY(specResult.isValid);

    for (const auto profile : { MagicMaster::EqProfile::TranceAir, MagicMaster::EqProfile::Edm }) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(profile));
        const auto cal { MagicMasterCalibrator::calibrate(mm, hpMix, static_cast<uint32_t>(Rate)) };
        QVERIFY(cal.valid);
        QVERIFY(cal.hasMeasuredSpectrum);
        // Calibrated sub reading above active HPF must not be dragged down by attenuated 25/31 Hz bins
        QVERIFY2(cal.measuredBandRelDb[0] > static_cast<double>(specResult.subDb) + 2.0,
                 qPrintable(QString { "profile=%1 calSub=%2 specSub=%3" }.arg(static_cast<int>(profile)).arg(cal.measuredBandRelDb[0]).arg(specResult.subDb)));
        // Must never slam +40 Hz boost on a cleanly high-passed bass-heavy mix
        QVERIFY2(cal.autoEqBandDb[0] <= 0.5,
                 qPrintable(QString { "profile=%1 autoEq[0]=%2 bass=%3" }.arg(static_cast<int>(profile)).arg(cal.autoEqBandDb[0]).arg(cal.measuredBandRelDb[1])));
    }

    // 2. Excess 32 Hz + 40 Hz sub boom still triggers a clear negative cut
    const auto pinkBoom { makePinkBed(202u) };
    std::vector<float> boomMix(totalFrames * 2, 0.0f);
    for (size_t i = 0; i < totalFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const float s { static_cast<float>(pinkBoom[i]
                                           + 0.35 * std::sin(2.0 * std::numbers::pi * 32.0 * t)
                                           + 0.35 * std::sin(2.0 * std::numbers::pi * 42.0 * t)) };
        boomMix[i * 2] = s;
        boomMix[i * 2 + 1] = s;
    }
    MagicMaster mmBoom;
    mmBoom.setSampleRate(Rate);
    setParam(mmBoom, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::Edm));
    const auto boomCal { MagicMasterCalibrator::calibrate(mmBoom, boomMix, static_cast<uint32_t>(Rate)) };
    QVERIFY(boomCal.valid);
    QVERIFY2(boomCal.autoEqBandDb[0] < -2.0, qPrintable(QString { "boomCal band0=%1" }.arg(boomCal.autoEqBandDb[0])));

    // 3. Genuinely thin low-end mix receives bounded upward support (<= SubMaxBoostDb)
    const auto pinkThin { makePinkBed(303u) };
    SvfFilter thinHpf1;
    SvfFilter thinHpf2;
    thinHpf1.calculateLowCut(160.0, Rate, 0.54119610);
    thinHpf2.calculateLowCut(160.0, Rate, 1.30656296);
    std::vector<float> thinMix(totalFrames * 2, 0.0f);
    for (size_t i = 0; i < totalFrames; i++) {
        const float s { static_cast<float>(thinHpf2.process(thinHpf1.process(pinkThin[i]))) };
        thinMix[i * 2] = s;
        thinMix[i * 2 + 1] = s;
    }
    MagicMaster mmThin;
    mmThin.setSampleRate(Rate);
    setParam(mmThin, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::Edm));
    const auto thinCal { MagicMasterCalibrator::calibrate(mmThin, thinMix, static_cast<uint32_t>(Rate)) };
    QVERIFY(thinCal.valid);
    QVERIFY2(thinCal.autoEqBandDb[0] > 0.5 && thinCal.autoEqBandDb[0] <= MagicMaster::SubMaxBoostDb + 1.0e-6,
             qPrintable(QString { "thinCal band0=%1" }.arg(thinCal.autoEqBandDb[0])));
}

void MagicMasterTest::test_stereoAir_lowCorrelationGuard_shouldNotWidenPhaseyMaterial()
{
    // 1. Verify exact boundary curve and monotonicity of guardStereoWidth
    QVERIFY(std::abs(MagicMaster::guardStereoWidth(1.35, 0.25) - 1.0) < 1.0e-9);
    QVERIFY(MagicMaster::guardStereoWidth(1.35, 0.20) < 1.0);
    QVERIFY(std::abs(MagicMaster::guardStereoWidth(1.35, 0.0) - 0.90) < 1.0e-9);
    QVERIFY(std::abs(MagicMaster::guardStereoWidth(1.35, -0.5) - 0.75) < 1.0e-9);
    QVERIFY(std::abs(MagicMaster::guardStereoWidth(1.35, -1.0) - 0.75) < 1.0e-9);
    QVERIFY(std::abs(MagicMaster::guardStereoWidth(1.35, 0.40) - 1.175) < 1.0e-9);
    QVERIFY(std::abs(MagicMaster::guardStereoWidth(1.35, 0.55) - 1.35) < 1.0e-9);
    QVERIFY(MagicMaster::guardStereoWidth(0.92, 0.20) <= 0.92 + 1.0e-9);

    const size_t totalFrames { static_cast<size_t>(Rate * 1.5) };
    const size_t measureStart { static_cast<size_t>(Rate * 0.5) };

    const auto makeStereoNoise = [&](double sideScale, uint32_t seed) {
        std::mt19937 rng { seed };
        std::uniform_real_distribution<double> dist { -1.0, 1.0 };
        std::vector<double> buf(totalFrames * 2, 0.0);
        for (size_t i = 0; i < totalFrames; i++) {
            const double mid { dist(rng) * 0.15 };
            const double side { dist(rng) * 0.15 * sideScale };
            buf[i * 2] = mid + side;
            buf[i * 2 + 1] = mid - side;
        }
        return buf;
    };

    const auto measureCorrelation = [&](std::span<const double> buf) {
        double lr { 0.0 };
        double ll { 0.0 };
        double rr { 0.0 };
        for (size_t i = measureStart; i < totalFrames; i++) {
            const double l { buf[i * 2] };
            const double r { buf[i * 2 + 1] };
            lr += l * r;
            ll += l * l;
            rr += r * r;
        }
        return lr / std::sqrt(std::max(1.0e-20, ll * rr));
    };

    // 2. Phasey/already-wide signal (corr ~ +0.20): TranceAir StereoAir must not widen and should improve correlation
    const auto wideInput { makeStereoNoise(0.82, 77u) }; // E[m^2 - s^2] / (m^2 + s^2) = (1 - 0.67)/(1 + 0.67) ~ 0.20
    const double inputCorr { measureCorrelation(wideInput) };
    QVERIFY2(inputCorr > 0.10 && inputCorr < 0.25, qPrintable(QString { "inputCorr=%1" }.arg(inputCorr)));

    MagicMaster mmWide;
    mmWide.setSampleRate(Rate);
    disableAllStages(mmWide);
    setParam(mmWide, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::TranceAir));
    setParam(mmWide, C::xmlKeyStereoEnabled(), 1.0f);

    auto wideOut { wideInput };
    AudioContext wideCtx { .buffer = wideOut, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mmWide.process(wideCtx);
    const double outCorr { measureCorrelation(wideOut) };
    QVERIFY2(mmWide.stereoWidthPercent() <= 100.0f,
             qPrintable(QString { "wide stereoWidthPercent=%1" }.arg(mmWide.stereoWidthPercent())));
    QVERIFY2(outCorr >= inputCorr,
             qPrintable(QString { "outCorr=%1 inputCorr=%2" }.arg(outCorr).arg(inputCorr)));

    // 3. Well-correlated stereo signal (corr ~ +0.85): TranceAir widens normally
    const auto normalInput { makeStereoNoise(0.28, 88u) }; // (1 - 0.078)/(1 + 0.078) ~ 0.85
    const double normalCorr { measureCorrelation(normalInput) };
    QVERIFY2(normalCorr > 0.75, qPrintable(QString { "normalCorr=%1" }.arg(normalCorr)));

    MagicMaster mmNormal;
    mmNormal.setSampleRate(Rate);
    disableAllStages(mmNormal);
    setParam(mmNormal, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::TranceAir));
    setParam(mmNormal, C::xmlKeyStereoEnabled(), 1.0f);

    auto normalOut { normalInput };
    AudioContext normalCtx { .buffer = normalOut, .frameCount = static_cast<uint32_t>(totalFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mmNormal.process(normalCtx);
    QVERIFY2(mmNormal.stereoWidthPercent() > 105.0f,
             qPrintable(QString { "normal stereoWidthPercent=%1" }.arg(mmNormal.stereoWidthPercent())));
}

void MagicMasterTest::test_inputTrim_shouldScaleRampAlignMultibandAndAutoCalibrate()
{
    // 1. Default inputGainDb is 0.0 and position helper round-trips
    MagicMaster mm;
    mm.setSampleRate(Rate);
    QVERIFY(std::abs(mm.inputGainDb()) < 1.0e-6);
    QVERIFY(std::abs(MagicMaster::inputGainDb(MagicMaster::inputGainPosition(7.3)) - 7.3) < 1.0e-4);

    // 2. Calibrator recommendation targets -16 LUFS and respects -1 dBFS peak cap
    const auto measureRecommendation = [&](double amplitude, double & outPeakDb, double & outLufs) {
        const size_t frames { static_cast<size_t>(Rate * 2) };
        const auto dbl { makeEdmSignal(frames, amplitude) };
        std::vector<float> flt(dbl.size(), 0.0f);
        for (size_t i = 0; i < dbl.size(); i++) {
            flt[i] = static_cast<float>(dbl[i]);
        }
        const auto cal { MagicMasterCalibrator::calibrate(mm, flt, static_cast<uint32_t>(Rate)) };
        outPeakDb = cal.measuredInputPeakDb;
        outLufs = cal.measuredInputLufs;
        return cal;
    };

    double quietPeak { 0.0 };
    double quietLufs { 0.0 };
    const auto quietCal { measureRecommendation(0.06, quietPeak, quietLufs) };
    QVERIFY(quietCal.valid);
    QVERIFY(quietCal.recommendedInputTrimDb > 0.0);
    QVERIFY(quietPeak + quietCal.recommendedInputTrimDb <= -0.95);

    double hotPeak { 0.0 };
    double hotLufs { 0.0 };
    const auto hotCal { measureRecommendation(0.45, hotPeak, hotLufs) };
    QVERIFY(hotCal.valid);
    QVERIFY(hotCal.recommendedInputTrimDb < 0.0);
    QVERIFY(hotPeak + hotCal.recommendedInputTrimDb <= -0.95);

    // 3. High-crest peaky signal: RMS/LUFS is quiet (~ -26 LUFS), but occasional peak sits near -3 dBFS -> capped by -1 dBFS peak headroom
    {
        const size_t frames { static_cast<size_t>(Rate * 2) };
        std::vector<float> cresty(frames * 2, 0.0f);
        for (size_t i = 0; i < frames; i++) {
            const double t { static_cast<double>(i) / Rate };
            double s { 0.05 * std::sin(2.0 * std::numbers::pi * 220.0 * t) };
            if (i % 24000 == 100) {
                s = 0.708; // ~ -3.0 dBFS spike
            }
            cresty[i * 2] = static_cast<float>(s);
            cresty[i * 2 + 1] = static_cast<float>(s);
        }
        const auto peakyCal { MagicMasterCalibrator::calibrate(mm, cresty, static_cast<uint32_t>(Rate)) };
        QVERIFY(peakyCal.valid);
        QVERIFY(peakyCal.measuredInputPeakDb > -3.5);
        QVERIFY2(peakyCal.recommendedInputTrimDb <= 2.2, qPrintable(QString { "trim=%1" }.arg(peakyCal.recommendedInputTrimDb)));
        QVERIFY(peakyCal.measuredInputPeakDb + peakyCal.recommendedInputTrimDb <= -0.95);
    }

    // 4. Live change ramps smoothly over ~20 ms, while reset() jumps immediately for deterministic offline render
    {
        MagicMaster trimMm;
        trimMm.setSampleRate(Rate);
        disableAllStages(trimMm);
        trimMm.applyCalibratedInputTrim(6.0);

        const size_t frames { 2048 }; // ~42.7 ms at 48 kHz
        std::vector<double> buf(frames * 2, 0.1);
        AudioContext ctx { .buffer = buf, .frameCount = static_cast<uint32_t>(frames), .sampleRate = static_cast<uint32_t>(Rate) };
        trimMm.process(ctx);

        const double expectedLinear { std::pow(10.0, 6.0 / 20.0) * 0.1 };
        // First sample starts ramping from unity (0.1), settled end samples match +6 dB
        QVERIFY(buf[0] < expectedLinear * 0.8);
        QVERIFY(std::abs(buf[(frames - 1) * 2] - expectedLinear) < 1.0e-4);

        // After reset(), offline render starts immediately at +6 dB on sample 0
        trimMm.reset();
        std::vector<double> offlineBuf(64 * 2, 0.1);
        AudioContext offCtx { .buffer = offlineBuf, .frameCount = 64, .sampleRate = static_cast<uint32_t>(Rate) };
        offCtx.offline = true;
        trimMm.process(offCtx);
        QVERIFY(std::abs(offlineBuf[0] - expectedLinear) < 1.0e-4);

        // Factory preset preserves calibrated Input Trim
        QVERIFY(trimMm.applyFactoryPreset(0));
        QVERIFY(std::abs(trimMm.inputGainDb() - 6.0) < 0.05);
    }
}

void MagicMasterTest::test_idleFastPath_silenceAfterAudio_shouldDecayMetersAndSettleIdle()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    QVERIFY(mm.isIdle());

    // 1. Live audio wakes meters and keeps isIdle() false while meters are active
    const size_t blockFrames { 512 };
    std::vector<double> tone(blockFrames * 2, 0.0);
    for (size_t b = 0; b < 50; b++) { // ~0.53 s at 48 kHz (past 400ms gating threshold for integrated LUFS)
        for (size_t i = 0; i < blockFrames; i++) {
            const size_t sampleIdx { b * blockFrames + i };
            const double s { 0.4 * std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(sampleIdx) / Rate) };
            tone[i * 2] = s;
            tone[i * 2 + 1] = s;
        }
        AudioContext ctx { .buffer = tone, .frameCount = static_cast<uint32_t>(blockFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }
    QVERIFY(!mm.isIdle());
    QVERIFY(mm.shortTermLufs() > -30.0f);
    QVERIFY(mm.truePeakDb() > -20.0f);
    QVERIFY(mm.truePeakHoldDb() > -20.0f);
    const float integratedDuringAudio { mm.integratedLufs() };
    QVERIFY(integratedDuringAudio > -30.0f);

    // 2. Live silence must keep ticking LUFS and True Peak until they reach their floors, then mark isIdle() true
    std::vector<double> silence(blockFrames * 2, 0.0);
    for (int block = 0; block < 750 && !mm.isIdle(); block++) { // up to 8 seconds at 48 kHz
        std::fill(silence.begin(), silence.end(), 0.0);
        AudioContext ctx { .buffer = silence, .frameCount = static_cast<uint32_t>(blockFrames), .sampleRate = static_cast<uint32_t>(Rate) };
        mm.process(ctx);
    }
    QVERIFY(mm.isIdle());
    QCOMPARE(mm.shortTermLufs(), -70.0f);
    QCOMPARE(mm.truePeakDb(), -70.0f);
    QCOMPARE(mm.truePeakHoldDb(), -70.0f);
    QVERIFY(mm.integratedLufs() > -30.0f);

    // 3. New tone wakes processing immediately
    AudioContext wakeCtx { .buffer = tone, .frameCount = static_cast<uint32_t>(blockFrames), .sampleRate = static_cast<uint32_t>(Rate) };
    mm.process(wakeCtx);
    QVERIFY(!mm.isIdle());
    const double peak { std::ranges::max(tone) };
    QVERIFY(peak > 0.05);
}

void MagicMasterTest::test_calibratedPeakNotches_detectAndProcess_shouldRespectTameModeAndGentle()
{
    // 1. Smooth -1 dB/oct tilted third-octave spectrum produces zero peak notches
    SpectrumAnalyzer::Result smoothSpec {};
    smoothSpec.isValid = true;
    const std::array<double, 29> thirdOctHz {
        25.0, 31.5, 40.0, 50.0, 63.0, 80.0, 100.0, 125.0, 160.0, 200.0,
        250.0, 315.0, 400.0, 500.0, 630.0, 794.0, 1000.0, 1250.0, 1600.0, 2000.0,
        2500.0, 3150.0, 4000.0, 5000.0, 6300.0, 8000.0, 10000.0, 12500.0, 16000.0
    };
    for (const double hz : thirdOctHz) {
        smoothSpec.bands.push_back(SpectrumAnalyzer::Band { hz, static_cast<float>(-1.0 * std::log2(hz / 1000.0)) });
    }
    std::array<MasterCalibration::PeakNotch, MasterCalibration::MaxPeakNotches> notches {};
    QCOMPARE(MagicMasterCalibrator::detectPeakNotches(smoothSpec, notches), size_t { 0 });

    // 2. Spikes at 50 Hz (+10 dB -> capped at -3.5 dB), 794 Hz (+6 dB), 2500 Hz (+5 dB), 4000 Hz (+4.5 dB) -> picks top 3 sorted by Hz
    auto spikySpec { smoothSpec };
    spikySpec.bands[3].levelDb += 10.0f; // 50 Hz
    spikySpec.bands[15].levelDb += 6.0f; // 794 Hz
    spikySpec.bands[20].levelDb += 5.0f; // 2500 Hz
    spikySpec.bands[22].levelDb += 4.5f; // 4000 Hz (4th largest, omitted by MaxPeakNotches=3)
    const size_t foundCount { MagicMasterCalibrator::detectPeakNotches(spikySpec, notches) };
    QCOMPARE(foundCount, size_t { 3 });
    QCOMPARE(notches[0].frequencyHz, 50.0);
    QVERIFY(std::abs(notches[0].gainDb - (-3.5)) < 1.0e-6);
    QCOMPARE(notches[0].q, 4.0);
    QCOMPARE(notches[1].frequencyHz, 794.0);
    QVERIFY(notches[1].gainDb < -1.5 && notches[1].gainDb > -3.5);
    QCOMPARE(notches[2].frequencyHz, 2500.0);

    // 3. Process dual-tone (50 Hz + 400 Hz, both below the live 1.2 kHz tamer floor) with flat 7-band EQ and a 50 Hz calibrated notch (-3.5 dB)
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);
    setParam(mm, C::xmlKeyEqEnabled(), 1.0f);

    MasterCalibration cal {};
    cal.valid = true;
    cal.hasMeasuredSpectrum = false;
    cal.peakNotchCount = 1;
    cal.peakNotches[0] = MasterCalibration::PeakNotch { 50.0, -3.5, 4.0 };
    mm.setCalibration(cal);
    mm.sync();

    const auto measure50Vs400RatioDb = [&](MagicMaster::TameMode mode, bool gentle) {
        setParam(mm, C::xmlKeyResonanceEnabled(), static_cast<float>(mode));
        setParam(mm, C::xmlKeyEqGentle(), gentle ? 1.0f : 0.0f);
        mm.reset();
        const size_t totalFrames { static_cast<size_t>(Rate * 0.6) };
        const size_t tailStart { static_cast<size_t>(Rate * 0.2) };
        std::vector<double> buf(totalFrames * 2, 0.0);
        for (size_t i = 0; i < totalFrames; i++) {
            const double t { static_cast<double>(i) / Rate };
            const double s { 0.25 * std::sin(2.0 * std::numbers::pi * 50.0 * t) + 0.25 * std::sin(2.0 * std::numbers::pi * 400.0 * t) };
            buf[i * 2] = s;
            buf[i * 2 + 1] = s;
        }
        for (size_t pos = 0; pos < totalFrames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, totalFrames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { buf.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }
        const double mag50 { toneMagnitudeAt(buf, tailStart, totalFrames - tailStart, 50.0) };
        const double mag400 { toneMagnitudeAt(buf, tailStart, totalFrames - tailStart, 400.0) };
        return 20.0 * std::log10(std::max(1.0e-12, mag50 / mag400));
    };

    const double offRatioDb { measure50Vs400RatioDb(MagicMaster::TameMode::Off, false) };
    QCOMPARE(mm.resonanceCutDb(), 0.0f);
    const double highsRatioDb { measure50Vs400RatioDb(MagicMaster::TameMode::Highs, false) };
    QCOMPARE(mm.resonanceCutDb(), 0.0f);
    const double gentleRatioDb { measure50Vs400RatioDb(MagicMaster::TameMode::Full, true) };
    const double gentleMeterCut { mm.resonanceCutDb() };
    const double fullRatioDb { measure50Vs400RatioDb(MagicMaster::TameMode::Full, false) };
    const double fullMeterCut { mm.resonanceCutDb() };

    // Highs ignores the calibrated 50 Hz notch cleanly (ratio matches Off)
    QVERIFY2(std::abs(highsRatioDb - offRatioDb) < 0.05, qPrintable(QString { "highs=%1 off=%2" }.arg(highsRatioDb).arg(offRatioDb)));
    // Full attenuates 50 Hz relative to 400 Hz by ~3.5 dB, and Gentle halves it
    QVERIFY2(fullRatioDb - offRatioDb < -3.0, qPrintable(QString { "fullDiff=%1" }.arg(fullRatioDb - offRatioDb)));
    QVERIFY2(gentleRatioDb - offRatioDb < -1.3 && gentleRatioDb - offRatioDb > -2.2, qPrintable(QString { "gentleDiff=%1" }.arg(gentleRatioDb - offRatioDb)));
    QVERIFY(fullMeterCut <= -3.4f);
    QVERIFY(std::abs(gentleMeterCut - (-1.75)) < 0.05);
}

void MagicMasterTest::test_profileLearner_medianRobustnessAndVoicingBounds()
{
    // Empty or silent measurements produce invalid profiles
    QVERIFY(!MagicMasterProfileLearner::learnFromMeasurements("Empty", {}).valid);
    MagicMasterProfileLearner::TrackMeasurements silent {};
    silent.valid = false;
    QVERIFY(!MagicMasterProfileLearner::learnFromMeasurements("Silent", { silent }).valid);

    // Helper to synthesize a reference TrackMeasurements with controlled tonal tilt, dynamics, and stereo spread
    const auto makeRef = [](double sub, double bass, double lowMid, double mid, double upperMid, double high, double air, double lufs, double peak, double lra, double midS2M, double highS2M) {
        MagicMasterProfileLearner::TrackMeasurements m {};
        m.valid = true;
        m.spectrum.isValid = true;
        m.spectrum.subDb = static_cast<float>(sub);
        m.spectrum.bassDb = static_cast<float>(bass);
        m.spectrum.lowMidDb = static_cast<float>(lowMid);
        m.spectrum.midDb = static_cast<float>(mid);
        m.spectrum.upperMidDb = static_cast<float>(upperMid);
        m.spectrum.highDb = static_cast<float>(high);
        m.spectrum.airDb = static_cast<float>(air);
        m.loudness.integratedLoudness = static_cast<float>(lufs);
        m.loudness.truePeak = static_cast<float>(peak);
        m.loudness.loudnessRange = static_cast<float>(lra);
        m.stereo.isValid = true;
        m.stereo.mid.hasEnergy = true;
        m.stereo.mid.sideToMidRatio = midS2M;
        m.stereo.high.hasEnergy = true;
        m.stereo.high.sideToMidRatio = highS2M;
        return m;
    };

    // 4 bright/loud/wide trance references + 1 dark extreme outlier -> median ignores the outlier
    const std::vector<MagicMasterProfileLearner::TrackMeasurements> tranceSet {
        makeRef(4.0, 3.8, 1.0, -0.2, 0.5, 0.2, -2.5, -8.0, -1.0, 3.0, 0.45, 0.65),
        makeRef(4.2, 3.6, 1.2, 0.0, 0.4, 0.0, -2.8, -8.2, -1.0, 3.2, 0.48, 0.62),
        makeRef(3.9, 3.9, 0.9, -0.1, 0.6, 0.1, -2.6, -7.8, -1.0, 2.8, 0.44, 0.60),
        makeRef(4.1, 3.7, 1.1, 0.1, 0.3, -0.1, -2.4, -8.1, -1.0, 3.1, 0.46, 0.64),
        makeRef(-15.0, -12.0, -8.0, 8.0, 8.0, -12.0, -20.0, -22.0, -2.0, 14.0, 0.05, 0.05) // outlier
    };
    const auto trance { MagicMasterProfileLearner::learnFromMeasurements("TranceRef", tranceSet) };
    QVERIFY(trance.valid);
    QCOMPARE(trance.sourceTrackCount, size_t { 5 });
    QCOMPARE(trance.name, std::string { "TranceRef" });
    QVERIFY(std::abs(trance.contour[1] - 3.8) < 0.25);
    QVERIFY(std::abs(trance.contour[6] - (-2.6)) < 0.3);
    QVERIFY(std::abs(trance.targetLufs - (-8.1)) < 0.2);

    // Compare against a warm/dynamic/narrow acoustic reference set
    const std::vector<MagicMasterProfileLearner::TrackMeasurements> dynamicSet {
        makeRef(0.5, 1.8, 2.2, 0.5, -0.4, -3.2, -8.5, -15.0, -1.5, 9.0, 0.18, 0.22),
        makeRef(0.8, 2.0, 2.0, 0.4, -0.3, -3.0, -8.0, -14.5, -1.2, 8.5, 0.20, 0.25)
    };
    const auto acoustic { MagicMasterProfileLearner::learnFromMeasurements("AcousticRef", dynamicSet) };
    QVERIFY(acoustic.valid);
    QVERIFY(trance.contour[5] > acoustic.contour[5] + 2.0);
    QVERIFY(trance.stereoHighWidthTrim > acoustic.stereoHighWidthTrim + 0.05);
    QVERIFY(trance.clipCeilingOffsetDb < acoustic.clipCeilingOffsetDb);
    QVERIFY(trance.mbLowPushScale > acoustic.mbLowPushScale);

    // Single-track smoothing & safety clamps on extreme values
    const auto extremeSingle { MagicMasterProfileLearner::learnFromMeasurements("Extreme", { makeRef(12.0, 14.0, -10.0, 0.0, 0.0, 8.0, 2.0, -5.0, -0.5, 1.5, 0.8, 0.9) }) };
    QVERIFY(extremeSingle.valid);
    QVERIFY(extremeSingle.contour[0] <= 7.5 && extremeSingle.contour[1] <= 6.5);
    QVERIFY(extremeSingle.contour[2] >= -0.5);
    QVERIFY(extremeSingle.contour[6] <= -1.5);

    // Threshold estimation bounds
    const double thLoud { MagicMasterProfileLearner::computeThresholdForTargetLufs(-8.0, -1.0) };
    QVERIFY(thLoud <= -6.0 && thLoud >= -10.0);
    const double thQuiet { MagicMasterProfileLearner::computeThresholdForTargetLufs(-16.0, -1.2) };
    QCOMPARE(thQuiet, -1.2);
}

void MagicMasterTest::test_customProfile_shouldApplyContourAndRecalculateCalibratedEq()
{
    MagicMaster mm;
    mm.setSampleRate(Rate);
    disableAllStages(mm);
    setParam(mm, C::xmlKeyEqEnabled(), 1.0f);

    MasterProfile custom {};
    custom.valid = true;
    custom.name = "MyReference";
    custom.sourceTrackCount = 6;
    custom.contour = { 5.5, 4.5, 1.8, 0.0, 0.2, 1.0, -2.0 };
    custom.mbLowAttackMs = 30.0;
    custom.mbLowRatioScale = 1.1;
    custom.mbLowPushScale = 1.1;
    custom.mbThresholdTrimDb = 0.5;
    custom.stereoMidWidthTrim = 0.06;
    custom.stereoHighWidthTrim = 0.12;
    custom.stereoSheenOffsetDb = 2.0;
    custom.clipCeilingOffsetDb = 1.0;
    custom.clipKneeDb = 2.5;
    custom.targetLufs = -8.5;
    custom.targetLra = 3.2;

    MasterCalibration cal {};
    cal.valid = true;
    cal.hasMeasuredSpectrum = true;
    cal.measuredBandRelDb = { 0.0, 0.0, 0.0, 0.0, 0.0, -3.5, -8.0 };
    cal.autoEqBandDb = MagicMaster::computeAutoEqGains(cal.measuredBandRelDb, MagicMaster::EqProfile::Edm, mm.songContext(), MagicMaster::CalibratedEqSlope, 1.0);
    mm.setCalibration(cal);
    mm.setCustomProfile(custom);
    mm.sync();

    const float edmHighDb { mm.autoEqBandDb(5) };

    // Switching to EqProfile::Custom immediately applies the custom contour and recalculates calibrated EQ without rescan
    setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::Custom));
    QCOMPARE(mm.eqProfile(), MagicMaster::EqProfile::Custom);
    QVERIFY(std::abs(mm.autoEqBandDb(5) - edmHighDb) > 1.5f);
    const auto expectedCustomEq { MagicMaster::computeAutoEqGains(cal.measuredBandRelDb, MagicMaster::EqProfile::Custom, mm.songContext(), MagicMaster::CalibratedEqSlope, 1.0, &custom) };
    QVERIFY(std::abs(mm.autoEqBandDb(5) - static_cast<float>(expectedCustomEq[5])) < 0.01f);
    QVERIFY(QString::fromStdString(mm.songContextSummary()).contains("Learned: MyReference (6t)"));

    // Updating the custom profile while already on Custom updates calibrated EQ immediately
    custom.contour[5] = -5.0;
    mm.setCustomProfile(custom);
    mm.sync();
    QVERIFY(mm.autoEqBandDb(5) < 0.0f);

    // Switching back to Edm restores built-in voicing cleanly
    setParam(mm, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::Edm));
    QVERIFY(std::abs(mm.autoEqBandDb(5) - edmHighDb) < 0.01f);
}

void MagicMasterTest::test_liveAutoEq_basslessBridgeToDrop_shouldNotWindUpLowEndBoom()
{
    const size_t bridgeFrames { static_cast<size_t>(Rate * 6.0) };
    const size_t dropFrames { static_cast<size_t>(Rate * 2.0) };
    const size_t beatFrames { static_cast<size_t>(Rate * 0.4) };

    // 6-second mid-only bridge (200 Hz, 500 Hz, 1400 Hz, 4800 Hz; zero sub/bass)
    std::vector<double> bridge(bridgeFrames * 2, 0.0);
    for (size_t i = 0; i < bridgeFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s {
            0.055 * std::sin(2.0 * std::numbers::pi * 200.0 * t)
            + 0.055 * std::sin(2.0 * std::numbers::pi * 500.0 * t)
            + 0.050 * std::sin(2.0 * std::numbers::pi * 1400.0 * t)
            + 0.040 * std::sin(2.0 * std::numbers::pi * 4800.0 * t)
        };
        bridge[i * 2] = s;
        bridge[i * 2 + 1] = s;
    }

    // 2-second full-band EDM drop (kick transient + 55 Hz / 85 Hz bass + mids)
    std::vector<double> drop(dropFrames * 2, 0.0);
    for (size_t i = 0; i < dropFrames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double beatPhase { std::fmod(t, 0.45) };
        const double kickEnv { std::exp(-beatPhase * 22.0) };
        const double kick { 0.25 * kickEnv * std::sin(2.0 * std::numbers::pi * (50.0 + 110.0 * kickEnv) * beatPhase) };
        const double bass { 0.12 * std::sin(2.0 * std::numbers::pi * 55.0 * t) + 0.10 * std::sin(2.0 * std::numbers::pi * 85.0 * t) };
        const double mids {
            0.04 * std::sin(2.0 * std::numbers::pi * 200.0 * t)
            + 0.05 * std::sin(2.0 * std::numbers::pi * 500.0 * t)
            + 0.05 * std::sin(2.0 * std::numbers::pi * 1400.0 * t)
            + 0.025 * std::sin(2.0 * std::numbers::pi * 4800.0 * t)
        };
        const double s { kick + bass + mids };
        drop[i * 2] = s;
        drop[i * 2 + 1] = s;
    }

    const auto processChunked = [](MagicMaster & mm, std::vector<double> & buf, size_t frames) {
        for (size_t pos = 0; pos < frames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, frames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { buf.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mm.process(ctx);
        }
    };

    const auto rmsDb = [](std::span<const double> buf, size_t startFrame, size_t count) {
        double sq { 0.0 };
        for (size_t f = startFrame; f < startFrame + count; f++) {
            sq += 0.5 * (buf[f * 2] * buf[f * 2] + buf[f * 2 + 1] * buf[f * 2 + 1]);
        }
        return 10.0 * std::log10(std::max(1.0e-12, sq / static_cast<double>(count)));
    };

    // 1. Isolated SubClean + Live Auto-EQ: bassless bridge must not wind up Sub/Bass bands or boom on Beat 0
    {
        MagicMaster mmEq;
        mmEq.setSampleRate(Rate);
        disableAllStages(mmEq);
        setParam(mmEq, C::xmlKeySubCleanEnabled(), 1.0f);
        setParam(mmEq, C::xmlKeyEqEnabled(), 1.0f);
        setParam(mmEq, C::xmlKeyInputGain(), MagicMaster::inputGainPosition(6.0));

        auto bridgeBuf { bridge };
        processChunked(mmEq, bridgeBuf, bridgeFrames);

        QVERIFY2(mmEq.autoEqBandDb(0) <= 0.25f, qPrintable(QString { "end-of-bridge sub band0=%1" }.arg(mmEq.autoEqBandDb(0))));
        QVERIFY2(mmEq.autoEqBandDb(1) <= 0.25f, qPrintable(QString { "end-of-bridge bass band1=%1" }.arg(mmEq.autoEqBandDb(1))));

        auto dropAfterBridge { drop };
        float maxBeat0SubDb { 0.0f };
        float maxBeat0BassDb { 0.0f };
        for (size_t pos = 0; pos < dropFrames; pos += 512) {
            const uint32_t n { static_cast<uint32_t>(std::min<size_t>(512, dropFrames - pos)) };
            AudioContext ctx { .buffer = std::span<double> { dropAfterBridge.data() + pos * 2, static_cast<size_t>(n) * 2 }, .frameCount = n, .sampleRate = static_cast<uint32_t>(Rate) };
            mmEq.process(ctx);
            if (pos < beatFrames) {
                maxBeat0SubDb = std::max(maxBeat0SubDb, mmEq.autoEqBandDb(0));
                maxBeat0BassDb = std::max(maxBeat0BassDb, mmEq.autoEqBandDb(1));
            }
        }
        QVERIFY2(maxBeat0SubDb <= 0.5f, qPrintable(QString { "beat0 maxBeat0SubDb=%1" }.arg(maxBeat0SubDb)));
        QVERIFY2(maxBeat0BassDb <= 0.5f, qPrintable(QString { "beat0 maxBeat0BassDb=%1" }.arg(maxBeat0BassDb)));

        setParam(mmEq, C::xmlKeyEqEnabled(), 0.0f);
        mmEq.reset();
        auto dropSolo { drop };
        processChunked(mmEq, dropSolo, dropFrames);

        const double seq55Mag { toneMagnitudeAt(dropAfterBridge, 0, beatFrames, 55.0) };
        const double solo55Mag { toneMagnitudeAt(dropSolo, 0, beatFrames, 55.0) };
        const double delta55Db { 20.0 * std::log10(std::max(1.0e-12, seq55Mag) / std::max(1.0e-12, solo55Mag)) };
        QVERIFY2(delta55Db <= 1.0, qPrintable(QString { "55Hz beat0 delta55Db=%1" }.arg(delta55Db)));

        const double seq85Mag { toneMagnitudeAt(dropAfterBridge, 0, beatFrames, 85.0) };
        const double solo85Mag { toneMagnitudeAt(dropSolo, 0, beatFrames, 85.0) };
        const double delta85Db { 20.0 * std::log10(std::max(1.0e-12, seq85Mag) / std::max(1.0e-12, solo85Mag)) };
        QVERIFY2(delta85Db <= 1.0, qPrintable(QString { "85Hz beat0 delta85Db=%1" }.arg(delta85Db)));
    }

    // 2. Full mastering rack: bridge -> drop with Live Auto-EQ enabled must not beat-0 boom hotter than EQ bypassed
    const auto runFullRack = [&](bool eqEnabled) {
        MagicMaster mm;
        mm.setSampleRate(Rate);
        disableAllStages(mm);
        setParam(mm, C::xmlKeySubCleanEnabled(), 1.0f);
        setParam(mm, C::xmlKeyEqEnabled(), eqEnabled ? 1.0f : 0.0f);
        setParam(mm, C::xmlKeyMultibandEnabled(), 1.0f);
        setParam(mm, C::xmlKeyClipperEnabled(), 1.0f);
        setParam(mm, C::xmlKeyLimiterEnabled(), 1.0f);
        setParam(mm, C::xmlKeyInputGain(), MagicMaster::inputGainPosition(6.0));
        setParam(mm, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-10.8));
        setParam(mm, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.2));

        auto bridgeBuf { bridge };
        processChunked(mm, bridgeBuf, bridgeFrames);

        auto dropBuf { drop };
        processChunked(mm, dropBuf, dropFrames);
        return rmsDb(dropBuf, 0, beatFrames);
    };

    const double eqOnFirstBeatDb { runFullRack(true) };
    const double eqOffFirstBeatDb { runFullRack(false) };
    QVERIFY2(eqOnFirstBeatDb <= eqOffFirstBeatDb + 0.5,
             qPrintable(QString { "eqOnFirstBeatDb=%1 eqOffFirstBeatDb=%2" }.arg(eqOnFirstBeatDb).arg(eqOffFirstBeatDb)));
}

void MagicMasterTest::test_autoEqEvaluation_shouldFlagCappedBandsAndBassExcessHold()
{
    SongContext denseCtx {};
    denseCtx.hasSongData = true;
    denseCtx.arrangementDensity = 0.8;

    // 1. Balanced spectrum matching EDM contour -> zero bands limited
    const auto edmContour { MagicMaster::eqProfileContour(MagicMaster::EqProfile::Edm, denseCtx) };
    const auto balancedEval { MagicMaster::computeAutoEqEvaluation(edmContour, MagicMaster::EqProfile::Edm, denseCtx, MagicMaster::CalibratedEqSlope, 1.0) };
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY(!balancedEval[b].limited);
        QVERIFY(!balancedEval[b].bassExcessHeld);
        QVERIFY(std::abs(balancedEval[b].appliedDb) < 1.0e-9);
    }

    // 2. Dark + muddy spectrum (similar to Black Winter: low 4.8k/13k, high 85Hz/200Hz, low 40Hz sub)
    const std::array<double, MagicMaster::EqBandCount> darkMuddy { -0.4, 10.2, 7.8, 3.9, 0.4, -10.5, -18.2 };
    const auto darkEval { MagicMaster::computeAutoEqEvaluation(darkMuddy, MagicMaster::EqProfile::Edm, denseCtx, MagicMaster::CalibratedEqSlope, 1.0) };

    // 40 Hz Sub held at 0 dB by 85 Hz bass excess
    QVERIFY(darkEval[0].limited);
    QVERIFY(darkEval[0].bassExcessHeld);
    QCOMPARE(darkEval[0].appliedDb, 0.0);
    QCOMPARE(darkEval[0].limitDb, 0.0);
    QVERIFY(darkEval[0].desiredDb > 2.0);

    // 200 Hz Low-Mid capped at -3.0 dB
    QVERIFY(darkEval[2].limited);
    QVERIFY(!darkEval[2].bassExcessHeld);
    QCOMPARE(darkEval[2].appliedDb, -MagicMaster::LowMidMaxCutDb);
    QCOMPARE(darkEval[2].limitDb, -MagicMaster::LowMidMaxCutDb);
    QVERIFY(darkEval[2].desiredDb < -MagicMaster::LowMidMaxCutDb);

    // 4.8 kHz Highs capped at +6.0 dB
    QVERIFY(darkEval[5].limited);
    QCOMPARE(darkEval[5].appliedDb, 6.0);
    QCOMPARE(darkEval[5].limitDb, 6.0);
    QVERIFY(darkEval[5].desiredDb > 6.5);

    // 13 kHz Air capped at +2.5 dB
    QVERIFY(darkEval[6].limited);
    QCOMPARE(darkEval[6].appliedDb, MagicMaster::AirMaxBoostDb);
    QCOMPARE(darkEval[6].limitDb, MagicMaster::AirMaxBoostDb);
    QVERIFY(darkEval[6].desiredDb > 9.0);

    // 3. Small shortfall (< 0.5 dB beyond cap) is NOT flagged as limited
    std::array<double, MagicMaster::EqBandCount> tinyOverCap { edmContour };
    // Want raw ~2.8 dB on Air (cap is 2.5 -> shortfall 0.3 dB < 0.5 dB)
    const double targetAirRaw { MagicMaster::AirMaxBoostDb + 0.3 };
    tinyOverCap[6] = edmContour[6] - (targetAirRaw / MagicMaster::CalibratedEqSlope + 0.25);
    const auto tinyEval { MagicMaster::computeAutoEqEvaluation(tinyOverCap, MagicMaster::EqProfile::Edm, denseCtx, MagicMaster::CalibratedEqSlope, 1.0) };
    QCOMPARE(tinyEval[6].appliedDb, MagicMaster::AirMaxBoostDb);
    QVERIFY(!tinyEval[6].limited);

    // 4. Gentle mode halves caps and flags bands exceeding the halved caps
    std::array<double, MagicMaster::EqBandCount> gentleTest { edmContour };
    gentleTest[5] = edmContour[5] - 10.0; // desired in Gentle = (10 - 0.25)*0.85*0.5 = 4.14 > 3.0 cap
    const auto gentleEval { MagicMaster::computeAutoEqEvaluation(gentleTest, MagicMaster::EqProfile::Edm, denseCtx, MagicMaster::CalibratedEqSlope, MagicMaster::GentleEqStrength) };
    QVERIFY(gentleEval[5].limited);
    QCOMPARE(gentleEval[5].appliedDb, 3.0);
    QCOMPARE(gentleEval[5].limitDb, 3.0);
    QVERIFY(gentleEval[5].desiredDb > 3.5);
}

void MagicMasterTest::test_limitTelemetry_shouldUpdateOnCalibrationToggleAndClear()
{
    namespace C = Constants::NahdXml;

    MagicMaster mm;
    mm.setSampleRate(Rate);

    SongContext ctx {};
    ctx.hasSongData = true;
    ctx.arrangementDensity = 0.8;
    mm.setSongContext(ctx);

    // 1. Dark calibrated spectrum flags 13 kHz Air and 4.8 kHz Highs immediately on sync()
    MasterCalibration cal {};
    cal.valid = true;
    cal.hasMeasuredSpectrum = true;
    cal.measuredBandRelDb = { -0.4, 10.2, 7.8, 3.9, 0.4, -10.5, -18.2 };
    cal.measuredInputLufs = -38.0; // wants +22.0 dB -> hits +18 dB range cap
    cal.measuredInputPeakDb = -25.0;
    cal.recommendedInputTrimDb = MagicMaster::MaxInputGainDb;
    mm.setCalibration(cal);
    setParam(mm, C::xmlKeyInputGain(), MagicMaster::inputGainPosition(MagicMaster::MaxInputGainDb));
    mm.sync();

    QVERIFY(mm.anyAutoEqBandLimited());
    QVERIFY(mm.autoEqBandLimited(6));
    QVERIFY(mm.autoEqBandLimited(5));
    QVERIFY(mm.autoEqBandBassExcessHeld(0));
    QVERIFY(mm.autoEqBandDesiredDb(6) > 9.0f);
    QCOMPARE(mm.autoEqBandLimitDb(6), static_cast<float>(MagicMaster::AirMaxBoostDb));

    const auto rangeTrimLimit { mm.inputTrimLimit() };
    QCOMPARE(rangeTrimLimit.reason, MagicMaster::InputTrimLimit::Reason::RangeLimit);
    QVERIFY(std::abs(rangeTrimLimit.desiredDb - 22.0) < 0.1);
    QVERIFY(std::abs(rangeTrimLimit.appliedDb - MagicMaster::MaxInputGainDb) < 0.1);

    // 2. Peak-headroom cap reports PeakHeadroom when trim sits near recommendedInputTrimDb
    MasterCalibration peakCal {};
    peakCal.valid = true;
    peakCal.hasMeasuredSpectrum = false;
    peakCal.measuredInputLufs = -26.0; // wants +10.0 dB
    peakCal.measuredInputPeakDb = -3.0; // peakCap = +2.0 dB (< +10 - 2)
    peakCal.recommendedInputTrimDb = 2.0;
    mm.setCalibration(peakCal);
    setParam(mm, C::xmlKeyInputGain(), MagicMaster::inputGainPosition(2.0));
    mm.sync();

    const auto peakTrimLimit { mm.inputTrimLimit() };
    QCOMPARE(peakTrimLimit.reason, MagicMaster::InputTrimLimit::Reason::PeakHeadroom);
    QVERIFY(std::abs(peakTrimLimit.desiredDb - 10.0) < 0.1);
    QVERIFY(std::abs(peakTrimLimit.appliedDb - 2.0) < 0.1);

    // Moving Input Trim away manually clears PeakHeadroom warning
    setParam(mm, C::xmlKeyInputGain(), MagicMaster::inputGainPosition(4.0));
    mm.sync();
    QCOMPARE(mm.inputTrimLimit().reason, MagicMaster::InputTrimLimit::Reason::None);

    // 3. Re-apply dark calibration, toggle Auto EQ off -> warnings clear immediately without process()
    mm.setCalibration(cal);
    mm.sync();
    QVERIFY(mm.anyAutoEqBandLimited());
    setParam(mm, C::xmlKeyEqEnabled(), 0.0f);
    mm.sync();
    QVERIFY(!mm.anyAutoEqBandLimited());
    QVERIFY(!mm.autoEqBandLimited(6));

    // Re-enabling Auto EQ restores warnings
    setParam(mm, C::xmlKeyEqEnabled(), 1.0f);
    mm.sync();
    QVERIFY(mm.anyAutoEqBandLimited());

    // 4. clearCalibration() clears both Auto EQ and Input Trim limits
    mm.clearCalibration();
    mm.sync();
    QVERIFY(!mm.anyAutoEqBandLimited());
    QCOMPARE(mm.inputTrimLimit().reason, MagicMaster::InputTrimLimit::Reason::None);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(magic_master_test, noteahead::MagicMasterTest)
