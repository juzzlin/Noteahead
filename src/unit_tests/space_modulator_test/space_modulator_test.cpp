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

#include "space_modulator_test.hpp"

#include "../../domain/dsp/space_modulator.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace noteahead {

namespace {

constexpr double SampleRate { 48000.0 };

double goertzelMagnitude(const std::vector<double> & samples, size_t start, double freqHz)
{
    const double omega { 2.0 * std::numbers::pi * freqHz / SampleRate };
    const double coeff { 2.0 * std::cos(omega) };
    double q1 { 0.0 };
    double q2 { 0.0 };
    for (size_t i = start; i < samples.size(); i++) {
        const double q0 { coeff * q1 - q2 + samples[i] };
        q2 = q1;
        q1 = q0;
    }
    const double power { q1 * q1 + q2 * q2 - q1 * q2 * coeff };
    return std::sqrt(std::max(0.0, power)) / static_cast<double>(samples.size() - start);
}

} // namespace

void SpaceModulatorTest::test_off_shouldPassThroughUntouched()
{
    SpaceModulator mod;
    mod.setSampleRate(SampleRate);
    mod.setMode(SpaceModulator::Mode::Off);
    mod.setMix(1.0);

    double l { 0.37 };
    double r { -0.61 };
    mod.processSample(l, r);
    QCOMPARE(l, 0.37);
    QCOMPARE(r, -0.61);
}

void SpaceModulatorTest::test_phaserFlangerComb_shouldModulateInStereo()
{
    for (const auto mode : { SpaceModulator::Mode::Phaser, SpaceModulator::Mode::Flanger, SpaceModulator::Mode::Comb }) {
        SpaceModulator mod;
        mod.setSampleRate(SampleRate);
        mod.setMode(mode);
        mod.setRate(0.55);
        mod.setDepth(0.8);
        mod.setFeedback(0.6);
        mod.setMix(1.0);

        double maxStereoDiff { 0.0 };
        double maxWetDiff { 0.0 };
        for (int i = 0; i < 8192; i++) {
            const double in { 0.35 * std::sin(2.0 * std::numbers::pi * 300.0 * static_cast<double>(i) / SampleRate) };
            double l { in };
            double r { in };
            mod.processSample(l, r);
            QVERIFY(std::isfinite(l) && std::isfinite(r));
            maxStereoDiff = std::max(maxStereoDiff, std::abs(l - r));
            maxWetDiff = std::max(maxWetDiff, std::abs(l - in));
        }
        QVERIFY(maxStereoDiff > 1.0e-3);
        QVERIFY(maxWetDiff > 1.0e-2);
    }
}

void SpaceModulatorTest::test_freqShift_shouldShiftSineFrequency()
{
    SpaceModulator mod;
    mod.setSampleRate(SampleRate);
    mod.setMode(SpaceModulator::Mode::FreqShift);
    mod.setRate(1.0);
    mod.setDepth(1.0); // Shifts left up by +180 Hz
    mod.setFeedback(0.0);
    mod.setMix(1.0);

    const size_t frames { 24000 };
    std::vector<double> leftOut(frames, 0.0);
    for (size_t i = 0; i < frames; i++) {
        double l { 0.5 * std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(i) / SampleRate) };
        double r { l };
        mod.processSample(l, r);
        leftOut[i] = l;
    }

    const double at1000 { goertzelMagnitude(leftOut, 4096, 1000.0) };
    const double at1180 { goertzelMagnitude(leftOut, 4096, 1180.0) };
    QVERIFY2(at1180 > at1000 * 10.0, qPrintable(QString { "1180=%1 vs 1000=%2" }.arg(at1180).arg(at1000)));
}

void SpaceModulatorTest::test_maxFeedback_shouldRemainStable()
{
    for (const auto mode : { SpaceModulator::Mode::Phaser, SpaceModulator::Mode::Flanger, SpaceModulator::Mode::Comb, SpaceModulator::Mode::FreqShift }) {
        SpaceModulator mod;
        mod.setSampleRate(SampleRate);
        mod.setMode(mode);
        mod.setRate(0.8);
        mod.setDepth(1.0);
        mod.setFeedback(1.0);
        mod.setMix(1.0);

        double peak { 0.0 };
        for (int i = 0; i < 16384; i++) {
            double l { i < 512 ? 0.9 * std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(i) / SampleRate) : 0.0 };
            double r { -l };
            mod.processSample(l, r);
            QVERIFY(std::isfinite(l) && std::isfinite(r));
            peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
        }
        QVERIFY(peak < 5.0);
    }
}

void SpaceModulatorTest::test_reset_shouldBeDeterministic()
{
    SpaceModulator mod;
    mod.setSampleRate(SampleRate);
    mod.setMode(SpaceModulator::Mode::Comb);
    mod.setRate(0.6);
    mod.setDepth(0.7);
    mod.setFeedback(0.8);
    mod.setMix(0.9);

    const auto capture = [&mod]() {
        std::vector<double> out(2048 * 2, 0.0);
        for (size_t i = 0; i < 2048; i++) {
            double l { 0.4 * std::sin(2.0 * std::numbers::pi * 220.0 * static_cast<double>(i) / SampleRate) };
            double r { -l };
            mod.processSample(l, r);
            out[i * 2] = l;
            out[i * 2 + 1] = r;
        }
        return out;
    };

    mod.reset();
    const auto first { capture() };
    for (int i = 0; i < 1000; i++) {
        double l { 0.9 };
        double r { 0.9 };
        mod.processSample(l, r);
    }
    mod.reset();
    const auto second { capture() };
    QCOMPARE(second, first);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(space_modulator_test, noteahead::SpaceModulatorTest)
