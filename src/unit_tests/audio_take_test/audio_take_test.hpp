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

#ifndef AUDIO_TAKE_TEST_HPP
#define AUDIO_TAKE_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioTakeTest : public QObject
{
    Q_OBJECT

private slots:
    void test_splitAudioTake_shouldCutAtPatternBoundaries();
    void test_splitAudioTake_countIn_shouldBeLeftOut();
    void test_splitAudioTake_lateRecording_shouldStartLater();
    void test_splitAudioTake_stopped_shouldEndTheClipThere();
    void test_splitAudioTake_stoppedJustPastABoundary_shouldLeaveTheNextPatternAlone();
    void test_splitAudioTake_runningJustPastABoundary_shouldShowTheNextPattern();
    void test_splitAudioTake_loop_shouldGiveAClipForEachRound();
    void test_splitAudioTake_nothingRecorded_shouldGiveNoClips();
};

} // namespace noteahead

#endif // AUDIO_TAKE_TEST_HPP
