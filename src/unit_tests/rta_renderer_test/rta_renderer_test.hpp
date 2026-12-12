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

#ifndef RTA_RENDERER_TEST_HPP
#define RTA_RENDERER_TEST_HPP

#include <QObject>

namespace noteahead {

class RtaRendererTest : public QObject
{
    Q_OBJECT

private slots:
    void test_fitTop_louderPeak_shouldRaiseTheTopAtOnce();
    void test_fitTop_anyPeak_shouldSnapToTheGridWithHeadroom();
    void test_fitTop_hitsWithinTheHold_shouldKeepTheTop();
    void test_fitTop_lowerPeaksPastTheHold_shouldLowerTheTopToTheHighestOfThem();
    void test_fitTop_silence_shouldFreezeTheTop();
    void test_fitTop_beyondTheLimits_shouldClamp();
    void test_setBandLevels_autoTopOff_shouldLeaveTheTop();
    void test_setBandLevels_autoTopOn_shouldFitTheTop();
    void test_setBandLevels_identicalInput_shouldNotScheduleRepaint();
    void test_setBandLayout_identicalInput_shouldNotScheduleRepaint();
    void test_eqCurveRenderer_identicalSpectrum_shouldNotScheduleRepaint();
};

} // namespace noteahead

#endif // RTA_RENDERER_TEST_HPP
