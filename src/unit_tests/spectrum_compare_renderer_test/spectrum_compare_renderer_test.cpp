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

#include "spectrum_compare_renderer_test.hpp"

#include "../../view/qml/Dialogs/spectrum_compare_renderer.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QImage>
#include <QPainter>
#include <QSignalSpy>
#include <QTest>

#include <cmath>

namespace noteahead {

namespace {

constexpr double LeftMargin = 34.0;
constexpr double RightMargin = 8.0;
constexpr double RendererWidth = 600.0;
constexpr double RendererHeight = 240.0;
constexpr double MinHz = 25.0;
constexpr double MaxHz = 16000.0;

double xForFrequency(double frequency)
{
    const double plotWidth { RendererWidth - LeftMargin - RightMargin };
    const double fraction { std::log(frequency / MinHz) / std::log(MaxHz / MinHz) };
    return LeftMargin + plotWidth * fraction;
}

} // namespace

void SpectrumCompareRendererTest::test_inspectAt_emptyBands_shouldReturnEmpty()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });

    QVERIFY(!renderer.inspectAt(xForFrequency(1000.0)).has_value());
    QVERIFY(!renderer.cursorActive());
}

void SpectrumCompareRendererTest::test_inspectAt_outOfPlot_shouldReturnEmpty()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });
    renderer.setBands({ { 25.0, 0.0f }, { 16000.0, 0.0f } }, {});

    QVERIFY(!renderer.inspectAt(10.0).has_value());
    QVERIFY(!renderer.inspectAt(598.0).has_value());
}

void SpectrumCompareRendererTest::test_inspectAt_exactBandAndLogInterpolation_shouldMatchCurve()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });
    renderer.setBands({ { 25.0, -6.0f }, { 100.0, 0.0f }, { 400.0, 6.0f }, { 16000.0, -3.0f } }, {});

    const auto at100 { renderer.inspectAt(xForFrequency(100.0)) };
    QVERIFY(at100.has_value());
    QVERIFY(std::abs(at100->frequency - 100.0) < 0.01);
    QVERIFY(at100->leftDb.has_value());
    QVERIFY(std::abs(*at100->leftDb - 0.0) < 1e-4);
    QVERIFY(!at100->rightDb.has_value());
    QVERIFY(!at100->differenceDb.has_value());

    const auto at200 { renderer.inspectAt(xForFrequency(200.0)) };
    QVERIFY(at200.has_value());
    QVERIFY(std::abs(at200->frequency - 200.0) < 0.01);
    QVERIFY(at200->leftDb.has_value());
    QVERIFY(std::abs(*at200->leftDb - 3.0) < 1e-4);
    QVERIFY(!at200->rightDb.has_value());
    QVERIFY(!at200->differenceDb.has_value());
}

void SpectrumCompareRendererTest::test_inspectAt_rightOnly_shouldReportRightWithoutDifference()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });
    renderer.setBands({}, { { 25.0, -4.0f }, { 1000.0, 2.0f }, { 16000.0, -2.0f } });

    const auto reading { renderer.inspectAt(xForFrequency(1000.0)) };
    QVERIFY(reading.has_value());
    QVERIFY(!reading->leftDb.has_value());
    QVERIFY(reading->rightDb.has_value());
    QVERIFY(std::abs(*reading->rightDb - 2.0) < 1e-4);
    QVERIFY(!reading->differenceDb.has_value());
}

void SpectrumCompareRendererTest::test_inspectAt_bothLoaded_shouldReportDifferenceBMinusA()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });
    renderer.setBands(
      { { 25.0, -2.0f }, { 1000.0, 1.5f }, { 16000.0, -4.0f } },
      { { 25.0, 1.0f }, { 1000.0, -2.5f }, { 16000.0, 2.0f } });

    const auto reading { renderer.inspectAt(xForFrequency(1000.0)) };
    QVERIFY(reading.has_value());
    QVERIFY(reading->leftDb.has_value());
    QVERIFY(reading->rightDb.has_value());
    QVERIFY(reading->differenceDb.has_value());
    QVERIFY(std::abs(*reading->leftDb - 1.5) < 1e-4);
    QVERIFY(std::abs(*reading->rightDb - (-2.5)) < 1e-4);
    QVERIFY(std::abs(*reading->differenceDb - (-4.0)) < 1e-4);
}

void SpectrumCompareRendererTest::test_setCursorPosition_andClear_shouldToggleCursorActiveSignal()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });
    const SpectrumCompareRenderer::Bands bands { { 25.0, 0.0f }, { 16000.0, 0.0f } };
    renderer.setBands(bands, {});

    QSignalSpy spy { &renderer, &SpectrumCompareRenderer::cursorActiveChanged };

    renderer.setCursorPosition(xForFrequency(500.0), 100.0);
    QVERIFY(renderer.cursorActive());
    QCOMPARE(spy.count(), 1);

    renderer.setCursorPosition(xForFrequency(800.0), 120.0);
    QVERIFY(renderer.cursorActive());
    QCOMPARE(spy.count(), 1);

    renderer.setCursorPosition(xForFrequency(800.0), 2.0);
    QVERIFY(!renderer.cursorActive());
    QCOMPARE(spy.count(), 2);

    renderer.setCursorPosition(xForFrequency(800.0), 120.0);
    QVERIFY(renderer.cursorActive());
    QCOMPARE(spy.count(), 3);

    renderer.setBands({}, {});
    QVERIFY(!renderer.cursorActive());
    QCOMPARE(spy.count(), 4);

    renderer.setBands(bands, bands);
    QVERIFY(renderer.cursorActive());
    QCOMPARE(spy.count(), 5);

    renderer.clearCursor();
    QVERIFY(!renderer.cursorActive());
    QCOMPARE(spy.count(), 6);
}

void SpectrumCompareRendererTest::test_paint_withActiveCursor_shouldNotCrash()
{
    SpectrumCompareRenderer renderer;
    renderer.setSize(QSizeF { RendererWidth, RendererHeight });
    renderer.setNames("mix_a.wav", "mix_b.wav");

    const SpectrumCompareRenderer::Bands leftBands { { 25.0, -3.0f }, { 250.0, 2.0f }, { 16000.0, -1.0f } };
    const SpectrumCompareRenderer::Bands rightBands { { 25.0, -1.0f }, { 250.0, -2.0f }, { 16000.0, 4.0f } };

    const auto paintAt = [&](double x, double y) {
        renderer.setCursorPosition(x, y);
        QImage image { static_cast<int>(RendererWidth), static_cast<int>(RendererHeight), QImage::Format_ARGB32 };
        image.fill(Qt::black);
        QPainter painter { &image };
        renderer.paint(&painter);
        painter.end();
    };

    renderer.setBands(leftBands, {});
    paintAt(xForFrequency(25.0), 100.0);

    renderer.setBands({}, rightBands);
    paintAt(xForFrequency(1000.0), 120.0);

    renderer.setBands(leftBands, rightBands);
    paintAt(xForFrequency(16000.0), 140.0);
}

} // namespace noteahead

NOTEAHEAD_GUI_TEST_MAIN(spectrum_compare_renderer_test, noteahead::SpectrumCompareRendererTest)
