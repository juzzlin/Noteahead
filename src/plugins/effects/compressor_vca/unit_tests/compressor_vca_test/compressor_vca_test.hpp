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

#ifndef COMPRESSOR_VCA_TEST_HPP
#define COMPRESSOR_VCA_TEST_HPP

#include <QObject>

namespace noteahead {

class CompressorVcaTest : public QObject
{
    Q_OBJECT

private slots:
    void test_threshold_high_shouldPassWithoutReduction();
    void test_staticCurve_ratiosAndSoftKnee_shouldMatchSpecification();

    void test_attack_steppedTimes_shouldClampFasterAtShorterSteps();
    void test_release_manualSteppedTimes_shouldRecoverFasterAtShorterSteps();
    void test_release_classicAuto_shouldBeProgramDependentAndBpmIndependent();
    void test_release_bpmAuto_shouldRecoverFasterAtHigherBpmAndBeProgramDependent();

    void test_sideChainHpf_shouldKeepSubBassOutOfDetector();
    void test_stereoLink_unlinked_shouldCompressChannelsIndependently();

    void test_drive_zeroShouldStayCleanAndRaisedShouldAddHarmonics();
    void test_mix_zeroAndParallel_andOversampledPhaseCoherence();
    void test_isSettled_andReset_shouldSettleAndRenderIdentically();
    void test_factoryPresets_shouldBeUniqueAlphabeticalAndRenderCleanly();
    void test_averageReductionDb_steadyTone_shouldMatchTheReductionAndHoldInSilence();
    void test_makeupMatchPosition_shouldPutTheAverageReductionBack();
    void test_dialogModel_matchMakeup_shouldSetTheMakeupToTheMatch();
};

} // namespace noteahead

#endif // COMPRESSOR_VCA_TEST_HPP
