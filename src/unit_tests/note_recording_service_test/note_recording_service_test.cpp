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

#include "note_recording_service_test.hpp"

#include "../../application/note_converter.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/note_recording_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/data_service.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

namespace noteahead {

namespace {

QTemporaryDir & settingsDirectory()
{
    static QTemporaryDir directory;
    return directory;
}

struct TestHarness
{
    std::shared_ptr<SelectionService> selectionService { std::make_shared<SelectionService>() };
    std::shared_ptr<SettingsService> settingsService { std::make_shared<SettingsService>() };
    std::shared_ptr<PropertyService> propertyService { std::make_shared<PropertyService>() };
    std::shared_ptr<AutomationService> automationService { std::make_shared<AutomationService>(propertyService) };
    std::shared_ptr<DataService> dataService { std::make_shared<DataService>() };
    std::shared_ptr<EditorService> editorService { std::make_shared<EditorService>(selectionService, settingsService, automationService, dataService) };
    std::shared_ptr<NoteRecordingService> recordingService { std::make_shared<NoteRecordingService>(editorService, settingsService) };

    TestHarness()
    {
        QSettings settings {};
        settings.clear();
        settingsService->setStep(1);
        settingsService->setAutoAddColumnsOnStepRecording(true);
        settingsService->setAutoAddColumnsOnLiveRecording(true);
        settingsService->setMaxAutoAddColumns(4);
    }

    bool pressMidiNote(quint8 midiNote, quint8 velocity, bool isLive)
    {
        const auto [key, octave] = NoteConverter::midiToKeyAndOctave(midiNote);
        return recordingService->recordNoteOn(key, octave, velocity, isLive);
    }

    void releaseMidiNote(quint8 midiNote, bool isLive)
    {
        recordingService->recordNoteOff(midiNote, isLive);
    }

    std::optional<uint8_t> noteAt(quint64 pattern, quint64 track, quint64 column, quint64 line) const
    {
        const auto data = editorService->song()->noteDataAtPosition(Position { pattern, track, column, line, 0 });
        return data && data->type() == NoteData::Type::NoteOn ? data->note() : std::nullopt;
    }
};

} // namespace

void NoteRecordingServiceTest::initTestCase()
{
    QCoreApplication::setOrganizationName("NoteaheadTest");
    QCoreApplication::setApplicationName("NoteRecordingServiceTest");
    QVERIFY(settingsDirectory().isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory().path());
}

void NoteRecordingServiceTest::cleanupTestCase()
{
    QSettings settings {};
    settings.clear();
}

void NoteRecordingServiceTest::test_live_chord_shouldAutoAddColumnsAndKeepCursorOnAnchorColumn()
{
    TestHarness h {};
    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });

    QVERIFY(h.pressMidiNote(60, 100, true));
    QVERIFY(h.pressMidiNote(64, 100, true));
    QVERIFY(h.pressMidiNote(67, 100, true));

    QCOMPARE(h.editorService->columnCount(0), quint64 { 3 });
    QCOMPARE(h.editorService->position().column, quint64 { 0 });
    QCOMPARE(h.editorService->position().line, quint64 { 0 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(h.noteAt(0, 0, 1, 0), std::optional<uint8_t> { 64 });
    QCOMPARE(h.noteAt(0, 0, 2, 0), std::optional<uint8_t> { 67 });
}

void NoteRecordingServiceTest::test_live_shouldReuseExistingFreeColumnsAcrossChords()
{
    TestHarness h {};

    QVERIFY(h.pressMidiNote(60, 100, true));
    QVERIFY(h.pressMidiNote(64, 100, true));
    QVERIFY(h.pressMidiNote(67, 100, true));
    h.releaseMidiNote(60, true);
    h.releaseMidiNote(64, true);
    h.releaseMidiNote(67, true);
    QCOMPARE(h.editorService->columnCount(0), quint64 { 3 });

    QVERIFY(h.editorService->requestPosition(0, 0, 0, 4, 0));
    QVERIFY(h.pressMidiNote(62, 100, true));
    QVERIFY(h.pressMidiNote(65, 100, true));
    QVERIFY(h.pressMidiNote(69, 100, true));

    QCOMPARE(h.editorService->columnCount(0), quint64 { 3 });
    QCOMPARE(h.noteAt(0, 0, 0, 4), std::optional<uint8_t> { 62 });
    QCOMPARE(h.noteAt(0, 0, 1, 4), std::optional<uint8_t> { 65 });
    QCOMPARE(h.noteAt(0, 0, 2, 4), std::optional<uint8_t> { 69 });
}

void NoteRecordingServiceTest::test_live_heldNoteAcrossLines_shouldPreservePolyphonyAndReuseOnceReleased()
{
    TestHarness h {};

    // Hold C-4 on line 0 (lands on col 0)
    QVERIFY(h.pressMidiNote(60, 100, true));
    QVERIFY(h.editorService->requestPosition(0, 0, 0, 2, 0));

    // Press E-4 on line 2 while C-4 is still held -> spills to col 1
    QVERIFY(h.pressMidiNote(64, 100, true));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 2 });
    QCOMPARE(h.noteAt(0, 0, 1, 2), std::optional<uint8_t> { 64 });

    // Release C-4, move to line 4 while E-4 is still held -> C-4's column 0 is now free
    h.releaseMidiNote(60, true);
    QVERIFY(h.editorService->requestPosition(0, 0, 0, 4, 0));
    QVERIFY(h.pressMidiNote(67, 100, true));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 2 });
    QCOMPARE(h.noteAt(0, 0, 0, 4), std::optional<uint8_t> { 67 });
}

void NoteRecordingServiceTest::test_live_rapidStaccatoOnSameLine_shouldNotOverwriteSameLine()
{
    TestHarness h {};

    QVERIFY(h.pressMidiNote(60, 100, true));
    h.releaseMidiNote(60, true);
    QVERIFY(h.pressMidiNote(64, 100, true));
    h.releaseMidiNote(64, true);

    QCOMPARE(h.editorService->columnCount(0), quint64 { 2 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(h.noteAt(0, 0, 1, 0), std::optional<uint8_t> { 64 });
}

void NoteRecordingServiceTest::test_live_startingOnSecondColumn_shouldOnlySpillRightward()
{
    TestHarness h {};
    h.editorService->requestNewColumn(0);
    QCOMPARE(h.editorService->columnCount(0), quint64 { 2 });
    QVERIFY(h.editorService->requestPosition(0, 0, 1, 0, 0));

    QVERIFY(h.pressMidiNote(60, 100, true));
    QVERIFY(h.pressMidiNote(64, 100, true));

    QCOMPARE(h.editorService->columnCount(0), quint64 { 3 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::nullopt);
    QCOMPARE(h.noteAt(0, 0, 1, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(h.noteAt(0, 0, 2, 0), std::optional<uint8_t> { 64 });
}

void NoteRecordingServiceTest::test_live_shouldRespectMaxAutoAddColumnsCap_defaultAndCustom()
{
    TestHarness h {};
    QCOMPARE(h.settingsService->maxAutoAddColumns(), 4);

    // 5 simultaneous notes with default cap 4 -> expands to 4 cols, 5th falls back to col 3
    for (quint8 note : { quint8 { 60 }, quint8 { 62 }, quint8 { 64 }, quint8 { 65 }, quint8 { 67 } }) {
        QVERIFY(h.pressMidiNote(note, 100, true));
    }
    QCOMPARE(h.editorService->columnCount(0), quint64 { 4 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(h.noteAt(0, 0, 1, 0), std::optional<uint8_t> { 62 });
    QCOMPARE(h.noteAt(0, 0, 2, 0), std::optional<uint8_t> { 64 });
    QCOMPARE(h.noteAt(0, 0, 3, 0), std::optional<uint8_t> { 67 });

    // Fresh track with custom cap = 2
    TestHarness custom {};
    custom.settingsService->setMaxAutoAddColumns(2);
    QVERIFY(custom.pressMidiNote(60, 100, true));
    QVERIFY(custom.pressMidiNote(64, 100, true));
    QVERIFY(custom.pressMidiNote(67, 100, true));
    QCOMPARE(custom.editorService->columnCount(0), quint64 { 2 });
    QCOMPARE(custom.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(custom.noteAt(0, 0, 1, 0), std::optional<uint8_t> { 67 });
}

void NoteRecordingServiceTest::test_live_disabledSetting_shouldOverwriteCursorColumnWithoutAdding()
{
    TestHarness h {};
    h.settingsService->setAutoAddColumnsOnLiveRecording(false);

    QVERIFY(h.pressMidiNote(60, 100, true));
    QVERIFY(h.pressMidiNote(64, 100, true));

    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 64 });
}

void NoteRecordingServiceTest::test_resetAndPositionChange_shouldReleaseHeldNotesCleanly()
{
    TestHarness h {};

    // Held note cleared on reset()
    QVERIFY(h.pressMidiNote(60, 100, true));
    h.recordingService->reset();
    QVERIFY(h.editorService->requestPosition(0, 0, 0, 2, 0));
    QVERIFY(h.pressMidiNote(64, 100, true));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });
    QCOMPARE(h.noteAt(0, 0, 0, 2), std::optional<uint8_t> { 64 });

    // Moving cursor column clears held notes
    h.recordingService->reset();
    QVERIFY(h.pressMidiNote(60, 100, true));
    h.editorService->requestNewColumn(0);
    const auto oldPos = h.editorService->position();
    QVERIFY(h.editorService->requestPosition(0, 0, 1, 3, 0));
    h.recordingService->onPositionChanged(h.editorService->position(), oldPos, true);
    QVERIFY(h.editorService->requestPosition(0, 0, 0, 4, 0));
    const auto backPos = h.editorService->position();
    h.recordingService->onPositionChanged(backPos, Position { 0, 0, 1, 3, 0 }, true);
    QVERIFY(h.pressMidiNote(67, 100, true));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 2 });
    QCOMPARE(h.noteAt(0, 0, 0, 4), std::optional<uint8_t> { 67 });
}

void NoteRecordingServiceTest::test_step_singleNote_shouldWriteAndScrollOnRelease()
{
    TestHarness h {};
    h.settingsService->setStep(2);

    QVERIFY(h.pressMidiNote(60, 110, false));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });
    QCOMPARE(h.editorService->position().line, quint64 { 0 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });

    h.releaseMidiNote(60, false);
    QCOMPARE(h.editorService->position().line, quint64 { 2 });
    QCOMPARE(h.editorService->position().column, quint64 { 0 });
}

void NoteRecordingServiceTest::test_step_chordAndRollingChord_shouldSpreadColumnsAndScrollOnLastRelease()
{
    TestHarness h {};
    h.settingsService->setStep(4);

    // Three simultaneous held notes
    QVERIFY(h.pressMidiNote(60, 100, false));
    QCOMPARE(h.editorService->position().line, quint64 { 0 });
    QVERIFY(h.pressMidiNote(64, 100, false));
    QCOMPARE(h.editorService->position().line, quint64 { 0 });
    QVERIFY(h.pressMidiNote(67, 100, false));
    QCOMPARE(h.editorService->position().line, quint64 { 0 });

    QCOMPARE(h.editorService->columnCount(0), quint64 { 3 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(h.noteAt(0, 0, 1, 0), std::optional<uint8_t> { 64 });
    QCOMPARE(h.noteAt(0, 0, 2, 0), std::optional<uint8_t> { 67 });

    // Releasing first 2 does not scroll yet
    h.releaseMidiNote(60, false);
    h.releaseMidiNote(64, false);
    QCOMPARE(h.editorService->position().line, quint64 { 0 });

    // Rolling fourth note before releasing the last held key -> goes to col 3 (still line 0)
    QVERIFY(h.pressMidiNote(71, 100, false));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 4 });
    QCOMPARE(h.noteAt(0, 0, 3, 0), std::optional<uint8_t> { 71 });

    h.releaseMidiNote(67, false);
    QCOMPARE(h.editorService->position().line, quint64 { 0 });
    h.releaseMidiNote(71, false);
    QCOMPARE(h.editorService->position().line, quint64 { 4 });
    QCOMPARE(h.editorService->position().column, quint64 { 0 });
}

void NoteRecordingServiceTest::test_step_duplicatePitch_shouldReuseOwnColumn()
{
    TestHarness h {};

    QVERIFY(h.pressMidiNote(60, 100, false));
    QVERIFY(h.pressMidiNote(60, 120, false));

    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
}

void NoteRecordingServiceTest::test_step_disabledSetting_shouldScrollImmediatelyOnNoteOn()
{
    TestHarness h {};
    h.settingsService->setStep(2);
    h.settingsService->setAutoAddColumnsOnStepRecording(false);

    QVERIFY(h.pressMidiNote(60, 100, false));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });
    QCOMPARE(h.editorService->position().line, quint64 { 2 });

    QVERIFY(h.pressMidiNote(64, 100, false));
    QCOMPARE(h.editorService->columnCount(0), quint64 { 1 });
    QCOMPARE(h.editorService->position().line, quint64 { 4 });
    QCOMPARE(h.noteAt(0, 0, 0, 0), std::optional<uint8_t> { 60 });
    QCOMPARE(h.noteAt(0, 0, 0, 2), std::optional<uint8_t> { 64 });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(note_recording_service_test, noteahead::NoteRecordingServiceTest)
