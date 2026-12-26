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

#ifndef SONG_DIFF_TEST_HPP
#define SONG_DIFF_TEST_HPP

#include <QObject>

namespace noteahead {

class SongDiffTest : public QObject
{
    Q_OBJECT

private slots:
    void test_changes_identicalSongs_shouldBeEmpty();
    void test_changes_buildAttributesOnly_shouldBeEmpty();
    void test_changes_newParameterFromUpdate_shouldBeEmpty();
    void test_changes_noteEdits_shouldCountLinesPerPatternAndTrack();
    void test_changes_tempo_shouldGiveOldAndNew();
    void test_changes_trackAdded_shouldNameIt();
    void test_changes_trackRenamed_shouldNameBoth();
    void test_changes_patternAdded_shouldNameIt();
    void test_changes_deviceParameter_shouldNameDeviceTrackAndParameter();
    void test_changes_deviceParameter_resolver_shouldUseGalleryName();
    void test_changes_manyParameters_shouldCountThem();
    void test_changes_deviceAdded_shouldNameIt();
    void test_changes_deviceReplaced_shouldNameBoth();
    void test_changes_notesIntoEmptyTrack_shouldBeNoteEdits();
    void test_changes_masterEffectAdded_shouldNameEffectAndRack();
    void test_changes_insertEffectBypassed_shouldNameIt();
    void test_changes_automationAdded_shouldCountIt();
    void test_changes_notesAndPlayOrder_shouldBeListed();
    void test_changes_audioClipAdded_shouldNamePatternAndTrack();
    void test_changes_audioClipAdded_otherAudioEmbedded_shouldNotReportOtherAudio();
    void test_changes_audioClipRemoved_shouldNamePatternAndTrack();
    void test_changes_audioClipRecordedAgain_sameId_shouldBeRemovedAndAdded();
    void test_changes_audioClipMoved_shouldBeMoved();
    void test_changes_audioClipTrimmed_shouldBeEdited();
    void test_changes_audioClipPathOnly_shouldBeEmpty();
    void test_commitMessage_oneChange_shouldBeTheSubjectAlone();
    void test_commitMessage_manyChanges_shouldListThemAsBullets();
    void test_commitMessage_noChanges_shouldSayUpdate();
};

} // namespace noteahead

#endif // SONG_DIFF_TEST_HPP
