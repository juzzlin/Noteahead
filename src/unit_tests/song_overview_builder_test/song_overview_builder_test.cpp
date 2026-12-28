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

#include "song_overview_builder_test.hpp"

#include "../../application/position.hpp"
#include "../../application/service/audio_clip_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/song_overview_builder.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../view/controllers/song_overview_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTest>

#include <algorithm>

#include <memory>

namespace noteahead {

namespace {

void setNoteOn(Song & song, size_t pattern, size_t track, size_t column, size_t line, uint8_t pitch, uint8_t velocity = 100)
{
    NoteData noteData { track, column };
    noteData.setAsNoteOn(pitch, velocity);
    song.setNoteDataAtPosition(noteData, { .pattern = pattern, .track = track, .column = column, .line = line });
}

void setNoteOff(Song & song, size_t pattern, size_t track, size_t column, size_t line)
{
    NoteData noteData { track, column };
    noteData.setAsNoteOff();
    song.setNoteDataAtPosition(noteData, { .pattern = pattern, .track = track, .column = column, .line = line });
}

const SongOverview::Pattern & patternOf(const SongOverview & overview, size_t pattern)
{
    return overview.patterns.at(pattern);
}

AudioClip makeClip(uint64_t id, size_t line, uint64_t frameCount)
{
    AudioClip clip;
    clip.id = id;
    clip.filePath = "take.wav";
    clip.name = "take";
    clip.line = line;
    clip.frameCount = frameCount;
    clip.sampleRate = 48000;
    return clip;
}

SongOverview::ClipSource clipsOf(const Song & song)
{
    return [&song](size_t pattern, size_t track, size_t column) { return song.audioClips(pattern, track, column); };
}

struct ControllerContext
{
    std::shared_ptr<EditorService> editorService;
    std::shared_ptr<Song> song;
    std::unique_ptr<SongOverviewController> controller;
};

ControllerContext createControllerContext()
{
    const auto editorService = std::make_shared<EditorService>();
    auto controller = std::make_unique<SongOverviewController>(editorService, nullptr, nullptr, nullptr);
    return ControllerContext {
        editorService,
        editorService->song(),
        std::move(controller)
    };
}

} // namespace

void SongOverviewBuilderTest::test_build_note_shouldLastUntilTheNextNote()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOn(song, 0, 0, 0, 4, 64);

    const auto overview = SongOverview::build(song);
    const auto & notes = patternOf(overview, 0).notes;

    QCOMPARE(notes.size(), size_t { 2 });
    QCOMPARE(notes.at(0).pitch, uint8_t { 60 });
    QCOMPARE(notes.at(0).startLine, 0.0);
    QCOMPARE(notes.at(0).lengthLines, 4.0);
}

void SongOverviewBuilderTest::test_build_note_shouldEndAtANoteOff()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOff(song, 0, 0, 0, 2);

    const auto overview = SongOverview::build(song);
    const auto & notes = patternOf(overview, 0).notes;

    QCOMPARE(notes.size(), size_t { 1 });
    QCOMPARE(notes.at(0).lengthLines, 2.0);
}

void SongOverviewBuilderTest::test_build_note_shouldLastUntilThePatternEnd()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 10, 60);

    const auto overview = SongOverview::build(song);
    const auto & notes = patternOf(overview, 0).notes;

    QCOMPARE(notes.size(), size_t { 1 });
    QCOMPARE(notes.at(0).lengthLines, static_cast<double>(song.lineCount(0) - 10));
}

void SongOverviewBuilderTest::test_build_note_limitLine_shouldBeTheEventAfterItsNoteOff()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOff(song, 0, 0, 0, 2);
    setNoteOn(song, 0, 0, 0, 6, 62);
    setNoteOn(song, 0, 0, 0, 9, 64);

    const auto overview = SongOverview::build(song);
    const auto & notes = patternOf(overview, 0).notes;

    QCOMPARE(notes.size(), size_t { 3 });
    QCOMPARE(notes.at(0).limitLine, size_t { 6 });
    QCOMPARE(notes.at(1).limitLine, size_t { 9 });
    QCOMPARE(notes.at(2).limitLine, song.lineCount(0));
}

void SongOverviewBuilderTest::test_build_note_withDelay_shouldStartInsideItsLine()
{
    Song song;
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    noteData.setDelay(static_cast<uint8_t>(song.ticksPerLine() / 2));
    song.setNoteDataAtPosition(noteData, { .pattern = 0, .track = 0, .column = 0, .line = 3 });

    const auto overview = SongOverview::build(song);

    QCOMPARE(patternOf(overview, 0).notes.at(0).startLine, 3.5);
}

void SongOverviewBuilderTest::test_build_columnsAndTracks_shouldKeepTheirOwnNotes()
{
    Song song;
    song.addColumn(0);
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOn(song, 0, 0, 1, 2, 67);
    setNoteOn(song, 0, 2, 0, 1, 36);
    setNoteOn(song, 0, 0, 0, 8, 62);

    const auto overview = SongOverview::build(song);
    const auto & notes = patternOf(overview, 0).notes;

    QCOMPARE(notes.size(), size_t { 4 });
    // The note in column 1 does not end the one in column 0
    const auto first = std::ranges::find_if(notes, [](auto && note) { return note.pitch == 60; });
    QVERIFY(first != notes.end());
    QCOMPARE(first->lengthLines, 8.0);
    const auto second = std::ranges::find_if(notes, [](auto && note) { return note.pitch == 67; });
    QCOMPARE(second->column, size_t { 1 });
    const auto bass = std::ranges::find_if(notes, [](auto && note) { return note.pitch == 36; });
    QCOMPARE(bass->track, size_t { 2 });
    // Drawn track by track, so the later track's notes come last and are on top
    QCOMPARE(notes.back().track, size_t { 2 });
}

void SongOverviewBuilderTest::test_build_playOrder_shouldBuildARepeatedPatternOnce()
{
    Song song;
    song.createPattern(1);
    song.setLength(3);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 1);
    song.setPatternAtSongPosition(2, 0);

    const auto overview = SongOverview::build(song);

    QCOMPARE(overview.rows.size(), size_t { 3 });
    QCOMPARE(overview.rows.at(1).pattern, size_t { 1 });
    QCOMPARE(overview.rows.at(2).pattern, size_t { 0 });
    QCOMPARE(overview.rows.at(2).position, size_t { 2 });
    QCOMPARE(overview.patterns.size(), size_t { 2 });
}

void SongOverviewBuilderTest::test_build_patternsOfDifferentLengths_shouldFollowOnTheTimeline()
{
    Song song;
    song.createPattern(1);
    song.setLineCount(1, 32);
    song.setLength(2);
    song.setPatternAtSongPosition(1, 1);

    const auto overview = SongOverview::build(song);

    QCOMPARE(patternOf(overview, 1).lineCount, size_t { 32 });
    QCOMPARE(overview.rows.at(1).startLine, song.lineCount(0));
    QCOMPARE(overview.totalLines, song.lineCount(0) + 32);
    QCOMPARE(overview.rowAt(static_cast<double>(song.lineCount(0)) - 0.5), std::optional<size_t> { 0 });
    QCOMPARE(overview.rowAt(static_cast<double>(song.lineCount(0))), std::optional<size_t> { 1 });
    QVERIFY(!overview.rowAt(static_cast<double>(overview.totalLines)).has_value());
}

void SongOverviewBuilderTest::test_build_skippedPosition_shouldBeMarked()
{
    Song song;
    song.setLength(2);
    song.setSkipped(1, true);

    const auto overview = SongOverview::build(song);

    QVERIFY(!overview.rows.at(0).skipped);
    QVERIFY(overview.rows.at(1).skipped);
}

void SongOverviewBuilderTest::test_build_pitchRange_shouldSpanTheTracksNotes()
{
    Song song;
    song.createPattern(1);
    song.setLength(2);
    song.setPatternAtSongPosition(1, 1);
    setNoteOn(song, 0, 0, 0, 0, 40);
    setNoteOn(song, 1, 0, 0, 0, 90);
    setNoteOn(song, 0, 1, 0, 0, 36);

    const auto overview = SongOverview::build(song);

    QCOMPARE(overview.tracks.at(0).lowestPitch, uint8_t { 40 });
    QCOMPARE(overview.tracks.at(0).highestPitch, uint8_t { 90 });
    // A lane of one drum still gets an octave around it
    QCOMPARE(overview.tracks.at(1).highestPitch - overview.tracks.at(1).lowestPitch, 11);
    QVERIFY(overview.tracks.at(1).lowestPitch <= 36 && overview.tracks.at(1).highestPitch >= 36);
}

void SongOverviewBuilderTest::test_build_emptySong_shouldHaveADefaultRange()
{
    Song song;

    const auto overview = SongOverview::build(song);

    QCOMPARE(overview.rows.size(), size_t { 1 });
    QVERIFY(patternOf(overview, 0).notes.empty());
    QVERIFY(overview.tracks.at(0).highestPitch > overview.tracks.at(0).lowestPitch);
}

void SongOverviewBuilderTest::test_build_automation_shouldBeACurveOfItsColumn()
{
    Song song;
    AutomationService automationService { nullptr };
    // Pitch bend -100 to 100 is 0 to 1 on the curve
    automationService.addPitchBendAutomation(0, 1, 0, 2, 6, -100, 100, {}, true);

    const auto overview = SongOverview::build(song, automationService);
    const auto & curves = patternOf(overview, 0).curves;

    QCOMPARE(curves.size(), size_t { 1 });
    QCOMPARE(curves.at(0).track, size_t { 1 });
    QCOMPARE(curves.at(0).column, size_t { 0 });
    QCOMPARE(curves.at(0).values.size(), song.lineCount(0));
    QVERIFY(!curves.at(0).values.at(1).has_value());
    QCOMPARE(*curves.at(0).values.at(2), 0.0);
    QCOMPARE(*curves.at(0).values.at(4), 0.5);
    QCOMPARE(*curves.at(0).values.at(6), 1.0);
    QVERIFY(!curves.at(0).values.at(7).has_value());
}

void SongOverviewBuilderTest::test_build_automation_shouldNameItsAutomation()
{
    Song song;
    AutomationService automationService { nullptr };
    const auto pitchBendId = automationService.addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, "Dive", true);
    const auto midiCcId = automationService.addMidiCcAutomation(0, 1, 0, 74, 0, 8, 0, 127, {}, true, 0, 0);

    const auto overview = SongOverview::build(song, automationService);
    const auto & curves = patternOf(overview, 0).curves;

    QCOMPARE(curves.size(), size_t { 2 });
    const auto pitchBend = std::ranges::find_if(curves, [](auto && curve) { return curve.track == 0; });
    const auto midiCc = std::ranges::find_if(curves, [](auto && curve) { return curve.track == 1; });
    QCOMPARE(pitchBend->kind, static_cast<int>(AutomationService::AutomationKind::PitchBend));
    QCOMPARE(pitchBend->automationId, static_cast<uint64_t>(pitchBendId));
    QCOMPARE(pitchBend->comment, std::string { "Dive" });
    QVERIFY(!pitchBend->controller.has_value());
    QCOMPARE(midiCc->kind, static_cast<int>(AutomationService::AutomationKind::MidiCc));
    QCOMPARE(midiCc->automationId, static_cast<uint64_t>(midiCcId));
    QVERIFY(midiCc->comment.empty());
    QCOMPARE(midiCc->controller, std::optional<uint8_t> { 74 });
}

void SongOverviewBuilderTest::test_build_automation_disabled_shouldBeLeftOut()
{
    Song song;
    AutomationService automationService { nullptr };
    automationService.addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, {}, false);

    const auto overview = SongOverview::build(song, automationService);

    QVERIFY(patternOf(overview, 0).curves.empty());
}

void SongOverviewBuilderTest::test_build_automation_repeatedPattern_shouldBeBuiltOnce()
{
    Song song;
    song.createPattern(1);
    song.setLength(3);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 1);
    song.setPatternAtSongPosition(2, 0);
    AutomationService automationService { nullptr };
    automationService.addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, {}, true);

    const auto overview = SongOverview::build(song, automationService);

    QCOMPARE(patternOf(overview, 0).curves.size(), size_t { 1 });
    QVERIFY(patternOf(overview, 1).curves.empty());
}

void SongOverviewBuilderTest::test_build_automation_withoutAutomationService_shouldHaveNoCurves()
{
    Song song;
    AutomationService automationService { nullptr };
    automationService.addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, {}, true);

    const auto overview = SongOverview::build(song);

    QVERIFY(patternOf(overview, 0).curves.empty());
}

void SongOverviewBuilderTest::test_controller_automationAdded_shouldRebuild()
{
    const auto editorService = std::make_shared<EditorService>();
    const auto automationService = std::make_shared<AutomationService>(nullptr);
    SongOverviewController controller { editorService, nullptr, nullptr, automationService };
    controller.setActive(true);
    QVERIFY(controller.overview().patterns.at(0).curves.empty());

    automationService->addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, {}, true);

    QTRY_COMPARE(controller.overview().patterns.at(0).curves.size(), size_t { 1 });
}

void SongOverviewBuilderTest::test_noteAt_overlappingNotes_shouldReturnTheTopOne()
{
    Song song;
    song.addColumn(0);
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOn(song, 0, 0, 1, 0, 60);
    setNoteOn(song, 0, 1, 0, 0, 60);

    const auto overview = SongOverview::build(song);
    const auto note = overview.noteAt(0, 0, 1.0, 60.0, 0.5);

    QVERIFY(note.has_value());
    QCOMPARE(note->track, size_t { 0 });
    QCOMPARE(note->column, size_t { 1 });
}

void SongOverviewBuilderTest::test_noteAt_outsideTolerance_shouldReturnNothing()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOff(song, 0, 0, 0, 4);

    const auto overview = SongOverview::build(song);

    QVERIFY(overview.noteAt(0, 0, 1.0, 60.4, 0.5).has_value());
    QVERIFY(!overview.noteAt(0, 0, 1.0, 62.0, 0.5).has_value());
    QVERIFY(!overview.noteAt(0, 0, 4.0, 60.0, 0.5).has_value());
    // Another track's lane does not see it
    QVERIFY(!overview.noteAt(0, 1, 1.0, 60.0, 0.5).has_value());
}

namespace {

Position notePosition(size_t track, size_t line, size_t column = 0)
{
    Position position;
    position.track = track;
    position.column = column;
    position.line = line;
    return position;
}

std::vector<uint8_t> pitchesOf(const SongOverview & overview)
{
    std::vector<uint8_t> pitches;
    for (auto && note : overview.patterns.at(0).notes) {
        pitches.push_back(note.pitch);
    }
    return pitches;
}

} // namespace

void SongOverviewBuilderTest::test_notesIn_shouldReturnTheNotesReachingIntoTheRange()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOn(song, 0, 0, 0, 4, 64);
    setNoteOn(song, 0, 0, 0, 8, 60);
    const auto overview = SongOverview::build(song);

    // The note at 4 lasts to 8: a range from 3 reaches into the first one's end too
    QCOMPARE(overview.notesIn(0, 0, 4.5, 6.0, 0.0, 127.0), std::vector<Position> { notePosition(0, 4) });
    QCOMPARE(overview.notesIn(0, 0, 3.0, 6.0, 0.0, 127.0), (std::vector<Position> { notePosition(0, 0), notePosition(0, 4) }));
    // Where a bar ends is not in it
    QCOMPARE(overview.notesIn(0, 0, 8.0, 8.5, 0.0, 127.0), std::vector<Position> { notePosition(0, 8) });
}

void SongOverviewBuilderTest::test_notesIn_shouldKeepToItsTrackAndPitches()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 0, 60);
    setNoteOn(song, 0, 0, 0, 4, 64);
    setNoteOn(song, 0, 1, 0, 0, 64);
    const auto overview = SongOverview::build(song);

    QCOMPARE(overview.notesIn(0, 0, 0.0, 16.0, 63.0, 65.0), std::vector<Position> { notePosition(0, 4) });
    QCOMPARE(overview.notesIn(0, 1, 0.0, 16.0, 0.0, 127.0), std::vector<Position> { notePosition(1, 0) });
    QVERIFY(overview.notesIn(1, 0, 0.0, 16.0, 0.0, 127.0).empty());
}

void SongOverviewBuilderTest::test_controller_toggleNote_shouldSelectAndDeselect()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 0, 0, 4, 60);
    context.controller->setActive(true);

    context.controller->toggleNote(0, 0, 0, 4);
    QCOMPARE(context.controller->selectionCount(), 1);
    QVERIFY(context.controller->isNoteSelected(0, 0, 0, 4));

    // Not a note: nothing to select
    context.controller->toggleNote(0, 0, 0, 5);
    QCOMPARE(context.controller->selectionCount(), 1);

    context.controller->toggleNote(0, 0, 0, 4);
    QCOMPARE(context.controller->selectionCount(), 0);
}

void SongOverviewBuilderTest::test_controller_selectAll_tracks_shouldSelectOnlyTheirNotes()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 0, 0, 0, 60);
    setNoteOn(*context.song, 0, 1, 0, 0, 60);
    setNoteOn(*context.song, 0, 2, 0, 0, 60);
    context.controller->setActive(true);

    context.controller->selectAll({ 0, 2 });
    QCOMPARE(context.controller->selectionCount(), 2);
    QVERIFY(!context.controller->isNoteSelected(0, 1, 0, 0));

    context.controller->selectAll({});
    QCOMPARE(context.controller->selectionCount(), 3);
}

void SongOverviewBuilderTest::test_controller_deleteSelection_shouldBeOneUndoStep()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 0, 0, 0, 60);
    setNoteOn(*context.song, 0, 1, 0, 4, 64);
    setNoteOn(*context.song, 0, 1, 0, 8, 67);
    context.controller->setActive(true);
    context.controller->selectNotes({ notePosition(0, 0), notePosition(1, 8) }, false);

    QVERIFY(context.controller->deleteSelection());
    context.controller->refresh();

    QCOMPARE(context.controller->selectionCount(), 0);
    QCOMPARE(pitchesOf(context.controller->overview()), std::vector<uint8_t> { 64 });

    context.editorService->undo();
    context.controller->refresh();
    QCOMPARE(context.controller->overview().patterns.at(0).notes.size(), size_t { 3 });
}

void SongOverviewBuilderTest::test_controller_transposeSelection_shouldKeepTheSelection()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 0, 0, 0, 60);
    setNoteOn(*context.song, 0, 1, 0, 4, 64);
    context.controller->setActive(true);
    context.controller->selectAll({});

    QVERIFY(context.controller->transposeSelection(-12));
    context.controller->refresh();

    QCOMPARE(pitchesOf(context.controller->overview()), (std::vector<uint8_t> { 48, 52 }));
    QCOMPARE(context.controller->selectionCount(), 2);
}

void SongOverviewBuilderTest::test_controller_selection_noteGone_shouldBePruned()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 0, 0, 0, 60);
    setNoteOn(*context.song, 0, 0, 0, 4, 64);
    context.controller->setActive(true);
    context.controller->selectAll({});

    QVERIFY(context.editorService->requestNoteDelete(0, 0, 0, 4));
    context.controller->refresh();

    QCOMPARE(context.controller->selectionCount(), 1);
    QVERIFY(context.controller->isNoteSelected(0, 0, 0, 0));
}

void SongOverviewBuilderTest::test_controller_inactive_shouldClearTheSelection()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 0, 0, 0, 60);
    context.controller->setActive(true);
    context.controller->selectAll({});

    context.controller->setActive(false);
    context.controller->setActive(true);

    QCOMPARE(context.controller->selectionCount(), 0);
}

void SongOverviewBuilderTest::test_controller_targetAt_note_shouldGoToItsTrackColumnAndStart()
{
    const auto context = createControllerContext();
    setNoteOn(*context.song, 0, 3, 0, 8, 60);
    context.controller->setActive(true);

    const auto target = context.controller->targetAt(0, 3, 10.5, 60.0, 0.5);

    QVERIFY(target["valid"].toBool());
    QVERIFY(target["isNote"].toBool());
    QCOMPARE(target["track"].toULongLong(), quint64 { 3 });
    QCOMPARE(target["column"].toULongLong(), quint64 { 0 });
    QCOMPARE(target["line"].toULongLong(), quint64 { 8 });
    QCOMPARE(target["noteName"].toString(), QString { "C-5" });
}

void SongOverviewBuilderTest::test_controller_targetAt_emptyLane_shouldGoToTheLanesTrack()
{
    const auto context = createControllerContext();
    context.editorService->requestPosition(0, 5, 0, 0, 0);
    context.controller->setActive(true);

    const auto target = context.controller->targetAt(0, 2, 12.7, 60.0, 0.5);

    QVERIFY(target["valid"].toBool());
    QVERIFY(!target["isNote"].toBool());
    QCOMPARE(target["track"].toULongLong(), quint64 { 2 });
    QCOMPARE(target["column"].toULongLong(), quint64 { 0 });
    QCOMPARE(target["line"].toULongLong(), quint64 { 12 });
}

void SongOverviewBuilderTest::test_controller_targetAt_strip_shouldKeepTheCursorsTrack()
{
    const auto context = createControllerContext();
    context.editorService->requestPosition(0, 5, 0, 0, 0);
    context.controller->setActive(true);

    const auto target = context.controller->targetAt(0, -1, 0.0, 0.0, 0.0);

    QVERIFY(target["valid"].toBool());
    QCOMPARE(target["track"].toULongLong(), quint64 { 5 });
    QCOMPARE(target["line"].toULongLong(), quint64 { 0 });
}

void SongOverviewBuilderTest::test_controller_targetAt_repeatedPattern_shouldGoToTheClickedRow()
{
    const auto context = createControllerContext();
    context.song->createPattern(1);
    context.song->setLength(3);
    context.song->setPatternAtSongPosition(1, 1);
    context.song->setPatternAtSongPosition(2, 0);
    context.controller->setActive(true);

    const auto target = context.controller->targetAt(2, 0, 0.0, 60.0, 0.5);

    QCOMPARE(target["position"].toULongLong(), quint64 { 2 });
    QCOMPARE(target["pattern"].toULongLong(), quint64 { 0 });
}

void SongOverviewBuilderTest::test_controller_playhead_whenStopped_shouldFollowTheEditor()
{
    const auto context = createControllerContext();
    context.song->createPattern(1);
    context.song->setLength(2);
    context.song->setPatternAtSongPosition(1, 1);
    context.controller->setActive(true);

    context.editorService->setSongPosition(1);
    context.editorService->requestPosition(1, 0, 0, 6, 0);

    QCOMPARE(context.controller->playheadRow(), 1);
    QCOMPARE(context.controller->playheadLine(), 6.0);
    QCOMPARE(context.controller->playheadSongLine(), static_cast<double>(context.song->lineCount(0)) + 6.0);
}

void SongOverviewBuilderTest::test_controller_inactive_shouldNotBuild()
{
    const auto context = createControllerContext();

    QCOMPARE(context.controller->rowCount(), 0);
    context.controller->setActive(true);
    QCOMPARE(context.controller->rowCount(), 1);
    context.controller->setActive(false);
    QCOMPARE(context.controller->rowCount(), 0);
}

void SongOverviewBuilderTest::test_controller_notesStartingIn_shouldReturnTheNotesOfTheLines()
{
    const auto context = createControllerContext();
    context.song->setLength(3);
    context.song->setSkipped(2, true);
    setNoteOn(*context.song, 0, 1, 0, 0, 60, 127);
    setNoteOn(*context.song, 0, 0, 0, 4, 48, 64);
    context.controller->setActive(true);

    // The second time the pattern plays, on the timeline after the first
    const auto atStart = context.controller->notesStartingIn(1, 0.0, 1.0);
    QCOMPARE(atStart.size(), 1);
    const auto note = atStart.at(0).toMap();
    QCOMPARE(note["lane"].toInt(), 1);
    QCOMPARE(note["pitch"].toInt(), 60);
    QCOMPARE(note["velocity"].toInt(), 127);
    QCOMPARE(note["songLine"].toDouble(), static_cast<double>(context.song->lineCount(0)));

    // A range of lines takes every note in it, and none past it
    QCOMPARE(context.controller->notesStartingIn(0, 0.0, 5.0).size(), 2);
    QCOMPARE(context.controller->notesStartingIn(0, 1.0, 4.0).size(), 0);
    // A skipped position plays nothing
    QCOMPARE(context.controller->notesStartingIn(2, 0.0, 5.0).size(), 0);
}

void SongOverviewBuilderTest::test_build_positionMutes_shouldBeOnTheirRowsOnly()
{
    Song song;
    song.setLength(3);
    song.setTrackMutedAtPosition(1, 2, true);
    song.setColumnMutedAtPosition(2, 0, 0, true);

    const auto overview = SongOverview::build(song);

    QVERIFY(!overview.rows.at(0).hasMutes());
    QVERIFY(overview.rows.at(1).isSilenced(2, 0));
    QVERIFY(!overview.rows.at(1).isSilenced(0, 0));
    QVERIFY(overview.rows.at(2).isSilenced(0, 0));
    QVERIFY(!overview.rows.at(2).isSilenced(2, 0));
}

void SongOverviewBuilderTest::test_controller_notesStartingIn_positionMuted_shouldLeaveTheMutedNotesOut()
{
    const auto context = createControllerContext();
    context.song->setLength(2);
    setNoteOn(*context.song, 0, 0, 0, 0, 60, 100);
    setNoteOn(*context.song, 0, 1, 0, 0, 64, 100);
    context.song->setTrackMutedAtPosition(1, 0, true);
    context.controller->setActive(true);

    QCOMPARE(context.controller->notesStartingIn(0, 0.0, 1.0).size(), 2);
    // Only the other track's note lights up where track 0 is muted
    const auto notes = context.controller->notesStartingIn(1, 0.0, 1.0);
    QCOMPARE(notes.size(), 1);
    QCOMPARE(notes.at(0).toMap()["pitch"].toInt(), 64);
}

void SongOverviewBuilderTest::test_controller_targetAt_positionMuted_shouldSayWhatIsMuted()
{
    const auto context = createControllerContext();
    context.song->setLength(2);
    context.song->addColumn(2);
    context.song->setColumnMutedAtPosition(1, 2, 0, true);
    context.controller->setActive(true);

    const auto target = context.controller->targetAt(1, 2, 3.0, 60.0, 0.5);

    QVERIFY(target["valid"].toBool());
    QCOMPARE(target["position"].toULongLong(), quint64 { 1 });
    QVERIFY(!target["trackMutedAtPosition"].toBool());
    QVERIFY(target["columnMutedAtPosition"].toBool());
    QCOMPARE(target["columnNumber"].toInt(), 1);
    QCOMPARE(target["columnCount"].toInt(), 2);

    const auto other = context.controller->targetAt(0, 2, 3.0, 60.0, 0.5);
    QVERIFY(!other["columnMutedAtPosition"].toBool());
}

void SongOverviewBuilderTest::test_controller_positionMuted_shouldRebuild()
{
    const auto context = createControllerContext();
    context.song->setLength(2);
    context.controller->setActive(true);
    QVERIFY(!context.controller->overview().rows.at(1).hasMutes());

    context.editorService->setTrackMutedAtPosition(1, 3, true);
    QCoreApplication::processEvents();

    QVERIFY(context.controller->overview().rows.at(1).isSilenced(3, 0));
}

void SongOverviewBuilderTest::test_setClips_shouldPlaceTheClipCutToItsPattern()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);
    auto clip = makeClip(1, 60, 48000); // A second, eight lines
    clip.delayTicks = song.ticksPerLine() / 2;
    song.setAudioClips(0, 0, 0, { makeClip(2, 4, 48000), clip });
    auto overview = SongOverview::build(song);

    overview.setClips(song, clipsOf(song));

    const auto & clips = patternOf(overview, 0).clips;
    QCOMPARE(clips.size(), size_t { 2 });
    QCOMPARE(clips.at(0).startLine, 4.0);
    QCOMPARE(clips.at(0).lengthLines, 8.0);
    QCOMPARE(clips.at(1).startLine, 60.5);
    QCOMPARE(clips.at(1).lengthLines, 3.5);
}

void SongOverviewBuilderTest::test_setClips_severalColumns_shouldShareTheLane()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    song.setAudioClips(0, 0, 0, { makeClip(1, 0, 480000) });
    song.setAudioClips(0, 0, 2, { makeClip(2, 0, 480000) });
    auto overview = SongOverview::build(song);

    overview.setClips(song, clipsOf(song));

    // The column without audio takes no room
    QCOMPARE(overview.tracks.at(0).clipColumns, (std::vector<size_t> { 0, 2 }));
    QVERIFY(overview.tracks.at(1).clipColumns.empty());
    QCOMPARE(overview.clipAt(0, 0, 1.0, 0.2)->audio.id, uint64_t { 1 });
    QCOMPARE(overview.clipAt(0, 0, 1.0, 0.8)->audio.id, uint64_t { 2 });
    QVERIFY(!overview.clipAt(0, 1, 1.0, 0.2));
}

void SongOverviewBuilderTest::test_controller_targetAt_audioClip_shouldGoToItsColumn()
{
    const auto context = createControllerContext();
    context.song->addColumn(2);
    context.song->setAudioClips(0, 2, 1, { makeClip(1, 4, 48000) });
    context.controller->setActive(true);

    const auto target = context.controller->targetAt(0, 2, 5.5, 60.0, 0.5, 0.5);

    QVERIFY(target["isClip"].toBool());
    QVERIFY(!target["isNote"].toBool());
    QCOMPARE(target["clipName"].toString(), QString { "take" });
    QCOMPARE(target["column"].toULongLong(), quint64 { 1 });
    QCOMPARE(target["line"].toULongLong(), quint64 { 5 });
    QVERIFY(!context.controller->targetAt(0, 2, 1.0, 60.0, 0.5, 0.5).contains("isClip"));
}

void SongOverviewBuilderTest::test_controller_targetAt_noteOnAudioClip_shouldBeTheNote()
{
    const auto context = createControllerContext();
    context.song->setAudioClips(0, 0, 0, { makeClip(1, 0, 480000) });
    setNoteOn(*context.song, 0, 0, 0, 0, 60);
    context.controller->setActive(true);

    QVERIFY(context.controller->targetAt(0, 0, 1.0, 60.0, 0.5, 0.5)["isNote"].toBool());
    QVERIFY(context.controller->targetAt(0, 0, 1.0, 64.0, 0.5, 0.5)["isClip"].toBool());
}

void SongOverviewBuilderTest::test_controller_audioClipsChanged_shouldRebuild()
{
    const auto context = createControllerContext();
    context.controller->setActive(true);
    QVERIFY(patternOf(context.controller->overview(), 0).clips.empty());

    context.editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 0, 48000) });
    QCoreApplication::processEvents();
    QCOMPARE(patternOf(context.controller->overview(), 0).clips.size(), size_t { 1 });

    context.editorService->undo();
    QCoreApplication::processEvents();
    QVERIFY(patternOf(context.controller->overview(), 0).clips.empty());
}

void SongOverviewBuilderTest::test_controller_tempoChanged_shouldChangeTheClipLength()
{
    const auto context = createControllerContext();
    context.editorService->setBeatsPerMinute(120);
    context.song->setAudioClips(0, 0, 0, { makeClip(1, 0, 48000) });
    context.controller->setActive(true);
    const auto length = patternOf(context.controller->overview(), 0).clips.at(0).lengthLines;

    context.editorService->setBeatsPerMinute(60);
    QCoreApplication::processEvents();

    QCOMPARE(patternOf(context.controller->overview(), 0).clips.at(0).lengthLines, length / 2.0);
}

void SongOverviewBuilderTest::test_controller_recordingShown_shouldShowTheRecording()
{
    const auto editorService = std::make_shared<EditorService>();
    const auto audioClipService = std::make_shared<AudioClipService>(editorService);
    SongOverviewController controller { editorService, nullptr, nullptr, nullptr, nullptr, audioClipService };
    controller.setActive(true);
    QSignalSpy overviewSpy { &controller, &SongOverviewController::overviewChanged };
    QSignalSpy clipsSpy { &controller, &SongOverviewController::clipsChanged };

    audioClipService->showRecording("take.wav", { { -0.5f, 0.25f } }, { { { 0, 1, 0 }, { makeClip(1, 0, 48000) } } });

    // A take grows many times a second, which must not rebuild the notes
    QCOMPARE(clipsSpy.count(), 1);
    QCOMPARE(overviewSpy.count(), 0);
    const auto & clips = patternOf(controller.overview(), 0).clips;
    QCOMPARE(clips.size(), size_t { 1 });
    const auto shape = controller.clipShape(clips.at(0));
    QCOMPARE(shape.peakAt(0.0, 128.0), (std::optional<WaveformPeak> { { -0.5f, 0.25f } }));

    audioClipService->endRecording();
    QVERIFY(patternOf(controller.overview(), 0).clips.empty());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(song_overview_builder_test, noteahead::SongOverviewBuilderTest)
