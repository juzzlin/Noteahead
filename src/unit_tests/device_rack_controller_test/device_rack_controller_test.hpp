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

#ifndef DEVICE_RACK_CONTROLLER_TEST_HPP
#define DEVICE_RACK_CONTROLLER_TEST_HPP

#include <QObject>

namespace noteahead {

class DeviceRackControllerTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_devices_shouldReturnDeviceNames();
    void test_moveSlot_shouldReorderSlotAtAndKeepTheSlotsDevice();
    void test_trackNames_shouldReturnTrackNamesForDevice();
    void test_subMixerCandidates_shouldCarryTrackNames();
    void test_usageSummary_device_shouldReturnTrackNames();
    void test_usageSummary_subMixer_shouldReturnMemberTrackNames();
    void test_isSubMixer_shouldBeTrueOnlyForSubMixers();
    void test_deviceGain_shouldDefaultToUnityAndRoundTrip();

    void test_deviceMuted_shouldReachTheDeviceAndRefresh();
    void test_deviceSolo_shouldReachDeviceInvertClearAndRefresh();
    void test_revision_burstOfChanges_shouldRefreshOncePerFrame();
    void test_setDevice_shouldAddDeviceAndNotify();
    void test_setDevice_newDeviceDefaults_shouldSetChannelStrip();
    void test_replaceDevice_shouldKeepInsertEffectsAndNotify();
    void test_clearDevice_shouldRemoveDeviceAndNotify();
    void test_availableDevices_shouldReturnCorrectList();
    void test_availableDevices_shouldHaveCategories();
    void test_availableDevices_filter_shouldKeepOnlyTheMatches();
    void test_availableDevices_shouldHaveKeywordsOfTheirOwn();
    void test_availableDevices_keywordFilter_shouldReportTheKeyword();
    void test_deviceMeterLevels_shouldReportPreInsertLevel();
    void test_deviceMeterLevels_afterSlotChanged_shouldFollowTheActiveGate();
    void test_deviceOutputMeters_shouldCarryEveryReadingOfTheOutputTaps();
    void test_setMetersActive_twoViews_shouldStayOnUntilBothTurnThemOff();
    void test_deviceClipped_shouldLatchUntilCleared();
    void test_deviceClipped_afterClearing_shouldStayClearWhileBelowFullScale();
    void test_masterStereoLevels_shouldFollowIndependentAndCombinedGates();
    void test_deviceSettings_shouldRoundTripThroughController();
    void test_deviceMidiMappings_shouldRoundTripThroughController();
    void test_importSettings_matchingType_shouldEmitConfirmationWithoutMismatch();
    void test_importSettings_differentType_shouldEmitConfirmationWithMismatch();
    void test_confirmImportSettings_shouldImportAndNotify();
    void test_confirmImportSettings_sameType_shouldReportTheImportedSlot();
    void test_confirmImportSettings_differentType_shouldReportTheReplacedSlot();
    void test_copyDevice_shouldDuplicateAndNotify();
    void test_populatedDevices_shouldReturnOnlyFilledSlots();
    void test_openDevice_shouldSnapshotStateForCancel();
    void test_mixerCancel_shouldRestoreAllChannelStripParametersAndFlags();
    void test_mixerCancel_afterDeviceReplacedOrCleared_shouldSkipReplacedSlotSafely();
    void test_mixerCancel_withoutChanges_shouldNotMarkModifiedAndDiscardShouldClearSnapshot();
};

} // namespace noteahead

#endif // DEVICE_RACK_CONTROLLER_TEST_HPP
