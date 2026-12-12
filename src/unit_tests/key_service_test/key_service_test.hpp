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

#ifndef KEY_SERVICE_TEST_HPP
#define KEY_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class KeyServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_update_shouldDetectTheSongsKeys();
    void test_keyAtPosition_shouldFollowTheLastChange();
    void test_keyAtTick_shouldFollowThePosition();
    void test_noteEdit_shouldUpdateKeys();
    void test_overview_keyChanges_shouldMarkRows();
    void test_keyForPattern_shouldPreferTheCurrentPosition();
    void test_keyForPattern_notPlayed_shouldBeNone();
    void test_spellingKey_settingOff_shouldBeNone();
    void test_spellingKey_settingToggled_shouldAnnounce();
    void test_noteColumnModelHandler_settingOn_shouldWriteFlats();
    void test_songOverviewController_stripTarget_shouldDescribeThePosition();
};

} // namespace noteahead

#endif // KEY_SERVICE_TEST_HPP
