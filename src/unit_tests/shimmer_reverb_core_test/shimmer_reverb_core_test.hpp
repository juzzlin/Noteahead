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

#ifndef SHIMMER_REVERB_CORE_TEST_HPP
#define SHIMMER_REVERB_CORE_TEST_HPP

#include <QObject>

namespace noteahead {

class ShimmerReverbCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void test_impulse_shouldProduceLongStereoTail();
    void test_shimmer_shouldCreateOctaveUpEnergy();
    void test_maxDecayAndShimmer_shouldStayBounded();
    void test_freeze_shimmerUp_shouldHoldTheTailLevel();
    void test_isSettled_shouldTrackTailAndReset();
    void test_reset_shouldBeDeterministic();
};

} // namespace noteahead

#endif // SHIMMER_REVERB_CORE_TEST_HPP
