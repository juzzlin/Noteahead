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

#include "oscilloscope_renderer_test.hpp"

#include "../../view/qml/Components/oscilloscope_renderer.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

namespace noteahead {

void OscilloscopeRendererTest::test_setSamples_identicalInput_shouldNotEmitSignal()
{
    OscilloscopeRenderer renderer;
    QSignalSpy spy { &renderer, &OscilloscopeRenderer::samplesChanged };

    const QVariantList idleSamples = { 0.0, 0.0, 0.0, 0.0 };
    renderer.setSamples(idleSamples);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(renderer.peak(), 0.0);

    renderer.setSamples(idleSamples);
    QCOMPARE(spy.count(), 1);

    const QVariantList activeSamples = { 0.0, 0.5, -0.25, 0.0 };
    renderer.setSamples(activeSamples);
    QCOMPARE(spy.count(), 2);
    QCOMPARE(renderer.peak(), 0.5);

    renderer.setSamples(activeSamples);
    QCOMPARE(spy.count(), 2);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(oscilloscope_renderer_test, noteahead::OscilloscopeRendererTest)
