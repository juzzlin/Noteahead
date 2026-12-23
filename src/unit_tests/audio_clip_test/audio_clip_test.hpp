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

#ifndef AUDIO_CLIP_TEST_HPP
#define AUDIO_CLIP_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioClipTest : public QObject
{
    Q_OBJECT

private slots:
    void test_framesPerLine_shouldFollowTheTempo();
    void test_placeAudioClip_apart_shouldKeepBothInOrder();
    void test_placeAudioClip_overTheEnd_shouldTrimTheEnd();
    void test_placeAudioClip_overTheStart_shouldTrimTheStart();
    void test_placeAudioClip_inTheMiddle_shouldSplit();
    void test_placeAudioClip_overTheWhole_shouldRemove();
    void test_placeAudioClip_endingBetweenTicks_shouldStartTheRestOnTheNextTick();
    void test_draggedAudioClip_body_shouldMoveByWholeLines();
    void test_draggedAudioClip_body_free_shouldMoveByTicks();
    void test_draggedAudioClip_body_shouldStayInThePattern();
    void test_draggedAudioClip_start_shouldKeepTheAudioInPlace();
    void test_draggedAudioClip_start_shouldNotPassTheFileOrTheEnd();
    void test_draggedAudioClip_end_shouldSnapToLines();
    void test_draggedAudioClip_end_shouldNotPassTheFileOrThePattern();
    void test_draggedAudioClip_barelyMoved_shouldChangeNothing();
    void test_nudgedAudioClips_shouldMoveTheAudioExactly();
    void test_nudgedAudioClips_acrossPatterns_shouldStaySeamless();
    void test_nudgedAudioClips_otherFile_shouldKeepItsRoom();
    void test_findSound_shouldLeaveOutTheSilence();
    void test_findSound_silent_shouldFindNothing();
    void test_trimmedAudioClip_shouldKeepTheAudioInPlace();
    void test_placeAudioClip_overAFade_shouldTakeThatPartOfIt();
    void test_normalizingGainTenths_shouldReachTheTarget();
};

} // namespace noteahead

#endif // AUDIO_CLIP_TEST_HPP
