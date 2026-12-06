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

#include "reduction_averager_test.hpp"

#include "../../domain/dsp/reduction_averager.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double sampleRate { 48000.0 };
constexpr double loud { 0.5 };

ReductionAverager makeAverager()
{
    ReductionAverager averager;
    averager.setSampleRate(sampleRate);
    return averager;
}

void feed(ReductionAverager & averager, double seconds, double inputLevel, double reductionDb)
{
    const auto samples { static_cast<int>(seconds * sampleRate) };
    for (int i = 0; i < samples; i++) {
        averager.add(inputLevel, reductionDb);
    }
}

} // namespace

void ReductionAveragerTest::test_averageDb_steadyReduction_shouldEqualIt()
{
    auto averager { makeAverager() };
    feed(averager, 2.0, loud, -4.5);
    QCOMPARE_LE(std::abs(averager.averageDb() - -4.5f), 1.0e-4f);
}

void ReductionAveragerTest::test_averageDb_beforeFirstChunk_shouldBeZero()
{
    auto averager { makeAverager() };
    feed(averager, ReductionAverager::ChunkSeconds * 0.5, loud, -6.0);
    QCOMPARE(averager.averageDb(), 0.0f);
}

void ReductionAveragerTest::test_averageDb_silentGaps_shouldNotCount()
{
    auto averager { makeAverager() };
    for (int phrase = 0; phrase < 4; phrase++) {
        feed(averager, 0.25, loud, -6.0);
        feed(averager, 0.25, 0.0, 0.0);
    }
    QCOMPARE_LE(std::abs(averager.averageDb() - -6.0f), 1.0e-4f);
}

void ReductionAveragerTest::test_averageDb_quietInput_shouldCount()
{
    auto averager { makeAverager() };
    feed(averager, 1.0, loud, -6.0);
    feed(averager, 1.0, std::pow(10.0, -50.0 / 20.0), -2.0);
    QCOMPARE_LE(std::abs(averager.averageDb() - -2.0f), 1.0e-4f);
}

void ReductionAveragerTest::test_averageDb_afterStop_shouldHold()
{
    auto averager { makeAverager() };
    feed(averager, 1.0, loud, -3.0);
    // The release the silence brings would read as less reduction, were it counted
    feed(averager, 5.0, 0.0, -0.5);
    QCOMPARE_LE(std::abs(averager.averageDb() - -3.0f), 0.05f);
}

void ReductionAveragerTest::test_averageDb_step_shouldLeaveTheWindowAfterOneSecond()
{
    auto averager { makeAverager() };
    feed(averager, 1.0, loud, -10.0);
    feed(averager, 0.5, loud, -2.0);
    QCOMPARE_LE(std::abs(averager.averageDb() - -6.0f), 1.0e-4f);
    feed(averager, 0.5, loud, -2.0);
    QCOMPARE_LE(std::abs(averager.averageDb() - -2.0f), 1.0e-4f);
}

void ReductionAveragerTest::test_averageDb_sine_shouldNotTakeZeroCrossingsForSilence()
{
    // The samples near a zero crossing are below the floor. They are tagged 0 dB and the rest -6 dB,
    // so were the crossings taken for silence the average would be -6 dB exactly
    auto averager { makeAverager() };
    const double floor { std::pow(10.0, ReductionAverager::SilenceFloorDb / 20.0) };
    const auto samples { static_cast<int>(2.0 * sampleRate) };
    double lastSecondSum { 0.0 };
    for (int i = 0; i < samples; i++) {
        const double input { 0.1 * std::sin(2.0 * std::numbers::pi * 50.0 * i / sampleRate) };
        const double reductionDb { std::abs(input) < floor ? 0.0 : -6.0 };
        averager.add(input, reductionDb);
        if (i >= samples / 2) {
            lastSecondSum += reductionDb;
        }
    }
    const double expectedDb { lastSecondSum / (samples / 2) };
    QVERIFY(expectedDb > -5.99);
    QCOMPARE_LE(std::abs(averager.averageDb() - static_cast<float>(expectedDb)), 2.0e-3f);
}

void ReductionAveragerTest::test_reset_shouldClearTheAverage()
{
    auto averager { makeAverager() };
    feed(averager, 1.0, loud, -6.0);
    averager.reset();
    QCOMPARE(averager.averageDb(), 0.0f);
    feed(averager, 1.0, loud, -1.0);
    QCOMPARE_LE(std::abs(averager.averageDb() - -1.0f), 1.0e-4f);
}

void ReductionAveragerTest::test_setSampleRate_sameRate_shouldKeepTheAverage()
{
    auto averager { makeAverager() };
    feed(averager, 1.0, loud, -6.0);
    averager.setSampleRate(sampleRate);
    QCOMPARE_LE(std::abs(averager.averageDb() - -6.0f), 1.0e-4f);
    averager.setSampleRate(sampleRate * 2.0);
    QCOMPARE(averager.averageDb(), 0.0f);
}

void ReductionAveragerTest::test_copy_shouldKeepTheAverage()
{
    auto averager { makeAverager() };
    feed(averager, 1.0, loud, -6.0);
    const ReductionAverager copy { averager };
    QCOMPARE(copy.averageDb(), averager.averageDb());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(reduction_averager_test, noteahead::ReductionAveragerTest)
