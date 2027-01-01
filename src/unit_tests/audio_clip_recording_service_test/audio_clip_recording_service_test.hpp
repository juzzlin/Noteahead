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

#ifndef AUDIO_CLIP_RECORDING_SERVICE_TEST_HPP
#define AUDIO_CLIP_RECORDING_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioClipRecordingServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_arm_trackWithoutInstrument_shouldAddAnAudioTrackDevice();
    void test_arm_externalInstrument_shouldKeepItAndAddADeviceForTheClips();
    void test_armNewColumn_shouldAddAColumnAndMoveThere();
    void test_finishTake_delayedTrack_shouldPlayWhereItWasHeard();
    void test_arm_recordingAlreadyEnabled_shouldLeaveItEnabled();
    void test_recordingTurnedOff_shouldDisarm();
    void test_armNewTrack_shouldAddATrackAndMoveThere();
    void test_armNewTrack_rackFull_shouldAddNoTrack();
    void test_finishTake_shouldPlaceAClipOnEachPattern();
    void test_finishTake_loop_shouldKeepTheLastRound();
    void test_finishTake_stoppedInCountIn_shouldRemoveTheFile();
    void test_finishTake_otherRecording_shouldBeIgnored();
    void test_updateTake_shouldShowTheTakeAsItGrows();
    void test_updateTake_stoppedInCountIn_shouldShowNothingAfter();
    void test_failTake_shouldShowNothing();
    void test_beginRun_tailStillRecording_shouldStopItFirst();
    void test_arm_input_shouldBeRecordedAndRemembered();
    void test_songChanged_shouldDisarm();
};

} // namespace noteahead

#endif // AUDIO_CLIP_RECORDING_SERVICE_TEST_HPP
