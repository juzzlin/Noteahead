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

#ifndef FM_SYNTH_TEST_HPP
#define FM_SYNTH_TEST_HPP

#include <QObject>

namespace noteahead {

class FmSynthTest : public QObject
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

    void test_lpfSlope_shouldDefaultToTheSlopeItAlwaysHad();
    void test_lpfSlope_shallow_shouldKeepMoreOfTheTop();
    void test_name_shouldReturnCorrectName();
    void test_defaultValues_shouldBeCorrect();
    void test_parameterSetting_shouldUpdateValues();
    void test_operatorParameters_shouldBeIndependentPerOperator();
    void test_lfoEngagement_shouldDefaultToImmediate();
    void test_lfoEngagement_parameterSetting_shouldUpdateValues();

    void test_algorithms_everyOne_shouldOnlyModulateHigherOperators();
    void test_algorithms_everyOne_shouldHaveACarrier();
    void test_algorithms_everyOne_shouldMakeOperatorOneACarrier();
    void test_algorithms_shouldAllBeDistinct();
    void test_algorithmNames_shouldNameEveryAlgorithm();

    void test_ratioForSetting_shouldFollowTheDxGrid();

    void test_defaultPatch_shouldSoundAPlainSine();
    void test_modulatorLevel_shouldBrightenTheOutput();
    void test_modulatorLevel_shouldNotShiftThePitch();
    void test_modIndexModulation_atRest_shouldLeaveTheTimbreAlone();
    void test_modEg_shouldReachEveryTarget();
    void test_feedback_shouldBrightenTheOutput();

    void test_absSineCarrier_shouldNotOffsetTheOutput();
    void test_algorithm_additive_shouldNotBeLouderThanSerial();

    void test_keyScale_shouldQuietenTheModulatorOnHighNotes();
    void test_velocitySensitivity_shouldQuietenTheModulatorOnSoftNotes();
    void test_velocitySensitivity_zero_shouldLeaveTheModulatorAlone();

    void test_noteOn_shouldProduceAudio();
    void test_noteOff_shouldEventuallySilenceTheVoice();
    void test_ampRelease_shouldGovernTheTail_whateverTheOperatorRelease();
    void test_ampRelease_short_shouldCutALongOperatorRelease();
    void test_noteOff_shouldNotChangeTheTimbre();
    void test_allNotesOff_shouldReleaseEveryVoice();
    void test_polyphony_shouldPlayEveryVoice();
    void test_panSpread_poly_shouldAlternateSides();
    void test_panSpread_polyZero_shouldBeMono();
    void test_pitchBend_shouldChangeTheOutput();
    void test_midiCcModWheel_atRest_shouldLeaveThePatchAlone();
    void test_midiCcModWheel_shouldNotMoveTheIntensityKnob();
    void test_resetAllControllers_shouldTakeBackTheModWheel();

    void test_delay_atZeroMix_shouldLeaveNothingBehind();
    void test_delay_shouldRepeatAfterTheNoteStops();
    void test_delayTime_shouldSpanTenSeconds();
    void test_voiceMode_unison_shouldDetuneTheStack();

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
    void test_polyMode_repeatedHeldNote_shouldNotStackVoices();
    void test_envLink_shouldInitializeMirrorRenderAndSerialize();
};

} // namespace noteahead

#endif // FM_SYNTH_TEST_HPP
