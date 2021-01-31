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

#ifndef DEVICE_SERVICE_TEST_HPP
#define DEVICE_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class DeviceServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_midiCc_shouldNotEmitDataChanged();
    void test_midiCc_drumSynthVoice_shouldNotEmitDataChanged();
    void test_clearAutomation_shouldRestoreEveryDevice();
    void test_notifyParameterAutomation_device_shouldAnnounceOnTheDevice();
    void test_clearAutomation_shouldAnnounceOnEveryDevice();
    void test_allNotesOff_sampler_shouldNotEmitDataChanged();
    void test_exportDeviceSettings_shouldGenerateCorrectXml();
    void test_importDeviceSettings_shouldRestoreParameters();
    void test_importDeviceSettings_shouldReplaceDeviceIfTypeDiffers();
    void test_importDeviceSettings_emptySlot_shouldCreateDeviceFromFile();
    void test_replaceDevice_shouldKeepChannelStrip();
    void test_replaceDevice_shouldKeepEffectIds();
    void test_replaceDevice_shouldGiveTheNewDeviceItsOwnUuid();
    void test_deviceUuid_newDevices_shouldBeUnique();
    void test_replaceDevice_emptySlot_shouldUseNewDeviceDefaults();
    void test_addDevice_newDeviceDefaults_shouldSetChannelStrip();
    void test_addDevice_noDefaultsSet_shouldUsePostInsertsAndPostFader();
    void test_deserializeFromXml_projectWithoutChannelStrip_shouldIgnoreNewDeviceDefaults();
    void test_deserializeFromXml_savedChannelStrip_shouldWinOverNewDeviceDefaults();
    void test_replaceDevice_subMixerMember_shouldKeepMembership();
    void test_copyDevice_shouldDuplicateParametersIntoTargetSlot();
    void test_copyDevice_shouldRenewEffectIds();
    void test_copyDevice_shouldRenewTheDeviceUuid();
    void test_findEffect_shouldSearchEveryRack();
    void test_findDevice_shouldFindItByUuid();
    void test_deviceUuidForPort_shouldNameTheDeviceBehindThePort();
    void test_scheduleParameterChange_device_shouldApplyInTheBlockOfItsFrame();
    void test_clearAutomation_shouldRestoreAutomatedDevices();
    void test_scheduleParameterChange_shouldApplyInTheBlockOfItsFrame();
    void test_scheduleParameterChange_relative_shouldScaleTheKnob();
    void test_scheduleSideChainCc_fader_shouldDuckUnderTheKnob();
    void test_modulationWheel_everyDevice_shouldOpenItsTargetUnderTheKnob();
    void test_midiMapping_everyDevice_shouldMoveItsTargetAndSurviveXml();
    void test_midiMapping_mappedCc_shouldOverrideTheDevice();
    void test_midiMapping_withoutMappings_shouldWriteNothingAndReadOverOldOnes();
    void test_scheduleSideChainCc_notSideChain_shouldBeLeftToTheCcPath();
    void test_clearAutomation_shouldRestoreAutomatedEffects();
    void test_copyDevice_differentType_shouldReplaceTargetDevice();
    void test_copyDevice_emptySource_shouldFail();
    void test_copyDevice_sameSlot_shouldFail();
    void test_exportImport_withEmbeddedData_shouldWork();
    void test_importDeviceSettings_embeddedData_emptySlot_shouldExtractDataBeforeLoadingSamples();
    void test_peekDeviceTypeInfo_synth_shouldReturnCorrectTypeInfo();
    void test_peekDeviceTypeInfo_nonexistentFile_shouldReturnEmpty();
    void test_reverbSends_shouldSaveAndLoadCorrectly();
    void test_reverbSends_decimalValueOfOlderProjects_shouldStillLoad();
    void test_parameterDefaults_everyDevice_shouldBeWhereTheDeviceStarts();
    void test_partSends_shouldSaveAndLoadCorrectly();
    void test_partSends_projectWithoutThem_shouldLoadAsUnrouted();
    void test_masterRackEnabled_shouldSaveAndLoadCorrectly();

    void test_device_bySlotAndByName_shouldResolveWithoutTheEngine();
    void test_processMidiNoteOn_whileEngineIsProcessing_shouldNotBlock();
    void test_deserialize_unknownDevice_shouldNotDropTheKnownOnes();
    void test_deserialize_unknownDevice_shouldReportIt();
    void test_deserialize_unknownDevice_loadedAgain_shouldNotAccumulate();
    void test_serialize_unknownDevice_shouldWriteItBackUnchanged();
    void test_serialize_unknownDevice_slotTakenByARealDevice_shouldBeForgotten();
    void test_rankModulationParameters_priority_shouldComeFirstAndTheRestFollow();
    void test_rankModulationParameters_taken_shouldBeSkipped();
    void test_rankModulationParameters_allTaken_shouldFallBackToTheTop();
    void test_rankModulationParameters_groupedKeys_shouldMatchByWhatFollowsThePrefix();
    void test_modulationPriority_everyDevice_shouldNameItsOwnParameters();
    void test_resetAudio_everyDevice_shouldRenderTheSameAgain();

    void test_slotAt_default_shouldBeTheSlotItself();
    void test_moveSlot_up_shouldShiftTheSlotsInBetweenDown();
    void test_moveSlot_down_shouldShiftTheSlotsInBetweenUp();
    void test_moveSlot_shouldLeaveTheDevicesInTheirSlots();
    void test_moveSlot_outOfRange_shouldChangeNothing();
    void test_reset_movedSlots_shouldRestoreTheDefaultOrder();
    void test_slotOrder_xml_shouldSurviveRoundTrip();
    void test_slotOrder_xml_default_shouldNotBeWritten();
    void test_slotOrder_xml_damaged_shouldKeepEverySlot();
};

} // namespace noteahead

#endif // DEVICE_SERVICE_TEST_HPP
