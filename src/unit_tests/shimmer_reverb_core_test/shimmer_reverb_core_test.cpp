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

#include "shimmer_reverb_core_test.hpp"

#include "../../domain/dsp/shimmer_reverb_core.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace noteahead {

namespace {

constexpr double SampleRate { 48000.0 };

double goertzelMagnitude(const std::vector<double> & mono, double freqHz)
{
    const double omega { 2.0 * std::numbers::pi * freqHz / SampleRate };
    const double coeff { 2.0 * std::cos(omega) };
    double q1 { 0.0 };
    double q2 { 0.0 };
    for (const double s : mono) {
        const double q0 { coeff * q1 - q2 + s };
        q2 = q1;
        q1 = q0;
    }
    const double power { q1 * q1 + q2 * q2 - q1 * q2 * coeff };
    return std::sqrt(std::max(0.0, power)) / static_cast<double>(mono.size());
}

} // namespace

void ShimmerReverbCoreTest::test_impulse_shouldProduceLongStereoTail()
{
    ShimmerReverbCore reverb;
    reverb.setSampleRate(SampleRate);
    reverb.setSize(0.75);
    reverb.setDecay(0.85);
    reverb.setShimmer(0.0);
    reverb.setPreDelayMs(10.0);
    reverb.setMix(1.0);

    double maxTail { 0.0 };
    double lrDiff { 0.0 };
    for (int i = 0; i < 24000; i++) {
        double l { i == 0 ? 1.0 : 0.0 };
        double r { i == 0 ? 1.0 : 0.0 };
        reverb.processSample(l, r);
        QVERIFY(std::isfinite(l) && std::isfinite(r));
        if (i >= 4800) {
            maxTail = std::max(maxTail, std::abs(l));
            lrDiff = std::max(lrDiff, std::abs(l - r));
        }
    }

    QVERIFY(maxTail > 1.0e-3);
    QVERIFY(lrDiff > 1.0e-4);
}

void ShimmerReverbCoreTest::test_shimmer_shouldCreateOctaveUpEnergy()
{
    const auto measureOctaveRatio = [](double shimmerAmount) {
        ShimmerReverbCore reverb;
        reverb.setSampleRate(SampleRate);
        reverb.setSize(0.45);
        reverb.setDecay(0.88);
        reverb.setDamping(0.15);
        reverb.setShimmer(shimmerAmount);
        reverb.setPreDelayMs(0.0);
        reverb.setModDepth(0.0);
        reverb.setMix(1.0);

        const size_t total { 72000 };
        std::vector<double> tail(total, 0.0);
        for (size_t i = 0; i < total; i++) {
            double s { i < 24000 ? 0.5 * std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(i) / SampleRate) : 0.0 };
            double r { s };
            reverb.processSample(s, r);
            if (i >= 24000) {
                tail[i] = 0.5 * (s + r);
            }
        }
        return goertzelMagnitude(tail, 880.0);
    };

    const double off880 { measureOctaveRatio(0.0) };
    const double on880 { measureOctaveRatio(0.85) };
    QVERIFY2(on880 > off880 * 3.0 + 1.0e-5, qPrintable(QString { "880 Hz: on=%1 off=%2" }.arg(on880).arg(off880)));
}

void ShimmerReverbCoreTest::test_maxDecayAndShimmer_shouldStayBounded()
{
    ShimmerReverbCore reverb;
    reverb.setSampleRate(SampleRate);
    reverb.setSize(1.0);
    reverb.setDecay(1.0);
    reverb.setDamping(0.0);
    reverb.setShimmer(1.0);
    reverb.setMix(0.8);

    double peak { 0.0 };
    for (int i = 0; i < 48000; i++) {
        double l { 0.7 * std::sin(2.0 * std::numbers::pi * 330.0 * static_cast<double>(i) / SampleRate) };
        double r { -l };
        reverb.processSample(l, r);
        QVERIFY(std::isfinite(l) && std::isfinite(r));
        peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
    }
    QVERIFY2(peak < 5.0, qPrintable(QString { "Peak %1" }.arg(peak)));
}

void ShimmerReverbCoreTest::test_freeze_shimmerUp_shouldHoldTheTailLevel()
{
    ShimmerReverbCore reverb;
    reverb.setSampleRate(SampleRate);
    reverb.setShimmer(1.0);
    reverb.setModDepth(0.35);
    reverb.setMix(1.0);

    // A tone, then frozen. Quiet enough to stay under the tank's soft ceiling, which takes a few
    // dB off a hotter frozen tail whatever Freeze does
    for (int i = 0; i < 24000; i++) {
        double l { 0.005 * std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(i) / SampleRate) };
        double r { l };
        reverb.processSample(l, r);
    }
    reverb.setFreeze(true);
    const auto secondDb = [&reverb]() {
        double sum { 0.0 };
        for (int i = 0; i < 48000; i++) {
            double l { 0.0 };
            double r { 0.0 };
            reverb.processSample(l, r);
            sum += l * l + r * r;
        }
        return 10.0 * std::log10(sum / 48000.0 + 1.0e-30);
    };
    const double first { secondDb() };
    double last { first };
    for (int second = 1; second < 6; second++) {
        last = secondDb();
    }
    // Neither dying away nor climbing: the octave fed into a lossless tank grew it by 7 dB
    QVERIFY2(std::abs(last - first) < 2.0, qPrintable(QString { "%1 dB -> %2 dB" }.arg(first).arg(last)));
}

void ShimmerReverbCoreTest::test_isSettled_shouldTrackTailAndReset()
{
    ShimmerReverbCore reverb;
    reverb.setSampleRate(SampleRate);
    reverb.setSize(0.2);
    reverb.setDecay(0.15);
    reverb.setShimmer(0.0);
    reverb.setPreDelayMs(0.0);
    reverb.setMix(0.5);

    QVERIFY(reverb.isSettled());
    double l { 0.5 };
    double r { 0.5 };
    reverb.processSample(l, r);
    QVERIFY(!reverb.isSettled());

    for (int i = 0; i < 120000 && !reverb.isSettled(); i++) {
        l = 0.0;
        r = 0.0;
        reverb.processSample(l, r);
    }
    QVERIFY(reverb.isSettled());
}

void ShimmerReverbCoreTest::test_reset_shouldBeDeterministic()
{
    ShimmerReverbCore reverb;
    reverb.setSampleRate(SampleRate);
    reverb.setSize(0.65);
    reverb.setDecay(0.8);
    reverb.setShimmer(0.6);
    reverb.setMix(0.7);

    const auto capture = [&reverb]() {
        std::vector<double> out(4096 * 2, 0.0);
        for (size_t i = 0; i < 4096; i++) {
            double l { i < 512 ? 0.5 * std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(i) / SampleRate) : 0.0 };
            double r { -0.3 * l };
            reverb.processSample(l, r);
            out[i * 2] = l;
            out[i * 2 + 1] = r;
        }
        return out;
    };

    reverb.reset();
    const auto first { capture() };
    for (int i = 0; i < 2000; i++) {
        double l { 0.9 };
        double r { -0.9 };
        reverb.processSample(l, r);
    }
    reverb.reset();
    const auto second { capture() };

    QCOMPARE(second, first);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(shimmer_reverb_core_test, noteahead::ShimmerReverbCoreTest)
