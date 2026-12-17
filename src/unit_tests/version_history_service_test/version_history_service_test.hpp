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

#ifndef VERSION_HISTORY_SERVICE_TEST_HPP
#define VERSION_HISTORY_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class VersionHistoryServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void test_refresh_unsavedSong_shouldHaveNoFile();
    void test_commitVersion_notInRepository_shouldStartOneAndCommit();
    void test_commitVersion_modifiedSong_shouldSaveFirstAndNotCommitTwice();
    void test_commitVersion_noChanges_shouldNotCommit();
    void test_commitVersion_otherFiles_shouldCommitTheSongAlone();
    void test_onProjectSaved_settingOn_shouldCommitWithGeneratedMessage();
    void test_onProjectSaved_settingOff_shouldNotCommit();
    void test_onProjectSaved_notInRepository_shouldNotStartOne();
    void test_pendingChanges_shouldCompareTheSongWithTheLastVersion();
    void test_changesIn_shouldCompareWithThePreviousVersion();
    void test_restore_shouldLoadTheVersion();
    void test_openAsCopy_shouldLoadTheVersionUnnamed();
};

} // namespace noteahead

#endif // VERSION_HISTORY_SERVICE_TEST_HPP
