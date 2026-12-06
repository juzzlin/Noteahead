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

#ifndef REDUCTION_AVERAGER_TEST_HPP
#define REDUCTION_AVERAGER_TEST_HPP

#include <QObject>

namespace noteahead {

class ReductionAveragerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_averageDb_steadyReduction_shouldEqualIt();
    void test_averageDb_beforeFirstChunk_shouldBeZero();
    void test_averageDb_silentGaps_shouldNotCount();
    void test_averageDb_quietInput_shouldCount();
    void test_averageDb_afterStop_shouldHold();
    void test_averageDb_step_shouldLeaveTheWindowAfterOneSecond();
    void test_averageDb_sine_shouldNotTakeZeroCrossingsForSilence();
    void test_reset_shouldClearTheAverage();
    void test_setSampleRate_sameRate_shouldKeepTheAverage();
    void test_copy_shouldKeepTheAverage();
};

} // namespace noteahead

#endif // REDUCTION_AVERAGER_TEST_HPP
