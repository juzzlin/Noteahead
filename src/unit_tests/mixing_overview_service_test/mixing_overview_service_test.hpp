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

#ifndef MIXING_OVERVIEW_SERVICE_TEST_HPP
#define MIXING_OVERVIEW_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class MixingOverviewServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_cleanMix_shouldReportZeroIssuesAndWarnings();
    void test_stackedHotFaders_shouldFlagWarning();
    void test_cumulativeLowMidScoop_shouldFlagWarning();
    void test_cumulativeLowMidScoop_shouldIgnoreDrumCutsAndHealthyScan();
    void test_cumulativeLowMidScoop_shouldRequireSimultaneousPlayback();
    void test_stackedLowEndBoost_shouldFlagWarning();
    void test_stackedLowEndBoost_shouldRespectBellWidthOffBeatAndDucking();
    void test_stackedLowEndBoost_shouldIgnoreSilentAndNonOverlappingInstruments();
    void test_effectAfterLimiter_shouldFlagIssue();
    void test_doubleLimitingAndBypassedMasterRack_shouldFlagWarnings();
    void test_magicMasterUncalibrated_shouldFlagWarning();
    void test_vintageOnDrumsSubMixer_shouldFlagWarning();
    void test_autoGainOnHighPassedEq_shouldFlagInfo();
    void test_brokenSidechain_shouldFlagIssue();
    void test_soloLeftOn_shouldFlagWarning();
    void test_deviceSoloLeftOn_shouldFlagWarningAndMuteNonSoloed();
    void test_sendBeforeSubMixerEq_shouldFlagInfo();
    void test_repeatedPitchPileup_shouldFlagInfo();
    void test_ditherOff16Bit_shouldFlagInfo();
    void test_gainStageAlone_shouldNotFlagGainStacked();
    void test_kickBassDucking_shouldRequireTimeAndOctaveOverlap();
    void test_stereoAnalyzer_shouldDistinguishMonoWideAndOutOfPhaseBass();
    void test_stereoAnalyzer_shouldMeasureOverallAndSectionLrBalance();
    void test_synthDPanSpread_shouldFlagAsymmetricOscillatorsAndIgnoreBalanced();
    void test_pianoKeyPanSpread_shouldFlagStackedRightOrLeftSkew();
    void test_audioScanMerge_shouldFlagClippedDeviceWideBassAndSpectralAdvice();
    void test_audioScanMerge_shouldFlagOverallAndSectionLrImbalance();
    void test_audioScanMerge_shouldWarnOnBoxyMidAndStrongResonance();
    void test_renderWorkerScanMixOverview_shouldMeasureRenderedSong();
    void test_controller_filteringAndNavigation_shouldWork();
    void test_controller_scanAudio_shouldRunQueuedWorkerAndUpdateReport();
    void test_parameterAutomation_missingTarget_shouldWarnAndSkipValidOrDisabled();
    void test_midiCcAndPitchBend_missingTarget_shouldWarnAndRespectMappingsAndExternalPorts();
    void test_modulationSource_missingTarget_shouldWarnWithDeviceTarget();
    void test_controller_openFindingTarget_shouldEmitAutomationDialogSignals();
    void test_gainCutBoostFight_shouldFlagInfo();
    void test_subMixerHot_shouldRequireTwoMembersAndNoLimiter();
    void test_missingHpf_shouldScaleSeverityWithTrackCount();
    void test_heavyMidDucking_shouldRequireHighPassAndOverlappingTrigger();
    void test_bypassedInsertRack_shouldRequireEnabledEffect();
    void test_compressorStacking_shouldCountTrackGroupAndMaster();
    void test_unusedActiveDevice_shouldIgnoreMutedAndSidechainSources();
    void test_noMasterLimiter_shouldRequireNotes();
    void test_audioScanMerge_shouldFlagHotAndClippedDevicePeaks();
    void test_audioScanMerge_shouldFlagTruePeakBySeverity();
    void test_audioScanMerge_shouldFlagLoudnessOutsideTargets();
    void test_audioScanMerge_shouldFlagPhaseAndNarrowStereo();
    void test_audioScanMerge_shouldIgnoreInvalidScan();
    void test_report_shouldSortAndCountFindings();
    void test_analyze_shouldReturnEmptyReportWithoutDeviceService();
};

} // namespace noteahead

#endif // MIXING_OVERVIEW_SERVICE_TEST_HPP
