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

#ifndef COLUMN_SPLIT_NAMING_TEST_HPP
#define COLUMN_SPLIT_NAMING_TEST_HPP

#include <QObject>

namespace noteahead {

class ColumnSplitNamingTest : public QObject
{
    Q_OBJECT

private slots:
    void test_columnName_drum_shouldUseDrumName();
    void test_columnName_drum_sourceNamed_shouldUseDrumNameAlone();
    void test_columnName_pitch_sourceUnnamed_shouldUseNote();
    void test_columnName_pitch_sourceNamed_shouldPrefixSourceName();
    void test_columnName_twoDrums_shouldJoinNames();
    void test_columnName_twoPitches_shouldJoinNotes();
    void test_columnName_threePitches_shouldUseRange();
    void test_columnName_threeDrums_shouldJoinNames();
    void test_columnName_samplePadAndEmptyPad_shouldJoinSoundAndNote();
    void test_columnName_noNotes_shouldKeepSourceName();

    void test_sourceColumnName_unnamed_oneDrumLeft_shouldUseDrumName();
    void test_sourceColumnName_unnamed_onePitchLeft_shouldUseNote();
    void test_sourceColumnName_unnamed_twoNotesLeft_shouldKeepUnnamed();
    void test_sourceColumnName_named_shouldKeepName();
};

} // namespace noteahead

#endif // COLUMN_SPLIT_NAMING_TEST_HPP
