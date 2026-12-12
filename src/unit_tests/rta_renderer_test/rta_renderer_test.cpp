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

#include "rta_renderer_test.hpp"

#include "../../view/qml/Dialogs/eq_curve_renderer.hpp"
#include "../../view/qml/Dialogs/rta_renderer.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <memory>

namespace noteahead {

namespace {

//! A renderer fitting its top, starting from @p topDb
std::unique_ptr<RtaRenderer> fitting(int topDb)
{
    auto renderer = std::make_unique<RtaRenderer>();
    renderer->setTopDb(topDb);
    renderer->setAutoTop(true);
    return renderer;
}

} // namespace

void RtaRendererTest::test_fitTop_louderPeak_shouldRaiseTheTopAtOnce()
{
    const auto renderer = fitting(-60);
    renderer->fitTop(-21.0f, 0.0);
    QCOMPARE(renderer->topDb(), -18);
}

void RtaRendererTest::test_fitTop_anyPeak_shouldSnapToTheGridWithHeadroom()
{
    for (float loudestDb = -55.0f; loudestDb < 5.0f; loudestDb += 0.7f) {
        const auto renderer = fitting(-60);
        renderer->fitTop(loudestDb, 0.0);
        QCOMPARE(renderer->topDb() % 6, 0);
        QVERIFY(static_cast<float>(renderer->topDb()) - loudestDb >= 3.0f);
        QVERIFY(static_cast<float>(renderer->topDb()) - loudestDb < 9.0f);
    }
}

void RtaRendererTest::test_fitTop_hitsWithinTheHold_shouldKeepTheTop()
{
    // A hit every second, the bars falling far between them
    const auto renderer = fitting(-60);
    for (int step = 0; step < 100; step++) {
        const bool onHit = step % 10 == 0;
        renderer->fitTop(onHit ? -21.0f : -70.0f, step * 0.1);
        QCOMPARE(renderer->topDb(), -18);
    }
}

void RtaRendererTest::test_fitTop_lowerPeaksPastTheHold_shouldLowerTheTopToTheHighestOfThem()
{
    const auto renderer = fitting(-60);
    renderer->fitTop(-21.0f, 0.0);
    renderer->fitTop(-40.0f, 1.0);
    renderer->fitTop(-35.0f, 2.0);
    QCOMPARE(renderer->topDb(), -18);
    renderer->fitTop(-40.0f, 3.1);
    QCOMPARE(renderer->topDb(), -30);
}

void RtaRendererTest::test_fitTop_silence_shouldFreezeTheTop()
{
    const auto renderer = fitting(-60);
    renderer->fitTop(-21.0f, 0.0);
    for (double second = 0.1; second < 10.0; second += 0.1) {
        renderer->fitTop(-200.0f, second);
    }
    QCOMPARE(renderer->topDb(), -18);
}

void RtaRendererTest::test_fitTop_beyondTheLimits_shouldClamp()
{
    const auto renderer = fitting(-60);
    renderer->fitTop(20.0f, 0.0);
    QCOMPARE(renderer->topDb(), 12);
    for (double second = 0.0; second < 5.0; second += 0.1) {
        renderer->fitTop(-85.0f, second);
    }
    QCOMPARE(renderer->topDb(), -60);
}

void RtaRendererTest::test_setBandLevels_autoTopOff_shouldLeaveTheTop()
{
    RtaRenderer renderer;
    renderer.setTopDb(0);
    renderer.setBandLevels({ -40.0f, 6.0f, -50.0f });
    QCOMPARE(renderer.topDb(), 0);
}

void RtaRendererTest::test_setBandLevels_autoTopOn_shouldFitTheTop()
{
    const auto renderer = fitting(-60);
    renderer->setBandLevels({ -40.0f, -21.0f, -50.0f });
    QCOMPARE(renderer->topDb(), -18);
}

void RtaRendererTest::test_setBandLevels_identicalInput_shouldNotScheduleRepaint()
{
    RtaRenderer renderer;
    const std::vector<float> idle { -100.0f, -100.0f, -100.0f };
    QVERIFY(renderer.setBandLevels(idle));
    QVERIFY(!renderer.setBandLevels(idle));

    const std::vector<float> active { -100.0f, -24.0f, -100.0f };
    QVERIFY(renderer.setBandLevels(active));
    QVERIFY(!renderer.setBandLevels(active));
}

void RtaRendererTest::test_setBandLayout_identicalInput_shouldNotScheduleRepaint()
{
    RtaRenderer renderer;
    const std::vector<std::pair<float, float>> positions { { 0.0f, 0.3f }, { 0.3f, 0.7f }, { 0.7f, 1.0f } };
    QVERIFY(renderer.setBandLayout(positions, 1));
    QVERIFY(!renderer.setBandLayout(positions, 1));

    QVERIFY(renderer.setBandLayout(positions, 2));
    QVERIFY(!renderer.setBandLayout(positions, 2));
}

void RtaRendererTest::test_eqCurveRenderer_identicalSpectrum_shouldNotScheduleRepaint()
{
    EqCurveRenderer renderer;
    const std::vector<std::pair<float, float>> positions { { 0.0f, 0.5f }, { 0.5f, 1.0f } };
    QVERIFY(renderer.setSpectrumLayout(positions, 1));
    QVERIFY(!renderer.setSpectrumLayout(positions, 1));

    const std::vector<float> idle { -100.0f, -100.0f };
    QVERIFY(renderer.setSpectrumLevels(idle, idle));
    QVERIFY(!renderer.setSpectrumLevels(idle, idle));

    const std::vector<float> active { -30.0f, -24.0f };
    QVERIFY(renderer.setSpectrumLevels(active, idle));
    QVERIFY(!renderer.setSpectrumLevels(active, idle));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(rta_renderer_test, noteahead::RtaRendererTest)
