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

#ifndef AUDIO_CLIP_LAYOUT_TEST_HPP
#define AUDIO_CLIP_LAYOUT_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioClipLayoutTest : public QObject
{
    Q_OBJECT

private slots:
    void test_spreadAudioClip_shouldCutAtPatternBoundaries();
    void test_spreadAudioClip_noRoom_lastShouldKeepTheRest();
    void test_isAudioClipCut_shouldAllowForRounding();
    void test_refitAudioClips_faster_shouldPlayOnOverTheNextPattern();
    void test_refitAudioClips_backAndForth_shouldRestoreTheClips();
    void test_refitAudioClips_noNextPattern_shouldKeepTheRestAndTell();
    void test_refitAudioClips_nextPatternInUse_shouldLeaveItAlone();
    void test_refitAudioClips_clipAlone_shouldStay();
    void test_refitAudioClips_patternsPlayedTwice_shouldRefitOnce();
};

} // namespace noteahead

#endif // AUDIO_CLIP_LAYOUT_TEST_HPP
