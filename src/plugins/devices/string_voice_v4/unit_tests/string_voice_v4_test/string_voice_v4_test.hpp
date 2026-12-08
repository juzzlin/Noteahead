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

#ifndef STRING_VOICE_V4_TEST_HPP
#define STRING_VOICE_V4_TEST_HPP

#include <QObject>

namespace noteahead {

class StringVoiceV4Test : public QObject
{
    Q_OBJECT

private slots:
    void test_midiNoteOn_shouldActivateAudio();
    void test_midiNoteOff_shouldDecayToSilenceAfterBbdTail();
    void test_polyphony_shouldSupportMultipleSimultaneousNotes();
    void test_polyphony_shouldNotClipWithManyNotes();
    void test_allNotesOff_shouldUseUpdatedReleaseTime();
    void test_serialization_shouldPreserveFinePrecision();
    void test_presets_everyOne_shouldPlayWithoutClipping();
    void test_voiceStealing_oneEnvelopeIdleWhileOtherReleasing_shouldStealReleasingVoice();
    void test_retrigger_shouldNotPopToZero();
    void test_strings_withEnsembleOff_shouldShimmerViaOwnBbdChorus();
    void test_stringsAndVoice_shouldBeTimeAligned();
    void test_voiceEnsemble_shouldPreservePanSpread();
    void test_globalVibrato_andPitchBend_shouldShiftAndModulatePitch();
    void test_vocoder_shouldHaveCleanHeadroomSampleRateInvarianceAndSibilance();
    void test_reset_shouldReplayPolyChordDeterministically();
};

} // namespace noteahead

#endif // STRING_VOICE_V4_TEST_HPP
