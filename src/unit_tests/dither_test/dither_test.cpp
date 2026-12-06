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

#include "dither_test.hpp"

#include "../../domain/dsp/dither.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace noteahead {

namespace {

double dftMagnitude(const std::vector<double> & signal, double binFreqHz, double sampleRate)
{
    double sumCos { 0.0 };
    double sumSin { 0.0 };
    const double w { 2.0 * std::numbers::pi * binFreqHz / sampleRate };
    for (size_t i = 0; i < signal.size(); i++) {
        sumCos += signal[i] * std::cos(w * static_cast<double>(i));
        sumSin += signal[i] * std::sin(w * static_cast<double>(i));
    }
    return 2.0 * std::hypot(sumCos, sumSin) / static_cast<double>(signal.size());
}

} // namespace

void DitherTest::test_determinism_andChannelUncorrelation()
{
    Dither d1 {};
    d1.configure(DitherMode::NoiseShaped, BitDepth::PCM_16, 2);

    std::vector<int32_t> left1;
    std::vector<int32_t> right1;
    for (size_t i = 0; i < 1024; i++) {
        const double x { 0.001 * std::sin(0.1 * static_cast<double>(i)) };
        left1.push_back(d1.quantizeToPcmInt32(x, 0));
        right1.push_back(d1.quantizeToPcmInt32(x, 1));
    }

    d1.reset();
    size_t lrDiffCount { 0 };
    for (size_t i = 0; i < 1024; i++) {
        const double x { 0.001 * std::sin(0.1 * static_cast<double>(i)) };
        const int32_t l2 { d1.quantizeToPcmInt32(x, 0) };
        const int32_t r2 { d1.quantizeToPcmInt32(x, 1) };
        QCOMPARE(l2, left1[i]);
        QCOMPARE(r2, right1[i]);
        if (l2 != r2) {
            lrDiffCount++;
        }
    }
    QVERIFY(lrDiffCount > 200);
}

void DitherTest::test_tpdf_shouldEliminateLowLevelQuantizationHarmonics()
{
    constexpr double SampleRate { 48000.0 };
    constexpr size_t Frames { 48000 };
    // ~-86.5 dBFS prime-frequency sine (~1.5 LSB peak at 16-bit) so quantization distortion produces strong harmonics
    constexpr double FreqHz { 997.0 };
    constexpr double Amp { 1.5 / 32768.0 };

    Dither off {};
    off.configure(DitherMode::Off, BitDepth::PCM_16, 1);

    Dither tpdf {};
    tpdf.configure(DitherMode::Tpdf, BitDepth::PCM_16, 1);

    std::vector<double> offOut(Frames);
    std::vector<double> tpdfOut(Frames);
    for (size_t i = 0; i < Frames; i++) {
        const double x { Amp * std::sin(2.0 * std::numbers::pi * FreqHz * static_cast<double>(i) / SampleRate) };
        offOut[i] = static_cast<double>(off.quantizeToPcmInt32(x, 0)) / 2147483648.0;
        tpdfOut[i] = static_cast<double>(tpdf.quantizeToPcmInt32(x, 0)) / 2147483648.0;
    }

    const double off3rd { dftMagnitude(offOut, 3.0 * FreqHz, SampleRate) };
    const double tpdf3rd { dftMagnitude(tpdfOut, 3.0 * FreqHz, SampleRate) };
    const double off5th { dftMagnitude(offOut, 5.0 * FreqHz, SampleRate) };
    const double tpdf5th { dftMagnitude(tpdfOut, 5.0 * FreqHz, SampleRate) };

    QVERIFY2(tpdf3rd < off3rd * 0.2, qPrintable(QString { "tpdf3rd=%1 off3rd=%2" }.arg(tpdf3rd).arg(off3rd)));
    QVERIFY2(tpdf5th < off5th * 0.25, qPrintable(QString { "tpdf5th=%1 off5th=%2" }.arg(tpdf5th).arg(off5th)));
}

void DitherTest::test_noiseShaped_shouldReduceMidbandNoiseAndStayStableAtFullScale()
{
    constexpr double SampleRate { 48000.0 };
    constexpr size_t Frames { 16384 };

    Dither tpdf {};
    tpdf.configure(DitherMode::Tpdf, BitDepth::PCM_16, 1);

    Dither shaped {};
    shaped.configure(DitherMode::NoiseShaped, BitDepth::PCM_16, 1);

    std::vector<double> tpdfErr(Frames);
    std::vector<double> shapedErr(Frames);
    for (size_t i = 0; i < Frames; i++) {
        const double x { 0.0005 * std::sin(2.0 * std::numbers::pi * 250.0 * static_cast<double>(i) / SampleRate) };
        const double qt { static_cast<double>(tpdf.quantizeToPcmInt32(x, 0)) / 2147483648.0 };
        const double qs { static_cast<double>(shaped.quantizeToPcmInt32(x, 0)) / 2147483648.0 };
        tpdfErr[i] = qt - x;
        shapedErr[i] = qs - x;
    }

    const auto bandPower = [](const std::vector<double> & err, double lowHz, double highHz, double stepHz) {
        double sum { 0.0 };
        for (double f = lowHz; f <= highHz; f += stepHz) {
            const double m { dftMagnitude(err, f, SampleRate) };
            sum += m * m;
        }
        return sum;
    };

    const double tpdfMid { bandPower(tpdfErr, 1000.0, 5000.0, 200.0) };
    const double shapedMid { bandPower(shapedErr, 1000.0, 5000.0, 200.0) };
    const double tpdfHigh { bandPower(tpdfErr, 16000.0, 22000.0, 300.0) };
    const double shapedHigh { bandPower(shapedErr, 16000.0, 22000.0, 300.0) };

    QVERIFY2(shapedMid < tpdfMid * 0.25, qPrintable(QString { "shapedMid=%1 tpdfMid=%2" }.arg(shapedMid).arg(tpdfMid)));
    QVERIFY2(shapedHigh > tpdfHigh * 2.0, qPrintable(QString { "shapedHigh=%1 tpdfHigh=%2" }.arg(shapedHigh).arg(tpdfHigh)));

    // Stress at full-scale clipping and verify rapid recovery to quiet signal without instability
    for (size_t i = 0; i < 512; i++) {
        const double hot { (i % 2 == 0) ? 1.5 : -1.5 };
        Q_UNUSED(shaped.quantizeToPcmInt32(hot, 0));
    }
    double maxQuietErrorLsb { 0.0 };
    for (size_t i = 0; i < 256; i++) {
        const int32_t out { shaped.quantizeToPcmInt32(0.0, 0) };
        if (i >= 64) {
            const double lsb { std::abs(static_cast<double>(out >> 16)) };
            maxQuietErrorLsb = std::max(maxQuietErrorLsb, lsb);
        }
    }
    QVERIFY2(maxQuietErrorLsb <= 3.0, qPrintable(QString { "maxQuietErrorLsb=%1" }.arg(maxQuietErrorLsb)));
}

void DitherTest::test_silenceAutoBlank_shouldReturnExactZeroAfterSustainedSilence()
{
    Dither shaped {};
    shaped.configure(DitherMode::NoiseShaped, BitDepth::PCM_16, 2);

    // Excite the shaper first
    for (size_t i = 0; i < 64; i++) {
        Q_UNUSED(shaped.quantizeToPcmInt32(0.01 * std::sin(0.2 * static_cast<double>(i)), 0));
        Q_UNUSED(shaped.quantizeToPcmInt32(0.01 * std::sin(0.2 * static_cast<double>(i)), 1));
    }

    for (size_t i = 0; i < 512; i++) {
        const int32_t l { shaped.quantizeToPcmInt32(0.0, 0) };
        const int32_t r { shaped.quantizeToPcmInt32(0.0, 1) };
        if (i >= 300) {
            QCOMPARE(l, int32_t { 0 });
            QCOMPARE(r, int32_t { 0 });
        }
    }
}

void DitherTest::test_bitDepthAlignment_shouldMatchPcm16AndPcm24()
{
    QCOMPARE(Dither::effectiveBitDepth(BitDepth::PCM_16, AudioFormat::Wav), BitDepth::PCM_16);
    QCOMPARE(Dither::effectiveBitDepth(BitDepth::PCM_32, AudioFormat::Wav), BitDepth::PCM_32);
    QCOMPARE(Dither::effectiveBitDepth(BitDepth::Float_32, AudioFormat::Wav), BitDepth::Float_32);
    QCOMPARE(Dither::effectiveBitDepth(BitDepth::PCM_32, AudioFormat::Flac), BitDepth::PCM_24);
    QCOMPARE(Dither::effectiveBitDepth(BitDepth::Float_32, AudioFormat::Flac), BitDepth::PCM_24);

    QVERIFY(!Dither::appliesTo(DitherMode::Off, BitDepth::PCM_16));
    QVERIFY(Dither::appliesTo(DitherMode::Tpdf, BitDepth::PCM_16));
    QVERIFY(Dither::appliesTo(DitherMode::NoiseShaped, BitDepth::PCM_24));
    QVERIFY(!Dither::appliesTo(DitherMode::NoiseShaped, BitDepth::PCM_32));
    QVERIFY(!Dither::appliesTo(DitherMode::NoiseShaped, BitDepth::Float_32));

    Dither d16 {};
    d16.configure(DitherMode::Tpdf, BitDepth::PCM_16, 1);
    Dither d24 {};
    d24.configure(DitherMode::Tpdf, BitDepth::PCM_24, 1);

    size_t nonzeroLow24 { 0 };
    for (size_t i = 0; i < 256; i++) {
        const double x { 0.25 * std::sin(0.07 * static_cast<double>(i)) };
        const int32_t s16 { d16.quantizeToPcmInt32(x, 0) };
        const int32_t s24 { d24.quantizeToPcmInt32(x, 0) };
        QCOMPARE(s16 & 0xFFFF, int32_t { 0 });
        QCOMPARE(s24 & 0xFF, int32_t { 0 });
        if ((s24 & 0xFF00) != 0) {
            nonzeroLow24++;
        }
    }
    QVERIFY(nonzeroLow24 > 100);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(dither_test, noteahead::DitherTest)
