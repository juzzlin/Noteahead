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

#ifndef KNOB_CONTROLLER_TEST_HPP
#define KNOB_CONTROLLER_TEST_HPP

#include <QObject>

namespace noteahead {

class KnobControllerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_format_exponentialFromZero_shouldReadNothingAtTheBottom();
    void test_intensityMapping_shouldMapValuesCorrectly();
    void test_intensityToString_shouldFormatPercentageStrings();
    void test_panMapping_shouldMapValuesCorrectly();
    void test_panToString_shouldFormatPanLabels();
    void test_format_swing_shouldReadHalfTheDepthEitherWay();
    void test_parse_swing_shouldTakeTheSwing();
    void test_timeMapping_shouldMapTimeValuesCorrectly();
    void test_timeToString_shouldFormatTimeStrings();
    void test_percentageToString_shouldFormatPercentageStrings();
    void test_decibelToString_shouldFormatDecibelStrings();
    void test_decibelMultiplierToString_shouldFormatDecibelStrings();
    void test_valueToString_shouldFormatUnitStrings();
    void test_format_shouldHandleMappingAndUnits();
    void test_parse_shouldReadTypedUnits();
    void test_parse_shouldRoundTripFormattedStrings();
    void test_parse_shouldRejectTextWithoutANumber();
    void test_bipolarMapping_shouldReadZeroAtTheCentre();
    void test_valueMapping_shouldReadPastFullScale();
    void test_fineValueMapping_shouldReadAndParseHundredths();
    void test_exponentialHzMapping_shouldReadAndParseFrequencies();
    void test_valueMapping_shouldHonourTheUnit();
    void test_frequencyToString_shouldFormatFrequencyStrings();
    void test_format_highPass_shouldBypassAtTheBottom();
    void test_parse_highPass_bypass_shouldBeTheBottom();
    void test_syncLogic_shouldHandleSyncValuesAndLabels();
    void test_map_parameterDisplay_shouldAgreeWithTheDomain();
    void test_integerMapping_shouldFormatAndParseUnits();
    void test_stepDragValue_shouldScaleAndClamp();
    void test_positionToValue_shouldMapTrackClicks();
};

} // namespace noteahead

#endif // KNOB_CONTROLLER_TEST_HPP
