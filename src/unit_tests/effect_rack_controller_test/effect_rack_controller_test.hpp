#ifndef EFFECT_RACK_CONTROLLER_TEST_HPP
#define EFFECT_RACK_CONTROLLER_TEST_HPP

#include <QObject>

namespace noteahead {

class EffectRackControllerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_effectId_shouldNameTheEffectInThatSlot();
    void test_rtaUpdateRenderer_shouldHandTheAnalyzersLayoutToTheRenderer();
    void test_spectrumSetActive_postMode_shouldRunOnlyThePostTap();
    void test_spectrumSetActive_inactive_shouldStopTheTaps();
    void test_spectrumUpdateRenderer_shouldHandTheLayoutToTheRenderer();
    void test_eqAutoGainDb_switchedOn_shouldReportTheCompensation();
    void initTestCase();
    void cleanupTestCase();
    void test_effectParametersSummary_reverb_shouldReturnFormattedSummary();
    void test_effectParametersSummary_allPassFilter_shouldReportHertz();
    void test_effectParametersSummary_endlessReverb_shouldReportPreDelay();
    void test_effectParametersSummary_compressor_shouldReturnFormattedSummary();
    void test_effectParametersSummary_autoPanner_shouldReturnFormattedSummary();
    void test_effectParametersSummary_autoFilter_shouldReturnFormattedSummary();
    void test_effectParametersSummary_phaser_shouldReturnFormattedSummary();
    void test_effectParametersSummary_panner_shouldReturnFormattedSummary();
    void test_effectParametersSummary_clipper_shouldReturnFormattedSummary();
    void test_effectParametersSummary_saturator_shouldReturnFormattedSummary();
    void test_effectParametersSummary_eq8BandParametric_shouldReturnFormattedSummary();
    void test_effectParametersSummary_emptySlot_shouldReturnEmptyString();
    void test_availableEffects_shouldBeSortedByName();
    void test_availableEffects_shouldHaveCategories();
    void test_availableEffects_filter_shouldKeepOnlyTheMatches();
    void test_availableEffects_shouldHaveKeywordsOfTheirOwn();
    void test_availableEffects_keywordFilter_shouldReportTheKeyword();
    void test_availableEffects_nameFilter_shouldReportNoKeyword();
    void test_availableEffects_excludingFilter_shouldLeaveOutTheMatches();
    void test_availableEffects_shouldOfferTheMonitoringEffects();
    void test_partSend_shouldAddressOnePadOnly();
    void test_partSend_negativeSubIndex_shouldBeTheDeviceItself();
    void test_targetSubIndex_masterSendRack_shouldAddressTheBusChain();
    void test_targetSubIndex_devicesWithParts_shouldAddressThePartRack();
    void test_availableEffects_shouldOfferTheAmbience();
    void test_availableEffects_shouldOfferTheShimmerReverb();
    void test_availableEffects_shouldOfferTheCompressor76();
    void test_availableEffects_shouldOfferTheCompressorVca();
    void test_availableEffects_shouldOfferTheDeEsser();
    void test_availableEffects_shouldOfferTheReverb224();
    void test_availableEffects_shouldOfferTheRoomMics();
    void test_availableEffects_shouldOfferTheResonanceTamer();
    void test_availableEffects_shouldOfferTheAnalogBus();
    void test_effectParametersSummary_limiter_shouldShowThreshold();
    void test_availableEffects_shouldOfferTheTruePeakLimiter();
    void test_availableEffects_shouldOfferTheMagicMaster();
    void test_effectDisplayName_phaseScope_shouldBeTwoWords();
    void test_effectDisplayName_registeredEffect_shouldBeGalleryName();
    void test_setEffect_masterSendRack_shouldStartMixAtTheTop();
    void test_parameterAutomation_effectInView_shouldRefreshWhenTheChangeLands();
    void test_parameterAutomation_effectNotInView_shouldNotRefresh();
    void test_parameterAutomation_burst_shouldRefreshAtMostEvery33ms();
    void test_parameterAutomation_cleared_shouldRefresh();
    void test_loadEffectPreset_masterSendRack_shouldKeepTheMix();
    void test_targetSubIndex_deviceWithoutParts_shouldHaveNoRack();
    void test_sendChainEffectCount_shouldCountTheChainOfTheGivenBus();
    void test_effectParametersSummary_lufsMeter_shouldPadReadingsToConstantWidth();
    void test_effectParametersSummary_dbtpMeter_shouldPadReadingsToConstantWidth();
    void test_isEffectEnabled_shouldReturnEnabledState();
    void test_currentRack_drumVoiceSubIndex_shouldTargetVoiceRack();

    void test_copyEffect_sendBus_shouldCopyTheChainToo();
    void test_copyEffect_sendBus_sourceWithNoChain_shouldClearTheTargetChain();
    void test_copyEffect_insertRack_shouldLeaveSendChainsAlone();
    void test_revision_shouldIncrementOnPropertySet();
    void test_exportSettings_shouldSerializeEffects();
    void test_importSettings_shouldRestoreEffects();
    void test_importEffectSettings_matchingType_shouldEmitConfirmationWithoutMismatch();
    void test_importEffectSettings_differentType_shouldEmitConfirmationWithMismatch();
    void test_confirmImportEffectSettings_shouldImportAndNotify();
    void test_copyEffect_shouldDuplicateAndNotify();
    void test_copyRackFrom_device_shouldReplaceTargetRackAndNotify();
    void test_copyRackFrom_sameRack_shouldFail();
    void test_availableRackSources_shouldLeaveOutTheTargetRack();
    void test_revertEffect_shouldRestoreSnapshotAndNotify();
    void test_revertEffect_withoutSnapshot_shouldKeepEdits();
    void test_revertEffect_otherSlot_shouldKeepEdits();
    void test_populatedEffects_shouldReturnOnlyFilledSlots();

    void test_effectPresetNames_eq8_shouldOfferItsFactoryPresets();
    void test_effectPresetNames_effectWithoutPresets_shouldBeEmpty();
    void test_effectPresetNames_emptySlot_shouldBeEmpty();
    void test_loadEffectPreset_shouldApplyItAndNotify();
    void test_loadEffectPreset_shouldNotBeMarkedAsAUserPreset();
    void test_snapshotEffect_shouldSelectTheFirstPreset();
    void test_saveEffectUserPreset_shouldOfferItAndSelectIt();
    void test_saveEffectUserPreset_effectWithoutFactoryPresets_shouldOfferIt();
    void test_saveEffectUserPreset_shouldRoundTripThroughTheStore();
    void test_deleteCurrentEffectUserPreset_shouldRemoveItAndClampTheSelection();
    void test_deleteCurrentEffectUserPreset_factoryPreset_shouldFail();
    void test_effectUserPresets_shouldNotLeakBetweenEffectTypes();
};

} // namespace noteahead

#endif // EFFECT_RACK_CONTROLLER_TEST_HPP
