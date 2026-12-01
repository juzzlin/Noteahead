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

#ifndef STEREO_PERCUSSIONS_TEST_HPP
#define STEREO_PERCUSSIONS_TEST_HPP

#include <QObject>

namespace noteahead {

class StereoPercussionsTest : public QObject
{
    Q_OBJECT

private slots:
    void test_engines_defaultHit_shouldPeakNearTheSameLevel();
    void test_engines_tuneAndColor_shouldKeepTheirLevel();
    void test_engines_hit_shouldEndAfterItsDecay();
    void test_noteOn_chromatic_shouldTransposeFromTune();
    void test_width_zero_shouldBeMono();
    void test_width_full_shouldScatterHitsAcrossTheField();
    void test_width_full_shouldStayMonoCompatible();
    void test_hits_default_shouldDifferFromEachOther();
    void test_render_afterReset_shouldRepeatExactly();
    void test_levelRandom_full_shouldOnlyMakeHitsQuieter();
    void test_timingRandom_full_shouldDelayWithinItsRange();
    void test_hits_moreThanMax_shouldStillPlayTheNewest();
    void test_isPulse_euclidean_shouldSpreadPulsesEvenly();
    void test_pattern_heldNote_shouldPlayItsPulsesInTime();
    void test_pattern_noteOff_shouldStopThePattern();
    void test_pattern_bpm_shouldSetTheStepLength();
    void test_pattern_manualMode_shouldPlayOneHitPerNote();
    void test_accent_full_shouldMakeOffBeatsQuieter();
    void test_ratchet_full_shouldStrikeEveryStepTwice();
    void test_probability_half_shouldPlayAboutHalfTheSteps();
    void test_presets_every_shouldPlayWithoutClipping();
    void test_presets_init_shouldBeTheDefaults();
    void test_noteOn_velocityZero_shouldActAsNoteOff();
    void test_modes_nearNyquistWithDecorrelation_shouldStayCleanAndSymmetric();
    void test_voiceStealing_shouldPreferQuieterHit();
    void test_newEngines_color_shouldShapeTimbre();
    void test_dialogModel_engineNamesAndColorToolTip_shouldMatchSpecs();
    void test_playhead_shouldTrackActiveStepAndResetOnStop();
    void test_manualPattern_shouldPlayEditedStepsAndRespectControls();
    void test_shaker_shouldSwellSmoothlyWithoutSpikes();
};

} // namespace noteahead

#endif // STEREO_PERCUSSIONS_TEST_HPP
