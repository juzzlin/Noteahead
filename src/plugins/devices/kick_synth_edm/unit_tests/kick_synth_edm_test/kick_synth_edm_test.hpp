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

#ifndef KICK_SYNTH_EDM_TEST_HPP
#define KICK_SYNTH_EDM_TEST_HPP

#include <QObject>

namespace noteahead {

class KickSynthEdmTest : public QObject
{
    Q_OBJECT

private slots:
    void test_layer_trigger_shouldSoundAndFallSilent();
    void test_layer_pitchSweep_shouldSettleOnTune();
    void test_layer_beater_shouldAddLowMidKnock();
    void test_layer_click_shouldAddHighs();
    void test_layer_clickNoise_shouldBeSampleRateInvariant();
    void test_layer_clickTick_shouldStayCrispAtLongLengthAndAcrossSampleRates();
    void test_layer_clickNoise_shouldStayBalancedAcrossClickToneAndBeDeterministic();
    void test_layer_zeroBodyLevel_shouldDeactivateAfterTransient();
    void test_layer_retrigger_shouldNotJump();
    void test_layer_offset_shouldDelayTheLayer();
    void test_layer_polarity_inverted_shouldNegate();
    void test_layer_disabled_shouldStaySilent();
    void test_layer_sectionToggles_shouldMuteIndependentlyAndDeactivateCleanly();
    void test_device_init_shouldPlayLayerAOnly();
    void test_device_chromatic_shouldTransposeTheBody();
    void test_device_driveModes_every_shouldStayBounded();
    void test_device_tubeDrive_shouldBeSmoothThroughZero();
    void test_device_tubeDrive_shouldPreservePositiveAttackHeadroom();
    void test_device_oversampling_shouldPreserveOffsetAndStayClean();
    void test_device_raveKnock_randomLfo_shouldVaryAcrossHits();
    void test_device_trap808_chromatic_shouldPlayConcertCAtRootNote();
    void test_device_bpmLfo_preset_shouldFollowTempo();
    void test_device_midiCcControllers_shouldExposeVolumeAndPan();
    void test_device_lfo_tune_shouldMoveThePitch();
    void test_device_automatableParameters_shouldGroupTheLayers();
    void test_presets_count_shouldBeThirtyAndInit();
    void test_presets_909ClickLength_shouldNotClampAt50Ms();
    void test_presets_909_shouldHaveCrispClickNotMidrangeKnock();
    void test_presets_every_shouldPeakNearInit();
    void test_presets_every_shouldFallSilent();
    void test_preview_render_shouldDrawTheHit();
    void test_preview_envelope_shouldFollowTheSelectedLayer();
    void test_preview_spectrum_shouldTapOnlyWhileShown();
    void test_preview_spectrum_mode_shouldStopTheWaveform();
    void test_device_copyLayer_shouldCopyAllParametersFromAToB();
    void test_dialogModel_noteTuning_shouldInitializeHzAndMatchNearestNote();
};

} // namespace noteahead

#endif // KICK_SYNTH_EDM_TEST_HPP
