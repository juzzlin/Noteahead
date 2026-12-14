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

#ifndef NOTE_RECORDING_SERVICE_TEST_HPP
#define NOTE_RECORDING_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class NoteRecordingServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_live_chord_shouldAutoAddColumnsAndKeepCursorOnAnchorColumn();
    void test_live_shouldReuseExistingFreeColumnsAcrossChords();
    void test_live_heldNoteAcrossLines_shouldPreservePolyphonyAndReuseOnceReleased();
    void test_live_rapidStaccatoOnSameLine_shouldNotOverwriteSameLine();
    void test_live_startingOnSecondColumn_shouldOnlySpillRightward();
    void test_live_shouldRespectMaxAutoAddColumnsCap_defaultAndCustom();
    void test_live_disabledSetting_shouldOverwriteCursorColumnWithoutAdding();
    void test_resetAndPositionChange_shouldReleaseHeldNotesCleanly();
    void test_step_singleNote_shouldWriteAndScrollOnRelease();
    void test_step_chordAndRollingChord_shouldSpreadColumnsAndScrollOnLastRelease();
    void test_step_duplicatePitch_shouldReuseOwnColumn();
    void test_step_disabledSetting_shouldScrollImmediatelyOnNoteOn();
};

} // namespace noteahead

#endif // NOTE_RECORDING_SERVICE_TEST_HPP
