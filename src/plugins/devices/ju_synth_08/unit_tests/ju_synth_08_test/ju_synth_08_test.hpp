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

#ifndef UNIT_TESTS_JU_SYNTH_08_TEST_HPP
#define UNIT_TESTS_JU_SYNTH_08_TEST_HPP

#include <QObject>

class JuSynth08Test : public QObject
{
    Q_OBJECT

private slots:
    void test_instantiation();
    void test_polyModeNoteOnAndOff();
    void test_soloModeLegatoGlide();
    void test_unisonModeDetune();
    void test_vcfSlopeSwitching();
    void test_vco2HardSync();
    void test_crossModulationFm();
    void test_presetLoadingDoesNotDeadlock();
    void test_advanceIdle_shouldKeepTheLfoRunning();
    void test_unisonNoteOn_shouldNotSpikeOnTheAttack();
    void test_envMod_closedEnvelope_shouldLeaveTheCutoffAtTheKnob();
    void test_presets_heldNote_shouldBeAudibleAndUnclipped();
    void test_initPreset_heldNote_shouldPlayAtConcertPitch();
    void test_oscillatorDrift_zero_shouldHoldThePitch();
    void test_oscillatorDrift_full_shouldWanderAFewCents();
    void test_oscillatorInstability_full_shouldWanderAFewCents();
    void test_oscillatorInstability_full_shouldBeatTheTwoVcos();
    void test_oscillatorDrift_afterReset_shouldRenderTheSame();
    void test_voiceTolerance_full_shouldTuneTheVoicesApart();
    void test_panSpread_zero_shouldBeCentredInEveryMode();
    void test_panSpread_poly_shouldAlternateSuccessiveNotes();
    void test_panSpread_solo_shouldAlternateSuccessiveNotes();
    void test_panSpread_solo_legato_shouldKeepTheSide();
    void test_panSpread_unison_shouldWidenTheStack();
    void test_panSpread_changed_shouldMoveTheHeldNote();
    void test_xmlSerialization();
    void test_octave_shouldShiftByItsOwnOctavesOnly();
    void test_hasActiveAudio_delayOn_shouldGoIdleAfterTheTail();
    void test_hpfCutoff_zeroIsTrueBypass_andRaisedThinsBass();
    void test_oversampleFactor_4x_shouldRenderCleanly();
    void test_lfoWaveform_noiseShouldDifferFromSampleAndHold();
    void test_voiceStealing_andRetrigger_shouldNotClick();
    void test_vco2CoarseTune_shouldShiftBySemitones();
    void test_vcfEnvSource_env2_shouldModulateFilter();
    void test_delayTimeSweep_shouldStaySmoothAndProduceEchoes();
    void test_bipolarDisplays_shouldRestAtCentre();
    void test_polyPortamento_shouldGlideFromPreviousNote();
    void test_envKeyFollow_shouldShortenHigherNotes();
    void test_filterVelocitySensitivity_shouldBrightenLouderNotes();
    void test_envLink_shouldInitializeMirrorRenderAndSerialize();
};

#endif // UNIT_TESTS_JU_SYNTH_08_TEST_HPP
