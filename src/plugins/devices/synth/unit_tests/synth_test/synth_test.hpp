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

#ifndef SYNTH_TEST_HPP
#define SYNTH_TEST_HPP

#include <QObject>

namespace noteahead {

class SynthTest : public QObject
{
    Q_OBJECT

private slots:
    void test_lfoRateDivider_default_shouldBeOne();
    void test_lfoRateDivider_shouldRoundTrip();
    void test_lfoRateDivider_projectWithoutIt_shouldLoadOne();
    void test_lfoRateDivider_shouldSlowTheVoicesLfo();
    void test_phaseRandomness_default_shouldBeFullyRandom();
    void test_phaseRandomness_shouldRoundTrip();
    void test_phaseRandomness_projectWithoutIt_shouldLoadFullyRandom();
    void test_phaseRandomness_zero_shouldStartEveryNoteTheSame();
    void test_phaseRandomness_zeroDual_shouldStartEveryPairTheSame();
    void test_phaseRandomness_full_shouldVaryFromNoteToNote();
    void test_phaseRandomness_zero_shouldStartAsLoudAsTheRandomAverage();
    void test_phaseRandomness_partial_shouldRenderTheSameEveryTime();
    void test_phaseRandomness_phaseSync_shouldMakeItIrrelevant();

    void test_applyParameterAutomation_absolute_shouldDriveTheFilter();
    void test_applyParameterAutomation_relative_shouldScaleTheKnob();
    void test_applyParameterAutomation_unknownOrSwitch_shouldBeRefused();
    void test_applyParameterAutomation_shouldNotSignalFromTheAudioThread();
    void test_clearParameterAutomation_shouldRestoreTheKnob();
    void test_display_cutoffs_shouldMatchTheFilters();

    void test_vco4_shouldBeSilentUntilMixedIn();
    void test_vco4_settings_shouldRoundTrip();
    void test_vco4_shouldSoundAtItsOwnPitch();
    void test_vco4_modTarget_shouldMoveItsPitch();
    void test_vco4_lfoTarget_shouldMoveItsPitch();
    void test_lpfSlope_shouldDefaultToTheSlopeItAlwaysHad();
    void test_lpfSlope_legacyName_shouldStillLoad();
    void test_lpfSlope_shallow_shouldKeepMoreOfTheTop();

    void test_vcoFilter_default_shouldBeDisengagedOnEveryOscillator();
    void test_vcoFilter_closedLowPass_shouldEngageThatOscillatorAlone();
    void test_vcoFilter_modTarget_shouldEngageAFilterLeftWideOpen();
    void test_vcoFilter_lowPass_shouldDarkenOnlyItsOwnOscillator();
    void test_vcoFilter_settings_shouldRoundTrip();
    void test_vcoFilter_absentFromXml_shouldLoadWideOpen();
    void test_multiFilter_default_shouldBeDisengaged();
    void test_multiFilter_lfoTarget_shouldEngageItAlone();
    void test_multiFilter_lowPass_shouldDarkenTheMultiEngine();
    void test_multiFilter_settings_shouldRoundTrip();
    void test_multiFilter_automation_shouldOfferCutoffsAndResonance();
    void test_chorus_default_shouldBeDry();
    void test_chorus_mix_shouldWidenAMonoNote();
    void test_chorus_settings_shouldRoundTrip();
    void test_chorus_absentFromXml_shouldLoadDry();
    void test_chorus_automation_shouldOfferMixRateAndDepth();
    void test_presets_chorus_shouldBeOnOnlyWhereIntended();
    void test_delayFilter_automation_shouldOfferBothCutoffs();
    void test_delayFilter_lfoTarget_shouldDarkenTheEchoes();
    void test_delayFilter_lfoTarget_shouldLeaveTheControlsAlone();
    void initTestCase();
    void cleanupTestCase();

    void test_defaultValues_shouldBeCorrect();
    void test_parameterSetting_shouldUpdateValues();
    void test_polyphony_shouldActiveMultipleVoices();
    void test_presets_shouldLoadCorrectValues();
    void test_midiCc_shouldUpdateParameters();
    void test_presetMidiCcReset_shouldRestorePresetValues();
    void test_lfoModulation_shouldUpdateInternalState();
    void test_lfoEngagement_shouldDefaultToImmediate();
    void test_lfoEngagement_delay_shouldSuppressModulationUntilItExpires();
    void test_lfoEngagement_fade_shouldEaseModulationIn();
    void test_voiceStealing_shouldStealQuietestVoice();
    void test_softClipper_shouldPreventClipping();
    void test_reset_shouldRestoreDefaults();
    void test_portamento_shouldGlideFrequency();
    void test_portamentoOff_shouldJumpImmediately();
    void test_parameterDiscreteFlag_shouldReturnCorrectDiscreteState();
    void test_vcoOctave_32Foot_shouldSoundTwoOctavesBelow8Foot();
    void test_vcoOctave_belowRange_shouldClampTo32Foot();
    void test_midiProgramChange_shouldLoadCorrectPreset();
    void test_projectLoadPhaseSync_shouldLoadCorrectly();
    void test_serialization_shouldSaveAndLoadGain();
    void test_serialization_shouldSaveAndLoadPitchBendRange();
    void test_midiCcResetPanAndVolume_shouldRestoreManualValues();
    void test_projectLoadMidiCcReset_shouldRestoreLoadedValues();
    void test_adsrEnvelope_shouldUpdateStepsOnSampleRateChange();
    void test_pitchBend_shouldUpdateFrequency();
    void test_pulseWidth_shouldUpdateDutyCycle();
    void test_pwm_shouldModulatePulseWidth();
    void test_midiVelocity_shouldAffectVolume();
    void test_oscillatorOptimization_shouldSkipSilentOscillators();
    void test_liveUnisonDepth_shouldUpdateFrequency();
    void test_lfoWaveform_random_serialization_shouldPreserveState();
    void test_panningAndAmplitude_shouldBeCorrect();
    void test_oscillatorDrift_zero_shouldProduceSameFrequency();
    void test_oscillatorDrift_nonZero_shouldModulateFrequency();
    void test_oscillatorDrift_serialization_shouldPreserveState();
    void test_crossModDepth_zero_shouldProduceSameFrequency();
    void test_crossModDepth_nonZero_shouldModulateVco2Frequency();
    void test_crossModDepth_serialization_shouldPreserveState();

    void test_dcOffset_syncWithCrossMod_shouldStayNearZero();
    void test_vco2Ring_default_shouldBeOff();
    void test_vco2Ring_sines_shouldSoundSumAndDifferenceOnly();
    void test_vco2Ring_serialization_shouldPreserveState();

    void test_multiEngine_default_shouldBeNoise();
    void test_multiEngine_vpm_shouldPlayNotePitch();
    void test_multiEngine_vpmOctave_shouldTransposeByOctave();
    void test_multiEngine_vpmSettings_serialization_shouldPreserveState();
    void test_dcOffset_ringWithSyncAndCrossMod_shouldStayNearZero();
    void test_oscillatorPreview_saw_shouldRampAndDrop();
    void test_oscillatorPreview_squareShape_shouldNarrowThePulse();
    void test_oscillatorPreview_sync_shouldRepeatAtTheMasterCycle();
    void test_oscillatorPreview_ring_shouldBeTheProductOfTheVcos();
    void test_oscillatorPreview_mutedVco1_shouldStillDriveRing();

    void test_resetAudio_afterOtherNotes_shouldRenderIdenticalAudio();

    void test_midiCcResonance_shouldUpdateParameter();
    void test_midiCcResonanceReset_shouldRestoreManualValue();
    void test_saveState_restore_shouldRestoreParameters();
    void test_saveState_restore_shouldRestoreManualValues();
    void test_midiCcModWheel_shouldOpenLfoIntensityFromTheKnob();
    void test_midiCcModWheelReset_shouldRestoreLfoIntensity();
    void test_lfoTarget_volume_shouldModulateAmplitude();
    void test_lfoTarget_resonance_shouldModulateResonance();
    void test_lfoTarget_pan_shouldModulatePanning();
    void test_lfoTarget_perOscillatorPitch_shouldModulateOnlyTargetedVco();

    void test_dualMode_shouldProduceAudioOnNote();
    void test_dualMode_polyphony_shouldAllowChords();
    void test_dualMode_portamento_shouldGlideFrequency();
    void test_dualMode_portamentoOff_shouldJumpImmediately();
    void test_dualMode_liveDepth_shouldUpdateFrequency();
    void test_dualMode_serialization_shouldPreserveState();
    void test_dualMode_depth_shouldMatchUnisonOuterSpread();
    void test_dualMode_noteOn_shouldMatchLiveDetune();

    void test_voiceMode_unison_shouldMatchPolyLevel();
    void test_voiceMode_dual_shouldMatchPolyLevel();
    void test_voiceMode_supersaw_shouldMatchPolyLevel();
    void test_voiceMode_drift_shouldMatchPolyLevel();
    void test_voiceMode_supersaw_shouldSpaceDetuneUnevenly();
    void test_voiceMode_supersaw_zeroDepth_shouldCollapseToOneVoice();
    void test_voiceMode_drift_shouldNotDetuneStatically();
    void test_voiceMode_mono_shouldMatchPolyLevel();
    void test_voiceMode_mono_overlappingNotes_shouldUseOneVoice();
    void test_voiceMode_mono_overlappingNotes_shouldGlideToNewPitch();
    void test_voiceMode_mono_overlappingNote_shouldRetriggerAmpEnvelope();
    void test_voiceMode_mono_newNotes_shouldStepThroughPanSpread();
    void test_voiceMode_mono_overlappingNote_shouldKeepPanPosition();
    void test_voiceMode_serialization_shouldPreserveEveryMode();

    void test_modEg_defaultSustain_shouldReturnToStart();
    void test_modEg_sustain_shouldHoldTheModulation();

    void test_phaseSync_repeatedNote_shouldRestartTheSameWaveform();
    void test_phaseSync_repeatedNote_shouldFadeOutBeforeRestarting();
    void test_phaseSyncOff_repeatedNote_shouldNotFadeOut();
    void test_ampCurve_shouldSteepenTheAudibleDecay();
    void test_ampCurve_serialization_shouldPreserveState();
    void test_modCurve_serialization_shouldPreserveState();
    void test_repeatedNote_afterVoiceRetired_shouldSweepTheSameWay();
    void test_filterDrive_shouldFoldHarmonicsIntoASineTheFilterWouldNotHave();
    void test_filterDrive_shouldNotRunAwayWithTheLevel();
    void test_filterDrive_serialization_shouldPreserveState();
    void test_oscillatorInstability_serialization_shouldPreserveState();
    void test_oscillatorInstability_oscillatorsInUnison_shouldBeatAgainstEachOther();
    void test_oscillatorInstability_off_shouldLeaveTheStackStanding();
    void test_phaseSync_vco4_shouldStartEveryNoteFromTheSamePhase();

    void test_lfoFreeRun_default_shouldBeOff();
    void test_lfoFreeRun_shouldRoundTrip();
    void test_lfoFreeRun_projectWithoutIt_shouldLoadOff();
    void test_lfoFreeRun_off_shouldStartEveryNoteFromTheTop();
    void test_lfoFreeRun_on_shouldKeepRunningThroughTheSilence();
    void test_lfoFreeRun_idle_shouldKeepTimeAsRenderingDoes();
    void test_lfoLed_noteOn_shouldRestartTheShape();
    void test_lfoLed_freeRun_shouldNotRestartOnTheNote();
    void test_lfoLed_idle_shouldGoDark();
    void test_lfoLed_renderedSilence_shouldGoDark();
    void test_lfoLed_idleFreeRun_shouldKeepShowingTheLfo();
    void test_oscillatorStage_mutedSyncMaster_shouldStillRun();
    void test_voiceMode_unisonWithFilterDrive_shouldRenderDeterministically();
    void test_voiceMode_poly_repeatedSameNoteDuringRelease_shouldAlternatePanSpread();
    void test_ampAttackZero_freshVoiceAfterRetirement_shouldNotPopFromStaleFilterState();
    void test_ampAttackZero_monoRetriggerDuringRelease_shouldRampSmoothly();
    void test_envLink_shouldInitializeMirrorRenderAndSerialize();
};

} // namespace noteahead

#endif // SYNTH_TEST_HPP
