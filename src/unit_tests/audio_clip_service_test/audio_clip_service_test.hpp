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

#ifndef AUDIO_CLIP_SERVICE_TEST_HPP
#define AUDIO_CLIP_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioClipServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_importAudioClip_shouldPlaceTheFileAtTheCursor();
    void test_importAudioClip_notAudio_shouldReportAnError();
    void test_importAudioClip_longerThanThePattern_shouldAsk();
    void test_importAudioClipOverPatterns_shouldAddPatternsInOneUndo();
    void test_importAudioClipOverPatterns_undoInANewPattern_shouldLeaveIt();
    void test_importAudioClipOverPatterns_existingPatterns_shouldBeUsed();
    void test_importAudioClipOverPatterns_repeatedPattern_shouldGiveWayToACopy();
    void test_importAudioClip_trackCannotPlay_shouldNotImport();
    void test_continueAudioClip_shouldPlayOnOverTheNextPatterns();
    void test_tempo_audioOverPatterns_shouldRefitInOneUndo();
    void test_deleteAudioClip_shouldBeUndoable();
    void test_pasteAudioClip_shouldStartAtTheCursorKeepingItsOffset();
    void test_cutAudioClip_shouldBePastable();
    void test_dragAudioClip_shouldShowTheClipAndChangeTheSongAtTheEnd();
    void test_dragAudioClip_overAnother_shouldBringItBack();
    void test_dragAudioClip_cancelled_shouldChangeNothing();
    void test_moveAudioClipToCursor_shouldKeepItsOffset();
    void test_audioClipNudge_end_shouldNudgeTheTakeInOneUndo();
    void test_audioClipNudge_shown_shouldNotChangeTheSong();
    void test_audioClipNudge_patternChangedMeanwhile_shouldNudgeTheSameTake();
    void test_autoTrimAudioClip_shouldTrimTheSilence();
    void test_normalizeAudioClip_shouldGiveTheRecordingOneGain();
    void test_setAudioClipLevels_shouldFadeTheOneClipOnly();
    void test_pasteColumn_shouldBringTheClips();
    void test_pastePattern_shouldBringTheClips();
    void test_cutPattern_shouldTakeTheClipsInOneUndo();
    void test_pasteColumnAllPatterns_shouldBringTheClipsOfEachPattern();
    void test_waveform_shouldHaveTheExtremesOfAllChannels();
    void test_waveform_missingFile_shouldHaveNoPeaks();
    void test_audioMeterLevel_shouldFollowTheAudioOnTheLine();
    void test_save_audioFileDeleted_shouldPlayTheAudioInTheProject();
    void test_save_sameFileNames_shouldKeepThemApart();
    void test_save_repeated_shouldKeepTheProjectTheSame();
    void test_save_missingFile_shouldKeepItsPath();
    void test_missingFile_shouldBeReportedOnce();
};

} // namespace noteahead

#endif // AUDIO_CLIP_SERVICE_TEST_HPP
