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

#ifndef AUDIO_TRACK_TEST_HPP
#define AUDIO_TRACK_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioTrackTest : public QObject
{
    Q_OBJECT

private slots:
    void test_playAudioClip_shouldPlayTheStretchAtItsOwnLevel();
    void test_playAudioClip_mono_shouldPlayOnBothSides();
    void test_playAudioClip_startBeforeTheFile_shouldPlaySilenceFirst();
    void test_playAudioClip_fades_shouldRampTheLevel();
    void test_playAudioClip_otherSampleRate_shouldKeepTheLength();
    void test_playAudioClip_sameColumn_shouldReplaceTheClip();
    void test_scheduledAudioClip_shouldStartOnItsFrame();
    void test_stopAudioClips_shouldFadeOut();
    void test_setAudioClipMuted_unmuted_shouldPlayOnFromWhereItWouldBe();
    void test_setAudioClipMuted_scheduled_shouldStartMuted();
    void test_resetAudio_shouldSilenceAtOnce();
};

} // namespace noteahead

#endif // AUDIO_TRACK_TEST_HPP
