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

#ifndef REVERB_RANDOM_HALL_TEST_HPP
#define REVERB_RANDOM_HALL_TEST_HPP

#include <QObject>

namespace noteahead {

class ReverbRandomHallTest : public QObject
{
    Q_OBJECT

private slots:
    void test_impulseAndDecay_shouldScaleWithRt60AndSettleCleanly();
    void test_bassMultiplyAndDamping_shouldShapeSpectralDecay();
    void test_shapeSpreadAndSpinWander_shouldAffectEnvelopeAndModulation();
    void test_stereoWidthDepthVintageAndReset_shouldBeDeterministicAndStable();
    void test_factoryPresetsAndSampleRates_shouldStayFiniteAndAudible();
};

} // namespace noteahead

#endif // REVERB_RANDOM_HALL_TEST_HPP
