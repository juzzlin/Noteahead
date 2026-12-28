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

#ifndef SYNTH_5_TEST_HPP
#define SYNTH_5_TEST_HPP

#include <QObject>

namespace noteahead {

class Synth5Test : public QObject
{
    Q_OBJECT

private slots:
    void test_noteOnAndNoteOff_shouldPlayAndSilence();
    void test_pitchAccuracy_a4_andOctaveShift();
    void test_polyphony_fiveVoicesAndVoiceStealing();
    void test_unison_detuneAndNotePriority();
    void test_unisonSawLead_firstAndRepeatedNotes_shouldKeepConsistentLevel();
    void test_glide_polyAndUnison_shouldSweepSmoothly();
    void test_hardSync_oscBToOscA_shouldShapeOscA();
    void test_polyMod_filterEnvAndOscB_shouldModulateTargets();
    void test_filterRevision_rev3VsRev2_shouldSoundDistinct();
    void test_vintage_shouldCreatePerVoiceDivergence();
    void test_wheelMod_midiCc1_shouldModulateTarget();
    void test_velocitySensitivity_shouldScaleAmplitude();
    void test_panSpread_poly_shouldAlternateSidesAndCenterAtZero();
    void test_panSpread_unison_shouldWidenStack();
    void test_presets_allUniqueAndPlayable();
    void test_fittedPresets_shouldMatchKeyAcousticTraits();
    void test_resetAudio_shouldRenderIdentically();
    void test_oscillatorPreview_waveformsAndPulseWidth();
    void test_oscillatorPreview_syncAndPolyMod();
    void test_envLink_shouldInitializeMirrorRenderAndSerialize();
};

} // namespace noteahead

#endif // SYNTH_5_TEST_HPP
