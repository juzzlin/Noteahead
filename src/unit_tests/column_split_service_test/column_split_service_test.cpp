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

#include "column_split_service_test.hpp"

#include "../../application/service/automation_service.hpp"
#include "../../application/service/column_split_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
#include "unit_tests/runner/test_runner.hpp"

namespace noteahead {

namespace {

struct Fixture
{
    Fixture()
      : editorService { std::make_shared<EditorService>(std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>()) }
      , service { editorService, std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>()) }
    {
        // Closed and open hats in one column of an external MIDI track: F#3, A#3, F#3
        editorService->requestPosition(0, 0, 0, 0, 0);
        editorService->requestNoteOnAtCurrentPosition(7, 3, 64);
        editorService->requestPosition(0, 0, 0, 1, 0);
        editorService->requestNoteOnAtCurrentPosition(11, 3, 64);
        editorService->requestPosition(0, 0, 0, 2, 0);
        editorService->requestNoteOnAtCurrentPosition(7, 3, 64);
    }

    std::shared_ptr<EditorService> editorService;
    ColumnSplitService service;
};

} // namespace

void ColumnSplitServiceTest::test_split_someNotes_shouldMoveThemToNewColumn()
{
    Fixture fixture;
    const QVariantList moved { 46 };

    const auto names = fixture.service.suggestedNames(0, 0, moved, false, true);
    QCOMPARE(names["newColumns"].toStringList(), QStringList { "A#3" });
    QCOMPARE(names["source"].toString(), "F#3");

    QVERIFY(fixture.service.split(0, 0, moved, true, false, false, "F#3", { "A#3" }));
    QCOMPARE(fixture.editorService->columnCount(0), 2);
    QCOMPARE(fixture.editorService->displayNoteAtPosition(0, 0, 0, 0), "F#3");
    QCOMPARE(fixture.editorService->displayNoteAtPosition(0, 0, 1, 1), "A#3");
}

void ColumnSplitServiceTest::test_split_allNotes_columnPerNote_shouldKeepLowestNoteInColumn()
{
    Fixture fixture;
    const QVariantList moved { 42, 46 };

    // A column for each note would leave the column empty between them
    const auto names = fixture.service.suggestedNames(0, 0, moved, true, true);
    QCOMPARE(names["newColumns"].toStringList(), QStringList { "A#3" });
    QCOMPARE(names["source"].toString(), "F#3");

    QVERIFY(fixture.service.split(0, 0, moved, true, true, false, "F#3", { "A#3" }));
    QCOMPARE(fixture.editorService->columnCount(0), 2);
    QCOMPARE(fixture.editorService->columnName(0, 0), "F#3");
    QCOMPARE(fixture.editorService->displayNoteAtPosition(0, 0, 0, 0), "F#3");
    QCOMPARE(fixture.editorService->displayNoteAtPosition(0, 0, 0, 2), "F#3");
    QCOMPARE(fixture.editorService->displayNoteAtPosition(0, 0, 1, 1), "A#3");
}

void ColumnSplitServiceTest::test_split_allNotes_oneColumn_shouldDoNothing()
{
    Fixture fixture;
    const QVariantList moved { 42, 46 };

    QVERIFY(fixture.service.suggestedNames(0, 0, moved, false, true)["newColumns"].toStringList().isEmpty());
    QVERIFY(!fixture.service.split(0, 0, moved, true, false, false, "", {}));
    QCOMPARE(fixture.editorService->columnCount(0), 1);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(column_split_service_test, noteahead::ColumnSplitServiceTest)
