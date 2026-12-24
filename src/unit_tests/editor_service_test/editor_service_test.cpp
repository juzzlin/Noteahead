// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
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

#include "editor_service_test.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <algorithm> // Required for std::sort
#include <vector> // Required for std::vector

#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../domain/tracker/column_settings.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/pattern.hpp"
#include "../../domain/tracker/side_chain_settings.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../domain/tracker/track.hpp"
#include "../../infra/data_service.hpp"
#include "../../infra/settings.hpp"

#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace noteahead {

void EditorServiceTest::test_setPatternName_sameName_shouldNotMarkModified()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.initialize();
    editorService.setPatternName(0, "Verse");
    editorService.setIsModified(false);

    // The name field in the toolbar is bound to the current pattern's name, so moving to another
    // pattern and back hands the field its own value to write again. Rewinding after playback does
    // exactly that, and it used to leave the project looking edited.
    editorService.setPatternName(0, "Verse");
    QVERIFY(!editorService.isModified());

    editorService.setPatternName(0, "Chorus");
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_setSong_shouldNotifyExportMetadataAndNotes()
{
    // Both have a notifier of their own, so a new song has to emit them by name. Without that the
    // export dialog goes on showing the album, artist and notes of the song that was open before.
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    QSignalSpy exportSpy { &editorService, &EditorService::exportMetadataChanged };
    QSignalSpy notesSpy { &editorService, &EditorService::songNotesChanged };

    editorService.setSong(std::make_shared<Song>());

    QCOMPARE(exportSpy.count(), 1);
    QCOMPARE(notesSpy.count(), 1);
}

void EditorServiceTest::test_setSong_shouldReplaceExportMetadataOfThePreviousSong()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setExportMetadataAlbum("Frozenland");
    editorService.setSongNotes("Notes of the first song");
    QCOMPARE(editorService.exportMetadataAlbum(), QString { "Frozenland" });

    editorService.setSong(std::make_shared<Song>());

    QVERIFY(editorService.exportMetadataAlbum().isEmpty());
    QVERIFY(editorService.songNotes().isEmpty());
}

void EditorServiceTest::test_initialize_shouldInitializeCorrectly()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    // Track emitted signals
    QSignalSpy spyAboutToInitialize(&editorService, &EditorService::aboutToInitialize);
    QSignalSpy spyInitialized(&editorService, &EditorService::initialized);
    QSignalSpy spyStatusText(&editorService, &EditorService::statusTextRequested);
    QSignalSpy spySongChanged(&editorService, &EditorService::songChanged);
    QSignalSpy spyBpmChanged(&editorService, &EditorService::beatsPerMinuteChanged);
    QSignalSpy spyLpbChanged(&editorService, &EditorService::linesPerBeatChanged);
    QSignalSpy spyPatternChanged(&editorService, &EditorService::currentPatternChanged);
    QSignalSpy spyPatternAtCurrentPositionChanged(&editorService, &EditorService::patternAtCurrentSongPositionChanged);

    editorService.setSongPosition(1); // Alter song length and position

    QSignalSpy spySongLengthChanged(&editorService, &EditorService::songLengthChanged);
    QSignalSpy spySongPositionChanged(&editorService, &EditorService::songPositionChanged);

    QCOMPARE(spyPatternAtCurrentPositionChanged.count(), 1);

    editorService.initialize();

    // Assert: Check emitted signals
    QCOMPARE(spyAboutToInitialize.count(), 1);
    QCOMPARE(spyInitialized.count(), 1);
    QCOMPARE(spySongChanged.count(), 1);
    QCOMPARE(spyBpmChanged.count(), 1);
    QCOMPARE(spyLpbChanged.count(), 1);
    QCOMPARE(spyPatternChanged.count(), 1);
    QCOMPARE(spySongLengthChanged.count(), 1);
    QCOMPARE(spySongPositionChanged.count(), 1);
    QCOMPARE(spyPatternAtCurrentPositionChanged.count(), 2);

    // Verify status message
    QCOMPARE(spyStatusText.count(), 1);
    QCOMPARE(spyStatusText.takeFirst().at(0).toString(), QStringLiteral("An empty song initialized"));

    // Verify song initialization
    QVERIFY(editorService.song());
    QCOMPARE(editorService.songPosition(), 0);
}

void EditorServiceTest::test_defaultSong_shouldReturnCorrectProperties()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    const auto trackCount = 8;
    QCOMPARE(editorService.trackCount(), trackCount);
    for (size_t trackId = 0; trackId < trackCount; trackId++) {
        QCOMPARE(editorService.columnCount(trackId), 1);
        QCOMPARE(editorService.trackName(trackId), QString { "Track %1" }.arg(trackId + 1));
    }

    for (size_t trackId = 0; trackId < trackCount; trackId++) {
        QCOMPARE(editorService.columnCount(trackId), 1);
    }

    QCOMPARE(editorService.patternCount(), 1);
    QCOMPARE(editorService.lineCount(0), 64);

    QVERIFY(!editorService.canBeSaved());
    QVERIFY(!editorService.isModified());

    QCOMPARE(editorService.currentTime(), "00:00:00.000");
    QCOMPARE(editorService.duration(), "00:00:04.000");
}

void EditorServiceTest::test_defaultSong_shouldNotHaveNoteData()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    for (uint8_t pattern = 0; pattern < editorService.patternCount(); pattern++) {
        for (uint8_t track = 0; track < editorService.trackCount(); track++) {
            for (uint8_t column = 0; column < editorService.columnCount(track); column++) {
                for (uint8_t line = 0; line < editorService.lineCount(pattern); line++) {
                    QCOMPARE(editorService.displayNoteAtPosition(pattern, track, column, line), editorService.noDataString());
                    QCOMPARE(editorService.displayVelocityAtPosition(pattern, track, column, line), editorService.noDataString());
                }
            }
        }
    }
}

void EditorServiceTest::test_insertPattern_shouldInsertPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.setPatternAtSongPosition(0, 1);
    editorService.insertPatternToPlayOrder();

    editorService.setSongPosition(0);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 0);
    editorService.setSongPosition(1);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 1);
}

void EditorServiceTest::test_removePattern_shouldRemovePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.setPatternAtSongPosition(0, 1);
    editorService.insertPatternToPlayOrder();

    editorService.setSongPosition(0);
    editorService.removePatternFromPlayOrder();
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 1);
}

void EditorServiceTest::test_removePatternFromMiddle_shouldNotRemoveLastPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    // Initial length is 1.
    // Add two more patterns to have 3 patterns in total.
    editorService.setSongPosition(0);
    editorService.insertPatternToPlayOrder(); // Now 2
    editorService.insertPatternToPlayOrder(); // Now 3

    QCOMPARE(editorService.songLength(), 3);

    // Set some distinct patterns to verify they are still there
    editorService.setPatternAtSongPosition(0, 0);
    editorService.setPatternAtSongPosition(1, 1);
    editorService.setPatternAtSongPosition(2, 2);

    // Remove pattern at position 1 (the middle one)
    editorService.setSongPosition(1);
    editorService.removePatternFromPlayOrder();

    // Expect length to be 2 (original 3 - 1)
    QCOMPARE(editorService.songLength(), 2);

    // Verify remaining patterns: position 0 should be 0, position 1 should be 2
    QCOMPARE(editorService.patternAtSongPosition(0), 0);
    QCOMPARE(editorService.patternAtSongPosition(1), 2);
}

void EditorServiceTest::test_selection_afterColumnInsert_shouldFollowDisplayOrder()
{
    // The reported bug, against a real song rather than a stand-in order: insert a column and the
    // selection rectangle stops matching the columns dragged across.
    const auto selectionService = std::make_shared<SelectionService>();
    EditorService editorService { selectionService, std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.requestNewColumn(0);
    editorService.requestNewColumn(0);
    QCOMPARE(editorService.columnCount(0), static_cast<quint64>(3));

    // A new column on the left of the track. It takes the next free index and lands at the front,
    // so the indices stop running left to right.
    editorService.requestPosition(0, 0, 0, 0, 0);
    editorService.requestNewColumnToLeft();

    const auto order = editorService.columnIndices(0);
    QCOMPARE(order.size(), 4);

    // Drag across the first three columns on screen.
    selectionService->requestSelectionStart(0, 0, static_cast<size_t>(order.at(0)), 0);
    selectionService->requestSelectionEnd(0, 0, static_cast<size_t>(order.at(2)), 0);

    for (int i = 0; i < 3; i++) {
        QVERIFY2(selectionService->isSelected(0, 0, static_cast<size_t>(order.at(i)), 0),
                 qPrintable(QString { "Column at display position %1 (index %2) is not selected" }.arg(i).arg(order.at(i))));
    }

    // And the fourth, which the drag never reached, must stay out of it.
    QVERIFY2(!selectionService->isSelected(0, 0, static_cast<size_t>(order.at(3)), 0),
             qPrintable(QString { "Column at display position 3 (index %1) should not be selected" }.arg(order.at(3))));
}

void EditorServiceTest::test_columnCutPaste_equalSizes_shouldCopyColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestColumnCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 65);
    editorService.setCurrentPattern(1);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestColumnPaste();

    QCOMPARE(noteDataChangedSpy.count(), 129);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_columnCutPaste_shorterTarget_shouldCopyColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestColumnCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 65);
    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(32);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestColumnPaste();

    QCOMPARE(noteDataChangedSpy.count(), 97);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_columnCopyPaste_equalSizes_shouldCopyColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestColumnCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestColumnPaste();

    QCOMPARE(noteDataChangedSpy.count(), 65);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_columnCopyPaste_shorterTarget_shouldCopyColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestColumnCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(32);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestColumnPaste();

    QCOMPARE(noteDataChangedSpy.count(), 33);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_trackCutPaste_equalSizes_shouldCopyTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestTrackCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 65);
    editorService.setCurrentPattern(1);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestTrackPaste();

    QCOMPARE(noteDataChangedSpy.count(), 129);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

namespace {

//! A C-3 on the first line of pattern 0 and a D-3 on line 4 of pattern 1, both in the same place.
void writeTwoPatterns(EditorService & editorService, quint64 track, quint64 column)
{
    editorService.setCurrentPattern(0);
    QVERIFY(editorService.requestPosition({ 0, track, column, 0, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    editorService.setCurrentPattern(1);
    QVERIFY(editorService.requestPosition({ 1, track, column, 4, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 80));
}

} // namespace

void EditorServiceTest::test_columnCopyPasteAllPatterns_twoPatterns_shouldCopyEveryPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);
    writeTwoPatterns(editorService, 1, 0);
    automationService->addMidiCcAutomation(1, 1, 0, 7, 0, 8, 0, 127, "Test CC", true, 8, 0);

    editorService.requestColumnCopyAllPatterns();
    QVERIFY(editorService.hasColumnToPasteAllPatterns());
    QVERIFY(!editorService.hasColumnToPaste());

    // Pasted from pattern 1, but every pattern gets its own part
    QVERIFY(editorService.requestPosition({ 1, 2, 0, 0, 0 }));
    editorService.requestColumnPasteAllPatterns();

    QCOMPARE(editorService.displayNoteAtPosition({ 0, 2, 0, 0, 0 }), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 2, 0, 4, 0 }), "D-3");
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 2, 0, 0, 0 }), editorService.noDataString());
    QCOMPARE(editorService.song()->noteDataAtPosition({ 1, 2, 0, 4, 0 })->track(), size_t { 2 });
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 1, 0, 0, 0 }), "C-3");
    QCOMPARE(automationService->midiCcAutomationsByColumn(1, 2, 0).size(), size_t { 1 });
    QVERIFY(automationService->midiCcAutomationsByColumn(0, 2, 0).empty());

    // One step back takes the whole paste out
    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 2, 0, 0, 0 }), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 2, 0, 4, 0 }), editorService.noDataString());
    QVERIFY(automationService->midiCcAutomationsByColumn(1, 2, 0).empty());
}

void EditorServiceTest::test_columnCutAllPatterns_twoPatterns_shouldClearEveryPatternInOneUndoStep()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);
    writeTwoPatterns(editorService, 1, 0);
    automationService->addMidiCcAutomation(0, 1, 0, 7, 0, 8, 0, 127, "Test CC", true, 8, 0);

    editorService.setIsModified(false);
    editorService.requestColumnCutAllPatterns();
    QVERIFY(editorService.isModified());
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 1, 0, 0, 0 }), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 1, 0, 4, 0 }), editorService.noDataString());
    QVERIFY(automationService->midiCcAutomationsByColumn(0, 1, 0).empty());

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 1, 0, 0, 0 }), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 1, 0, 4, 0 }), "D-3");
    QCOMPARE(automationService->midiCcAutomationsByColumn(0, 1, 0).size(), size_t { 1 });

    // And what was cut is still there to paste
    QVERIFY(editorService.requestPosition({ 1, 3, 0, 0, 0 }));
    editorService.requestColumnPasteAllPatterns();
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 3, 0, 0, 0 }), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 3, 0, 4, 0 }), "D-3");
}

void EditorServiceTest::test_trackCopyPasteAllPatterns_twoPatterns_shouldCopyEveryPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    writeTwoPatterns(editorService, 1, 0);

    editorService.requestTrackCopyAllPatterns();
    QVERIFY(editorService.hasTrackToPasteAllPatterns());
    QVERIFY(!editorService.hasTrackToPaste());

    QVERIFY(editorService.requestPosition({ 1, 2, 0, 0, 0 }));
    editorService.requestTrackPasteAllPatterns();
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 2, 0, 0, 0 }), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 2, 0, 4, 0 }), "D-3");

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 2, 0, 0, 0 }), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition({ 1, 2, 0, 4, 0 }), editorService.noDataString());
}

void EditorServiceTest::test_trackPasteAllPatterns_patternMadeAfterCopy_shouldLeaveItAlone()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    writeTwoPatterns(editorService, 1, 0);
    editorService.requestTrackCopyAllPatterns();

    editorService.setCurrentPattern(2);
    QVERIFY(editorService.requestPosition({ 2, 2, 0, 0, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(5, 3, 64));
    editorService.requestTrackPasteAllPatterns();

    QCOMPARE(editorService.displayNoteAtPosition({ 2, 2, 0, 0, 0 }), "E-3");
    QCOMPARE(editorService.displayNoteAtPosition({ 0, 2, 0, 0, 0 }), "C-3");
}

void EditorServiceTest::test_columnCopy_afterCopyAllPatterns_shouldSwitchThePasteKind()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    writeTwoPatterns(editorService, 1, 0);

    editorService.requestColumnCopyAllPatterns();
    QVERIFY(editorService.hasColumnToPasteAllPatterns());
    editorService.requestColumnCopy();
    QVERIFY(editorService.hasColumnToPaste());
    QVERIFY(!editorService.hasColumnToPasteAllPatterns());
    editorService.requestTrackCopyAllPatterns();
    QVERIFY(editorService.hasTrackToPasteAllPatterns());
    QVERIFY(!editorService.hasColumnToPaste());
}

void EditorServiceTest::test_trackCutPaste_shorterTarget_shouldCopyTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestTrackCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 65);
    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(32);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestTrackPaste();

    QCOMPARE(noteDataChangedSpy.count(), 97);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_trackCopyPaste_equalSizes_shouldCopyTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestTrackCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestTrackPaste();

    QCOMPARE(noteDataChangedSpy.count(), 65);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_trackCopyPaste_shorterTarget_shouldCopyTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestTrackCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(32);
    const Position targetPosition = { 1, 2, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestTrackPaste();

    QCOMPARE(noteDataChangedSpy.count(), 33);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(targetPosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_trackCopyPaste_withAutomations_shouldCopyAutomations()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);

    const quint64 sourcePattern = 0;
    const quint64 sourceTrack = 1;
    const quint64 sourceColumn = 0;
    const quint64 sourceLine = 0;

    const Position sourcePosition = { sourcePattern, sourceTrack, sourceColumn, sourceLine, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    // Add MIDI CC automation
    automationService->addMidiCcAutomation(sourcePattern, sourceTrack, sourceColumn, 7, 0, 8, 0, 127, "Test CC", true, 8, 0);
    QCOMPARE(automationService->midiCcAutomationsByTrack(sourcePattern, sourceTrack).size(), 1);

    editorService.requestTrackCopy();

    const quint64 targetPattern = 1;
    const quint64 targetTrack = 2;
    editorService.setCurrentPattern(targetPattern);
    const Position targetPosition = { targetPattern, targetTrack, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));

    editorService.requestTrackPaste();

    // Verify automation is pasted
    auto pastedAutomations = automationService->midiCcAutomationsByTrack(targetPattern, targetTrack);
    QCOMPARE(pastedAutomations.size(), 1);
    QCOMPARE(pastedAutomations.at(0).location().pattern(), targetPattern);
    QCOMPARE(pastedAutomations.at(0).location().track(), targetTrack);
    QCOMPARE(pastedAutomations.at(0).controller(), 7);
    QCOMPARE(pastedAutomations.at(0).comment(), "Test CC");

    // Test Undo
    editorService.undo();
    QCOMPARE(automationService->midiCcAutomationsByTrack(targetPattern, targetTrack).size(), 0);

    // Test Redo
    editorService.redo();
    QCOMPARE(automationService->midiCcAutomationsByTrack(targetPattern, targetTrack).size(), 1);
}

namespace {

//! A cutoff sweep over the given lines, as the add dialog makes one.
quint64 addCutoffSweep(AutomationService & automationService, quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1)
{
    return automationService.addParameterAutomation(pattern, track, column, "effect", "effect-1", "cutoff", static_cast<int>(ParameterAutomation::Mode::Relative), line0, line1, 0.0, 1.0, 0, "Sweep", 0, 0);
}

} // namespace

void EditorServiceTest::test_trackCopyPaste_withParameterAutomations_shouldCopyThem()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);

    QVERIFY(editorService.requestPosition({ 0, 1, 0, 0, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    addCutoffSweep(*automationService, 0, 1, 0, 0, 8);

    editorService.requestTrackCopy();
    editorService.setCurrentPattern(1);
    QVERIFY(editorService.requestPosition({ 1, 2, 0, 0, 0 }));
    editorService.requestTrackPaste();

    const auto pasted = automationService->automationsByTrack(1, 2).parameter;
    QCOMPARE(pasted.size(), size_t { 1 });
    QCOMPARE(pasted.at(0).target().parameter, std::string { "cutoff" });
    QCOMPARE(pasted.at(0).mode(), ParameterAutomation::Mode::Relative);
    // The source is left where it was
    QCOMPARE(automationService->automationsByTrack(0, 1).parameter.size(), size_t { 1 });

    editorService.undo();
    QVERIFY(automationService->automationsByTrack(1, 2).parameter.empty());
    editorService.redo();
    QCOMPARE(automationService->automationsByTrack(1, 2).parameter.size(), size_t { 1 });
}

void EditorServiceTest::test_columnCopyPaste_withDeviceAutomations_shouldKeepTheirTarget()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);

    QVERIFY(editorService.requestPosition({ 0, 0, 0, 0, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    automationService->addParameterAutomation(0, 0, 0, "device", "device-1", "lpfCutoff", static_cast<int>(ParameterAutomation::Mode::Relative), 0, 8, 1.0, 0.0, 0, {}, 0, 0);

    editorService.requestColumnCopy();
    editorService.setCurrentPattern(1);
    QVERIFY(editorService.requestPosition({ 1, 0, 0, 0, 0 }));
    editorService.requestColumnPaste();

    const auto pasted = automationService->automationsByColumn(1, 0, 0).parameter;
    QCOMPARE(pasted.size(), size_t { 1 });
    // Still the same device, not turned into an effect on the way
    QCOMPARE(pasted.at(0).target().owner, ParameterAutomation::Target::Owner::Device);
    QCOMPARE(pasted.at(0).target().ownerId, std::string { "device-1" });

    editorService.undo();
    QVERIFY(automationService->automationsByColumn(1, 0, 0).parameter.empty());
    editorService.redo();
    QCOMPARE(automationService->automationsByColumn(1, 0, 0).parameter.size(), size_t { 1 });
}

void EditorServiceTest::test_columnCut_withParameterAutomations_shouldRemoveThem()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);

    QVERIFY(editorService.requestPosition({ 0, 0, 0, 0, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    addCutoffSweep(*automationService, 0, 0, 0, 0, 8);

    editorService.requestColumnCut();
    QVERIFY(automationService->automationsByColumn(0, 0, 0).parameter.empty());

    editorService.undo();
    QCOMPARE(automationService->automationsByColumn(0, 0, 0).parameter.size(), size_t { 1 });
}

void EditorServiceTest::test_selectionPaste_withParameterAutomations_shouldReplaceOverlappingOnes()
{
    auto selectionService = std::make_shared<SelectionService>();
    EditorService editorService { selectionService, std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    editorService.setAutomationService(automationService);

    QVERIFY(editorService.requestPosition({ 0, 0, 0, 0, 0 }));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    addCutoffSweep(*automationService, 0, 0, 0, 0, 3);
    // Lies under where the copy will land
    addCutoffSweep(*automationService, 0, 0, 0, 10, 12);

    selectionService->requestSelectionStart(0, 0, 0, 0);
    selectionService->requestSelectionEnd(0, 0, 0, 3);
    editorService.requestSelectionCopy();
    QVERIFY(editorService.requestPosition({ 0, 0, 0, 8, 0 }));
    editorService.requestSelectionPaste();

    // The copy runs over lines 8..11 and the one it overlapped is gone
    const auto automations = automationService->automationsByColumn(0, 0, 0).parameter;
    QCOMPARE(automations.size(), size_t { 2 });
    QVERIFY(std::ranges::any_of(automations, [](auto && automation) { return automation.interpolation().line0 == 8 && automation.interpolation().line1 == 11; }));
    QVERIFY(std::ranges::none_of(automations, [](auto && automation) { return automation.interpolation().line0 == 10; }));

    editorService.undo();
    const auto restored = automationService->automationsByColumn(0, 0, 0).parameter;
    QCOMPARE(restored.size(), size_t { 2 });
    QVERIFY(std::ranges::any_of(restored, [](auto && automation) { return automation.interpolation().line0 == 10; }));
}

void EditorServiceTest::test_patternCutPaste_equalSizes_shouldCopyPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 0, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestPatternCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 513);
    editorService.setCurrentPattern(1);
    editorService.requestPatternPaste();

    QCOMPARE(noteDataChangedSpy.count(), 1025);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    const Position targetPosition = { 1, 0, 0, 0, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
}

void EditorServiceTest::test_patternCutPaste_shorterTarget_shouldCopyPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 0, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestPatternCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 513);
    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(32);
    editorService.requestPatternPaste();

    QCOMPARE(editorService.currentLineCount(), 64);
    QCOMPARE(noteDataChangedSpy.count(), 1025);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    const Position targetPosition = { 1, 0, 0, 0, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
}

void EditorServiceTest::test_patternCopyPaste_equalSizes_shouldCopyPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 0, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestPatternCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    editorService.requestPatternPaste();

    QCOMPARE(noteDataChangedSpy.count(), 513);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    const Position targetPosition = { 1, 0, 0, 0, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
}

void EditorServiceTest::test_patternCopyPaste_trackDeleted_shouldCopyPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 0, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);
    QVERIFY(editorService.requestPosition({ 0, 1, 0, 0, 0 }));
    editorService.requestTrackDeletion();

    editorService.setIsModified(false);
    editorService.requestPatternCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    editorService.requestPatternPaste();

    QCOMPARE(noteDataChangedSpy.count(), 449);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    const Position targetPosition = { 1, 0, 0, 0, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
}

void EditorServiceTest::test_patternCopyPaste_shorterTarget_shouldCopyPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 0, 0, 0, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    editorService.requestPatternCopy();
    QVERIFY(!editorService.isModified());
    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(32);
    editorService.requestPatternPaste();

    QCOMPARE(editorService.currentLineCount(), 64);
    QCOMPARE(noteDataChangedSpy.count(), 513);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    const Position targetPosition = { 1, 0, 0, 0, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(targetPosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(targetPosition), "064");
}

void EditorServiceTest::test_selectionCutPaste_shouldCopySelection()
{
    const auto selectionService = std::make_shared<SelectionService>();
    const auto settingsService = std::make_shared<SettingsService>();
    EditorService editorService { selectionService, settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 8, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    selectionService->requestSelectionStart(0, 1, 0, 4);
    selectionService->requestSelectionEnd(0, 1, 0, 12);
    editorService.requestSelectionCut();
    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 10);
    const Position targetPosition = { 0, 2, 0, 16, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestSelectionPaste();

    QCOMPARE(noteDataChangedSpy.count(), 19);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), editorService.noDataString());
    const Position pastedNotePosition = { 0, 2, 0, targetPosition.line + sourcePosition.line - selectionService->selectedPositions().at(0).line, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(pastedNotePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(pastedNotePosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(pastedNotePosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(pastedNotePosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_selectionCopyPaste_shouldCopySelection()
{
    const auto selectionService = std::make_shared<SelectionService>();
    const auto settingsService = std::make_shared<SettingsService>();
    EditorService editorService { selectionService, settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    const Position sourcePosition = { 0, 1, 0, 8, 0 };
    QVERIFY(editorService.requestPosition(sourcePosition));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 1);

    editorService.setIsModified(false);
    selectionService->requestSelectionStart(0, 1, 0, 4);
    selectionService->requestSelectionEnd(0, 1, 0, 12);
    editorService.requestSelectionCopy();
    QVERIFY(!editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 1);
    const Position targetPosition = { 0, 2, 0, 16, 0 };
    QVERIFY(editorService.requestPosition(targetPosition));
    editorService.requestSelectionPaste();

    QCOMPARE(noteDataChangedSpy.count(), 10);
    QCOMPARE(editorService.displayNoteAtPosition(sourcePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(sourcePosition), "064");
    const Position pastedNotePosition = { 0, 2, 0, targetPosition.line + sourcePosition.line - selectionService->selectedPositions().at(0).line, 0 };
    QCOMPARE(editorService.displayNoteAtPosition(pastedNotePosition), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(pastedNotePosition), "064");
    QCOMPARE(editorService.song()->noteDataAtPosition(pastedNotePosition)->column(), targetPosition.column);
    QCOMPARE(editorService.song()->noteDataAtPosition(pastedNotePosition)->track(), targetPosition.track);
}

void EditorServiceTest::test_requestCursorLeft_shouldWrapCorrectly()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestPosition({ 0, 0, 0, 0, 0 });
    editorService.requestCursorLeft();

    QCOMPARE(editorService.position().track, editorService.trackIndices().back());
}

void EditorServiceTest::test_requestDigitSetAtCurrentPosition_velocity_shouldChangeVelocity()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.isModified());

    editorService.requestCursorRight();
    QVERIFY(!editorService.requestDigitSetAtCurrentPosition(4)); // 464 not possible
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(1)); // 164 not possible => 127
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "127");
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(0)); // 027 possible
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "027");

    editorService.requestCursorRight();
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(6));
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "067");
    editorService.requestCursorRight();
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(8));
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "068");

    editorService.requestCursorLeft();
    editorService.requestCursorLeft();
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(1)); // 168 not possible => 127
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "127");

    editorService.requestCursorRight();
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(0));

    editorService.requestCursorRight();
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(0));
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "100");

    editorService.requestCursorLeft();
    QVERIFY(editorService.requestDigitSetAtCurrentPosition(5)); // 150 not possible => 050
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "050");
}

void EditorServiceTest::test_velocity_input_hundreds_digit_shouldSetVelocity()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));

    // Move to Hundreds digit of velocity (LineColumn 1)
    editorService.requestCursorRight();

    // Helper to set velocity and try input '1'
    auto checkInput = [&](uint8_t startVelocity, QString expectedDisplay) {
        // Reset to start velocity using note on
        editorService.requestCursorLeft(); // Back to note column
        editorService.requestNoteOnAtCurrentPosition(1, 3, startVelocity);
        editorService.requestCursorRight(); // Back to velocity hundreds

        QVERIFY(editorService.requestDigitSetAtCurrentPosition(1));
        QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), expectedDisplay);
    };

    checkInput(0, "100");
    checkInput(27, "127");
    checkInput(28, "127");
    checkInput(50, "127");
    checkInput(99, "127");
    checkInput(100, "100");
    checkInput(127, "127");
}

void EditorServiceTest::test_requestHorizontalScrollPositionChange_shouldChangePosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy horizontalScrollChangeSpy(&editorService, &EditorService::horizontalScrollChanged);
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };

    editorService.requestHorizontalScrollBarPositionChange(0);
    QCOMPARE(editorService.horizontalScrollPosition(), 0);
    QVERIFY(editorService.isColumnVisible(0, 0));

    editorService.requestHorizontalScrollBarPositionChange(0.5);
    QCOMPARE(editorService.horizontalScrollPosition(), 2);
    QVERIFY(!editorService.isColumnVisible(0, 0));

    editorService.requestNewColumn(0);
    QCOMPARE(positionChangedSpy.count(), 2);
    editorService.requestHorizontalScrollBarPositionChange(0.5); // Not the exact threshold, but "enough"

    QCOMPARE(editorService.horizontalScrollPosition(), 3);
    QCOMPARE(horizontalScrollChangeSpy.count(), 2);
    QCOMPARE(positionChangedSpy.count(), 3);
}

void EditorServiceTest::test_requestNewColumn_shouldAddNewColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy columnAddedSpy { &editorService, &EditorService::columnAdded };
    QSignalSpy scrollBarSizeChangedSpy { &editorService, &EditorService::scrollBarHandleSizeChanged };
    QSignalSpy scrollBarStepSizeChangedSpy { &editorService, &EditorService::scrollBarStepSizeChanged };

    editorService.requestNewColumn(0);

    QVERIFY(editorService.isModified());
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(columnAddedSpy.count(), 1);
    QCOMPARE(scrollBarSizeChangedSpy.count(), 1);
    QCOMPARE(scrollBarStepSizeChangedSpy.count(), 1);
    QCOMPARE(editorService.columnCount(0), 2);
}

void EditorServiceTest::test_requestColumnDeletion_shouldDeleteColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QSignalSpy columnDeletedSpy { &editorService, &EditorService::columnDeleted };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy scrollBarSizeChangedSpy { &editorService, &EditorService::scrollBarHandleSizeChanged };
    QSignalSpy scrollBarStepSizeChangedSpy { &editorService, &EditorService::scrollBarStepSizeChanged };

    editorService.requestNewColumn(0);
    QCOMPARE(editorService.columnCount(0), 2);
    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    QCOMPARE(scrollBarSizeChangedSpy.count(), 1);

    editorService.requestColumnDeletion(0);

    QVERIFY(editorService.isModified());
    QCOMPARE(columnDeletedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 3);
    QCOMPARE(editorService.position().column, 0);
    QCOMPARE(scrollBarSizeChangedSpy.count(), 2);
    QCOMPARE(scrollBarStepSizeChangedSpy.count(), 2);
    QCOMPARE(editorService.columnCount(0), 1);
}

void EditorServiceTest::test_requestCurrentColumnDeletion_middleColumn_shouldKeepIndicesOfRemainingColumns()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    editorService.requestNewColumn(0);
    QSignalSpy columnDeletedSpy { &editorService, &EditorService::columnDeleted };

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    editorService.requestCurrentColumnDeletion();

    QCOMPARE(columnDeletedSpy.count(), 1);
    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 0, 2 }));
    // The cursor was on the deleted column, so it falls back to the last one
    QCOMPARE(editorService.position().column, 2);
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_requestCurrentColumnDeletion_onlyColumn_shouldFail()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QSignalSpy columnDeletedSpy { &editorService, &EditorService::columnDeleted };
    QSignalSpy statusTextSpy { &editorService, &EditorService::statusTextRequested };

    editorService.requestCurrentColumnDeletion();

    QCOMPARE(columnDeletedSpy.count(), 0);
    QCOMPARE(statusTextSpy.count(), 1);
    QCOMPARE(editorService.columnCount(0), 1);
}

void EditorServiceTest::test_requestNewColumnToLeft_shouldInsertColumnBeforeCursorColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    QSignalSpy columnAddedSpy { &editorService, &EditorService::columnAdded };

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    editorService.requestNewColumnToLeft();

    QCOMPARE(columnAddedSpy.count(), 1);
    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 0, 2, 1 }));
    // The cursor stays on the column it was on, which is now the rightmost one
    QCOMPARE(editorService.position().column, 1);
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_requestNewColumnToRight_shouldInsertColumnAfterCursorColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    QSignalSpy columnAddedSpy { &editorService, &EditorService::columnAdded };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    editorService.requestNewColumnToRight();

    QCOMPARE(columnAddedSpy.count(), 1);
    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 0, 2, 1 }));
    QCOMPARE(editorService.position().column, 0);
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_requestNewColumnToLeft_shouldAddColumnToEveryPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.setCurrentPattern(1);
    editorService.setCurrentPattern(0);

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    editorService.requestNewColumnToLeft();

    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 1, 0 }));
    editorService.setCurrentPattern(1);
    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 1, 0 }));
}

void EditorServiceTest::test_requestColumnMoveLeft_shouldChangeOrderButKeepCursorOnColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    QSignalSpy columnMovedSpy { &editorService, &EditorService::columnMoved };

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    editorService.requestColumnMoveLeft();

    QCOMPARE(columnMovedSpy.count(), 1);
    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 1, 0 }));
    // The cursor stays on the column it moved, which is now the leftmost one
    QCOMPARE(editorService.position().column, 1);
    QCOMPARE(editorService.columnPositionByIndex(0, 1), 0);
}

void EditorServiceTest::test_requestColumnMoveRight_lastColumn_shouldWrapToFirst()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    editorService.requestNewColumn(0);
    QSignalSpy columnMovedSpy { &editorService, &EditorService::columnMoved };

    QVERIFY(editorService.requestPosition(0, 0, 2, 0, 0));
    editorService.requestColumnMoveRight();

    QCOMPARE(columnMovedSpy.count(), 1);
    QCOMPARE(editorService.columnIndices(0), EditorService::ColumnIndexList({ 2, 0, 1 }));
    QCOMPARE(editorService.position().column, 2);
}

void EditorServiceTest::test_requestTrackMoveLeft_shouldChangeOrderButKeepCursorOnTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto trackIndices = editorService.trackIndices();
    QSignalSpy trackMovedSpy { &editorService, &EditorService::trackMoved };

    QVERIFY(editorService.requestPosition(0, trackIndices.at(1), 0, 0, 0));
    editorService.requestTrackMoveLeft();

    QCOMPARE(trackMovedSpy.count(), 1);
    QCOMPARE(editorService.trackIndices().at(0), trackIndices.at(1));
    // The cursor stays on the track it moved
    QCOMPARE(editorService.position().track, trackIndices.at(1));
    QCOMPARE(editorService.trackPositionByIndex(trackIndices.at(1)), 0);
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_requestTrackMoveRight_lastTrack_shouldWrapToFirst()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto trackIndices = editorService.trackIndices();
    QSignalSpy trackMovedSpy { &editorService, &EditorService::trackMoved };

    QVERIFY(editorService.requestPosition(0, trackIndices.back(), 0, 0, 0));
    editorService.requestTrackMoveRight();

    QCOMPARE(trackMovedSpy.count(), 1);
    QCOMPARE(editorService.trackIndices().at(0), trackIndices.back());
    QCOMPARE(editorService.position().track, trackIndices.back());
}

void EditorServiceTest::test_cursorNavigation_columnDeleted_shouldSkipDeletedColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    editorService.requestNewColumn(0);
    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    editorService.requestCurrentColumnDeletion();

    // Columns 0 and 2 are left, so moving right off column 0 has to land on column 2
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    editorService.requestColumnRight(false);
    QCOMPARE(editorService.position().column, 2);

    editorService.requestColumnLeft();
    QCOMPARE(editorService.position().column, 0);
}

void EditorServiceTest::test_columnPositionInUnits_columnMoved_shouldFollowOrder()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    QCOMPARE(editorService.onScreenColumnPositionInUnits(0, 1), 1);

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    editorService.requestColumnMoveLeft();

    // The column keeps its index but is drawn in its new place
    QCOMPARE(editorService.onScreenColumnPositionInUnits(0, 1), 0);
    QCOMPARE(editorService.onScreenColumnPositionInUnits(0, 0), 1);
}

void EditorServiceTest::test_requestNewTrackToRight_shouldAddNewTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto initialTrackCount = editorService.trackCount();
    QVERIFY(editorService.requestPosition(0, 1, 0, 0, 0));
    QSignalSpy trackAddedSpy { &editorService, &EditorService::trackAdded };
    editorService.requestNewTrackToRight();

    const auto newIndex = initialTrackCount;
    QCOMPARE(editorService.trackCount(), initialTrackCount + 1);
    QCOMPARE(editorService.trackName(newIndex), "Track " + QString::number(newIndex + 1));
    QCOMPARE(editorService.trackPositionByIndex(newIndex), 2);
    QCOMPARE(editorService.trackIndexByPosition(2), newIndex);
    QCOMPARE(trackAddedSpy.count(), 1);
    QCOMPARE(trackAddedSpy.at(0).at(0).toUInt(), newIndex);

    editorService.requestNewColumn(newIndex);
    QCOMPARE(editorService.columnCount(newIndex), 2);

    QVERIFY(editorService.requestPosition(0, newIndex, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    editorService.requestColumnTranspose(1);
    editorService.requestTrackTranspose(1);
    const auto noteAndVelocity = editorService.displayNoteAndVelocityAtPosition(0, newIndex, 1, 0);
    QCOMPARE(noteAndVelocity.at(0), "D-3");
    QCOMPARE(noteAndVelocity.at(1), "064");

    editorService.requestColumnDeletion(newIndex);
    QCOMPARE(editorService.columnCount(newIndex), 1);

    editorService.initialize();
    QCOMPARE(editorService.trackCount(), initialTrackCount);
}

void EditorServiceTest::test_requestNewTrackToLeft_shouldAddNewTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto initialTrackCount = editorService.trackCount();
    QVERIFY(editorService.requestPosition(0, 1, 0, 0, 0));
    QSignalSpy trackAddedSpy { &editorService, &EditorService::trackAdded };
    editorService.requestNewTrackToLeft();

    const auto newIndex = initialTrackCount;
    QCOMPARE(editorService.trackCount(), initialTrackCount + 1);
    QCOMPARE(editorService.trackName(newIndex), "Track " + QString::number(newIndex + 1));
    QCOMPARE(editorService.trackPositionByIndex(newIndex), 1);
    QCOMPARE(editorService.trackIndexByPosition(1), newIndex);
    QCOMPARE(trackAddedSpy.count(), 1);
    QCOMPARE(trackAddedSpy.at(0).at(0).toUInt(), newIndex);

    editorService.requestNewColumn(newIndex);
    QCOMPARE(editorService.columnCount(newIndex), 2);

    QVERIFY(editorService.requestPosition(0, newIndex, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    editorService.requestColumnTranspose(1);
    editorService.requestTrackTranspose(1);
    const auto noteAndVelocity = editorService.displayNoteAndVelocityAtPosition(0, newIndex, 1, 0);
    QCOMPARE(noteAndVelocity.at(0), "D-3");
    QCOMPARE(noteAndVelocity.at(1), "064");

    editorService.requestColumnDeletion(newIndex);
    QCOMPARE(editorService.columnCount(newIndex), 1);

    editorService.initialize();
    QCOMPARE(editorService.trackCount(), initialTrackCount);
}

void EditorServiceTest::test_requestNewTrackToLeft_firstTrack_shouldAddNewTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto initialTrackCount = editorService.trackCount();
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QSignalSpy trackAddedSpy { &editorService, &EditorService::trackAdded };
    editorService.requestNewTrackToLeft();

    const auto newIndex = initialTrackCount;
    QCOMPARE(editorService.trackCount(), initialTrackCount + 1);
    QCOMPARE(editorService.trackName(newIndex), "Track " + QString::number(newIndex + 1));
    QCOMPARE(editorService.trackPositionByIndex(newIndex), 0);
    QCOMPARE(editorService.trackIndexByPosition(0), newIndex);
    QCOMPARE(trackAddedSpy.count(), 1);
    QCOMPARE(trackAddedSpy.at(0).at(0).toUInt(), newIndex);

    editorService.initialize();
    QCOMPARE(editorService.trackCount(), initialTrackCount);
}

void EditorServiceTest::test_requestTrackDeletion_firstTrack_shouldDeleteTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto initialTrackCount = editorService.trackCount();
    QSignalSpy trackDeletedSpy { &editorService, &EditorService::trackDeleted };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy scrollBarSizeChangedSpy { &editorService, &EditorService::scrollBarHandleSizeChanged };
    QSignalSpy scrollBarStepSizeChangedSpy { &editorService, &EditorService::scrollBarStepSizeChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    editorService.requestTrackDeletion();

    QCOMPARE(editorService.trackCount(), initialTrackCount - 1);
    QVERIFY(editorService.isModified());
    QCOMPARE(trackDeletedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(editorService.position().track, editorService.trackIndices().at(0));
    QCOMPARE(editorService.position().column, 0);
    QCOMPARE(editorService.position().lineColumn, 0);
    QCOMPARE(scrollBarSizeChangedSpy.count(), 1);
    QCOMPARE(scrollBarStepSizeChangedSpy.count(), 1);
}

void EditorServiceTest::test_requestTrackDeletion_lastTrack_shouldDeleteTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto initialTrackCount = editorService.trackCount();
    QSignalSpy trackDeletedSpy { &editorService, &EditorService::trackDeleted };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy scrollBarSizeChangedSpy { &editorService, &EditorService::scrollBarHandleSizeChanged };
    QSignalSpy scrollBarStepSizeChangedSpy { &editorService, &EditorService::scrollBarStepSizeChanged };

    QVERIFY(editorService.requestPosition(0, editorService.trackCount() - 1, 0, 0, 0));
    editorService.requestTrackDeletion();

    QCOMPARE(editorService.trackCount(), initialTrackCount - 1);
    QVERIFY(editorService.isModified());
    QCOMPARE(trackDeletedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(editorService.position().track, editorService.trackIndices().at(initialTrackCount - 2));
    QCOMPARE(editorService.position().column, 0);
    QCOMPARE(editorService.position().lineColumn, 0);
    QCOMPARE(scrollBarSizeChangedSpy.count(), 1);
    QCOMPARE(scrollBarStepSizeChangedSpy.count(), 1);
}

void EditorServiceTest::test_requestTrackDeletion_fewVisibleUnits_shouldKeepMinimumTrackCount()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto initialTrackCount = editorService.trackCount();
    QVERIFY(initialTrackCount > Constants::minTrackCount());

    // How many tracks happen to fit on screen must not decide how many the song may have
    editorService.setVisibleUnitCount(Constants::minVisibleUnitCount());

    QVERIFY(editorService.requestPosition(0, editorService.trackIndices().at(0), 0, 0, 0));
    while (editorService.trackCount() > Constants::minTrackCount()) {
        editorService.requestTrackDeletion(); // Moves the cursor to a remaining track itself
    }

    QSignalSpy trackDeletedSpy { &editorService, &EditorService::trackDeleted };
    editorService.requestTrackDeletion();

    QCOMPARE(editorService.trackCount(), Constants::minTrackCount());
    QCOMPARE(trackDeletedSpy.count(), 0);
}

void EditorServiceTest::test_setVisibleUnitCount_belowMinimum_shouldClampToMinimum()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QCOMPARE(editorService.visibleUnitCount(), Constants::defaultVisibleUnitCount());

    editorService.setVisibleUnitCount(0);

    QCOMPARE(editorService.visibleUnitCount(), Constants::minVisibleUnitCount());
}

void EditorServiceTest::test_setVisibleUnitCount_aboveTheDefault_shouldBeAccepted()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    // A wide editor fits more columns than the six a fixed one shows, so nothing here may cap it.
    // What the editor is willing to show is the caller's business: it stops at what the song has.
    const auto wanted = Constants::defaultVisibleUnitCount() + 6;
    editorService.setVisibleUnitCount(wanted);

    QCOMPARE(editorService.visibleUnitCount(), wanted);
}

void EditorServiceTest::test_setVisibleUnitCount_shouldUpdateScrollBarAndLayout()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy horizontalScrollChangedSpy { &editorService, &EditorService::horizontalScrollChanged };
    QSignalSpy scrollBarSizeChangedSpy { &editorService, &EditorService::scrollBarHandleSizeChanged };
    QSignalSpy scrollBarStepSizeChangedSpy { &editorService, &EditorService::scrollBarStepSizeChanged };

    editorService.setVisibleUnitCount(4);

    QCOMPARE(editorService.visibleUnitCount(), 4);
    QCOMPARE(horizontalScrollChangedSpy.count(), 1);
    QCOMPARE(scrollBarSizeChangedSpy.count(), 1);
    QCOMPARE(scrollBarStepSizeChangedSpy.count(), 1);

    editorService.setVisibleUnitCount(4); // Same count, nothing to do

    QCOMPARE(horizontalScrollChangedSpy.count(), 1);
    QCOMPARE(scrollBarSizeChangedSpy.count(), 1);
}

void EditorServiceTest::test_setVisibleUnitCount_allUnitsVisible_shouldResetScrollPosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestHorizontalScrollBarPositionChange(1);
    QVERIFY(editorService.horizontalScrollPosition() > 0);

    editorService.setVisibleUnitCount(editorService.totalUnitCount());

    QCOMPARE(editorService.horizontalScrollPosition(), 0);
}

void EditorServiceTest::test_scrollBarStepSize_allUnitsVisible_shouldNotDivideByZero()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setVisibleUnitCount(editorService.totalUnitCount());

    QCOMPARE(editorService.scrollBarStepSize(), 1.0);
    QCOMPARE(editorService.scrollBarHandleSize(), 1.0);
}

void EditorServiceTest::test_requestNoteDeletionAtCurrentPosition_shouldDeleteNoteData()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    editorService.setIsModified(false);
    editorService.requestNoteDeletionAtCurrentPosition(false);

    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 2);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 4), editorService.noDataString());
}

void EditorServiceTest::test_requestNoteDeletionAtCurrentPosition_shouldDeleteNoteData_shouldShiftNotes()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    QVERIFY(editorService.requestPosition(0, 0, 0, 10, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    editorService.setIsModified(false);
    QVERIFY(editorService.requestPosition(0, 0, 0, 10, 0));
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    editorService.requestNoteDeletionAtCurrentPosition(true);

    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 56);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(editorService.position().line, 9);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 9), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 9), "064");
}

void EditorServiceTest::test_requestNoteInsertionAtCurrentPosition_shouldInsertNoteData()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorService.requestPosition(0, 0, 0, 10, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 0, 11, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(2, 3, 65));
    QCOMPARE(editorService.duration(), "00:00:04.000");

    editorService.setIsModified(false);
    QVERIFY(editorService.requestPosition(0, 0, 0, 10, 0));
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    editorService.requestNoteInsertionAtCurrentPosition();

    QVERIFY(editorService.isModified());
    QCOMPARE(noteDataChangedSpy.count(), 54);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 10), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 10), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 11), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 11), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 12), "C#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 12), "065");
    QCOMPARE(editorService.duration(), "00:00:04.000");
}

void EditorServiceTest::test_requestNoteOnAtCurrentPosition_shouldChangeNoteData()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.isModified());

    QCOMPARE(noteDataChangedSpy.count(), 1);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "064");

    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 88));
    QCOMPARE(noteDataChangedSpy.count(), 2);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "D-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "088");

    editorService.requestScroll(4);
    editorService.requestNoteOnAtCurrentPosition(2, 4, 72);
    QCOMPARE(noteDataChangedSpy.count(), 3);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "C#4");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 4), "072");
}

void EditorServiceTest::test_requestNoteOnAtCurrentPosition_notOnNoteColumn_shouldNotChangeNoteData()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 1));
    QVERIFY(!editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QCOMPARE(noteDataChangedSpy.count(), 0);
    QVERIFY(!editorService.isModified());

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), editorService.noDataString());
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), editorService.noDataString());
}

void EditorServiceTest::test_requestNoteOffAtColumnFirstLine_shouldAddNoteOff()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    editorService.requestPosition(0, 0, 0, 4, 0); // Move to line 4
    editorService.requestNoteOffAtColumnFirstLine();

    QCOMPARE(noteDataChangedSpy.count(), 1);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), editorService.noDataString());
    QVERIFY(editorService.isModified());

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), editorService.noDataString());
}

namespace {

void putNoteOn(EditorService & editorService, quint64 line)
{
    QVERIFY(editorService.requestPosition(0, 0, 0, line, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
}

void putNoteOff(EditorService & editorService, quint64 line)
{
    QVERIFY(editorService.requestPosition(0, 0, 0, line, 0));
    QVERIFY(editorService.requestNoteOffAtCurrentPosition());
}

} // namespace

void EditorServiceTest::test_requestNoteMove_right_shouldMoveNoteAndItsNoteOff()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 4);

    QVERIFY(editorService.requestNoteMove(0, 0, 0, 0, 2, 0));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 2), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 2), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 6), "OFF");

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 2), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 6), editorService.noDataString());
}

void EditorServiceTest::test_requestNoteMove_up_shouldTranspose()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 4);

    QVERIFY(editorService.requestNoteMove(0, 0, 0, 0, 0, 2));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "D-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QVERIFY(!editorService.requestNoteMove(0, 0, 0, 0, 0, 127));
}

void EditorServiceTest::test_requestNoteMove_ontoAnotherEvent_shouldFail()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOn(editorService, 4);

    QVERIFY(!editorService.requestNoteMove(0, 0, 0, 0, 4, 0));
    QVERIFY(!editorService.requestNoteMove(0, 0, 0, 0, -1, 0));
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "C-3");
}

void EditorServiceTest::test_requestNoteMove_legato_shouldKeepPreviousNoteLength()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOn(editorService, 4);
    putNoteOn(editorService, 8);

    // The note at 4 lasts to 8: moved to 6 it still lasts 4 lines, but the next note cuts it at 8
    QVERIFY(editorService.requestNoteMove(0, 0, 0, 4, 2, 0));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 6), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 8), "C-3");

    // Moved back before where it was, it keeps its length with a note-off of its own
    QVERIFY(editorService.requestNoteMove(0, 0, 0, 6, -5, 0));
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 1), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 3), "OFF");
}

void EditorServiceTest::test_requestNoteLength_shorter_shouldAddNoteOff()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOn(editorService, 8);

    QVERIFY(editorService.requestNoteLength(0, 0, 0, 0, 3));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 3), "OFF");
    QVERIFY(!editorService.requestNoteLength(0, 0, 0, 0, 3));

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 3), editorService.noDataString());
}

void EditorServiceTest::test_requestNoteLength_pastNextNote_shouldEndAtNextNote()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 2);
    putNoteOn(editorService, 8);

    QVERIFY(editorService.requestNoteLength(0, 0, 0, 0, 20));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 2), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 8), "C-3");
    for (quint64 line = 1; line < 8; line++) {
        QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, line), editorService.noDataString());
    }
}

void EditorServiceTest::test_requestNoteDelete_withNoteOff_shouldDeleteBoth()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 4);

    QVERIFY(editorService.requestNoteDelete(0, 0, 0, 0));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), editorService.noDataString());
    QVERIFY(!editorService.requestNoteDelete(0, 0, 0, 0));

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
}

void EditorServiceTest::test_requestNoteDelete_legato_shouldKeepPreviousNoteLength()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOn(editorService, 4);
    putNoteOn(editorService, 8);

    QVERIFY(editorService.requestNoteDelete(0, 0, 0, 4));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 8), "C-3");
}

namespace {

Position noteAt(quint64 line, quint64 column = 0)
{
    Position position;
    position.column = column;
    position.line = line;
    return position;
}

} // namespace

void EditorServiceTest::test_requestNotesDelete_legatoRun_shouldLeaveNoStrayNoteOff()
{
    // The first note keeps its length; the deleted ones leave a single note-off, not one each
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOn(editorService, 4);
    putNoteOn(editorService, 8);

    QVERIFY(editorService.requestNotesDelete({ noteAt(8), noteAt(4) }));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 8), editorService.noDataString());
}

void EditorServiceTest::test_requestNotesDelete_twoColumns_shouldBeOneUndoStep()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.requestNewColumn(0);
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 2);
    QVERIFY(editorService.requestPosition(0, 0, 1, 4, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    QVERIFY(editorService.requestNotesDelete({ noteAt(0), noteAt(4, 1) }));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 2), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 4), editorService.noDataString());

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 2), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 4), "C-3");
}

void EditorServiceTest::test_requestNotesDelete_noNotes_shouldChangeNothing()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 4);
    editorService.setIsModified(false);

    QVERIFY(!editorService.requestNotesDelete({ noteAt(1), noteAt(4) }));
    QVERIFY(!editorService.requestNotesDelete({}));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QVERIFY(!editorService.isModified());
}

void EditorServiceTest::test_requestNotesTranspose_shouldTransposeEveryNote()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    putNoteOff(editorService, 4);
    putNoteOn(editorService, 8);
    putNoteOn(editorService, 12);

    QVERIFY(editorService.requestNotesTranspose({ noteAt(0), noteAt(8) }, 13));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C#4");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 8), "C#4");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 12), "C-3");

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 8), "C-3");
}

void EditorServiceTest::test_requestNotesTranspose_outOfRange_shouldChangeNothing()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    putNoteOn(editorService, 0);
    QVERIFY(editorService.requestPosition(0, 0, 0, 4, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 9, 64));

    QVERIFY(!editorService.requestNotesTranspose({ noteAt(0), noteAt(4) }, 24));

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 4), "C-9");
}

void EditorServiceTest::test_requestNoteOffAtTrackFirstLine_shouldAddNoteOff()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    editorService.requestNewColumn(0); // Track 0 now has 2 columns
    QCOMPARE(static_cast<int>(editorService.columnCount(0)), 2);

    editorService.requestPosition(0, 0, 0, 5, 0); // Move to line 5
    editorService.requestNoteOffAtTrackFirstLine();

    QCOMPARE(noteDataChangedSpy.count(), 2);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "OFF");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "OFF");
    QVERIFY(editorService.isModified());

    editorService.undo();
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), editorService.noDataString());
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), editorService.noDataString());
}

void EditorServiceTest::test_requestNoteOffAtPatternFirstLine_shouldAddNoteOff()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    const auto numTracks = editorService.trackCount();
    editorService.requestPosition(0, 1, 0, 2, 0); // Track 1, Line 2
    editorService.requestNoteOffAtPatternFirstLine();

    QCOMPARE(noteDataChangedSpy.count(), static_cast<int>(numTracks));
    for (quint64 trk = 0; trk < numTracks; trk++) {
        QCOMPARE(editorService.displayNoteAtPosition(0, trk, 0, 0), "OFF");
    }
    QVERIFY(editorService.isModified());

    editorService.undo();
    for (quint64 trk = 0; trk < numTracks; trk++) {
        QCOMPARE(editorService.displayNoteAtPosition(0, trk, 0, 0), editorService.noDataString());
    }
}

void EditorServiceTest::test_requestColumnTranspose_shouldTransposeColumn()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    editorService.requestNewColumn(0);
    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 64));

    editorService.requestColumnTranspose(1);

    QCOMPARE(noteDataChangedSpy.count(), 3);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "D#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 0), "064");
}

void EditorServiceTest::test_requestTrackTranspose_shouldTransposeTrack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    editorService.requestNewColumn(0);
    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 64));

    editorService.requestTrackTranspose(1);

    QCOMPARE(noteDataChangedSpy.count(), 4);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "D#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 0), "064");
}

void EditorServiceTest::test_requestTrackTransposeAllPatterns_shouldTransposeTrackInEveryPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64)); // C-3 on track 0
    QVERIFY(editorService.requestPosition(0, 1, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64)); // C-3 on track 1, must not move

    editorService.setCurrentPattern(1);
    QVERIFY(editorService.requestPosition(1, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 64)); // D-3 on track 0

    // Asked from pattern 1, so pattern 0 moving is the whole point of the scope.
    editorService.requestTrackTransposeAllPatterns(1);

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C#3");
    QCOMPARE(editorService.displayNoteAtPosition(1, 0, 0, 0), "D#3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 1, 0, 0), "C-3");
}

void EditorServiceTest::test_requestColumnTransposeAllPatterns_shouldTransposeColumnInEveryPattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.requestNewColumn(0);

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64)); // C-3 on column 1
    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64)); // C-3 on column 0, must not move

    editorService.setCurrentPattern(1);
    QVERIFY(editorService.requestPosition(1, 0, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 64)); // D-3 on column 1

    editorService.requestColumnTransposeAllPatterns(1);

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "C#3");
    QCOMPARE(editorService.displayNoteAtPosition(1, 0, 1, 0), "D#3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
}

namespace {

//! Closed hats on lines 0 and 2 and an open hat on line 1, in the first column of the first track
EditorService::ColumnSplitRequest writeHatsAndOpenHatSplit(EditorService & editorService)
{
    editorService.requestPosition(0, 0, 0, 0, 0);
    editorService.requestNoteOnAtCurrentPosition(7, 3, 64); // F#3
    editorService.requestPosition(0, 0, 0, 1, 0);
    editorService.requestNoteOnAtCurrentPosition(11, 3, 64); // A#3
    editorService.requestPosition(0, 0, 0, 2, 0);
    editorService.requestNoteOnAtCurrentPosition(7, 3, 64);
    EditorService::ColumnSplitRequest request;
    request.noteGroups = { { 46 } };
    request.sourceColumnName = "Closed Hat";
    request.newColumnNames = { "Open Hat" };
    return request;
}

} // namespace

void EditorServiceTest::test_requestColumnSplitByNote_shouldAddNamedColumnAndMoveNotes()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto request = writeHatsAndOpenHatSplit(editorService);
    QSignalSpy columnAddedSpy { &editorService, &EditorService::columnAdded };

    QVERIFY(editorService.requestColumnSplitByNote(request));

    QCOMPARE(columnAddedSpy.count(), 1);
    QCOMPARE(editorService.columnCount(0), 2);
    QCOMPARE(editorService.columnName(0, 0), "Closed Hat");
    QCOMPARE(editorService.columnName(0, 1), "Open Hat");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 1), "A#3");
    QVERIFY(editorService.displayNoteAtPosition(0, 0, 0, 1) != "A#3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "F#3");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 2), "F#3");
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_requestColumnSplitByNote_undo_shouldMoveNotesBack()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorService.requestColumnSplitByNote(writeHatsAndOpenHatSplit(editorService)));

    editorService.undo();

    // The column stays, as no change to the columns is undone, but the notes are back
    QCOMPARE(editorService.columnCount(0), 2);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 1), "A#3");
    QVERIFY(editorService.displayNoteAtPosition(0, 0, 1, 1) != "A#3");
}

void EditorServiceTest::test_requestPatternTranspose_shouldTransposePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 1, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 64));

    editorService.requestPatternTranspose(1);

    QCOMPARE(noteDataChangedSpy.count(), 4);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 1, 0, 0), "D#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 1, 0, 0), "064");
}

void EditorServiceTest::test_requestSongTranspose_shouldTransposeSong()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64)); // C-3

    editorService.setCurrentPattern(1);
    QVERIFY(editorService.requestPosition(1, 1, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(3, 3, 64)); // D-3

    editorService.requestSongTranspose(1);

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C#3");
    QCOMPARE(editorService.displayNoteAtPosition(1, 1, 0, 0), "D#3");
}

void EditorServiceTest::test_requestSelectionTranspose_shouldTransposeSelection()
{
    const auto selectionService = std::make_shared<SelectionService>();
    const auto settingsService = std::make_shared<SettingsService>();
    EditorService editorService { selectionService, settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    editorService.requestNewColumn(0);

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 1, 4, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 1, 8, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    editorService.requestSelectionTranspose(1); // No selection => should do nothing

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 0), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 4), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 4), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 8), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 8), "064");

    selectionService->requestSelectionStart(0, 0, 1, 0);
    selectionService->requestSelectionEnd(0, 0, 1, 4);

    editorService.requestSelectionTranspose(1);

    QCOMPARE(noteDataChangedSpy.count(), 5);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "C#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 0), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 4), "C#3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 4), "064");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 8), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 8), "064");
}

void EditorServiceTest::test_requestLinearVelocityInterpolationOnColumn_shouldInterpolateVelocities()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 0, 3, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 0, 7, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    editorService.requestLinearVelocityInterpolationOnColumn(0, 7, 0, 100, false);

    QCOMPARE(noteDataChangedSpy.count(), 6);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "000");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 3), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 3), "042");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 7), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 7), "100");
}

void EditorServiceTest::test_requestLinearVelocityInterpolationOnTrack_shouldInterpolateVelocities()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 0, 3, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 0, 7, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    editorService.requestNewColumn(0);

    QVERIFY(editorService.requestPosition(0, 0, 1, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 1, 3, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));
    QVERIFY(editorService.requestPosition(0, 0, 1, 7, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 64));

    editorService.requestLinearVelocityInterpolationOnTrack(0, 7, 0, 100, false);

    QCOMPARE(noteDataChangedSpy.count(), 12);

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "000");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 3), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 3), "042");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 7), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 7), "100");

    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 0), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 0), "000");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 3), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 3), "042");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 1, 7), "C-3");
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 1, 7), "100");
}

void EditorServiceTest::test_requestLinearVelocityInterpolationOnColumn_shouldInterpolateVelocitiesAsPercentages()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy noteDataChangedSpy { &editorService, &EditorService::noteDataAtPositionChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 100)); // Initial velocity 100
    QVERIFY(editorService.requestPosition(0, 0, 0, 3, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 50)); // Initial velocity 50
    QVERIFY(editorService.requestPosition(0, 0, 0, 7, 0));
    QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 20)); // Initial velocity 20

    // Interpolate from 50% to 150%
    editorService.requestLinearVelocityInterpolationOnColumn(0, 7, 50, 150, true);

    QCOMPARE(noteDataChangedSpy.count(), 6);
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    // Line 0: 100 * 0.50 = 50
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 0), "050");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 3), "C-3");
    // Line 3: Interpolated percentage at line 3: 50 + (150 - 50) * (3.0 / 7.0) = 50 + 100 * 0.42857 = 50 + 42.857 = 92.857
    //         Velocity at line 3: 50 * 92.857 / 100 = 46.4285 -> 46
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 3), "046");
    QCOMPARE(editorService.displayNoteAtPosition(0, 0, 0, 7), "C-3");
    // Line 7: 20 * 1.50 = 30
    QCOMPARE(editorService.displayVelocityAtPosition(0, 0, 0, 7), "030");
}

void EditorServiceTest::test_requestPosition_invalidPosition_shouldNotChangePosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy currentTimeChangedSpy { &editorService, &EditorService::currentTimeChanged };

    const auto neg = static_cast<size_t>(-1);
    QVERIFY(!editorService.requestPosition(neg, 0, 0, 0, 0));
    QVERIFY(!editorService.requestPosition(0, neg, 0, 0, 0));
    QVERIFY(!editorService.requestPosition(0, 0, neg, 0, 0));
    QVERIFY(!editorService.requestPosition(0, 0, 0, 0, neg));
    QCOMPARE(positionChangedSpy.count(), 0);
    QCOMPARE(currentTimeChangedSpy.count(), 0);
}

void EditorServiceTest::test_requestPosition_validPosition_shouldChangePosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy currentTimeChangedSpy { &editorService, &EditorService::currentTimeChanged };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    QVERIFY(editorService.requestPosition(0, 0, 0, 1, 0));
    QVERIFY(editorService.requestPosition(0, 0, 0, 2, 0));
    QVERIFY(editorService.requestPosition(0, 0, 0, 3, 0));
    QCOMPARE(positionChangedSpy.count(), 4);
    QCOMPARE(currentTimeChangedSpy.count(), 3);
}

void EditorServiceTest::test_resetSongPosition_firstTrackRemoved_shouldResetPosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    QVERIFY(editorService.requestPosition(0, 0, 0, 0, 0));
    editorService.requestTrackDeletion();
    editorService.resetSongPosition();

    QCOMPARE(editorService.position().pattern, 0);
    QCOMPARE(editorService.position().track, 1);
    QCOMPARE(editorService.position().column, 0);
    QCOMPARE(editorService.position().line, 0);
}

void EditorServiceTest::test_requestScroll_shouldChangePosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setCurrentLineCount(65);
    editorService.requestPosition(0, 0, 0, 0, 0);

    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };

    QCOMPARE(editorService.position().line, 0);

    editorService.requestScroll(1);
    QCOMPARE(editorService.position().line, 1);
    QCOMPARE(positionChangedSpy.count(), 1);

    editorService.requestScroll(0);
    QCOMPARE(editorService.position().line, 1);
    QCOMPARE(positionChangedSpy.count(), 2);

    editorService.requestScroll(-1);
    QCOMPARE(editorService.position().line, 0);
    QCOMPARE(positionChangedSpy.count(), 3);

    editorService.requestScroll(-10);
    QCOMPARE(editorService.position().line, editorService.lineCount(editorService.currentPattern()) - 10);
    QCOMPARE(positionChangedSpy.count(), 4);

    editorService.requestScroll(10);
    QCOMPARE(editorService.position().line, 0);
    QCOMPARE(positionChangedSpy.count(), 5);

    editorService.requestScroll(static_cast<int>(editorService.lineCount(editorService.currentPattern()) + 10));
    QCOMPARE(editorService.position().line, 10);
    QCOMPARE(positionChangedSpy.count(), 6);
}

void EditorServiceTest::test_requestScroll_shouldChangeCurrentTime()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy currentTimeChangedSpy { &editorService, &EditorService::currentTimeChanged };
    QCOMPARE(currentTimeChangedSpy.count(), 0);
    QCOMPARE(editorService.position().line, 0);
    QCOMPARE(editorService.currentTime(), "00:00:00.000");

    editorService.requestScroll(1);

    QCOMPARE(currentTimeChangedSpy.count(), 1);
    QCOMPARE(editorService.position().line, 1);
    QCOMPARE(editorService.currentTime(), "00:00:00.062");
}

void EditorServiceTest::test_requestPosition_shouldUpdatePosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };

    editorService.requestPosition(0, 0, 0, 0, 0);
    QCOMPARE(positionChangedSpy.count(), 1);

    editorService.requestPosition(0, 0, 1, 0, 0);
    QCOMPARE(positionChangedSpy.count(), 1);

    editorService.requestNewColumn(0);
    QCOMPARE(positionChangedSpy.count(), 2);
    editorService.requestPosition(0, 0, 1, 0, 0);
    QCOMPARE(positionChangedSpy.count(), 3);
    QCOMPARE(editorService.position().track, 0);
    QCOMPARE(editorService.position().column, 1);

    editorService.requestPosition(0, editorService.trackCount() - 1, 0, 0, 0);
    QCOMPARE(positionChangedSpy.count(), 4);
    QCOMPARE(editorService.position().track, editorService.trackCount() - 1);
}

void EditorServiceTest::test_requestPosition_outOfBounds_shouldNotChangePosition()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };

    editorService.requestPosition(0, editorService.trackCount(), 0, 0, 0);

    QCOMPARE(positionChangedSpy.count(), 0);
    QCOMPARE(editorService.position().track, 0);
}

void EditorServiceTest::test_setCurrentLineCount_shouldSetLineCount()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy currentLineCountChangedSpy { &editorService, &EditorService::currentLineCountChanged };
    QSignalSpy durationChangedSpy { &editorService, &EditorService::durationChanged };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };

    // Min size
    editorService.setCurrentLineCount(0);
    QCOMPARE(currentLineCountChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(editorService.currentLineCount(), editorService.minLineCount());
    QVERIFY(editorService.isModified());
    QCOMPARE(durationChangedSpy.count(), 1);
    QCOMPARE(editorService.duration(), "00:00:00.125");

    // No change
    editorService.setCurrentLineCount(editorService.minLineCount());
    QCOMPARE(currentLineCountChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(editorService.currentLineCount(), editorService.minLineCount());
    QCOMPARE(durationChangedSpy.count(), 1);
    QCOMPARE(editorService.duration(), "00:00:00.125");

    // Expand
    editorService.setCurrentLineCount(256);
    QCOMPARE(currentLineCountChangedSpy.count(), 2);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(editorService.currentLineCount(), 256);
    QCOMPARE(durationChangedSpy.count(), 2);
    QCOMPARE(editorService.duration(), "00:00:16.000");

    // Shrink with cursor line over the bounds
    editorService.requestPosition(0, 0, 0, 200, 0);
    editorService.setCurrentLineCount(64);
    QCOMPARE(positionChangedSpy.count(), 5);
    QCOMPARE(currentLineCountChangedSpy.count(), 3);
    QCOMPARE(editorService.currentLineCount(), 64);
    QCOMPARE(editorService.position().line, 63);
    QCOMPARE(durationChangedSpy.count(), 3);
    QCOMPARE(editorService.duration(), "00:00:04.000");

    // Max size
    editorService.setCurrentLineCount(editorService.maxLineCount());
    QCOMPARE(positionChangedSpy.count(), 6);
    QCOMPARE(currentLineCountChangedSpy.count(), 4);
    QCOMPARE(editorService.currentLineCount(), editorService.maxLineCount());
    QCOMPARE(durationChangedSpy.count(), 4);
    QCOMPARE(editorService.duration(), "00:01:02.437");

    // Beyond max size
    editorService.setCurrentLineCount(editorService.maxLineCount() + 1);
    QCOMPARE(positionChangedSpy.count(), 7);
    QCOMPARE(currentLineCountChangedSpy.count(), 5);
    QCOMPARE(editorService.currentLineCount(), editorService.maxLineCount());
    QCOMPARE(durationChangedSpy.count(), 4);
    QCOMPARE(editorService.duration(), "00:01:02.437");
}

void EditorServiceTest::test_setCurrentPattern_shouldCreatePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setCurrentLineCount(32); // New pattern should take the previous line count

    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy patternCreatedSpy { &editorService, &EditorService::patternCreated };

    editorService.setCurrentPattern(0);

    QCOMPARE(editorService.currentPattern(), 0);
    QCOMPARE(editorService.patternCount(), 1);
    QCOMPARE(positionChangedSpy.count(), 0);
    QCOMPARE(patternCreatedSpy.count(), 0);
    QCOMPARE(editorService.duration(), "00:00:02.000");

    editorService.setCurrentPattern(1);

    QCOMPARE(editorService.currentPattern(), 1);
    QCOMPARE(editorService.patternCount(), 2);
    QCOMPARE(editorService.lineCount(1), 32);
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(patternCreatedSpy.count(), 1);
    QCOMPARE(editorService.duration(), "00:00:02.000"); // Play order has not changed

    editorService.setCurrentPattern(0);

    QCOMPARE(editorService.currentPattern(), 0);
    QCOMPARE(editorService.patternCount(), 2);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(patternCreatedSpy.count(), 1);
    QCOMPARE(editorService.duration(), "00:00:02.000");

    editorService.setCurrentPattern(1);
    editorService.setCurrentLineCount(128); // New pattern should take the previous line count

    editorService.setCurrentPattern(2);

    QCOMPARE(editorService.currentPattern(), 2);
    QCOMPARE(editorService.patternCount(), 3);
    QCOMPARE(editorService.lineCount(1), 128);
    QCOMPARE(positionChangedSpy.count(), 5);
    QCOMPARE(patternCreatedSpy.count(), 2);
    QCOMPARE(editorService.duration(), "00:00:02.000");
}

void EditorServiceTest::test_setCurrentPattern_addColumnFirst_shouldCreatePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy patternCreatedSpy { &editorService, &EditorService::patternCreated };

    editorService.setCurrentPattern(0);
    editorService.requestNewColumn(0);
    const auto newColumnCount = editorService.columnCount(0);
    editorService.setCurrentPattern(1);

    QCOMPARE(editorService.currentPattern(), 1);
    QCOMPARE(editorService.columnCount(0), newColumnCount);
    QCOMPARE(editorService.patternCount(), 2);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(patternCreatedSpy.count(), 1);
}

void EditorServiceTest::test_setInstrumentPortName_noInstrument_shouldCreateOne()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy instrumentChangedSpy { &editorService, &EditorService::instrumentChanged };
    QVERIFY(!editorService.instrument(1));

    editorService.setInstrumentPortName(1, "Noteahead Synth 1");

    QCOMPARE(editorService.instrumentPortName(1), QString { "Noteahead Synth 1" });
    QCOMPARE(instrumentChangedSpy.count(), 1);
    QCOMPARE(instrumentChangedSpy.at(0).at(0).toULongLong(), 1ULL);
    QVERIFY(editorService.isModified());
}

void EditorServiceTest::test_setInstrumentPortName_existingInstrument_shouldKeepItsSettings()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto midiInstrument = std::make_shared<Instrument>(MidiAddress { "External Synth", 5 });
    auto settings = midiInstrument->settings();
    settings.patch = 42;
    midiInstrument->setSettings(settings);
    editorService.setInstrument(1, midiInstrument);

    editorService.setInstrumentPortName(1, "Noteahead Synth 1");

    const auto instrument = editorService.instrument(1);
    QVERIFY(instrument);
    QCOMPARE(instrument->midiAddress().portName(), QString { "Noteahead Synth 1" });
    QCOMPARE(instrument->midiAddress().channel(), 5);
    QCOMPARE(instrument->settings().patch, 42);
    // The track's own copy changes, not the instrument it was given
    QCOMPARE(midiInstrument->midiAddress().portName(), QString { "External Synth" });
}

void EditorServiceTest::test_setInstrumentPortName_staleTrackIndex_shouldDoNothing()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy instrumentChangedSpy { &editorService, &EditorService::instrumentChanged };

    editorService.setInstrumentPortName(999, "Noteahead Synth 1");

    QCOMPARE(instrumentChangedSpy.count(), 0);
}

void EditorServiceTest::test_setInstrumentSettings_shouldSetInstrumentSettings()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy lineDataChangedSpy { &editorService, &EditorService::lineDataChanged };
    editorService.requestPosition(0, 1, 0, 0, 0);
    auto instrumentSettings = std::make_shared<InstrumentSettings>();
    instrumentSettings->patch = 42;

    editorService.setInstrumentSettingsAtCurrentPosition(instrumentSettings);

    QCOMPARE(lineDataChangedSpy.count(), 1);
    editorService.requestPosition(0, 1, 0, 0, 0);
    instrumentSettings = editorService.instrumentSettingsAtCurrentPosition();
    QVERIFY(instrumentSettings);
    QCOMPARE(instrumentSettings->patch, 42);
    QCOMPARE(instrumentSettings->track(), 1);
}

void EditorServiceTest::test_removeInstrumentSettings_shouldRemoveInstrumentSettings()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy lineDataChangedSpy { &editorService, &EditorService::lineDataChanged };
    editorService.requestPosition(0, 1, 0, 0, 0);
    auto instrumentSettings = std::make_shared<InstrumentSettings>();
    instrumentSettings->patch = 42;
    editorService.setInstrumentSettingsAtCurrentPosition(instrumentSettings);
    QCOMPARE(lineDataChangedSpy.count(), 1);

    editorService.removeInstrumentSettingsAtCurrentPosition();
    QCOMPARE(lineDataChangedSpy.count(), 2);

    editorService.requestPosition(0, 1, 0, 0, 0);
    instrumentSettings = editorService.instrumentSettingsAtCurrentPosition();
    QVERIFY(!instrumentSettings);
}

void EditorServiceTest::test_setPatternAtSongPosition_shouldCreatePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    QSignalSpy currentPatternChangedSpy { &editorService, &EditorService::currentPatternChanged };
    QSignalSpy durationChangedSpy { &editorService, &EditorService::durationChanged };
    QSignalSpy patternAtCurrentSongPositionChangedSpy { &editorService, &EditorService::patternAtCurrentSongPositionChanged };
    QSignalSpy patternCreatedChangedSpy { &editorService, &EditorService::patternCreated };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy songPositionChangedSpy { &editorService, &EditorService::songPositionChanged };

    editorService.setPatternAtSongPosition(0, 0);

    QCOMPARE(editorService.currentPattern(), 0);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 0);
    QCOMPARE(editorService.patternCount(), 1);

    QCOMPARE(currentPatternChangedSpy.count(), 0);
    QCOMPARE(patternAtCurrentSongPositionChangedSpy.count(), 0);
    QCOMPARE(patternCreatedChangedSpy.count(), 0);
    QCOMPARE(positionChangedSpy.count(), 0);
    QCOMPARE(songPositionChangedSpy.count(), 0);
    QCOMPARE(durationChangedSpy.count(), 0);
    QCOMPARE(editorService.duration(), "00:00:04.000");

    editorService.setPatternAtSongPosition(0, 1);

    QCOMPARE(editorService.currentPattern(), 1);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 1);
    QCOMPARE(editorService.patternCount(), 2);

    QCOMPARE(currentPatternChangedSpy.count(), 1);
    QCOMPARE(patternAtCurrentSongPositionChangedSpy.count(), 1);
    QCOMPARE(patternCreatedChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(songPositionChangedSpy.count(), 0);
    QCOMPARE(durationChangedSpy.count(), 0);
    QCOMPARE(editorService.duration(), "00:00:04.000");

    editorService.setPatternAtSongPosition(1, 1);

    QCOMPARE(editorService.currentPattern(), 1);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 1);
    QCOMPARE(editorService.patternCount(), 2);

    QCOMPARE(currentPatternChangedSpy.count(), 1);
    QCOMPARE(patternAtCurrentSongPositionChangedSpy.count(), 1);
    QCOMPARE(patternCreatedChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(songPositionChangedSpy.count(), 0);
    QCOMPARE(durationChangedSpy.count(), 1);
    QCOMPARE(editorService.duration(), "00:00:08.000");
}

void EditorServiceTest::test_setSongPosition_shouldChangePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    QSignalSpy currentPatternChangedSpy { &editorService, &EditorService::currentPatternChanged };
    QSignalSpy patternAtCurrentSongPositionChangedSpy { &editorService, &EditorService::patternAtCurrentSongPositionChanged };
    QSignalSpy patternCreatedChangedSpy { &editorService, &EditorService::patternCreated };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy songPositionChangedSpy { &editorService, &EditorService::songPositionChanged };

    editorService.setPatternAtSongPosition(1, 1);
    editorService.setSongPosition(1);

    QCOMPARE(editorService.currentPattern(), 1);
    QCOMPARE(editorService.position().pattern, 1);
    QCOMPARE(editorService.patternAtSongPosition(0), 0);
    QCOMPARE(editorService.patternAtSongPosition(1), 1);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 1);
    QCOMPARE(editorService.patternCount(), 2);

    QCOMPARE(currentPatternChangedSpy.count(), 1);
    QCOMPARE(patternAtCurrentSongPositionChangedSpy.count(), 1);
    QCOMPARE(patternCreatedChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(songPositionChangedSpy.count(), 1);

    editorService.setSongPosition(0);

    QCOMPARE(editorService.currentPattern(), 0);
    QCOMPARE(editorService.position().pattern, 0);
    QCOMPARE(editorService.position().line, 0);
    QCOMPARE(editorService.patternAtSongPosition(0), 0);
    QCOMPARE(editorService.patternAtSongPosition(1), 1);
    QCOMPARE(editorService.patternAtCurrentSongPosition(), 0);
    QCOMPARE(editorService.patternCount(), 2);

    QCOMPARE(currentPatternChangedSpy.count(), 3);
    QCOMPARE(patternAtCurrentSongPositionChangedSpy.count(), 2);
    QCOMPARE(patternCreatedChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 4);
    QCOMPARE(songPositionChangedSpy.count(), 2);
}

void EditorServiceTest::test_setSongPosition_trackDeleted_shouldCreatePattern()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.setPatternAtSongPosition(0, 0);
    editorService.requestTrackDeletion();
    editorService.setPatternAtSongPosition(1, 1);
    QCOMPARE(editorService.patternCount(), 2);
}

void EditorServiceTest::test_setPatternName_shouldChangePatternName()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setPatternName(0, "Foo");

    QVERIFY(editorService.isModified());
    QCOMPARE(editorService.patternName(0), "Foo");
    QCOMPARE(editorService.currentPatternName(), "Foo");

    editorService.setCurrentPatternName("Bar");

    QVERIFY(editorService.isModified());
    QCOMPARE(editorService.patternName(0), "Bar");
    QCOMPARE(editorService.currentPatternName(), "Bar");
}

void EditorServiceTest::test_setColumnName_shouldChangeColumnName()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setColumnName(0, 0, "Foo");
    editorService.setColumnName(1, 0, "Bar");

    QVERIFY(editorService.isModified());
    QCOMPARE(editorService.columnName(0, 0), "Foo");
    QCOMPARE(editorService.columnName(1, 0), "Bar");
}

void EditorServiceTest::test_setTrackName_shouldChangeTrackName()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setTrackName(0, "Foo");
    editorService.setTrackName(1, "Bar");

    QVERIFY(editorService.isModified());
    QCOMPARE(editorService.trackName(0), "Foo");
    QCOMPARE(editorService.trackName(1), "Bar");
}

void EditorServiceTest::test_velocityAtPosition_shouldReturnCorrectVelocity()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.requestPosition(0, 0, 0, 0, 0);
    editorService.requestNoteOnAtCurrentPosition(1, 1, 50);
    QCOMPARE(editorService.velocityAtPosition(0, 0, 0, 0), 50);

    editorService.requestNoteOffAtCurrentPosition();
    QCOMPARE(editorService.velocityAtPosition(0, 0, 0, 0), 0);

    QCOMPARE(editorService.velocityAtPosition(0, 1, 0, 0), 0);
}

void EditorServiceTest::test_requestPositionByTick_shouldRespectUiUpdatesDisabledSetting()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy positionChangedSpy { &editorService, &EditorService::positionChanged };
    QSignalSpy currentTimeChangedSpy { &editorService, &EditorService::currentTimeChanged };
    QSignalSpy songPositionChangedSpy { &editorService, &EditorService::songPositionChanged };

    // Enable disabling UI updates
    editorService.settingsService()->setUiUpdatesDisabledDuringPlayback(true);

    // Initial position
    QCOMPARE(editorService.songPosition(), 0);

    // Populate song position map manually as we don't have a PlayerService rendering
    editorService.song()->updateTickToSongPositionMapping(0, 0, 0, editorService.lineCount(0));

    // Tick update that triggers a line change
    const auto tick = editorService.ticksPerLine(); // Move to next line
    editorService.requestPositionByTick(tick);

    // Assert: Position should NOT change (UI update suppressed)
    QCOMPARE(positionChangedSpy.count(), 0);
    // Assert: Time should change
    QCOMPARE(currentTimeChangedSpy.count(), 1);
    // Assert: Song position should NOT change (we are still in the same pattern)
    QCOMPARE(songPositionChangedSpy.count(), 0);
    QCOMPARE(editorService.songPosition(), 0);

    // Reset setting
    editorService.settingsService()->setUiUpdatesDisabledDuringPlayback(false);

    // Another tick
    const auto nextTick = tick * 2;
    editorService.requestPositionByTick(nextTick);

    // Assert: Position should change now
    QCOMPARE(positionChangedSpy.count(), 1);
    QCOMPARE(currentTimeChangedSpy.count(), 2);
    // Assert: Song position still 0
    QCOMPARE(songPositionChangedSpy.count(), 0);
}

void EditorServiceTest::test_midiNotesAtPosition_shouldReturnCorrectNotes()
{
    auto selectionService = std::make_shared<SelectionService>();
    auto settingsService = std::make_shared<SettingsService>();
    auto mixerService = std::make_shared<MixerService>();
    EditorService editorService { selectionService, settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.setMixerService(mixerService);

    // Create a pattern with notes on different tracks/columns
    editorService.initialize();

    // Track 0, Column 0: Note 60
    editorService.requestPosition(0, 0, 0, 0, 0);
    editorService.requestNoteOnAtCurrentPosition(1, 5, 100); // C5 -> 60

    // Track 0, Column 1 (add column first)
    editorService.requestNewColumn(0);
    editorService.requestPosition(0, 0, 1, 0, 0);
    editorService.requestNoteOnAtCurrentPosition(3, 5, 100); // D5 -> 62

    // Track 1, Column 0: Note 64
    editorService.requestPosition(0, 1, 0, 0, 0);
    editorService.requestNoteOnAtCurrentPosition(5, 5, 100); // E5 -> 64

    // 1. Verify all notes are returned initially
    {
        const auto notesTrack0 = editorService.midiNotesAtPosition(0, 0, 0);
        QCOMPARE(notesTrack0.size(), 2);
        // Ordering depends on implementation, but likely 60, 62
        bool found60 = std::find(notesTrack0.begin(), notesTrack0.end(), 60) != notesTrack0.end();
        bool found62 = std::find(notesTrack0.begin(), notesTrack0.end(), 62) != notesTrack0.end();
        QVERIFY(found60);
        QVERIFY(found62);

        const auto notesTrack1 = editorService.midiNotesAtPosition(0, 1, 0);
        QCOMPARE(notesTrack1.size(), 1);
        QCOMPARE(notesTrack1[0], 64);
    }

    // 2. Mute Track 0 -> Should return empty list for Track 0
    mixerService->muteTrack(0, true);
    {
        const auto notesTrack0 = editorService.midiNotesAtPosition(0, 0, 0);
        QVERIFY(notesTrack0.empty());
    }
    mixerService->muteTrack(0, false);

    // 3. Mute Track 0, Column 0 -> Should return only Note 62 (from Column 1)
    mixerService->muteColumn(0, 0, true);
    {
        const auto notesTrack0 = editorService.midiNotesAtPosition(0, 0, 0);
        QCOMPARE(notesTrack0.size(), 1);
        QCOMPARE(notesTrack0[0], 62);
    }
    mixerService->muteColumn(0, 0, false);

    // 4. Solo Track 0, Column 0 -> Should return only Note 60
    mixerService->soloColumn(0, 0, true);
    {
        const auto notesTrack0 = editorService.midiNotesAtPosition(0, 0, 0);
        QCOMPARE(notesTrack0.size(), 1);
        QCOMPARE(notesTrack0[0], 60);
    }
    mixerService->soloColumn(0, 0, false);

    // 5. Solo Track 1 -> Should return notes for Track 1, but Track 0 might still return notes if logic only checks "shouldTrackPlay" for THAT track.
    // wait, mixerService->shouldTrackPlay(0) should be FALSE if Track 1 is soloed.
    mixerService->soloTrack(1, true);
    {
        const auto notesTrack0 = editorService.midiNotesAtPosition(0, 0, 0);
        QVERIFY(notesTrack0.empty());

        const auto notesTrack1 = editorService.midiNotesAtPosition(0, 1, 0);
        QCOMPARE(notesTrack1.size(), 1);
        QCOMPARE(notesTrack1[0], 64);
    }
}

void EditorServiceTest::test_setSongLength_clampingPosition_shouldClampCorrectly()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorService.setSongPosition(0);
    editorService.insertPatternToPlayOrder(); // Now length is 2
    editorService.insertPatternToPlayOrder(); // Now length is 3
    editorService.insertPatternToPlayOrder(); // Now length is 4

    QCOMPARE(editorService.songLength(), 4);

    editorService.setSongPosition(3); // Go to last position (3)
    QCOMPARE(editorService.songPosition(), 3);

    // Set song length to 2.
    // If the clamping bug exists, this will set song length to 2, then set position to 2,
    // which triggers extension back to 3!
    editorService.setSongLength(2);

    // The song length should be 2.
    QCOMPARE(editorService.songLength(), 2);
    // The song position should be clamped to 1.
    QCOMPARE(editorService.songPosition(), 1);
}

void EditorServiceTest::test_createdDate_reSave_shouldKeepTheOriginalDate()
{
    // The creation date says when the project was first created and must survive being opened and
    // saved again. It used to be held in the editor state, which setSong() resets on load, so every
    // open-and-save cycle stamped the project as created today.
    const auto makeService = [] {
        return EditorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    };
    const auto createdDateOf = [](const QString & xml) {
        const QRegularExpression re { R"re(createdDate="([^"]*)")re" };
        return re.match(xml).captured(1);
    };

    auto editorServiceOut = makeService();
    const auto originalXml = editorServiceOut.toXml();
    const auto originalDate = createdDateOf(originalXml);
    QVERIFY(!originalDate.isEmpty());

    // Open it and save it again, twice, as a user reworking a song over several sessions would.
    auto editorService = makeService();
    editorService.fromXml(originalXml);
    const auto reSavedXml = editorService.toXml();
    QCOMPARE(createdDateOf(reSavedXml), originalDate);

    editorService.fromXml(reSavedXml);
    QCOMPARE(createdDateOf(editorService.toXml()), originalDate);
}

void EditorServiceTest::test_createdDate_newSong_shouldStampOnFirstSave()
{
    // A new song started after a project was open must not inherit that project's creation date.
    const QRegularExpression re { R"re(createdDate="([^"]*)")re" };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    auto loadedXml = editorService.toXml();
    loadedXml.replace(re.match(loadedXml).captured(0), R"re(createdDate="2020-01-01T00:00:00.000")re");
    editorService.fromXml(loadedXml);
    QCOMPARE(re.match(editorService.toXml()).captured(1), QString { "2020-01-01T00:00:00.000" });

    editorService.initialize();
    QVERIFY(re.match(editorService.toXml()).captured(1) != QString { "2020-01-01T00:00:00.000" });
}

void EditorServiceTest::test_toXml_applicationCommit_shouldStampTheBuild()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto xml = editorService.toXml();

    // Left out when the build does not know its commit, and the dirty flag when it is clean, so
    // that nothing new is written that an older version would have to understand
    const QRegularExpression commitRe { R"re(applicationCommit="([0-9a-f]+)")re" };
    QCOMPARE(commitRe.match(xml).hasMatch(), Constants::applicationCommit().has_value());
    if (Constants::applicationCommit().has_value()) {
        QCOMPARE(commitRe.match(xml).captured(1), *Constants::applicationCommit());
    }
    QCOMPARE(xml.contains(R"(applicationCommitDirty="true")"), Constants::applicationCommitDirty());
}

void EditorServiceTest::test_savedWithVersion_loadedProject_shouldShowItsVersionAndCommit()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const QRegularExpression stampRe { R"re(applicationVersion="[^"]*"( applicationCommit="[^"]*")?( applicationCommitDirty="[^"]*")?)re" };
    const auto stamped = [&](const QString & stamp) {
        auto xml = editorService.toXml();
        return xml.replace(stampRe.match(xml).captured(0), stamp);
    };

    QCOMPARE(editorService.savedWithVersion(), QString {});

    editorService.fromXml(stamped(R"(applicationVersion="1.2.3" applicationCommit="0123456789abcdef0123456789abcdef01234567" applicationCommitDirty="true")"));
    QCOMPARE(editorService.savedWithVersion(), QString { "1.2.3-01234567-dirty" });

    editorService.fromXml(stamped(R"(applicationVersion="1.2.3" applicationCommit="0123456789abcdef0123456789abcdef01234567")"));
    QCOMPARE(editorService.savedWithVersion(), QString { "1.2.3-01234567" });

    // A project saved before the commit was recorded
    editorService.fromXml(stamped(R"(applicationVersion="1.2.3")"));
    QCOMPARE(editorService.savedWithVersion(), QString { "1.2.3" });

    // A new song has not been saved by anything
    editorService.initialize();
    QCOMPARE(editorService.savedWithVersion(), QString {});
}

void EditorServiceTest::test_savedWithVersion_saveAs_shouldShowThisBuild()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto xml = editorService.toXml();
    xml.replace(QRegularExpression { R"re(applicationVersion="[^"]*"( applicationCommit="[^"]*")?( applicationCommitDirty="[^"]*")?)re" }, R"(applicationVersion="1.2.3")");
    editorService.fromXml(xml);
    QCOMPARE(editorService.savedWithVersion(), QString { "1.2.3" });

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &editorService, &EditorService::savedWithVersionChanged };
    editorService.saveAs(tempDir.filePath("song.nahd"));
    QCOMPARE(editorService.savedWithVersion(), Constants::applicationVersionWithCommit());
    QCOMPARE(spy.count(), 1);
}

void EditorServiceTest::test_saveAs_shouldAnnounceTheSavedFile()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &editorService, &EditorService::projectSaved };

    editorService.saveAs(tempDir.filePath("song.nahd"));
    editorService.saveAsTemplate(tempDir.filePath("template.nahd"));

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), tempDir.filePath("song.nahd"));
}

void EditorServiceTest::test_loadVersion_shouldKeepTheFileAndBeModified()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    editorService.setBeatsPerMinute(100);
    const auto version = editorService.toXml();
    editorService.setBeatsPerMinute(140);
    editorService.saveAs(tempDir.filePath("song.nahd"));

    editorService.loadVersion(version);

    QCOMPARE(editorService.beatsPerMinute(), quint64 { 100 });
    QCOMPARE(editorService.currentFileName(), tempDir.filePath("song.nahd"));
    QVERIFY(editorService.isModified());
    QVERIFY(editorService.canBeSaved());
}

void EditorServiceTest::test_loadUnnamedXml_shouldHaveNoFile()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    editorService.setBeatsPerMinute(100);
    const auto version = editorService.toXml();
    editorService.saveAs(tempDir.filePath("song.nahd"));

    editorService.loadUnnamedXml(version, "Copy");

    QCOMPARE(editorService.beatsPerMinute(), quint64 { 100 });
    QVERIFY(editorService.currentFileName().isEmpty());
    QVERIFY(!editorService.isModified());
}

void EditorServiceTest::test_fromXml_truncated_shouldReportErrorInsteadOfHanging()
{
    // The deserializers read on until the end element of what they read, which a file cut short
    // never has: opening one used to hang in whichever loop the cut fell into.
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto xml = editorServiceOut.toXml();

    // Cut in the project's own start tag, inside the song and near its end
    for (auto && fraction : { 0.1, 0.5, 0.9 }) {
        EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
        QSignalSpy errorSpy { &editorServiceIn, &EditorService::errorTextRequested };
        editorServiceIn.fromXml(xml.left(static_cast<qsizetype>(static_cast<double>(xml.size()) * fraction)));

        QCOMPARE(errorSpy.count(), 1);
        QVERIFY2(errorSpy.at(0).at(0).toString().contains("Invalid XML"), qPrintable(errorSpy.at(0).at(0).toString()));
        QVERIFY(editorServiceIn.song());
    }
}

void EditorServiceTest::test_fromXml_songWithoutTrackIndexZero_shouldNotThrow()
{
    // Track indices are ids, not positions, so a song need not have one at zero: deleting the first
    // track leaves a gap, and projects saved by older versions can carry any set of indices. Loading
    // one used to leave the cursor on the default index zero, and the first QML binding that asked
    // that track for its port name took the whole application down with it.
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QVERIFY(editorServiceOut.song()->deleteTrack(0));
    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    const auto trackIndices = editorServiceIn.trackIndices();
    QVERIFY(!trackIndices.empty());
    QVERIFY(std::ranges::find(trackIndices, 0) == trackIndices.end());

    // The cursor has to land on a track that exists, which is the leftmost one.
    QCOMPARE(editorServiceIn.position().track, static_cast<size_t>(trackIndices.front()));

    // The call the QML bindings make must survive whatever the cursor is on.
    editorServiceIn.instrumentPortName(editorServiceIn.position().track);

    // And an index no track carries is reported as having no instrument rather than throwing.
    QVERIFY(!editorServiceIn.instrument(0));
    QCOMPARE(editorServiceIn.instrumentPortName(0), QString {});
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(editor_service_test, noteahead::EditorServiceTest)
