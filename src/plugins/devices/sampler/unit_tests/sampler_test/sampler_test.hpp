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

#ifndef SAMPLER_TEST_HPP
#define SAMPLER_TEST_HPP

#include <QObject>

namespace noteahead {

class SamplerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_modulationWheel_pads_shouldOpenTheFilterUnderTheKnob();
    void test_automatableParameters_loadedPad_shouldBeListedUnderItsKey();
    void test_noteSoundName_shouldNameTheLoadedFileOnly();
    void test_applyParameterAutomation_pad_shouldDriveThePadAndClearBack();
    void test_applyParameterModulation_pad_shouldModulateThePadAndClearBack();
    void test_applyParameterAutomation_padRelative_shouldScaleTheKnob();
    void test_applyParameterAutomation_padMissing_shouldBeRefused();
    void test_parsePadAutomationKey_shouldRoundTrip();
    void test_applyParameterAutomation_padCutoff_shouldReachASoundingNote();
    void test_attackSeconds_curve_shouldRiseFromZeroWithoutAStep();
    void test_envelopePositionFromLegacy_shouldKeepTheTime();
    void test_lpfSlope_shouldDefaultToTheSlopeItAlwaysHad();
    void test_hpfSlope_steep_shouldCutFurther();
    void test_lpfSlope_shallow_shouldRenderAsBefore();

    void test_filteredPeaks_neutralFilters_shouldBeTheFilesOwnPeaks();
    void test_filteredPeaks_hpf_shouldTakeAwayWhatThePadDoes();
    void test_filteredPeaks_reversedPad_shouldBeFilteredAsItPlays();
    void test_filteredPeaks_emptyPad_shouldBeEmpty();
    void initTestCase();
    void cleanupTestCase();

    void test_initialState_shouldBeCorrect();

    void test_loadAndClearSample_shouldUpdateModel();

    void test_loadSample_ontoLoadedPad_shouldKeepItsSettingsAndEffects();
    void test_normalize_off_shouldLeaveThePadAsItWas();
    void test_normalize_shouldNotTouchTheFile();
    void test_normalize_shouldMeasureOnlyWhatIsHeard();
    void test_normalize_silentPad_shouldNotGetAnInfiniteGain();
    void test_normalize_shouldSurviveARoundTrip();
    void test_autoTrim_shouldMoveTheTrimsPastTheSilence();
    void test_autoTrim_silence_shouldLeaveThePadAlone();
    void test_cropToTrim_shouldWriteANewFileAndNotTouchTheOriginal();
    void test_cropToTrim_shouldReallyWriteTheTrimmedAudio();
    void test_materializeEphemeralSamples_shouldWriteOutWhatWouldBeLost();
    void test_materializeEphemeralSamples_shouldLeaveOrdinarySamplesAlone();
    void test_padSend_shouldReachTheBusOnItsOwn();
    void test_padSend_otherPads_shouldStayOutOfIt();
    void test_padSend_postFader_shouldFollowTheFader();
    void test_loadSample_ontoEmptyPad_shouldStartFromTheDefaults();
    void test_loadSample_shorterFile_shouldPullTheStartOffsetInside();
    void test_copySample_shouldCopySampleAndSettings();
    void test_copySample_shouldGiveTargetIndependentEffectRack();
    void test_copySample_emptySource_shouldNotTouchTarget();
    void test_copySample_sameNote_shouldDoNothing();

    void test_restoreState_shouldRestorePerPadEffects();

    void test_midiNoteOn_shouldPlaySample();
    void test_midiAllNotesOff_shouldStopAllVoices();

    void test_pan_shouldAdjustPanning();
    void test_volume_shouldAdjustVolume();
    void test_cutoff_shouldAdjustCutoff();

    void test_channelMode_shouldToggleCorrectMode();
    void test_chromaticMode_shouldToggleCorrectMode();
    void test_restoreState_whilePlaying_shouldNotLeaveVoicesOnFreedSamples();
    void test_loadSample_whilePlaying_shouldNotLeaveVoicesOnFreedSamples();
    void test_clearSample_whilePlaying_shouldNotLeaveVoicesOnFreedSamples();
    void test_chromaticMode_singleSample_shouldCoverWholeRange();
    void test_chromaticMode_multipleSamples_shouldSelectCoveringSample();
    void test_chromaticMode_pitch_shouldMatchSemitoneRatio();
    void test_chromaticMode_shouldRoundTripThroughXml();
    void test_sampleMono_stereoPad_shouldFoldTheChannelsTogether();
    void test_sampleMono_off_shouldLeaveAStereoPadAlone();
    void test_setPadNote_shouldMoveThePadAndPitchFromItsNewNote();
    void test_setPadNote_bassStrings_shouldCoverUpToTheNextPad();
    void test_setPadNote_occupiedNote_shouldRefuseAndKeepBothPads();
    void test_serialize_defaultPadNotes_shouldWriteNoPadsElement();
    void test_serialize_movedPads_shouldRoundTripThroughXml();
    void test_deserialize_projectWithoutPads_shouldBehaveExactlyAsBefore();
    void test_deserialize_ontoADeviceWithMovedPads_shouldResetThePadNotes();
    void test_deserialize_ontoADeviceWithPads_shouldNotKeepThePadsTheFileDoesNotMention();
    void test_chromaticMode_playbackPosition_shouldFollowAPitchedNote();
    void test_chromaticMode_isFinished_shouldFollowAPitchedNote();
    void test_chromaticMode_setSampleVolume_shouldReachAPitchedNote();
    void test_midiCcReset_shouldResetInternalValues();

    void test_availableMidiCcControllers_shouldListGlobalsAndAllPads();
    void test_availableMidiCcControllers_chromaticMode_shouldFollowTheOctaveRoots();
    void test_processMidiCc_padPan_shouldAffectOnlyThatPad();
    void test_processMidiCc_padVolume_shouldUseFaderRange();
    void test_processMidiCc_padCutoffAndHpfCutoff_shouldReachThePad();
    void test_processMidiCc_padPan_shouldUpdateActiveVoice();
    void test_processMidiCc_padCc_channelModeEnabled_shouldStillApply();
    void test_processMidiCc_padCc_chromaticMode_shouldTargetOctaveRoot();
    void test_processMidiCc_padCc_chromaticModeOutOfRange_shouldBeIgnored();
    void test_processMidiCc_padPan_shouldNotDisturbDeviceWidePan();
    void test_midiCcReset_padCc_shouldRestoreManualValues();

    void test_startOffset_shouldShiftPlaybackStart();
    void test_endOffset_zero_shouldPlayToTheEndOfTheSample();
    void test_offsets_pastTheEndOfTheSample_shouldBeClamped();
    void test_endOffset_shouldTrimThatMuchOffTheEnd();
    void test_endOffset_beforeStartOffset_shouldPlayNothing();
    void test_loadSample_shorterFile_shouldPullTheEndOffsetInside();

    void test_tune_coarse_shouldSnapToWholeSemitones();
    void test_tune_octaveUp_shouldDoublePlaybackRate();
    void test_tune_fine_shouldDetuneWithinASemitone();

    void test_reverse_shouldPlayFromTheEndOfTheRange();
    void test_reverse_startOffset_shouldTrimWhatIsHeardFirst();
    void test_reverse_endOffset_shouldTrimWhatIsHeardLast();

    void test_ampEnvelope_defaults_shouldNotAttenuateTheSample();
    void test_ampEnvelope_curve_shouldBendTheDecay();
    void test_ampEnvelope_zeroSustain_shouldDropTheVoiceWithoutANoteOff();
    void test_ampEnvelope_noteOff_shouldReleaseRatherThanCutOff();
    void test_ampEnvelope_attack_shouldRampTheSampleIn();

    void test_loop_shouldWrapWithinTheRange();
    void test_loop_disabled_shouldStopAtTheEndOfTheRange();
    void test_loop_shouldNotInterpolateAcrossTheSeam();
    void test_loop_reverse_shouldWrapBackToTheEnd();
    void test_loop_loopStart_shouldWrapToTheLoopPoint();
    void test_loop_loopStart_reverse_shouldWrapToTheLoopPointFromTheEnd();
    void test_loop_loopStart_shouldPlayTheHeadOfTheRangeOnlyOnce();
    void test_loop_noteOff_shouldEndTheVoiceThroughTheRelease();

    void test_chokeGroup_shouldSilenceOtherPadsInTheSameGroup();
    void test_chokeGroup_zero_shouldChokeNothing();
    void test_chokeGroup_differentGroups_shouldNotInterfere();
    void test_chokeGroup_shouldNotChokeTheTriggeringPad();

    void test_copySample_shouldCopyTuningTrimAndEnvelope();
    void test_copySample_shouldCopyLoopAndChokeGroup();
    void test_reset_shouldResetParametersAndPads();
    void test_processAudio_shouldProduceOutput();
    void test_serialization_shouldSaveAndLoadGain();
    void test_midiCcResetGlobalPanAndVolume_shouldRestoreManualValues();
    void test_projectLoadMidiCcResetGlobal_shouldRestoreLoadedValues();
    void test_padMidiCc_shouldNotChangeAuthoredValue();
    void test_loadSample_relativePath_shouldWorkWithProjectPath();
    void test_deserialize_missingSample_shouldKeepTheRestOfTheDevice();
    void test_deserialize_missingSample_shouldReportWhatWasMissing();
    void test_deserialize_missingSample_shouldKeepThePadForTheNextSave();
    void test_deserialize_missingSample_reloaded_shouldForgetTheOldFailure();
    void test_embedWaveData_shouldBeOnByDefault();
    void test_embedWaveData_fromAnOlderProject_shouldMoveThePadAndItsDataTogether();
    void test_serialize_sampleOutsideTheProject_shouldStoreItRelativeToTheProject();
    void test_serialize_sampleOutsideTheProject_shouldSurviveAReload();
    void test_processAudio_reusesBuffersWithoutLeaking();
    void test_processMidiNoteOn_retrigger_shouldFadeTheSoundingVoiceOut();
    void test_processMidiNoteOn_retrigger_fullVoicePool_shouldStillSound();
    void test_audibleLength_shouldFollowTheTrimsAndTheTuning();
    void test_padDynamicEq_externalSidechainAndSpectrum_shouldWork();
};

} // namespace noteahead

#endif // SAMPLER_TEST_HPP
