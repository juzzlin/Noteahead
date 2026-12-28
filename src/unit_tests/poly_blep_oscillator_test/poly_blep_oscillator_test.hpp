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

#ifndef POLY_BLEP_OSCILLATOR_TEST_HPP
#define POLY_BLEP_OSCILLATOR_TEST_HPP

#include <QObject>

namespace noteahead {

class PolyBlepOscillatorTest : public QObject
{
    Q_OBJECT

private slots:
    void test_nextSample_saw_shouldReturnExpectedValues();
    void test_shapedSaw_shouldNotAliasMoreThanThePlainOne();
    void test_sawFold_noShape_shouldBeThePlainSaw();
    void test_sawFold_fullShape_shouldFoldIntoMAndW();
    void test_sawFold_fullShape_shouldLeaveOnlyOddHarmonics();
    void test_sawFold_shouldNotAliasMoreThanThePlainSaw();
    void test_nextSample_square_shouldReturnExpectedValues();
    void test_roundness_shouldSetTheEdgeRate();
    void test_roundness_default_shouldKeepTheOldEdgeRate();
    void test_roundness_shouldNotDependOnTheNote();
    void test_square_flatPartsShouldSagTowardsZero();
    void test_square_shapeShouldNotChangeTheLevel();
    void test_nextSample_triangle_shouldReturnExpectedValues();
    void test_nextSample_triangle_fold_shouldReturnExpectedValues();
    void test_nextSample_sine_shouldReturnExpectedValues();
    void test_nextSample_sine_fold_shouldReturnExpectedValues();
    void test_defaultFrequency_shouldAdvancePhase();
    void test_setFrequency_shouldUpdatePhaseStep();
    void test_sync_shouldResetPhase();
    void test_setPulseWidth_shouldClampValues();
    void test_setShape_shouldClampValues();
    void test_pulseWidth_shouldAffectOutput();
    void test_shape_shouldAffectSquareOutput();
    void test_shape_shouldAffectSawOutput();
};

} // namespace noteahead

#endif // POLY_BLEP_OSCILLATOR_TEST_HPP
