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

#ifndef PERFORMANCE_PANEL_TEST_HPP
#define PERFORMANCE_PANEL_TEST_HPP

#include <QObject>

namespace noteahead {

class PerformancePanelTest : public QObject
{
    Q_OBJECT

private slots:
    void test_addElement_shouldAppendAndMarkModified();
    void test_addElement_twice_shouldBeRefused();
    void test_removeElement_shouldDropThatOneAndMarkModified();
    void test_moveElement_right_shouldReorderAndMarkModified();
    void test_moveElement_left_shouldReorderAsOneMove();
    void test_moveElement_sameOrOutOfRange_shouldDoNothing();
    void test_clear_shouldNotMarkModified();

    void test_availableElements_shouldListXyPadDevicesOnly();
    void test_availableElements_rta_shouldListItWithItsLocation();
    void test_addEffect_otherEffect_shouldBeRefused();
    void test_availableElements_meters_shouldListThemByType();
    void test_addEffect_meter_shouldAddItByType();
    void test_setAnalysisActive_stereoFieldMeter_shouldStartAndStopIt();
    void test_updateRenderer_lufsMeter_shouldShowItsThreeReadings();
    void test_updateRenderer_dbtpMeter_shouldShowBothChannelsWithHolds();
    void test_effectLocation_effectRemoved_shouldBeEmpty();
    void test_setAnalysisActive_rtaTwice_shouldCountAsOneViewer();
    void test_setAnalysisActive_effectRemoved_shouldStillLetGoOfIt();
    void test_addDevice_otherDevice_shouldBeRefused();
    void test_deviceSlot_shouldFollowTheDevice();
    void test_xyPadController_shouldPlayThatDevice();
    void test_xyPadController_deviceRemoved_shouldBeDropped();

    void test_availableElements_magicMaster_shouldListItAsAPluginElement();
    void test_addEffect_magicMaster_shouldAddItByType();
    void test_updateRenderer_magicMaster_shouldShowItsReading();
    void test_setParameterValue_magicMaster_shouldSetItAndAnnounceTheEdit();

    void test_maxElementWidth_rtaStretchable_othersRefuse();
    void test_setElementWidth_shouldUpdateRoleAndMarkModified();
    void test_containsAndAdd_afterResize_shouldStillRejectDuplicate();
    void test_moveElement_shouldPreserveElementWidths();
    void test_xmlSerialization_elementWidth_shouldRoundTripAndOmitDefault();
    void test_masterStereoMeter_shouldAddOnceAndRoundTripXml();
};

} // namespace noteahead

#endif // PERFORMANCE_PANEL_TEST_HPP
