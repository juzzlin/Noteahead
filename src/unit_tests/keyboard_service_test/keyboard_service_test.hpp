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

#ifndef KEYBOARD_SERVICE_TEST_HPP
#define KEYBOARD_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class KeyboardServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_activeOctave_shouldUpdateAndEmitSignal();
    void test_handleKeyPressed_Up_shouldScrollEditor();
    void test_handleKeyPressed_Space_shouldTogglePlayback();
    void test_handleKeyPressed_Escape_shouldToggleEditMode();
    void test_handleKeyPressed_Note_shouldTriggerNoteOn();
    void test_handleKeyReleased_Note_shouldTriggerNoteOff();
    void test_handleKeyPressed_Digit_shouldSetDelay_whenAtDelayColumn();
    void test_handleKeyReleased_DigitThatIsANoteKey_shouldStopTheNoteAtTheCursor_whenAtVelocityColumn();
    void test_handleKeyPressed_Delete_shouldClearDelay_whenAtDelayColumn();
    void test_handleKeyPressed_Digit_shouldSetPan_whenAtPanColumn();
    void test_handleKeyPressed_Delete_shouldClearPan_whenAtPanColumn();
    void test_handleKeyPressed_Note_shouldIgnoreRepeatDuringPlayback();
    void test_handleKeyPressed_NoteOff_shouldIgnoreRepeatDuringPlayback();
    void test_handleKeyPressed_Digit_shouldIgnoreRepeatDuringPlayback();
    void test_handleKeyPressed_ChordWithNoteRecordingService_shouldSpreadColumnsAndScrollOnRelease();
};

} // namespace noteahead

#endif // KEYBOARD_SERVICE_TEST_HPP
