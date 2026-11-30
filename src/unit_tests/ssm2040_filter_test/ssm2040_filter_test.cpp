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

#include "ssm2040_filter_test.hpp"

#include "domain/dsp/ssm2040_filter.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double SampleRate { 48000.0 };

double measureRmsAtFrequency(Ssm2040Filter & filter, double frequencyHz, double amplitude = 0.2)
{
    filter.reset();
    double sumSq { 0.0 };
    constexpr size_t Warmup { 4096 };
    constexpr size_t Measure { 4096 };
    for (size_t i { 0 }; i < Warmup + Measure; i++) {
        const double input { amplitude * std::sin(2.0 * std::numbers::pi * frequencyHz * static_cast<double>(i) / SampleRate) };
        const double out { filter.process(input) };
        if (i >= Warmup) {
            sumSq += out * out;
        }
    }
    return std::sqrt(sumSq / static_cast<double>(Measure));
}

} // namespace

void Ssm2040FilterTest::test_lowPass_attenuatesHighFrequenciesAt24dBPerOctave()
{
    Ssm2040Filter filter;
    filter.setSampleRate(SampleRate);
    filter.setCutoff(500.0);
    filter.setResonance(0.0);

    const double lowRms { measureRmsAtFrequency(filter, 100.0) };
    const double highRms { measureRmsAtFrequency(filter, 4000.0) };
    QVERIFY(lowRms > 0.12);
    const double attenuationDb { 20.0 * std::log10(lowRms / std::max(highRms, 1.0e-12)) };
    QVERIFY2(attenuationDb > 55.0, qPrintable(QString::number(attenuationDb)));
}

void Ssm2040FilterTest::test_stageSaturation_compressesHotPassbandRelativeToQuiet()
{
    Ssm2040Filter filter;
    filter.setSampleRate(SampleRate);
    filter.setCutoff(4000.0);
    filter.setResonance(0.0);

    const double quietGain { measureRmsAtFrequency(filter, 200.0, 0.05) / 0.05 };
    const double hotGain { measureRmsAtFrequency(filter, 200.0, 2.0) / 2.0 };
    QVERIFY(hotGain < quietGain * 0.8);
}

void Ssm2040FilterTest::test_selfOscillation_sustainsNearCutoff()
{
    Ssm2040Filter filter;
    filter.setSampleRate(SampleRate);
    filter.setCutoff(1000.0);
    filter.setResonance(1.0);

    filter.process(0.5);
    for (size_t i { 0 }; i < 8192; i++) {
        filter.process(0.0);
    }

    double sumSq { 0.0 };
    double prev { filter.process(0.0) };
    size_t zeroCrossings { 0 };
    constexpr size_t Window { 4800 };
    for (size_t i { 0 }; i < Window; i++) {
        const double cur { filter.process(0.0) };
        sumSq += cur * cur;
        if (prev < 0.0 && cur >= 0.0) {
            zeroCrossings++;
        }
        prev = cur;
    }

    const double rms { std::sqrt(sumSq / static_cast<double>(Window)) };
    QVERIFY(rms > 0.05);
    QVERIFY(rms < 2.0);
    const double estimatedHz { static_cast<double>(zeroCrossings) * SampleRate / static_cast<double>(Window) };
    QVERIFY2(std::abs(estimatedHz - 1000.0) < 40.0, qPrintable(QString::number(estimatedHz)));
}

void Ssm2040FilterTest::test_audioRateModulation_remainsStable()
{
    Ssm2040Filter filter;
    filter.setSampleRate(SampleRate);
    filter.setResonance(0.92);

    for (size_t i { 0 }; i < 16384; i++) {
        const double mod { std::sin(2.0 * std::numbers::pi * 330.0 * static_cast<double>(i) / SampleRate) };
        filter.setCutoff(1200.0 * std::exp2(mod * 3.0));
        const double sig { 0.8 * std::sin(2.0 * std::numbers::pi * 110.0 * static_cast<double>(i) / SampleRate) };
        const double out { filter.process(sig) };
        QVERIFY(std::isfinite(out));
        QVERIFY(std::abs(out) < 5.0);
    }
}

void Ssm2040FilterTest::test_reset_clearsState()
{
    Ssm2040Filter filter;
    filter.setSampleRate(SampleRate);
    filter.setCutoff(800.0);
    filter.setResonance(0.95);

    for (size_t i { 0 }; i < 1024; i++) {
        filter.process(1.0);
    }
    filter.reset();
    QCOMPARE(filter.process(0.0), 0.0);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(ssm2040_filter_test, noteahead::Ssm2040FilterTest)
