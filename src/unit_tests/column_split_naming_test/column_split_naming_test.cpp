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

#include "column_split_naming_test.hpp"

#include "../../application/service/column_split_naming.hpp"
#include "unit_tests/runner/test_runner.hpp"

namespace noteahead {

using namespace ColumnSplitNaming;

void ColumnSplitNamingTest::test_columnName_drum_shouldUseDrumName()
{
    QCOMPARE(columnName({ { 46, "Open Hat" } }, ""), std::string { "Open Hat" });
}

void ColumnSplitNamingTest::test_columnName_drum_sourceNamed_shouldUseDrumNameAlone()
{
    QCOMPARE(columnName({ { 46, "Open Hat" } }, "Hats"), std::string { "Open Hat" });
}

void ColumnSplitNamingTest::test_columnName_pitch_sourceUnnamed_shouldUseNote()
{
    QCOMPARE(columnName({ { 46, {} } }, ""), std::string { "A#3" });
}

void ColumnSplitNamingTest::test_columnName_pitch_sourceNamed_shouldPrefixSourceName()
{
    QCOMPARE(columnName({ { 46, {} } }, "Pad"), std::string { "Pad A#3" });
}

void ColumnSplitNamingTest::test_columnName_twoDrums_shouldJoinNames()
{
    QCOMPARE(columnName({ { 46, "Open Hat" }, { 63, "Ride" } }, ""), std::string { "Open Hat + Ride" });
}

void ColumnSplitNamingTest::test_columnName_twoPitches_shouldJoinNotes()
{
    QCOMPARE(columnName({ { 48, {} }, { 55, {} } }, ""), std::string { "C-4 + G-4" });
}

void ColumnSplitNamingTest::test_columnName_threePitches_shouldUseRange()
{
    QCOMPARE(columnName({ { 52, {} }, { 48, {} }, { 55, {} } }, "Pad"), std::string { "Pad C-4..G-4" });
}

void ColumnSplitNamingTest::test_columnName_threeDrums_shouldJoinNames()
{
    QCOMPARE(columnName({ { 49, "Crash" }, { 51, "Ride" }, { 46, "Open Hat" } }, ""), std::string { "Crash + Ride + Open Hat" });
}

void ColumnSplitNamingTest::test_columnName_samplePadAndEmptyPad_shouldJoinSoundAndNote()
{
    QCOMPARE(columnName({ { 36, "kick_909" }, { 37, {} } }, "Drums"), std::string { "kick_909 + C#3" });
}

void ColumnSplitNamingTest::test_columnName_noNotes_shouldKeepSourceName()
{
    QCOMPARE(columnName({}, "Hats"), std::string { "Hats" });
}

void ColumnSplitNamingTest::test_sourceColumnName_unnamed_oneDrumLeft_shouldUseDrumName()
{
    QCOMPARE(sourceColumnName({ { 42, "Closed Hat" } }, "").value(), std::string { "Closed Hat" });
}

void ColumnSplitNamingTest::test_sourceColumnName_unnamed_onePitchLeft_shouldUseNote()
{
    QCOMPARE(sourceColumnName({ { 42, {} } }, "").value(), std::string { "F#3" });
}

void ColumnSplitNamingTest::test_sourceColumnName_unnamed_twoNotesLeft_shouldKeepUnnamed()
{
    QVERIFY(!sourceColumnName({ { 42, "Closed Hat" }, { 36, "Kick" } }, "").has_value());
}

void ColumnSplitNamingTest::test_sourceColumnName_named_shouldKeepName()
{
    QVERIFY(!sourceColumnName({ { 42, "Closed Hat" } }, "Hats").has_value());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(column_split_naming_test, noteahead::ColumnSplitNamingTest)
