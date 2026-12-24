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

#include "de_esser_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../de_esser.hpp"
#include "../../de_esser_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace noteahead {

namespace {

constexpr double Rate { 48000.0 };
namespace C = Constants::NahdXml;

void setParameter(DeEsser & deEsser, const QString & key, float value)
{
    if (const auto p = deEsser.parameter(key.toStdString()); p) {
        p->get().update(value);
    }
    deEsser.sync();
}

std::vector<double> renderSine(size_t frames, double frequencyHz, double amplitude, double sampleRate = Rate)
{
    std::vector<double> buffer(frames * 2, 0.0);
    for (size_t i { 0 }; i < frames; i++) {
        const double sample { amplitude * std::sin(2.0 * std::numbers::pi * frequencyHz * static_cast<double>(i) / sampleRate) };
        buffer[i * 2] = sample;
        buffer[i * 2 + 1] = sample;
    }
    return buffer;
}

double rmsDb(const std::vector<double> & stereoBuffer, size_t channel, size_t startFrame, size_t endFrame)
{
    double sumSq { 0.0 };
    const size_t count { endFrame - startFrame };
    for (size_t i { startFrame }; i < endFrame; i++) {
        const double s { stereoBuffer[i * 2 + channel] };
        sumSq += s * s;
    }
    const double rms { std::sqrt(sumSq / static_cast<double>(std::max<size_t>(1, count))) };
    return 20.0 * std::log10(std::max(1.0e-12, rms));
}

double toneAmplitudeAt(const std::vector<double> & stereoBuffer, size_t channel, size_t startFrame, size_t endFrame, double frequencyHz, double sampleRate = Rate)
{
    double real { 0.0 };
    double imag { 0.0 };
    const size_t count { endFrame - startFrame };
    for (size_t i { startFrame }; i < endFrame; i++) {
        const double phase { 2.0 * std::numbers::pi * frequencyHz * static_cast<double>(i) / sampleRate };
        const double s { stereoBuffer[i * 2 + channel] };
        real += s * std::cos(phase);
        imag += s * std::sin(phase);
    }
    return 2.0 * std::hypot(real, imag) / static_cast<double>(std::max<size_t>(1, count));
}

void runInBlocks(DeEsser & deEsser, std::vector<double> & buffer, double sampleRate = Rate)
{
    const size_t totalFrames { buffer.size() / 2 };
    constexpr uint32_t BlockSize { 256 };
    for (size_t offset { 0 }; offset < totalFrames; offset += BlockSize) {
        const uint32_t count { static_cast<uint32_t>(std::min<size_t>(BlockSize, totalFrames - offset)) };
        AudioContext context {
            std::span<double> { buffer.data() + offset * 2, static_cast<size_t>(count) * 2 },
            count,
            static_cast<uint32_t>(sampleRate),
            120.0,
            {}
        };
        deEsser.ensureSampleRate(sampleRate);
        deEsser.process(context);
    }
}

double linearFromDb(double db)
{
    return std::pow(10.0, db / 20.0);
}

} // namespace

void DeEsserTest::test_idleAndZeroRange_shouldLeaveSignalFlat()
{
    for (const auto mode : { DeEsser::FilterType::SplitBand, DeEsser::FilterType::Bell, DeEsser::FilterType::Wideband }) {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(mode));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(0.0));

        auto buf { renderSine(4800, 7000.0, linearFromDb(-6.0) * std::numbers::sqrt2) };
        const double inDb { rmsDb(buf, 0, 2400, 4800) };
        runInBlocks(deEsser, buf);
        const double outDb { rmsDb(buf, 0, 2400, 4800) };

        QVERIFY2(std::abs(outDb - inDb) < 0.05, qPrintable(QString::number(outDb - inDb)));
        QVERIFY(deEsser.reductionDb() < 0.01f);
        QVERIFY(deEsser.isSettled());
    }
}

void DeEsserTest::test_splitBand_shouldAttenuateSibilanceWhilePreservingLows()
{
    DeEsser deEsser;
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::SplitBand));
    setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(4500.0));
    setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-24.0));
    setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(12.0));
    setParameter(deEsser, C::xmlKeyRatio(), DeEsser::ratioPosition(10.0));
    setParameter(deEsser, C::xmlKeyAttack(), DeEsser::attackPosition(0.2));

    constexpr size_t Frames { 9600 };
    std::vector<double> buf(Frames * 2, 0.0);
    const double lowAmp { linearFromDb(-12.0) * std::numbers::sqrt2 };
    const double highAmp { linearFromDb(-9.0) * std::numbers::sqrt2 };
    for (size_t i { 0 }; i < Frames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s { lowAmp * std::sin(2.0 * std::numbers::pi * 300.0 * t) + highAmp * std::sin(2.0 * std::numbers::pi * 8000.0 * t) };
        buf[i * 2] = s;
        buf[i * 2 + 1] = s;
    }

    runInBlocks(deEsser, buf);

    const double outLow { toneAmplitudeAt(buf, 0, 4800, 9600, 300.0) };
    const double outHigh { toneAmplitudeAt(buf, 0, 4800, 9600, 8000.0) };
    const double lowDiffDb { 20.0 * std::log10(outLow / lowAmp) };
    const double highDiffDb { 20.0 * std::log10(outHigh / highAmp) };

    QVERIFY2(std::abs(lowDiffDb) < 0.3, qPrintable(QString { "Low changed by %1 dB" }.arg(lowDiffDb)));
    QVERIFY2(highDiffDb < -8.0, qPrintable(QString { "High only cut by %1 dB" }.arg(highDiffDb)));
}

void DeEsserTest::test_bell_shouldAttenuateTargetWhilePreservingLowsAndAir()
{
    DeEsser deEsser;
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::Bell));
    setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(6000.0));
    setParameter(deEsser, C::xmlKeyQ(), DeEsser::qPosition(3.0));
    setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-24.0));
    setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(14.0));
    setParameter(deEsser, C::xmlKeyRatio(), DeEsser::ratioPosition(10.0));
    setParameter(deEsser, C::xmlKeyAttack(), DeEsser::attackPosition(0.2));

    constexpr size_t Frames { 9600 };
    std::vector<double> buf(Frames * 2, 0.0);
    const double lowAmp { linearFromDb(-15.0) * std::numbers::sqrt2 };
    const double sibAmp { linearFromDb(-9.0) * std::numbers::sqrt2 };
    const double airAmp { linearFromDb(-18.0) * std::numbers::sqrt2 };
    for (size_t i { 0 }; i < Frames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s {
            lowAmp * std::sin(2.0 * std::numbers::pi * 300.0 * t)
            + sibAmp * std::sin(2.0 * std::numbers::pi * 6000.0 * t)
            + airAmp * std::sin(2.0 * std::numbers::pi * 15000.0 * t)
        };
        buf[i * 2] = s;
        buf[i * 2 + 1] = s;
    }

    runInBlocks(deEsser, buf);

    const double lowDiffDb { 20.0 * std::log10(toneAmplitudeAt(buf, 0, 4800, 9600, 300.0) / lowAmp) };
    const double sibDiffDb { 20.0 * std::log10(toneAmplitudeAt(buf, 0, 4800, 9600, 6000.0) / sibAmp) };
    const double airDiffDb { 20.0 * std::log10(toneAmplitudeAt(buf, 0, 4800, 9600, 15000.0) / airAmp) };

    QVERIFY2(std::abs(lowDiffDb) < 0.3, qPrintable(QString { "Low changed by %1 dB" }.arg(lowDiffDb)));
    QVERIFY2(sibDiffDb < -9.0, qPrintable(QString { "Bell target only cut by %1 dB" }.arg(sibDiffDb)));
    QVERIFY2(airDiffDb > -1.8, qPrintable(QString { "Air over-attenuated by %1 dB" }.arg(airDiffDb)));
}

void DeEsserTest::test_wideband_shouldAttenuateBroadbandOnSibilance()
{
    DeEsser deEsser;
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::Wideband));
    setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(6000.0));
    setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-24.0));
    setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(10.0));
    setParameter(deEsser, C::xmlKeyRatio(), DeEsser::ratioPosition(10.0));
    setParameter(deEsser, C::xmlKeyAttack(), DeEsser::attackPosition(0.2));

    constexpr size_t Frames { 9600 };
    std::vector<double> buf(Frames * 2, 0.0);
    const double lowAmp { linearFromDb(-15.0) * std::numbers::sqrt2 };
    const double sibAmp { linearFromDb(-9.0) * std::numbers::sqrt2 };
    for (size_t i { 0 }; i < Frames; i++) {
        const double t { static_cast<double>(i) / Rate };
        const double s { lowAmp * std::sin(2.0 * std::numbers::pi * 300.0 * t) + sibAmp * std::sin(2.0 * std::numbers::pi * 6000.0 * t) };
        buf[i * 2] = s;
        buf[i * 2 + 1] = s;
    }

    runInBlocks(deEsser, buf);

    const double lowDiffDb { 20.0 * std::log10(toneAmplitudeAt(buf, 0, 4800, 9600, 300.0) / lowAmp) };
    const double sibDiffDb { 20.0 * std::log10(toneAmplitudeAt(buf, 0, 4800, 9600, 6000.0) / sibAmp) };
    QVERIFY2(lowDiffDb < -7.0, qPrintable(QString { "Wideband did not dip broadband: %1 dB" }.arg(lowDiffDb)));
    QVERIFY2(std::abs(lowDiffDb - sibDiffDb) < 0.5, qPrintable(QString { "Wideband unevenly scaled low vs high: %1 vs %2" }.arg(lowDiffDb).arg(sibDiffDb)));
}

void DeEsserTest::test_relativeDetector_shouldBeLevelIndependentAndImmuneToVowelsAndSilence()
{
    const auto measureReduction = [](auto generator) {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::SplitBand));
        setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Relative));
        setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(5500.0));
        setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-18.0));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(12.0));
        setParameter(deEsser, C::xmlKeyRatio(), DeEsser::ratioPosition(6.0));
        setParameter(deEsser, C::xmlKeyAttack(), DeEsser::attackPosition(0.3));

        std::vector<double> buf(9600 * 2, 0.0);
        generator(buf);
        runInBlocks(deEsser, buf);
        return deEsser.reductionDb();
    };

    // 1. Quiet (-36 dBFS) vs loud (-6 dBFS) sibilant trigger nearly equally in Relative mode
    const float loudSibGr = measureReduction([](std::vector<double> & buf) {
        buf = renderSine(buf.size() / 2, 7500.0, linearFromDb(-6.0) * std::numbers::sqrt2);
    });
    const float quietSibGr = measureReduction([](std::vector<double> & buf) {
        buf = renderSine(buf.size() / 2, 7500.0, linearFromDb(-36.0) * std::numbers::sqrt2);
    });
    QVERIFY2(loudSibGr > 8.0f, qPrintable(QString::number(loudSibGr)));
    QVERIFY2(quietSibGr > 8.0f, qPrintable(QString::number(quietSibGr)));
    QVERIFY2(std::abs(loudSibGr - quietSibGr) < 0.5f, qPrintable(QString { "Loud=%1 Quiet=%2" }.arg(loudSibGr).arg(quietSibGr)));

    // 2. Loud vowel body (300 Hz @ -6 dBFS) with soft top harmonic (-32 dBFS @ 7.5 kHz) stays untouched
    const float vowelGr = measureReduction([](std::vector<double> & buf) {
        const size_t frames { buf.size() / 2 };
        const double vowelAmp { linearFromDb(-6.0) * std::numbers::sqrt2 };
        const double airAmp { linearFromDb(-32.0) * std::numbers::sqrt2 };
        for (size_t i { 0 }; i < frames; i++) {
            const double t { static_cast<double>(i) / Rate };
            const double s { vowelAmp * std::sin(2.0 * std::numbers::pi * 300.0 * t) + airAmp * std::sin(2.0 * std::numbers::pi * 7500.0 * t) };
            buf[i * 2] = s;
            buf[i * 2 + 1] = s;
        }
    });
    QVERIFY2(vowelGr < 0.2f, qPrintable(QString { "Vowel triggered GR=%1 dB" }.arg(vowelGr)));

    // 3. Quiet room hiss (-80 dBFS @ 7.5 kHz) must not trigger
    const float hissGr = measureReduction([](std::vector<double> & buf) {
        buf = renderSine(buf.size() / 2, 7500.0, linearFromDb(-80.0) * std::numbers::sqrt2);
    });
    QVERIFY2(hissGr < 0.05f, qPrintable(QString { "Silence floor hiss triggered GR=%1 dB" }.arg(hissGr)));

    // 4. 60 Hz sub-bass (-10 dBFS) should not blind the detector against a -18 dBFS sibilant
    const float subPlusSibGr = measureReduction([](std::vector<double> & buf) {
        const size_t frames { buf.size() / 2 };
        const double subAmp { linearFromDb(-10.0) * std::numbers::sqrt2 };
        const double sibAmp { linearFromDb(-18.0) * std::numbers::sqrt2 };
        for (size_t i { 0 }; i < frames; i++) {
            const double t { static_cast<double>(i) / Rate };
            const double s { subAmp * std::sin(2.0 * std::numbers::pi * 60.0 * t) + sibAmp * std::sin(2.0 * std::numbers::pi * 7500.0 * t) };
            buf[i * 2] = s;
            buf[i * 2 + 1] = s;
        }
    });
    QVERIFY2(subPlusSibGr > 5.0f, qPrintable(QString { "Sub-bass masked detector: GR=%1 dB" }.arg(subPlusSibGr)));
}

void DeEsserTest::test_absoluteDetector_shouldRespondToAbsoluteLevel()
{
    DeEsser loud;
    setParameter(loud, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(loud, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
    setParameter(loud, C::xmlKeyRange(), DeEsser::rangePosition(12.0));
    auto loudBuf { renderSine(9600, 8000.0, linearFromDb(-10.0) * std::numbers::sqrt2) };
    runInBlocks(loud, loudBuf);
    QVERIFY(loud.reductionDb() > 5.0f);

    DeEsser quiet;
    setParameter(quiet, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(quiet, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
    setParameter(quiet, C::xmlKeyRange(), DeEsser::rangePosition(12.0));
    auto quietBuf { renderSine(9600, 8000.0, linearFromDb(-35.0) * std::numbers::sqrt2) };
    runInBlocks(quiet, quietBuf);
    QVERIFY(quiet.reductionDb() < 0.1f);
}

void DeEsserTest::test_range_shouldCapMaximumReduction()
{
    DeEsser deEsser;
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::SplitBand));
    setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-50.0));
    setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(4.5));
    setParameter(deEsser, C::xmlKeyRatio(), DeEsser::ratioPosition(20.0));
    setParameter(deEsser, C::xmlKeyAttack(), DeEsser::attackPosition(0.1));

    auto buf { renderSine(9600, 14000.0, linearFromDb(-3.0) * std::numbers::sqrt2) };
    const double inDb { rmsDb(buf, 0, 4800, 9600) };
    runInBlocks(deEsser, buf);
    const double outDb { rmsDb(buf, 0, 4800, 9600) };

    QVERIFY(deEsser.reductionDb() <= 4.55f);
    QVERIFY(deEsser.reductionDb() >= 4.0f);
    QVERIFY2(std::abs((inDb - outDb) - 4.5) < 0.6, qPrintable(QString::number(inDb - outDb)));
}

void DeEsserTest::test_stereoModes_shouldRouteAndLinkCorrectly()
{
    constexpr size_t Frames { 9600 };
    const double loudAmp { linearFromDb(-10.0) * std::numbers::sqrt2 };
    const double quietAmp { linearFromDb(-30.0) * std::numbers::sqrt2 };

    // 1. Linked: loud on L triggers identical attenuation on R
    {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
        setParameter(deEsser, C::xmlKeyStereoMode(), static_cast<float>(DeEsser::StereoMode::Linked));
        setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(10.0));

        std::vector<double> buf(Frames * 2, 0.0);
        for (size_t i { 0 }; i < Frames; i++) {
            const double ph { 2.0 * std::numbers::pi * 8000.0 * static_cast<double>(i) / Rate };
            buf[i * 2] = loudAmp * std::sin(ph);
            buf[i * 2 + 1] = quietAmp * std::sin(ph);
        }
        const double inRDb { rmsDb(buf, 1, 4800, Frames) };
        runInBlocks(deEsser, buf);
        const double outRDb { rmsDb(buf, 1, 4800, Frames) };
        QCOMPARE(deEsser.reductionDbL(), deEsser.reductionDbR());
        QVERIFY(inRDb - outRDb > 4.0);
    }

    // 2. DualMono: loud on L only does not reduce R
    {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
        setParameter(deEsser, C::xmlKeyStereoMode(), static_cast<float>(DeEsser::StereoMode::DualMono));
        setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(10.0));

        std::vector<double> buf(Frames * 2, 0.0);
        for (size_t i { 0 }; i < Frames; i++) {
            const double ph { 2.0 * std::numbers::pi * 8000.0 * static_cast<double>(i) / Rate };
            buf[i * 2] = loudAmp * std::sin(ph);
            buf[i * 2 + 1] = quietAmp * std::sin(ph);
        }
        const double inRDb { rmsDb(buf, 1, 4800, Frames) };
        runInBlocks(deEsser, buf);
        const double outRDb { rmsDb(buf, 1, 4800, Frames) };
        QVERIFY(deEsser.reductionDbL() > 4.0f);
        QVERIFY(deEsser.reductionDbR() < 0.05f);
        QVERIFY(std::abs(inRDb - outRDb) < 0.1);
    }

    // 3. Mid: pure Side signal passes untouched and does not trigger
    {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
        setParameter(deEsser, C::xmlKeyStereoMode(), static_cast<float>(DeEsser::StereoMode::Mid));
        setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(10.0));

        std::vector<double> buf(Frames * 2, 0.0);
        for (size_t i { 0 }; i < Frames; i++) {
            const double s { loudAmp * std::sin(2.0 * std::numbers::pi * 8000.0 * static_cast<double>(i) / Rate) };
            buf[i * 2] = s;
            buf[i * 2 + 1] = -s;
        }
        const double inDb { rmsDb(buf, 0, 4800, Frames) };
        runInBlocks(deEsser, buf);
        const double outDb { rmsDb(buf, 0, 4800, Frames) };
        QVERIFY(deEsser.reductionDb() < 0.05f);
        QVERIFY(std::abs(inDb - outDb) < 0.05);
    }

    // 4. Side: pure Mid signal passes untouched, while pure Side is reduced
    {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
        setParameter(deEsser, C::xmlKeyStereoMode(), static_cast<float>(DeEsser::StereoMode::Side));
        setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(10.0));

        auto midBuf { renderSine(Frames, 8000.0, loudAmp) };
        const double inMidDb { rmsDb(midBuf, 0, 4800, Frames) };
        runInBlocks(deEsser, midBuf);
        QVERIFY(deEsser.reductionDb() < 0.05f);
        QVERIFY(std::abs(inMidDb - rmsDb(midBuf, 0, 4800, Frames)) < 0.05);

        std::vector<double> sideBuf(Frames * 2, 0.0);
        for (size_t i { 0 }; i < Frames; i++) {
            const double s { loudAmp * std::sin(2.0 * std::numbers::pi * 8000.0 * static_cast<double>(i) / Rate) };
            sideBuf[i * 2] = s;
            sideBuf[i * 2 + 1] = -s;
        }
        const double inSideDb { rmsDb(sideBuf, 0, 4800, Frames) };
        runInBlocks(deEsser, sideBuf);
        QVERIFY(deEsser.reductionDb() > 4.0f);
        QVERIFY(inSideDb - rmsDb(sideBuf, 0, 4800, Frames) > 4.0);
    }
}

void DeEsserTest::test_listenModes_shouldIsolateSidechainAndDelta()
{
    // Sidechain audition rejects 200 Hz vowel strongly and passes 6.5 kHz target
    for (const auto filterType : { DeEsser::FilterType::SplitBand, DeEsser::FilterType::Bell, DeEsser::FilterType::Wideband }) {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(filterType));
        setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(6500.0));
        setParameter(deEsser, C::xmlKeyQ(), DeEsser::qPosition(2.0));
        setParameter(deEsser, C::xmlKeyListen(), static_cast<float>(DeEsser::ListenMode::Sidechain));

        auto lowBuf { renderSine(4800, 200.0, 0.5) };
        runInBlocks(deEsser, lowBuf);
        const double lowOutDb { rmsDb(lowBuf, 0, 2400, 4800) };

        deEsser.reset();
        auto highBuf { renderSine(4800, 6500.0, 0.5) };
        runInBlocks(deEsser, highBuf);
        const double highOutDb { rmsDb(highBuf, 0, 2400, 4800) };

        QVERIFY2(highOutDb - lowOutDb > 25.0, qPrintable(QString { "Sidechain rejection insufficient: high=%1, low=%2" }.arg(highOutDb).arg(lowOutDb)));
    }

    // Delta audition outputs near-zero on idle and clear signal during reduction
    for (const auto filterType : { DeEsser::FilterType::SplitBand, DeEsser::FilterType::Bell, DeEsser::FilterType::Wideband }) {
        DeEsser deEsser;
        setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(filterType));
        setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
        setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(6000.0));
        setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-20.0));
        setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(12.0));
        setParameter(deEsser, C::xmlKeyListen(), static_cast<float>(DeEsser::ListenMode::Delta));

        auto idleLow { renderSine(4800, 200.0, linearFromDb(-10.0) * std::numbers::sqrt2) };
        runInBlocks(deEsser, idleLow);
        QVERIFY(rmsDb(idleLow, 0, 2400, 4800) < -80.0);

        deEsser.reset();
        auto activeSib { renderSine(9600, 6500.0, linearFromDb(-6.0) * std::numbers::sqrt2) };
        runInBlocks(deEsser, activeSib);
        QVERIFY(rmsDb(activeSib, 0, 4800, 9600) > -20.0);
    }
}

void DeEsserTest::test_settlingResetAndSampleRates_shouldBehaveDeterministically()
{
    DeEsser deEsser;
    setParameter(deEsser, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
    setParameter(deEsser, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-24.0));
    setParameter(deEsser, C::xmlKeyRange(), DeEsser::rangePosition(12.0));
    setParameter(deEsser, C::xmlKeyRelease(), DeEsser::releasePosition(15.0));

    auto burst { renderSine(4800, 7500.0, 0.5) };
    runInBlocks(deEsser, burst);
    QVERIFY(!deEsser.isSettled());
    QVERIFY(deEsser.reductionDb() > 1.0f);

    std::vector<double> silence(48000 * 2, 0.0);
    runInBlocks(deEsser, silence);
    QVERIFY(deEsser.isSettled());
    QVERIFY(deEsser.reductionDb() < 0.001f);

    // Determinism after reset
    const auto original { renderSine(4096, 7000.0, 0.5) };
    auto runA { original };
    auto runB { original };
    deEsser.reset();
    QVERIFY(deEsser.isSettled());
    runInBlocks(deEsser, runA);
    deEsser.reset();
    runInBlocks(deEsser, runB);
    for (size_t i { 0 }; i < runA.size(); i++) {
        QCOMPARE(runA[i], runB[i]);
    }

    // Multiple sample rates remain finite and active
    for (const double sr : { 44100.0, 48000.0, 96000.0 }) {
        DeEsser srTest;
        setParameter(srTest, C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute));
        setParameter(srTest, C::xmlKeyThreshold(), DeEsser::thresholdPosition(-24.0));
        auto sig { renderSine(static_cast<size_t>(sr * 0.2), 7000.0, 0.5, sr) };
        runInBlocks(srTest, sig, sr);
        QVERIFY(srTest.reductionDb() > 2.0f);
        for (const double s : sig) {
            QVERIFY(std::isfinite(s));
        }
    }
}

void DeEsserTest::test_magnitudesDbAt_shouldMatchModes()
{
    const std::array<double, 3> freqs { 200.0, 6000.0, 16000.0 };

    DeEsser deEsser;
    setParameter(deEsser, C::xmlKeyFrequency(), DeEsser::frequencyPosition(6000.0));
    setParameter(deEsser, C::xmlKeyQ(), DeEsser::qPosition(2.0));

    // SplitBand
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::SplitBand));
    const auto split { deEsser.magnitudesDbAt(freqs, 6.0) };
    QCOMPARE(split.size(), size_t { 3 });
    QVERIFY(std::abs(split[0]) < 0.05);
    QVERIFY(split[1] < -1.0 && split[1] > -4.5);
    QVERIFY(std::abs(split[2] + 6.0) < 0.5);

    // Bell
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::Bell));
    const auto bell { deEsser.magnitudesDbAt(freqs, 6.0) };
    QVERIFY(std::abs(bell[0]) < 0.1);
    QVERIFY(std::abs(bell[1] + 6.0) < 0.1);
    QVERIFY(bell[2] > -2.5);

    // Wideband
    setParameter(deEsser, C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::Wideband));
    const auto wide { deEsser.magnitudesDbAt(freqs, 6.0) };
    for (const double db : wide) {
        QCOMPARE(db, -6.0);
    }
}

void DeEsserTest::test_factoryPresets_shouldBeValidAndProcessCleanly()
{
    const auto & presets { DeEsserPresets::presets() };
    QCOMPARE(presets.size(), size_t { 13 });
    QCOMPARE(presets.front().name, std::string { "Init" });

    DeEsser deEsser;
    for (size_t i { 0 }; i < presets.size(); i++) {
        for (const auto & [paramName, paramValue] : presets[i].parameters) {
            const auto p { deEsser.parameter(paramName) };
            QVERIFY2(p.has_value(), qPrintable(QString { "Unknown parameter %1 in preset %2" }.arg(QString::fromStdString(paramName), QString::fromStdString(presets[i].name))));
            QVERIFY(std::isfinite(paramValue));
        }

        QVERIFY(deEsser.applyFactoryPreset(i));
        auto buf { renderSine(2048, 7000.0, 0.4) };
        runInBlocks(deEsser, buf);
        for (const double s : buf) {
            QVERIFY(std::isfinite(s));
        }
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(de_esser_test, noteahead::DeEsserTest)
