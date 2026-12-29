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

#ifndef MAGIC_MASTER_TEST_HPP
#define MAGIC_MASTER_TEST_HPP

#include <QObject>

namespace noteahead {

class MagicMasterTest : public QObject
{
    Q_OBJECT

private slots:
    void test_allOff_shouldPassAudioThroughUntouched();
    void test_latencyFrames_shouldMatchImpulseResponseForAllCombos();
    void test_subCleanStage_shouldFilterSubsonicAndMonoLowEnd();
    void test_autoEqStage_shouldVisiblyShapeTiltedMixAndBypassCleanly();
    void test_multibandStage_shouldPassQuietSignalAndCompressHotSignal();
    void test_multibandStage_shouldPreserveChorusDynamicsAfterQuietVerse();
    void test_multibandBeforeAutoEq_shouldStayIndependentOfAutoEqAndPreserveTilt();
    void test_boostingLimiter_shouldHoldFixedBoostAndRespectTruePeakCeiling();
    void test_truePeakToggle_shouldSwitchModeAndSurvivePresets();
    void test_songContext_shouldAdaptSubHpfAndMonoBassAndBpm();
    void test_calibration_shouldLockEqAndMultibandAndRespectCeiling();
    void test_computeAutoEqGains_fullStrength_shouldMatchTheFormula();
    void test_computeAutoEqGains_gentle_shouldHalveEveryBandIncludingTheCap();
    void test_autoEq_balancedEdmMix_shouldNotOverBrightenOrStripBass();
    void test_eqGentle_default_shouldBeOff();
    void test_eqGentle_calibrated_shouldRecalculateWithoutRescan();
    void test_eqMode_wide_shouldOnlyRaiseTheCaps();
    void test_eqMode_wide_calibrated_shouldRecalculateWithoutRescan();
    void test_resonanceEnabled_defaultAndPresetExempt();
    void test_resonanceTamer_retuned_shouldSpareLowMidLeadAndGentlyTameHighResonance();
    void test_calibratedPeakNotches_detectAndProcess_shouldRespectTameModeAndGentle();
    void test_toneEq_shouldShapePostCompressorAndBypassWhenFlat();
    void test_toneLow_pultecContour_shouldBoostSubWeightWhileClearing220HzMud();
    void test_presets_shouldProduceDistinctBassPunchAndTonalBalance();
    void test_presets_shouldKeepLufsConsistentWhileShapingTone();
    void test_newProfiles_shouldVoiceDistinctContoursAndDynamics();
    void test_factoryPresets_shouldPreserveThresholdAndCeilingAndBeValid();
    void test_reset_shouldBeDeterministicWhilePreservingContextAndCalibration();
    void test_setSampleRate_unchanged_shouldKeepStateBetweenBlocks();
    void test_calibrator_longBuffer_shouldMatchSerialAndHandleSilence();
    void test_calibrator_highPassedBassHeavyMix_shouldNotBoostSubIntoSpike();
    void test_liveAutoEq_basslessBridgeToDrop_shouldNotWindUpLowEndBoom();
    void test_profileLearner_medianRobustnessAndVoicingBounds();
    void test_customProfile_shouldApplyContourAndRecalculateCalibratedEq();
    void test_stereoAir_lowCorrelationGuard_shouldNotWidenPhaseyMaterial();
    void test_inputTrim_shouldScaleRampAlignMultibandAndAutoCalibrate();
    void test_idleFastPath_silenceAfterAudio_shouldDecayMetersAndSettleIdle();
    void test_autoEqEvaluation_shouldFlagCappedBandsAndBassExcessHold();
    void test_limitTelemetry_shouldUpdateOnCalibrationToggleAndClear();
};

} // namespace noteahead

#endif // MAGIC_MASTER_TEST_HPP
