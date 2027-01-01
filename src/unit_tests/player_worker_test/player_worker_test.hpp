// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#ifndef PLAYER_WORKER_TEST_HPP
#define PLAYER_WORKER_TEST_HPP

#include <QObject>

namespace noteahead {

class PlayerWorkerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_noteOn_shouldCarryTheNoteLengthInBeats();
    void test_noteOn_withoutANoteOffTick_shouldCarryNoLength();

    void test_columnMuteBehavior_shouldNotStopAllNotes();
    void test_trackMuteBehavior_shouldStopAllNotes();
    void test_playback_shouldSendMidiEvents();
    void test_stop_shouldLeaveNothingToBeSentAfterItReturns();
    void test_stop_songRunsToItsEnd_shouldKeepTheControllers();
    void test_stop_askedFor_shouldResetTheControllers();
    void test_mixerChange_shouldStopNotes();
    void test_columnMute_shouldStopActiveNote();
    void test_columnMute_audioClip_shouldPlayOnMuted();
    void test_columnMute_audioClipStartsMuted_shouldBeHeardOnceUnmuted();
    void test_noteOff_soloedElsewhere_shouldNotBeSent();
    void test_noteOff_mutedWhileSounding_shouldBeSentOnce();
    void test_lookahead_externalInstruments_shouldStayZero();
    void test_lookahead_internalInstruments_shouldRunAhead();
    void test_lookahead_engineCannotSay_shouldNotRunAhead();

    void test_countIn_shouldCountDownBeforeTheSong();
    void test_countIn_stopped_shouldNotStartTheSong();
};

} // namespace noteahead

#endif // PLAYER_WORKER_TEST_HPP
