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

#ifndef SHIMMER_REVERB_TEST_HPP
#define SHIMMER_REVERB_TEST_HPP

#include <QObject>

namespace noteahead {

class ShimmerReverbTest : public QObject
{
    Q_OBJECT

private slots:
    void test_process_mixZero_shouldLeaveTheSignalAlone();
    void test_process_impulse_shouldLeaveALongStereoTail();
    void test_process_shimmerUp_shouldAddEnergyAnOctaveAbove();
    void test_process_freezeOn_shouldHoldTheTailBounded();
    void test_process_beforeThePreDelay_shouldPassOnlyTheDry();
    void test_process_filtersOpen_shouldMatchTheCore();
    void test_process_hpfUp_shouldCutTheLowEndOfTheTail();
    void test_process_lpfDown_shouldCutTheTopOfTheTail();
    void test_parameters_filters_shouldDefaultOpen();
    void test_isSettled_shouldWaitForTheTailAndFollowReset();
    void test_factoryPresets_values_shouldBeKnobPositions();
    void test_modRateHz_position_shouldRoundTrip();
};

} // namespace noteahead

#endif // SHIMMER_REVERB_TEST_HPP
