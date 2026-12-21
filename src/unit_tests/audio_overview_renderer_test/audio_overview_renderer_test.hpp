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

#ifndef AUDIO_OVERVIEW_RENDERER_TEST_HPP
#define AUDIO_OVERVIEW_RENDERER_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioOverviewRendererTest : public QObject
{
    Q_OBJECT

private slots:
    void test_nodeAt_withPanAndZoom_shouldMapViewportCoordinatesToNodes();
    void test_hitTest_shouldIdentifyInsertCellsAcrossPanAndZoom();
    void test_edgeTelemetry_flashEnvelope_shouldAttackOnTransientAndDecayToIdle();
    void test_noteAnimation_shouldTriggerOnNewSerialAndDecayBackToIdle();
    void test_layout_boxesInSameColumn_shouldHaveEqualWidth();
    void test_layout_columns_shouldBeVerticallyCentered();
};

} // namespace noteahead

#endif // AUDIO_OVERVIEW_RENDERER_TEST_HPP
