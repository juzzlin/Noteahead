// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "song_test.hpp"

#include "../../application/position.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../domain/midi/midi_cc_data.hpp"
#include "../../domain/tracker/auto_note_off_offset.hpp"
#include "../../domain/tracker/column_settings.hpp"
#include "../../domain/tracker/event.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/line.hpp"
#include "../../domain/tracker/musical_key.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/pattern.hpp"
#include "../../domain/tracker/song.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace noteahead {

void SongTest::test_autoNoteOffOffset_milliseconds_shouldCalculateCorrectOffset()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);
    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 125ms });

    QCOMPARE(song.autoNoteOffOffsetTicks(), 24);

    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 250ms });

    QCOMPARE(song.autoNoteOffOffsetTicks(), 48);

    song.setBeatsPerMinute(240);

    QCOMPARE(song.autoNoteOffOffsetTicks(), 96);

    song.setLinesPerBeat(2);

    QCOMPARE(song.autoNoteOffOffsetTicks(), 48);

    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 0ms });

    QCOMPARE(song.autoNoteOffOffsetTicks(), 0);
}

void SongTest::test_autoNoteOffOffset_sync_shouldCalculateCorrectOffset()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);

    // A whole note is four beats, so 1/16 is a quarter of a beat: one line of 24 ticks.
    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 16 });

    QCOMPARE(song.autoNoteOffOffsetTicks(), 24);

    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 32 });

    QCOMPARE(song.autoNoteOffOffsetTicks(), 12);

    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 64 });

    QCOMPARE(song.autoNoteOffOffsetTicks(), 6);
}

void SongTest::test_autoNoteOffOffset_sync_shouldNotDependOnTempo()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);
    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 16 });

    const auto ticksAt120 = song.autoNoteOffOffsetTicks();

    song.setBeatsPerMinute(240);

    // Sync mode is in note lengths, so the tick count is the same however fast the song runs. It is
    // the milliseconds those ticks take that changes.
    QCOMPARE(song.autoNoteOffOffsetTicks(), ticksAt120);
}

void SongTest::test_autoNoteOffOffset_notSet_shouldUseDefault()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);

    QVERIFY(!song.settings().autoNoteOffOffset().has_value());
    // The 25 ms default: a fifth of a line at 120 BPM and four lines per beat.
    QCOMPARE(song.autoNoteOffOffsetTicks(), 4);
}

void SongTest::test_createPattern_columnAdded_shouldCreatePattern()
{
    Song song;

    song.addColumn(0);
    song.addColumn(2);
    song.addColumn(4);
    song.addColumn(6);
    song.addColumn(6);
    song.createPattern(1);

    QCOMPARE(song.patternCount(), 2);
    QCOMPARE(song.trackCount(0), song.trackCount(1));
    for (size_t i = 0; i < song.trackCount(0); i++) {
        QCOMPARE(song.columnCount(0, i), song.columnCount(1, i));
    }
    QCOMPARE(song.lineCount(0), song.lineCount(1));
}

void SongTest::test_hasData_emptySong_shouldReturnFalse()
{
    Song song;

    QVERIFY(!song.hasData());
}

void SongTest::test_hasData_noteOnAdded_shouldHaveData()
{
    Song song;

    song.noteDataAtPosition({ 0, 0, 0, 42, 0 })->setAsNoteOn(60, 100);

    QVERIFY(song.hasData());
}

void SongTest::test_hasData_noteOffAdded_shouldHaveData()
{
    Song song;

    song.noteDataAtPosition({ 0, 0, 0, 42, 0 })->setAsNoteOff(60);

    QVERIFY(song.hasData());
}

void SongTest::test_nextNoteDataOnSameColumn_noteOn_shouldFindNoteData()
{
    Song song;
    const Position notePosition = { 0, 1, 0, 8, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOn(60, 100);

    const Position testPosition1 = { 0, 0, 0, 0, 0 };
    auto nextPosition = song.nextNoteDataOnSameColumn(testPosition1);

    QCOMPARE(nextPosition, testPosition1);

    const Position testPosition2 = { 0, 1, 0, 4, 0 };
    nextPosition = song.nextNoteDataOnSameColumn(testPosition2);

    QCOMPARE(nextPosition, notePosition);
}

void SongTest::test_nextNoteDataOnSameColumn_noteOff_shouldFindNoteData()
{
    Song song;
    const Position notePosition = { 0, 1, 0, 8, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOff();

    const Position testPosition1 = { 0, 0, 0, 0, 0 };
    auto nextPosition = song.nextNoteDataOnSameColumn(testPosition1);

    QCOMPARE(nextPosition, testPosition1);

    const Position testPosition2 = { 0, 1, 0, 4, 0 };
    nextPosition = song.nextNoteDataOnSameColumn(testPosition2);

    QCOMPARE(nextPosition, notePosition);
}

void SongTest::test_prevNoteDataOnSameColumn_noteOn_shouldFindNoteData()
{
    Song song;
    const Position notePosition = { 0, 1, 0, 8, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOn(60, 100);

    const Position testPosition1 = { 0, 0, 0, 0, 0 };
    auto prevPosition = song.prevNoteDataOnSameColumn(testPosition1);

    QCOMPARE(prevPosition, testPosition1);

    const Position testPosition2 = { 0, 1, 0, 12, 0 };
    prevPosition = song.prevNoteDataOnSameColumn(testPosition2);

    QCOMPARE(prevPosition, notePosition);
}

void SongTest::test_prevNoteDataOnSameColumn_noteOff_shouldFindNoteData()
{
    Song song;
    const Position notePosition = { 0, 1, 0, 8, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOff();

    const Position testPosition1 = { 0, 0, 0, 0, 0 };
    auto prevPosition = song.prevNoteDataOnSameColumn(testPosition1);

    QCOMPARE(prevPosition, testPosition1);

    const Position testPosition2 = { 0, 1, 0, 12, 0 };
    prevPosition = song.prevNoteDataOnSameColumn(testPosition2);

    QCOMPARE(prevPosition, notePosition);
}

void SongTest::test_renderToEvents_clockEvents_shouldRenderClockEvents()
{
    Song song;
    auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 2);

    const auto instrument1 = std::make_shared<Instrument>("MyPort");
    song.setInstrument(0, instrument1);
    auto settings = instrument1->settings();
    settings.timing.sendMidiClock = true;
    instrument1->setSettings(settings);

    events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 194);

    const auto instrument2 = std::make_shared<Instrument>("MyPort");
    song.setInstrument(1, instrument2);
    settings = instrument2->settings();
    settings.timing.sendMidiClock = true;
    instrument2->setSettings(settings);

    events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 194);

    const auto instrument3 = std::make_shared<Instrument>("MyOtherPort");
    song.setInstrument(2, instrument3);
    settings = instrument3->settings();
    settings.timing.sendMidiClock = true;
    instrument3->setSettings(settings);

    events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 386);
}

void SongTest::test_renderToEvents_positiveDelaySet_shouldApplyDelay()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(8);

    const auto instrument1 = std::make_shared<Instrument>("DelayedInstrument1");
    song.setInstrument(0, instrument1);
    auto settings1 = instrument1->settings();
    settings1.timing.delay = 42ms;
    instrument1->setSettings(settings1);

    const auto instrument2 = std::make_shared<Instrument>("DelayedInstrument2");
    song.setInstrument(1, instrument2);
    auto settings2 = instrument2->settings();
    settings2.timing.delay = 666ms;
    instrument2->setSettings(settings2);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    const auto noteOn = events.at(1);
    const double msPerTick = 60000.0 / static_cast<double>(song.beatsPerMinute() * song.linesPerBeat() * song.ticksPerLine());
    const auto delay = static_cast<size_t>(std::round(static_cast<double>(instrument1->settings().timing.delay.count()) / msPerTick));
    QCOMPARE(noteOn->tick(), delay);
}

void SongTest::test_renderToEvents_negativeDelaySet_shouldApplyShiftedDelay()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(8);

    const auto instrument1 = std::make_shared<Instrument>("DelayedInstrument1");
    song.setInstrument(0, instrument1);
    auto settings1 = instrument1->settings();
    settings1.timing.delay = 42ms;
    instrument1->setSettings(settings1);

    const auto instrument2 = std::make_shared<Instrument>("DelayedInstrument2");
    song.setInstrument(1, instrument2);
    auto settings2 = instrument2->settings();
    settings2.timing.delay = -666ms;
    instrument2->setSettings(settings2);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    const auto noteOn = events.at(1);
    const double msPerTick = 60000.0 / static_cast<double>(song.beatsPerMinute() * song.linesPerBeat() * song.ticksPerLine());
    const auto delay = static_cast<size_t>(std::round(static_cast<double>(instrument1->settings().timing.delay.count() - instrument2->settings().timing.delay.count()) / msPerTick));
    QCOMPARE(noteOn->tick(), delay);
}

void SongTest::test_renderToEvents_columnDelaySet_shouldApplyDelay()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(8);

    const auto instrument1 = std::make_shared<Instrument>("DelayedInstrument1");
    song.setInstrument(0, instrument1);
    auto settings1 = instrument1->settings();
    settings1.timing.delay = 10ms;
    instrument1->setSettings(settings1);

    auto columnSettings = std::make_shared<ColumnSettings>();
    columnSettings->delay = 32ms;
    song.setColumnSettings(0, 0, columnSettings);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    const auto noteOn = events.at(1);
    const double msPerTick = 60000.0 / static_cast<double>(song.beatsPerMinute() * song.linesPerBeat() * song.ticksPerLine());
    const auto delay = static_cast<size_t>(std::round(static_cast<double>(instrument1->settings().timing.delay.count() + columnSettings->delay.count()) / msPerTick));
    QCOMPARE(noteOn->tick(), delay);
}

void SongTest::test_renderToEvents_noEvents_shouldAddStartAndEndOfSong()
{
    Song song;
    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 2);

    const auto startOfSong = events.at(0);
    QCOMPARE(startOfSong->tick(), 0);
    QCOMPARE(startOfSong->type(), Event::Type::StartOfSong);

    const auto endOfSong = events.at(1);
    QCOMPARE(endOfSong->tick(), song.lineCount(0) * song.ticksPerLine());
    QCOMPARE(endOfSong->type(), Event::Type::EndOfSong);
}

void SongTest::test_renderToEvents_noEvents_transportEnabled_shouldAddStartAndEndOfSong()
{
    Song song;
    const auto instrument1 = std::make_shared<Instrument>("");
    song.setInstrument(0, instrument1);
    auto settings = instrument1->settings();
    settings.timing.sendTransport = true;
    instrument1->setSettings(settings);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);

    auto event = events.at(0);
    QCOMPARE(event->tick(), 0);
    QCOMPARE(event->type(), Event::Type::StartOfSong);
    event = events.at(1);
    QCOMPARE(event->tick(), 0);
    QCOMPARE(event->type(), Event::Type::StartOfSong);
    event = events.at(2);
    QCOMPARE(event->tick(), song.lineCount(0) * song.ticksPerLine());
    QCOMPARE(event->type(), Event::Type::EndOfSong);
    event = events.at(3);
    QCOMPARE(event->tick(), song.lineCount(0) * song.ticksPerLine());
    QCOMPARE(event->type(), Event::Type::EndOfSong);
}

void SongTest::test_renderToEvents_noteOff_shouldMapNoteOff()
{
    Song song;
    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);
    const Position noteOffPosition = { 0, 0, 0, 1, 0 };
    song.noteDataAtPosition(noteOffPosition)->setAsNoteOff();

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);

    const auto noteOn = events.at(1);
    QCOMPARE(noteOn->tick(), 0 * song.ticksPerLine());
    QCOMPARE(noteOn->type(), Event::Type::NoteData);
    QCOMPARE(noteOn->noteData()->type(), NoteData::Type::NoteOn);
    QCOMPARE(noteOn->noteData()->note(), 60);
    QCOMPARE(noteOn->noteData()->velocity(), 100);

    const auto noteOff = events.at(2);
    QCOMPARE(noteOff->tick(), 1 * song.ticksPerLine());
    QCOMPARE(noteOff->type(), Event::Type::NoteData);
    QCOMPARE(noteOff->noteData()->type(), NoteData::Type::NoteOff);
    QCOMPARE(noteOff->noteData()->note(), 60);
    QCOMPARE(noteOff->noteData()->velocity(), 0);
}

void SongTest::test_renderToEvents_autoNoteOffOffsetLongerThanNoteGap_shouldNotLeaveNotesHanging()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);

    // A phrase whose notes sit one line apart. At this tempo a line is 125 ms, so the offset set
    // below reaches back further than the previous note-on.
    song.noteDataAtPosition({ 0, 0, 0, 0, 0 })->setAsNoteOn(57, 100);
    song.noteDataAtPosition({ 0, 0, 0, 1, 0 })->setAsNoteOn(65, 100);
    song.noteDataAtPosition({ 0, 0, 0, 2, 0 })->setAsNoteOn(67, 100);
    song.noteDataAtPosition({ 0, 0, 0, 3, 0 })->setAsNoteOn(65, 100);
    song.noteDataAtPosition({ 0, 0, 0, 4, 0 })->setAsNoteOff();

    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 250ms });

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);

    // Replay the events the way PlayerWorker does: bucketed by tick, and in list order within a tick.
    std::map<size_t, Song::EventList> eventsByTick;
    for (const auto & event : events) {
        eventsByTick[event->tick()].push_back(event);
    }

    std::set<uint8_t> sounding;
    std::vector<uint8_t> strayNoteOffs;
    for (const auto & [tick, tickEvents] : eventsByTick) {
        for (const auto & event : tickEvents) {
            const auto noteData = event->noteData();
            if (!noteData || !noteData->note().has_value()) {
                continue;
            }
            const auto note = static_cast<uint8_t>(noteData->note().value());
            if (noteData->type() == NoteData::Type::NoteOn) {
                sounding.insert(note);
            } else if (noteData->type() == NoteData::Type::NoteOff) {
                if (!sounding.erase(note)) {
                    strayNoteOffs.push_back(note);
                }
            }
        }
    }

    // A note-off placed before the note it ends is worse than useless: the tick map fires it first,
    // so it stops nothing, and the note-on that follows sounds for good because the note has already
    // been dropped from the active set and will never be given another note-off.
    QVERIFY2(strayNoteOffs.empty(),
             QString("%1 note-off(s) landed before the note they end, first was note %2").arg(strayNoteOffs.size()).arg(strayNoteOffs.empty() ? 0 : strayNoteOffs.front()).toUtf8().constData());
    QVERIFY2(sounding.empty(),
             QString("%1 note(s) were left hanging, first was note %2").arg(sounding.size()).arg(sounding.empty() ? 0 : *sounding.begin()).toUtf8().constData());
}

namespace {

//! Pan events the given song renders, as (tick, value) pairs, in list order.
std::vector<std::pair<size_t, uint8_t>> renderPanEvents(const Song & song)
{
    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    std::vector<std::pair<size_t, uint8_t>> panEvents;
    for (auto && event : events) {
        if (event->type() == Event::Type::MidiCcData) {
            if (const auto data = event->midiCcData(); data && data->controller() == Constants::panMidiCcController()) {
                panEvents.emplace_back(event->tick(), data->value());
            }
        }
    }
    return panEvents;
}

} // namespace

void SongTest::test_renderToEvents_panSetOnFirstColumn_shouldRenderPanEvent()
{
    Song song;
    const Position notePosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(notePosition)->setPan(100);

    const auto panEvents = renderPanEvents(song);
    QCOMPARE(panEvents.size(), 1);
    QCOMPARE(panEvents.at(0).first, 0);
    QCOMPARE(panEvents.at(0).second, 100);
}

void SongTest::test_renderToEvents_panSetOnSecondColumn_shouldRenderPanEvent()
{
    Song song;
    song.addColumn(0);
    const Position notePosition = { 0, 0, 1, 0, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(notePosition)->setPan(100);

    const auto panEvents = renderPanEvents(song);
    QCOMPARE(panEvents.size(), 1);
    QCOMPARE(panEvents.at(0).second, 100);
}

void SongTest::test_renderToEvents_panSetOnTwoColumns_shouldRenderAveragedPanEvent()
{
    Song song;
    song.addColumn(0);

    const Position firstColumnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(firstColumnPosition)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(firstColumnPosition)->setPan(0);

    const Position secondColumnPosition = { 0, 0, 1, 0, 0 };
    song.noteDataAtPosition(secondColumnPosition)->setAsNoteOn(64, 100);
    song.noteDataAtPosition(secondColumnPosition)->setPan(127);

    // A single averaged event, as MIDI CC 10 applies to the whole channel
    const auto panEvents = renderPanEvents(song);
    QCOMPARE(panEvents.size(), 1);
    QCOMPARE(panEvents.at(0).second, 64); // 127 / 2 rounded to nearest
}

void SongTest::test_renderToEvents_panSetWithoutNote_shouldRenderPanEvent()
{
    Song song;
    const Position panPosition = { 0, 0, 0, 3, 0 };
    song.noteDataAtPosition(panPosition)->setPan(20);

    const auto panEvents = renderPanEvents(song);
    QCOMPARE(panEvents.size(), 1);
    QCOMPARE(panEvents.at(0).first, 3 * song.ticksPerLine());
    QCOMPARE(panEvents.at(0).second, 20);
}

void SongTest::test_renderToEvents_panSetOnDelayedNote_shouldRenderPanEventBeforeNote()
{
    Song song;
    const Position notePosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(notePosition)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(notePosition)->setPan(100);
    song.noteDataAtPosition(notePosition)->setDelay(3);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    const auto pan = std::ranges::find_if(events, [](auto && event) { return event->type() == Event::Type::MidiCcData; });
    const auto noteOn = std::ranges::find_if(events, [](auto && event) { return event->type() == Event::Type::NoteData && event->noteData()->type() == NoteData::Type::NoteOn; });
    QVERIFY(pan != events.end());
    QVERIFY(noteOn != events.end());
    // The pan is set on the line's own tick so that it is in place before the delayed note
    QCOMPARE((*pan)->tick(), 0);
    QCOMPARE((*noteOn)->tick(), 3);
    QVERIFY(std::distance(events.begin(), pan) < std::distance(events.begin(), noteOn));
}

void SongTest::test_renderToEvents_playOrderSet_shouldRenderMultiplePatterns()
{
    Song song;
    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);
    const Position noteOffPosition = { 0, 0, 0, 1, 0 };
    song.noteDataAtPosition(noteOffPosition)->setAsNoteOff();

    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 0);

    song.setLength(1);
    auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);

    song.setLength(2);
    events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 6);

    auto noteOn = events.at(1);
    QCOMPARE(noteOn->tick(), 0 * song.ticksPerLine());
    QCOMPARE(noteOn->type(), Event::Type::NoteData);
    QCOMPARE(noteOn->noteData()->type(), NoteData::Type::NoteOn);
    QCOMPARE(noteOn->noteData()->note(), 60);
    QCOMPARE(noteOn->noteData()->velocity(), 100);

    auto noteOff = events.at(2);
    QCOMPARE(noteOff->tick(), 1 * song.ticksPerLine());
    QCOMPARE(noteOff->type(), Event::Type::NoteData);
    QCOMPARE(noteOff->noteData()->type(), NoteData::Type::NoteOff);
    QCOMPARE(noteOff->noteData()->note(), 60);
    QCOMPARE(noteOff->noteData()->velocity(), 0);

    noteOn = events.at(3);
    QCOMPARE(noteOn->tick(), song.ticksPerLine() * song.lineCount(0));
    QCOMPARE(noteOn->type(), Event::Type::NoteData);
    QCOMPARE(noteOn->noteData()->type(), NoteData::Type::NoteOn);
    QCOMPARE(noteOn->noteData()->note(), 60);
    QCOMPARE(noteOn->noteData()->velocity(), 100);

    noteOff = events.at(4);
    QCOMPARE(noteOff->tick(), song.ticksPerLine() * song.lineCount(0) + 1 * song.ticksPerLine());
    QCOMPARE(noteOff->type(), Event::Type::NoteData);
    QCOMPARE(noteOff->noteData()->type(), NoteData::Type::NoteOff);
    QCOMPARE(noteOff->noteData()->note(), 60);
    QCOMPARE(noteOff->noteData()->velocity(), 0);
}

namespace {

struct RenderedNote
{
    size_t tick;
    size_t track;
    size_t column;
    uint8_t note;

    bool operator==(const RenderedNote &) const = default;
};

std::vector<RenderedNote> renderedNotes(const Song & song, NoteData::Type type, size_t startPosition = 0)
{
    std::vector<RenderedNote> notes;
    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), startPosition);
    for (auto && event : events) {
        if (const auto noteData = event->noteData(); noteData && noteData->type() == type && noteData->note()) {
            notes.push_back({ event->tick(), noteData->track(), noteData->column(), *noteData->note() });
        }
    }
    std::ranges::sort(notes, [](auto && a, auto && b) {
        return std::tie(a.tick, a.track, a.column) < std::tie(b.tick, b.track, b.column);
    });
    return notes;
}

//! A note-on as the editor writes one, with its track and column in it
void setNoteOn(Song & song, size_t track, size_t column, size_t line, uint8_t note)
{
    NoteData noteData { track, column };
    noteData.setAsNoteOn(note, 100);
    song.setNoteDataAtPosition(noteData, { 0, track, column, line, 0 });
}

} // namespace

void SongTest::test_renderToEvents_trackMutedAtPosition_shouldLeaveOutItsNotesOnlyThere()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 60);
    setNoteOn(song, 1, 0, 0, 64);
    song.setLength(3);
    song.setTrackMutedAtPosition(1, 0, true);

    const size_t patternTicks = song.lineCount(0) * song.ticksPerLine();
    const auto noteOns = renderedNotes(song, NoteData::Type::NoteOn);

    const std::vector<RenderedNote> expected {
        { 0, 0, 0, 60 },
        { 0, 1, 0, 64 },
        // Position 1 plays track 1 alone
        { patternTicks, 1, 0, 64 },
        { 2 * patternTicks, 0, 0, 60 },
        { 2 * patternTicks, 1, 0, 64 },
    };
    QCOMPARE(noteOns, expected);
}

void SongTest::test_renderToEvents_columnMutedAtPosition_shouldLeaveOutOnlyThatColumn()
{
    Song song;
    song.addColumn(0);
    setNoteOn(song, 0, 0, 0, 60);
    setNoteOn(song, 0, 1, 0, 67);
    song.setLength(2);
    song.setColumnMutedAtPosition(1, 0, 1, true);

    const size_t patternTicks = song.lineCount(0) * song.ticksPerLine();
    const auto noteOns = renderedNotes(song, NoteData::Type::NoteOn);

    const std::vector<RenderedNote> expected {
        { 0, 0, 0, 60 },
        { 0, 0, 1, 67 },
        { patternTicks, 0, 0, 60 },
    };
    QCOMPARE(noteOns, expected);
}

void SongTest::test_renderToEvents_noteHeldIntoMutedPosition_shouldStopWhereThePositionStarts()
{
    Song song;
    // Held to the end of its pattern: nothing ends it until the next position's note would
    setNoteOn(song, 0, 0, 0, 60);
    song.setLength(2);
    song.setTrackMutedAtPosition(1, 0, true);

    const size_t patternTicks = song.lineCount(0) * song.ticksPerLine();

    QCOMPARE(renderedNotes(song, NoteData::Type::NoteOn), (std::vector<RenderedNote> { { 0, 0, 0, 60 } }));
    QCOMPARE(renderedNotes(song, NoteData::Type::NoteOff), (std::vector<RenderedNote> { { patternTicks, 0, 0, 60 } }));
}

void SongTest::test_renderToEvents_noteHeldOutOfMutedPosition_shouldNotSound()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 60);
    song.setLength(2);
    song.setTrackMutedAtPosition(0, 0, true);

    const size_t patternTicks = song.lineCount(0) * song.ticksPerLine();

    // Only position 1's note, and only its own note-off at the end of the song
    const auto noteOns = renderedNotes(song, NoteData::Type::NoteOn);
    QCOMPARE(noteOns, (std::vector<RenderedNote> { { patternTicks, 0, 0, 60 } }));
    const auto noteOffs = renderedNotes(song, NoteData::Type::NoteOff);
    QCOMPARE(noteOffs.size(), 1);
    QVERIFY(noteOffs.at(0).tick > patternTicks);
}

void SongTest::test_renderToEvents_startedAtMutedPosition_shouldPlayNothingThere()
{
    Song song;
    setNoteOn(song, 0, 0, 0, 60);
    song.setLength(3);
    song.setTrackMutedAtPosition(1, 0, true);

    const size_t patternTicks = song.lineCount(0) * song.ticksPerLine();

    QCOMPARE(renderedNotes(song, NoteData::Type::NoteOn, 1), (std::vector<RenderedNote> { { 2 * patternTicks, 0, 0, 60 } }));
}

void SongTest::test_deleteTrack_withPositionMutes_shouldForgetThem()
{
    Song song;
    song.setLength(2);
    song.setTrackMutedAtPosition(1, 1, true);
    song.setColumnMutedAtPosition(1, 1, 0, true);
    song.setTrackMutedAtPosition(1, 2, true);

    QVERIFY(song.deleteTrack(1));

    QVERIFY(!song.isTrackMutedAtPosition(1, 1));
    QVERIFY(!song.isColumnMutedAtPosition(1, 1, 0));
    QVERIFY(song.isTrackMutedAtPosition(1, 2));
}

void SongTest::test_deleteColumn_withPositionMutes_shouldForgetThem()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    song.setColumnMutedAtPosition(0, 0, 1, true);
    song.setColumnMutedAtPosition(0, 0, 2, true);

    QVERIFY(song.deleteColumn(0, 1));

    QVERIFY(!song.isColumnMutedAtPosition(0, 0, 1));
    QVERIFY(song.isColumnMutedAtPosition(0, 0, 2));
}

void SongTest::test_renderToEvents_singleEvent_shouldRenderEvent()
{
    Song song;
    song.noteDataAtPosition({ 0, 0, 0, 42, 0 })->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);

    const auto startOfSong = events.at(0);
    QCOMPARE(startOfSong->tick(), 0);
    QCOMPARE(startOfSong->type(), Event::Type::StartOfSong);

    const auto noteOn = events.at(1);
    QCOMPARE(noteOn->tick(), 42 * song.ticksPerLine());
    QCOMPARE(noteOn->type(), Event::Type::NoteData);
    QCOMPARE(noteOn->noteData()->type(), NoteData::Type::NoteOn);
    QCOMPARE(noteOn->noteData()->note(), 60);
    QCOMPARE(noteOn->noteData()->velocity(), 100);

    const auto endOfSong = events.at(2);
    QCOMPARE(endOfSong->tick(), song.lineCount(0) * song.ticksPerLine());
    QCOMPARE(endOfSong->type(), Event::Type::EndOfSong);

    const auto danglingNoteOff = events.at(3);
    QCOMPARE(danglingNoteOff->tick(), song.lineCount(0) * song.ticksPerLine() + 1);
    QCOMPARE(danglingNoteOff->type(), Event::Type::NoteData);
    QCOMPARE(danglingNoteOff->noteData()->type(), NoteData::Type::NoteOff);
    QCOMPARE(danglingNoteOff->noteData()->note(), 60);
}

void SongTest::test_renderToEvents_sameColumn_shouldAddNoteOff()
{
    Song song;
    song.noteDataAtPosition({ 0, 0, 0, 21, 0 })->setAsNoteOn(60, 100);
    song.noteDataAtPosition({ 0, 0, 0, 42, 0 })->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 6);

    auto noteOn = events.at(1);
    QCOMPARE(noteOn->tick(), 21 * song.ticksPerLine());
    QCOMPARE(noteOn->noteData()->type(), NoteData::Type::NoteOn);
    QCOMPARE(noteOn->noteData()->note(), 60);

    const auto noteOff = events.at(2);
    QCOMPARE(noteOff->tick(), 42 * song.ticksPerLine() - song.autoNoteOffOffsetTicks());
    QCOMPARE(noteOff->noteData()->type(), NoteData::Type::NoteOff);
    QCOMPARE(noteOff->noteData()->note(), 60);

    noteOn = events.at(3);
    QCOMPARE(noteOn->tick(), 42 * song.ticksPerLine());
    QCOMPARE(noteOn->noteData()->type(), NoteData::Type::NoteOn);
    QCOMPARE(noteOn->noteData()->note(), 60);
}

void SongTest::test_renderToEvents_chordAutomation_shouldRenderChordNotes()
{
    Song song;
    auto settings = std::make_shared<ColumnSettings>();
    settings->chordAutomationSettings.note1.offset = 4;
    settings->chordAutomationSettings.note1.velocity = 80;
    settings->chordAutomationSettings.note2.offset = 7;
    settings->chordAutomationSettings.note2.velocity = 60;
    song.setColumnSettings(0, 0, settings);

    song.noteDataAtPosition({ 0, 0, 0, 0, 0 })->setAsNoteOn(60, 100);
    song.noteDataAtPosition({ 0, 0, 0, 1, 0 })->setAsNoteOff();

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 8);

    const auto rootNoteOn = events.at(1);
    QCOMPARE(rootNoteOn->noteData()->note(), 60);
    QCOMPARE(rootNoteOn->noteData()->velocity(), 100);

    const auto chordNote1On = events.at(2);
    QCOMPARE(chordNote1On->noteData()->note(), 64);
    QCOMPARE(chordNote1On->noteData()->velocity(), 80);

    const auto chordNote2On = events.at(3);
    QCOMPARE(chordNote2On->noteData()->note(), 67);
    QCOMPARE(chordNote2On->noteData()->velocity(), 60);

    const auto rootNoteOff = events.at(4);
    QCOMPARE(rootNoteOff->noteData()->note(), 60);
    QCOMPARE(rootNoteOff->noteData()->type(), NoteData::Type::NoteOff);

    const auto chordNote1Off = events.at(5);
    QCOMPARE(chordNote1Off->noteData()->note(), 64);
    QCOMPARE(chordNote1Off->noteData()->type(), NoteData::Type::NoteOff);

    const auto chordNote2Off = events.at(6);
    QCOMPARE(chordNote2Off->noteData()->note(), 67);
    QCOMPARE(chordNote2Off->noteData()->type(), NoteData::Type::NoteOff);
}

void SongTest::test_renderToEvents_transposeSet_shouldApplyTranspose()
{
    Song song;

    const auto instrument1 = std::make_shared<Instrument>("TransposedInstrument1");
    song.setInstrument(0, instrument1);
    auto settings1 = instrument1->settings();
    settings1.transpose = 13;
    instrument1->setSettings(settings1);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    auto noteOn = events.at(1);
    QCOMPARE(noteOn->noteData()->note(), 73);

    settings1.transpose = -11;
    instrument1->setSettings(settings1);

    events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    noteOn = events.at(1);
    QCOMPARE(noteOn->noteData()->note(), 49);
}

void SongTest::test_renderToEvents_columnTransposeSet_shouldApplyTranspose()
{
    Song song;

    const auto instrument1 = std::make_shared<Instrument>("Instrument1");
    song.setInstrument(0, instrument1);
    auto instSettings = instrument1->settings();
    instSettings.transpose = 2;
    instrument1->setSettings(instSettings);

    const auto colSettings = std::make_shared<ColumnSettings>();
    colSettings->transpose = 10;
    song.setColumnSettings(0, 0, colSettings);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    const auto noteOn = events.at(1);
    // 60 + 2 (instrument) + 10 (column) = 72
    QCOMPARE(noteOn->noteData()->note(), 72);
}

void SongTest::test_renderToEvents_midiDelaySet_shouldApplyDelay()
{
    Song song;

    const auto instrument1 = std::make_shared<Instrument>("Instrument1");
    song.setInstrument(0, instrument1);

    const auto colSettings = std::make_shared<ColumnSettings>();
    colSettings->midiDelayEnabled = true;
    colSettings->midiDelayLines = 1.0;
    colSettings->midiDelayFeedback = 50;
    colSettings->midiDelayMaxRepetitions = 2;
    song.setColumnSettings(0, 0, colSettings);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    // StartOfSong, NoteOn (0), NoteOn (1 line), NoteOn (2 lines), EndOfSong, ...
    size_t noteOnCount = 0;
    for (auto && event : events) {
        if (event->type() == Event::Type::NoteData && event->noteData()->type() == NoteData::Type::NoteOn) {
            noteOnCount++;
            if (noteOnCount == 1) {
                QCOMPARE(event->tick(), 0);
                QCOMPARE(event->noteData()->velocity(), 100);
            } else if (noteOnCount == 2) {
                QCOMPARE(event->tick(), song.ticksPerLine());
                QCOMPARE(event->noteData()->velocity(), 50);
            } else if (noteOnCount == 3) {
                QCOMPARE(event->tick(), 2 * song.ticksPerLine());
                QCOMPARE(event->noteData()->velocity(), 25);
            }
        }
    }
    QCOMPARE(noteOnCount, 3);
}

void SongTest::test_renderToEvents_velocityJitterSet_shouldApplyVelocityJitter()
{
    Song song;

    const auto instrument = std::make_shared<Instrument>("");
    song.setInstrument(0, instrument);
    auto settings = instrument->settings();
    settings.midiEffects.velocityJitter = 50;
    instrument->setSettings(settings);

    const Position noteOnPosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(noteOnPosition)->setAsNoteOn(60, 100);

    auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4);
    auto noteOn = events.at(1);
    QCOMPARE(noteOn->noteData()->velocity(), 77);
}

void SongTest::test_renderToEvents_velocityKeyTrackSet_shouldScaleVelocity()
{
    Song song;

    const auto instrument = std::make_shared<Instrument>("TestInstrument");
    song.setInstrument(0, instrument);
    auto settings = instrument->settings();
    settings.midiEffects.velocityKeyTrack = 50; // 50% scaling
    instrument->setSettings(settings);

    // Low note (MIDI 0) - Should have near original velocity
    // Scaling factor: 1.0 - (0.5 * 0 / 127) = 1.0
    const Position lowNotePosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(lowNotePosition)->setAsNoteOn(0, 100);

    // Middle note (MIDI 64) - Should have reduced velocity
    // Scaling factor: 1.0 - (0.5 * 64 / 127) ~= 1.0 - 0.252 = 0.748
    // Velocity: 100 * 0.748 ~= 74.8 -> 74
    const Position midNotePosition = { 0, 0, 0, 1, 0 };
    song.noteDataAtPosition(midNotePosition)->setAsNoteOn(64, 100);

    // High note (MIDI 127) - Should have most reduced velocity
    // Scaling factor: 1.0 - (0.5 * 127 / 127) = 0.5
    // Velocity: 100 * 0.5 = 50
    const Position highNotePosition = { 0, 0, 0, 2, 0 };
    song.noteDataAtPosition(highNotePosition)->setAsNoteOn(127, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);

    auto findNoteOn = [&](uint8_t note) {
        for (auto && event : events) {
            if (event->type() == Event::Type::NoteData && event->noteData()->type() == NoteData::Type::NoteOn && event->noteData()->note() == note) {
                return event;
            }
        }
        return Song::EventS {};
    };

    const auto lowNoteOn = findNoteOn(0);
    QVERIFY(lowNoteOn);
    QCOMPARE(lowNoteOn->noteData()->velocity(), 100);

    const auto midNoteOn = findNoteOn(64);
    QVERIFY(midNoteOn);
    // Integer arithmetic: 1.0 - (50/100 * 64/127) -> 1.0 - (0.5 * 0.5039) -> 1.0 - 0.2519 -> 0.748
    // 100 * 0.748 = 74.8
    // We expect truncation to 74
    QCOMPARE(midNoteOn->noteData()->velocity(), 74);

    const auto highNoteOn = findNoteOn(127);
    QVERIFY(highNoteOn);
    QCOMPARE(highNoteOn->noteData()->velocity(), 50);
}

void SongTest::test_renderToEvents_velocityKeyTrackOffsetSet_shouldScaleVelocity()
{
    Song song;

    const auto instrument = std::make_shared<Instrument>("TestInstrument");
    song.setInstrument(0, instrument);
    auto settings = instrument->settings();
    settings.midiEffects.velocityKeyTrack = 100; // 100% scaling
    settings.midiEffects.velocityKeyTrackOffset = 60; // Scaling starts from middle C
    instrument->setSettings(settings);

    // Note at offset (60) - Should have original velocity
    // Scaling factor: 1.0 - (1.0 * max(0, 60 - 60) / 127) = 1.0
    const Position offsetNotePosition = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(offsetNotePosition)->setAsNoteOn(60, 100);

    // Note below offset (40) - Should have original velocity
    // Scaling factor: 1.0 - (1.0 * max(0, 40 - 60) / 127) = 1.0
    const Position lowNotePosition = { 0, 0, 0, 1, 0 };
    song.noteDataAtPosition(lowNotePosition)->setAsNoteOn(40, 100);

    // High note (127) - Should have reduced velocity
    // Scaling factor: 1.0 - (1.0 * (127 - 60) / 127) = 1.0 - 67/127 ~= 1.0 - 0.527 ~= 0.472
    // Velocity: 100 * 0.472 ~= 47
    const Position highNotePosition = { 0, 0, 0, 2, 0 };
    song.noteDataAtPosition(highNotePosition)->setAsNoteOn(127, 100);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);

    auto findNoteOn = [&](uint8_t note) {
        for (auto && event : events) {
            if (event->type() == Event::Type::NoteData && event->noteData()->type() == NoteData::Type::NoteOn && event->noteData()->note() == note) {
                return event;
            }
        }
        return Song::EventS {};
    };

    const auto offsetNoteOn = findNoteOn(60);
    QVERIFY(offsetNoteOn);
    QCOMPARE(offsetNoteOn->noteData()->velocity(), 100);

    const auto lowNoteOn = findNoteOn(40);
    QVERIFY(lowNoteOn);
    QCOMPARE(lowNoteOn->noteData()->velocity(), 100);

    const auto highNoteOn = findNoteOn(127);
    QVERIFY(highNoteOn);
    // 100 * (1.0 - 67.0/127.0) = 100 * (127-67)/127 = 100 * 60/127 = 6000 / 127 ~= 47.24
    QCOMPARE(highNoteOn->noteData()->velocity(), 47);
}

void SongTest::test_renderToEvents_customNoteOffOffsetSet_shouldApplyCorrectOffset()
{
    Song song;

    const auto instrument = std::make_shared<Instrument>("");
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);
    song.setInstrument(0, instrument);
    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 250ms }); // Should not apply
    auto settings = instrument->settings();
    settings.timing.autoNoteOffOffset = AutoNoteOffOffset { 125ms };
    instrument->setSettings(settings);

    song.noteDataAtPosition({ 0, 0, 0, 0, 0 })->setAsNoteOn(60, 100);
    song.noteDataAtPosition({ 0, 0, 0, 8, 0 })->setAsNoteOn(60, 100);

    auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 6);

    auto noteOn = events.at(1);
    QCOMPARE(noteOn->tick(), 0);

    auto noteOff = events.at(2);
    noteOn = events.at(3);
    QCOMPARE(noteOn->tick() - noteOff->tick(), song.autoNoteOffOffsetTicks(settings.timing.autoNoteOffOffset.value()));
}

void SongTest::test_renderToEvents_syncedNoteOffOffsetSet_shouldApplyCorrectOffset()
{
    Song song;

    const auto instrument = std::make_shared<Instrument>("");
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);
    song.setInstrument(0, instrument);
    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 250ms }); // Should not apply
    auto settings = instrument->settings();
    settings.timing.autoNoteOffOffset = AutoNoteOffOffset { 16 };
    instrument->setSettings(settings);

    song.noteDataAtPosition({ 0, 0, 0, 0, 0 })->setAsNoteOn(60, 100);
    song.noteDataAtPosition({ 0, 0, 0, 8, 0 })->setAsNoteOn(60, 100);

    auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 6);

    const auto noteOff = events.at(2);
    const auto noteOn = events.at(3);
    // One line at four lines per beat: a sixteenth note.
    QCOMPARE(noteOn->tick() - noteOff->tick(), song.ticksPerLine());
}

void SongTest::test_deleteColumn_middleColumn_shouldKeepIndicesOfRemainingColumns()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 0, 1, 2 }));

    const Position lastColumnPosition = { 0, 0, 2, 0, 0 };
    song.noteDataAtPosition(lastColumnPosition)->setAsNoteOn(60, 100);

    QVERIFY(song.deleteColumn(0, 1));

    // The remaining columns keep their indices: the automations and the mixer settings refer to them
    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 0, 2 }));
    QCOMPARE(song.columnCount(0), 2);
    QCOMPARE(song.columnPositionByIndex(0, 2), std::optional<size_t> { 1 });
    QCOMPARE(song.columnIndexByPosition(0, 1), std::optional<size_t> { 2 });
    QCOMPARE(song.noteDataAtPosition(lastColumnPosition)->note(), std::optional<uint8_t> { 60 });
}

void SongTest::test_deleteColumn_middleColumn_shouldApplyToAllPatterns()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    song.createPattern(1);

    QVERIFY(song.deleteColumn(0, 1));

    QCOMPARE(song.columnCount(0, 0), 2);
    QCOMPARE(song.columnCount(1, 0), 2);
}

void SongTest::test_deleteColumn_onlyColumn_shouldFail()
{
    Song song;
    QCOMPARE(song.columnCount(0), 1);
    QVERIFY(!song.deleteColumn(0, 0));
    QCOMPARE(song.columnCount(0), 1);
}

void SongTest::test_deleteColumn_deletedColumn_shouldNotRender()
{
    Song song;
    song.addColumn(0);
    const Position secondColumnPosition = { 0, 0, 1, 0, 0 };
    song.noteDataAtPosition(secondColumnPosition)->setAsNoteOn(60, 100);
    QVERIFY(song.hasData());

    QVERIFY(song.deleteColumn(0, 1));

    // The data is kept, but a deleted column is not part of the song any more
    QVERIFY(!song.hasData());
    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 2); // Start and end of song only
}

void SongTest::test_renderToEvents_middleColumnDeleted_shouldRenderRemainingColumns()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    const Position lastColumnPosition = { 0, 0, 2, 0, 0 };
    song.noteDataAtPosition(lastColumnPosition)->setAsNoteOn(60, 100);

    QVERIFY(song.deleteColumn(0, 1));

    // Everything that walks the columns of a track has to walk their indices, not 0..count-1:
    // column 1 is gone while column 2 is still there
    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    QCOMPARE(events.size(), 4); // Start of song, note on, note off, end of song
}

void SongTest::test_renderToEvents_middleColumnDeleted_columnDelaySet_shouldApplyDelay()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(8);
    song.addColumn(0);
    song.addColumn(0);

    const auto instrument = std::make_shared<Instrument>("DelayedInstrument");
    song.setInstrument(0, instrument);

    auto columnSettings = std::make_shared<ColumnSettings>();
    columnSettings->delay = 32ms;
    song.setColumnSettings(0, 2, columnSettings);

    const Position lastColumnPosition = { 0, 0, 2, 0, 0 };
    // Set through the song so that the note data gets stamped with the column it lands on
    NoteData noteData;
    noteData.setAsNoteOn(60, 100);
    song.setNoteDataAtPosition(noteData, lastColumnPosition);

    QVERIFY(song.deleteColumn(0, 1));

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    const auto noteOn = std::ranges::find_if(events, [](auto && event) { return event->type() == Event::Type::NoteData && event->noteData()->type() == NoteData::Type::NoteOn; });
    QVERIFY(noteOn != events.end());
    const double msPerTick = 60000.0 / static_cast<double>(song.beatsPerMinute() * song.linesPerBeat() * song.ticksPerLine());
    QCOMPARE((*noteOn)->tick(), static_cast<size_t>(std::round(static_cast<double>(columnSettings->delay.count()) / msPerTick)));
}

void SongTest::test_addColumn_columnDeleted_shouldRestoreDeletedColumn()
{
    Song song;
    song.addColumn(0);
    const Position secondColumnPosition = { 0, 0, 1, 0, 0 };
    song.noteDataAtPosition(secondColumnPosition)->setAsNoteOn(60, 100);

    QVERIFY(song.deleteColumn(0, 1));
    song.addColumn(0);

    // A soft delete: the column comes back with its index and its data
    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 0, 1 }));
    QCOMPARE(song.noteDataAtPosition(secondColumnPosition)->note(), std::optional<uint8_t> { 60 });
}

void SongTest::test_addColumn_noDeletedColumns_shouldUseSmallestFreeIndex()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 0, 1, 2 }));
}

void SongTest::test_moveColumnLeft_shouldChangeOrderButKeepIndices()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);

    QVERIFY(song.moveColumnLeft(0, 2));

    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 0, 2, 1 }));
    QCOMPARE(song.columnPositionByIndex(0, 2), std::optional<size_t> { 1 });
}

void SongTest::test_moveColumnLeft_firstColumn_shouldWrapToLast()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);

    QVERIFY(song.moveColumnLeft(0, 0));

    // The others keep their order, only the moved column travels to the other end
    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 1, 2, 0 }));
}

void SongTest::test_moveColumnRight_lastColumn_shouldWrapToFirst()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);

    QVERIFY(song.moveColumnRight(0, 2));

    QCOMPARE(song.columnIndices(0), Song::ColumnIndexList({ 2, 0, 1 }));
}

void SongTest::test_moveColumn_onlyColumn_shouldFail()
{
    Song song;
    QCOMPARE(song.columnCount(0), 1);
    QVERIFY(!song.moveColumnLeft(0, 0));
    QVERIFY(!song.moveColumnRight(0, 0));
}

void SongTest::test_moveTrackLeft_shouldChangeOrderButKeepIndices()
{
    Song song;
    const auto trackIndices = song.trackIndices();
    QVERIFY(trackIndices.size() >= 3);

    QVERIFY(song.moveTrackLeft(trackIndices.at(2)));

    auto expected = trackIndices;
    std::swap(expected.at(1), expected.at(2));
    QCOMPARE(song.trackIndices(), expected);
    QCOMPARE(song.trackPositionByIndex(trackIndices.at(2)), std::optional<size_t> { 1 });
}

void SongTest::test_moveTrackRight_shouldChangeOrderButKeepIndices()
{
    Song song;
    const auto trackIndices = song.trackIndices();

    QVERIFY(song.moveTrackRight(trackIndices.at(0)));

    auto expected = trackIndices;
    std::swap(expected.at(0), expected.at(1));
    QCOMPARE(song.trackIndices(), expected);
}

void SongTest::test_moveTrackLeft_firstTrack_shouldWrapToLast()
{
    Song song;
    const auto trackIndices = song.trackIndices();

    QVERIFY(song.moveTrackLeft(trackIndices.at(0)));

    Song::TrackIndexList expected { trackIndices.begin() + 1, trackIndices.end() };
    expected.push_back(trackIndices.at(0));
    QCOMPARE(song.trackIndices(), expected);
}

void SongTest::test_moveTrackRight_lastTrack_shouldWrapToFirst()
{
    Song song;
    const auto trackIndices = song.trackIndices();

    QVERIFY(song.moveTrackRight(trackIndices.back()));

    Song::TrackIndexList expected { trackIndices.back() };
    std::ranges::copy(trackIndices.begin(), trackIndices.end() - 1, std::back_inserter(expected));
    QCOMPARE(song.trackIndices(), expected);
}

void SongTest::test_moveTrackLeft_shouldApplyToAllPatterns()
{
    Song song;
    song.createPattern(1);
    const auto trackIndices = song.trackIndices();

    QVERIFY(song.moveTrackLeft(trackIndices.at(1)));

    QCOMPARE(song.pattern(0)->trackIndices(), song.pattern(1)->trackIndices());
    QCOMPARE(song.pattern(1)->trackIndices().at(0), trackIndices.at(1));
}

void SongTest::test_createPattern_trackMoved_shouldCopyTrackOrder()
{
    Song song;
    const auto trackIndices = song.trackIndices();
    QVERIFY(song.moveTrackLeft(trackIndices.at(2)));

    song.createPattern(1);

    // A new pattern has to lay its tracks out the same way the others do
    QCOMPARE(song.pattern(1)->trackIndices(), song.pattern(0)->trackIndices());
}

void SongTest::test_moveColumnLeft_shouldApplyToAllPatterns()
{
    Song song;
    song.addColumn(0);
    song.createPattern(1);

    QVERIFY(song.moveColumnLeft(0, 1));

    QCOMPARE(song.pattern(0)->columnIndices(0), Song::ColumnIndexList({ 1, 0 }));
    QCOMPARE(song.pattern(1)->columnIndices(0), Song::ColumnIndexList({ 1, 0 }));
}

void SongTest::test_createPattern_columnDeleted_shouldCopyColumnIndices()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    QVERIFY(song.deleteColumn(0, 1));

    song.createPattern(1);

    // A new pattern has to agree with the others on which columns a track has
    QCOMPARE(song.pattern(1)->columnIndices(0), Song::ColumnIndexList({ 0, 2 }));
}

void SongTest::test_addTrack_shouldUseSmallestFreeId()
{
    Song song;
    // Initial state is 8 tracks (0-7)
    QCOMPARE(song.trackCount(0), 8);

    song.deleteTrack(1);
    song.deleteTrack(3);
    song.deleteTrack(5);

    QCOMPARE(song.trackCount(0), 5);

    song.addTrackToRightOf(0);
    QCOMPARE(song.trackCount(0), 6);
    auto indices = song.pattern(0)->trackIndices();
    QVERIFY(std::find(indices.begin(), indices.end(), 1) != indices.end());

    song.addTrackToRightOf(2);
    QCOMPARE(song.trackCount(0), 7);
    indices = song.pattern(0)->trackIndices();
    QVERIFY(std::find(indices.begin(), indices.end(), 3) != indices.end());

    song.addTrackToRightOf(4);
    QCOMPARE(song.trackCount(0), 8);
    indices = song.pattern(0)->trackIndices();
    QVERIFY(std::find(indices.begin(), indices.end(), 5) != indices.end());
}

void SongTest::test_addTrackToLeft_shouldUseSmallestFreeId()
{
    Song song;
    song.addColumn(0);
    song.addColumn(2);
    song.addColumn(4);
    song.addColumn(6);
    song.addColumn(6);

    song.deleteTrack(1);
    song.deleteTrack(3);
    song.deleteTrack(5);
    song.deleteTrack(7);

    // Should be 0, 2, 4, 6
    QCOMPARE(song.trackCount(), 4);

    song.addTrackToLeftOf(0);
    // Should be 1, 0, 2, 4, 6
    QCOMPARE(song.trackIndices().at(0), 1);

    song.addTrackToLeftOf(2);
    // Should be 1, 0, 3, 2, 4, 6
    QCOMPARE(song.trackIndices().at(2), 3);

    song.addTrackToLeftOf(4);
    // Should be 1, 0, 3, 2, 5, 4, 6
    QCOMPARE(song.trackIndices().at(4), 5);

    QCOMPARE(song.trackCount(), 7);
    QCOMPARE(song.trackIndices().at(0), 1);
    QCOMPARE(song.trackIndices().at(1), 0);
    QCOMPARE(song.trackIndices().at(2), 3);
    QCOMPARE(song.trackIndices().at(3), 2);
    QCOMPARE(song.trackIndices().at(4), 5);
    QCOMPARE(song.trackIndices().at(5), 4);
    QCOMPARE(song.trackIndices().at(6), 6);
}

void SongTest::test_trackByName_shouldReturnTrack()
{
    Song song;
    song.setTrackName(1, "Foo");

    QVERIFY(!song.trackByName("").has_value());
    QVERIFY(!song.trackByName("Bar").has_value());
    QVERIFY(song.trackByName("Foo").has_value());
    QCOMPARE(song.trackByName("Foo").value(), 1);
}

void SongTest::test_columnByName_shouldReturnColumn()
{
    Song song;
    song.setTrackName(1, "Foo");
    song.setColumnName(1, 0, "Bar");

    QVERIFY(!song.columnByName(0, "").has_value());
    QVERIFY(!song.columnByName(0, "Bar").has_value());
    QVERIFY(!song.columnByName(1, "Foo").has_value());
    QVERIFY(!song.columnByName(1, "").has_value());
    QVERIFY(song.columnByName(1, "Bar").has_value());
    QCOMPARE(song.columnByName(1, "Bar").value(), 0);
}

void SongTest::test_trackIndexByPosition_and_trackPositionByIndex_shouldReturnCorrectValues()
{
    Song song;
    // Initial: 8 tracks [0, 1, 2, 3, 4, 5, 6, 7]
    QCOMPARE(song.trackCount(), 8u);

    // Test initial mapping
    for (size_t i = 0; i < 8; ++i) {
        QCOMPARE(song.trackIndexByPosition(i).value_or(999), i);
        QCOMPARE(song.trackPositionByIndex(i).value_or(999), i);
    }

    // Delete track at index 3 (position 3)
    // Remaining: [0, 1, 2, 4, 5, 6, 7]
    song.deleteTrack(3);
    QCOMPARE(song.trackCount(), 7u);
    QCOMPARE(song.trackIndexByPosition(0).value_or(999), 0u);
    QCOMPARE(song.trackIndexByPosition(2).value_or(999), 2u);
    QCOMPARE(song.trackIndexByPosition(3).value_or(999), 4u);
    QCOMPARE(song.trackIndexByPosition(6).value_or(999), 7u);
    QVERIFY(!song.trackIndexByPosition(7).has_value());

    QCOMPARE(song.trackPositionByIndex(0).value_or(999), 0u);
    QCOMPARE(song.trackPositionByIndex(2).value_or(999), 2u);
    QCOMPARE(song.trackPositionByIndex(4).value_or(999), 3u);
    QCOMPARE(song.trackPositionByIndex(7).value_or(999), 6u);
    QVERIFY(!song.trackPositionByIndex(3).has_value());

    // Add track to right of index 4 (current position 3)
    // New track will get index 3 (smallest free)
    // New order: [0, 1, 2, 4, 3, 5, 6, 7]
    song.addTrackToRightOf(4);
    QCOMPARE(song.trackCount(), 8u);
    QCOMPARE(song.trackIndexByPosition(3).value_or(999), 4u);
    QCOMPARE(song.trackIndexByPosition(4).value_or(999), 3u);
    QCOMPARE(song.trackIndexByPosition(5).value_or(999), 5u);

    QCOMPARE(song.trackPositionByIndex(4).value_or(999), 3u);
    QCOMPARE(song.trackPositionByIndex(3).value_or(999), 4u);
}

void SongTest::test_renderToEvents_midiSideChain_shouldGenerateEvents()
{
    Song song;
    const auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    const auto sideChainService = std::make_shared<SideChainService>();

    SideChainSettings sideChainSettings;
    sideChainSettings.enabled = true;
    sideChainSettings.sourceTrackIndex = 0;
    sideChainSettings.sourceColumnIndex = 0;
    sideChainSettings.lookahead = 100ms;
    sideChainSettings.release = 200ms;
    sideChainSettings.targets.push_back({ true, 80, 127, 0 });
    sideChainService->setSettings(1, sideChainSettings);

    const Position triggerPosition = { 0, 0, 0, 10, 0 };
    NoteData noteData { triggerPosition.track, triggerPosition.column };
    noteData.setAsNoteOn(60, 100);
    song.setNoteDataAtPosition(noteData, triggerPosition);

    const auto events = song.renderToEvents(automationService, sideChainService, 0);

    // Expected ticks
    const double msPerTick = 60000.0 / static_cast<double>(song.beatsPerMinute() * song.linesPerBeat() * song.ticksPerLine());
    const size_t triggerTick = triggerPosition.line * song.ticksPerLine();
    const size_t lookaheadTicks = static_cast<size_t>(sideChainSettings.lookahead.count() / msPerTick);
    const size_t releaseTicks = static_cast<size_t>(sideChainSettings.release.count() / msPerTick);
    const size_t expectedTargetTick = triggerTick > lookaheadTicks ? triggerTick - lookaheadTicks : 0;
    const size_t expectedReleaseTick = triggerTick + releaseTicks;

    bool targetEventFound = false;
    bool releaseEventFound = false;

    for (const auto & event : events) {
        if (auto ccData = event->midiCcData()) {
            if (ccData->track() == 1 && ccData->controller() == sideChainSettings.targets.at(0).controller) {
                if (event->tick() == expectedTargetTick && ccData->value() == sideChainSettings.targets.at(0).targetValue) {
                    targetEventFound = true;
                }
                if (event->tick() == expectedReleaseTick && ccData->value() == sideChainSettings.targets.at(0).releaseValue) {
                    releaseEventFound = true;
                }
            }
        }
    }

    QVERIFY(targetEventFound);
    QVERIFY(releaseEventFound);
}

void SongTest::test_renderToEvents_midiSideChain_shouldClampReleaseEvents()
{
    Song song;
    const auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    const auto sideChainService = std::make_shared<SideChainService>();

    SideChainSettings sideChainSettings;
    sideChainSettings.enabled = true;
    sideChainSettings.sourceTrackIndex = 0;
    sideChainSettings.sourceColumnIndex = 0;
    sideChainSettings.lookahead = 0ms; // No lookahead
    sideChainSettings.release = 500ms; // Long release
    sideChainSettings.targets.push_back({ true, 80, 127, 0 });
    sideChainService->setSettings(1, sideChainSettings);

    // Place a note at the end of the first line of pattern 0
    const Position triggerPosition = { 0, 0, 0, song.lineCount(0) - 1, 0 };
    NoteData noteData { triggerPosition.track, triggerPosition.column };
    noteData.setAsNoteOn(60, 100);
    song.setNoteDataAtPosition(noteData, triggerPosition);

    // Define an end position that cuts off the release event
    const size_t endPosition = 1; // End at the start of the second pattern position
    const auto events = song.renderToEvents(automationService, sideChainService, 0, endPosition);

    const size_t maxTick = song.positionToTick(endPosition);

    // Find the release event and check its tick
    bool releaseEventFound = false;
    for (const auto & event : events) {
        if (auto ccData = event->midiCcData()) {
            if (ccData->track() == 1 && ccData->controller() == sideChainSettings.targets.at(0).controller && ccData->value() == sideChainSettings.targets.at(0).releaseValue) {
                releaseEventFound = true;
                QCOMPARE(event->tick(), maxTick > 0 ? maxTick - 1 : 0);
                break;
            }
        }
    }

    QVERIFY(releaseEventFound);
}

void SongTest::test_renderToEvents_midiSideChain_shouldClampAttackEvents()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(4);
    song.createPattern(1);
    song.setPatternAtSongPosition(1, 1);
    song.setLength(2);

    const auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    const auto sideChainService = std::make_shared<SideChainService>();

    SideChainSettings sideChainSettings;
    sideChainSettings.enabled = true;
    sideChainSettings.sourceTrackIndex = 0;
    sideChainSettings.sourceColumnIndex = 0;
    sideChainSettings.lookahead = 200ms;
    sideChainSettings.release = 0ms;
    sideChainSettings.targets.push_back({ true, 80, 127, 0 });
    sideChainService->setSettings(1, sideChainSettings);

    const size_t startPosition = 1; // Start rendering from the second pattern
    const size_t endPosition = 2;

    // Place a note at the beginning of the second pattern
    const Position triggerPosition = { 1, 0, 0, 0, 0 };
    song.noteDataAtPosition(triggerPosition)->setAsNoteOn(60, 100);

    const auto events = song.renderToEvents(automationService, sideChainService, startPosition, endPosition);
    const size_t startTick = song.positionToTick(startPosition);
    bool targetEventFound = false;

    for (const auto & event : events) {
        if (auto ccData = event->midiCcData()) {
            if (ccData->track() == 1 && ccData->controller() == sideChainSettings.targets.at(0).controller) {
                if (ccData->value() == sideChainSettings.targets.at(0).targetValue) {
                    targetEventFound = true;
                    QCOMPARE(event->tick(), startTick);
                }
            }
        }
    }

    QVERIFY(targetEventFound);
}

void SongTest::test_transposeTrackAllPatterns_shouldTransposeTrackInEveryPattern()
{
    Song song;
    song.createPattern(1);
    song.createPattern(2);

    // The same track in all three patterns, on two different lines to show that the whole column is
    // taken rather than only the line the position names.
    const Position pos0 = { 0, 1, 0, 0, 0 };
    const Position pos1 = { 1, 1, 0, 3, 0 };
    const Position pos2 = { 2, 1, 0, 7, 0 };
    song.noteDataAtPosition(pos0)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(pos1)->setAsNoteOn(62, 100);
    song.noteDataAtPosition(pos2)->setAsNoteOn(64, 100);

    // Asked from pattern 0, so anything in patterns 1 and 2 comes from the new scope alone.
    const auto changes = song.transposeTrackAllPatterns({ 0, 1, 0, 0, 0 }, 12);

    QCOMPARE(changes.size(), static_cast<size_t>(3));
    for (auto && [position, expectedNote] : std::vector<std::pair<Position, int>> { { pos0, 72 }, { pos1, 74 }, { pos2, 76 } }) {
        const auto change = std::find_if(changes.begin(), changes.end(), [&](auto && candidate) { return candidate.position == position; });
        QVERIFY(change != changes.end());
        QCOMPARE(change->newNoteData.note().value(), expectedNote);
    }
}

void SongTest::test_transposeTrackAllPatterns_shouldNotTransposeOtherTracks()
{
    Song song;
    song.createPattern(1);

    const Position transposed = { 1, 1, 0, 0, 0 };
    const Position untouched = { 1, 0, 0, 0, 0 };
    song.noteDataAtPosition(transposed)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(untouched)->setAsNoteOn(60, 100);

    const auto changes = song.transposeTrackAllPatterns({ 0, 1, 0, 0, 0 }, 1);

    QCOMPARE(changes.size(), static_cast<size_t>(1));
    QCOMPARE(changes.at(0).position, transposed);
}

namespace {

//! Marks track 0 of @p song as a drum track.
void setDrumTrack(Song & song, size_t trackIndex)
{
    auto instrument = std::make_shared<Instrument>("");
    auto settings = instrument->settings();
    settings.drumTrack = true;
    instrument->setSettings(settings);
    song.setInstrument(trackIndex, instrument);
}

} // namespace

// Naming one track or column is asking for exactly it, so the drum-track exclusion does not apply:
// only the pattern- and song-wide transpositions leave drum tracks alone.
void SongTest::test_transposeTrackAllPatterns_drumTrackSet_shouldTransposeDrumTrack()
{
    Song song;
    song.createPattern(1);
    setDrumTrack(song, 0);

    const Position pos0 = { 0, 0, 0, 0, 0 };
    const Position pos1 = { 1, 0, 0, 0, 0 };
    song.noteDataAtPosition(pos0)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(pos1)->setAsNoteOn(60, 100);

    const auto changes = song.transposeTrackAllPatterns({ 0, 0, 0, 0, 0 }, 1);

    QCOMPARE(changes.size(), static_cast<size_t>(2));
    for (auto && change : changes) {
        QCOMPARE(change.newNoteData.note().value(), 61);
    }
}

void SongTest::test_transposeTrack_drumTrackSet_shouldTransposeDrumTrack()
{
    Song song;
    setDrumTrack(song, 0);

    const Position pos = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(pos)->setAsNoteOn(60, 100);

    const auto changes = song.transposeTrack(pos, 1);

    QCOMPARE(changes.size(), static_cast<size_t>(1));
    QCOMPARE(changes.at(0).newNoteData.note().value(), 61);
}

void SongTest::test_transposeColumn_drumTrackSet_shouldTransposeDrumTrack()
{
    Song song;
    setDrumTrack(song, 0);

    const Position pos = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(pos)->setAsNoteOn(60, 100);

    const auto changes = song.transposeColumn(pos, 1);

    QCOMPARE(changes.size(), static_cast<size_t>(1));
    QCOMPARE(changes.at(0).newNoteData.note().value(), 61);
}

void SongTest::test_transposeColumnAllPatterns_shouldTransposeColumnInEveryPattern()
{
    Song song;
    song.createPattern(1);

    const Position pos0 = { 0, 0, 0, 0, 0 };
    const Position pos1 = { 1, 0, 0, 5, 0 };
    song.noteDataAtPosition(pos0)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(pos1)->setAsNoteOn(60, 100);

    const auto changes = song.transposeColumnAllPatterns({ 0, 0, 0, 0, 0 }, -12);

    QCOMPARE(changes.size(), static_cast<size_t>(2));
    for (auto && position : { pos0, pos1 }) {
        const auto change = std::find_if(changes.begin(), changes.end(), [&](auto && candidate) { return candidate.position == position; });
        QVERIFY(change != changes.end());
        QCOMPARE(change->newNoteData.note().value(), 48);
    }
}

void SongTest::test_transposeColumnAllPatterns_shouldNotTransposeOtherColumns()
{
    Song song;
    // Adding a column applies to every pattern, which is what makes one position address the same
    // column in all of them.
    song.addColumn(0);
    song.createPattern(1);

    const Position transposed = { 1, 0, 1, 0, 0 };
    const Position untouched = { 1, 0, 0, 0, 0 };
    song.noteDataAtPosition(transposed)->setAsNoteOn(60, 100);
    song.noteDataAtPosition(untouched)->setAsNoteOn(60, 100);

    const auto changes = song.transposeColumnAllPatterns({ 0, 0, 1, 0, 0 }, 1);

    QCOMPARE(changes.size(), static_cast<size_t>(1));
    QCOMPARE(changes.at(0).position, transposed);
}

namespace {

constexpr uint8_t ClosedHat = 42; // F#3
constexpr uint8_t OpenHat = 46; // A#3

void applyChanges(Song & song, const NoteChangeList & changes)
{
    for (auto && change : changes) {
        song.setNoteDataAtPosition(change.newNoteData, change.position);
    }
}

//! Every note-on and note-off the song plays, as tick, type and note, in a stable order. Which
//! column played it is left out: that is the one thing a split is meant to change.
std::vector<std::tuple<size_t, int, int>> playedNotes(const Song & song)
{
    std::vector<std::tuple<size_t, int, int>> notes;
    for (auto && event : song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0)) {
        if (const auto noteData = event->noteData(); noteData && noteData->type() != NoteData::Type::None) {
            notes.emplace_back(event->tick(), static_cast<int>(noteData->type()), noteData->note().value_or(0));
        }
    }
    std::ranges::sort(notes);
    return notes;
}

//! Closed and open hats in one column, the open ones cut off by the closed ones and by a note-off:
//! CHH at 0, OHH at 2, CHH at 4 (delayed by 2 ticks), OHH at 6, note-off at 8 and CHH at 10.
void writeHats(Song & song, size_t patternIndex)
{
    song.noteDataAtPosition({ patternIndex, 0, 0, 0, 0 })->setAsNoteOn(ClosedHat, 100);
    song.noteDataAtPosition({ patternIndex, 0, 0, 2, 0 })->setAsNoteOn(OpenHat, 90);
    song.noteDataAtPosition({ patternIndex, 0, 0, 4, 0 })->setAsNoteOn(ClosedHat, 80);
    song.noteDataAtPosition({ patternIndex, 0, 0, 4, 0 })->setDelay(2);
    song.noteDataAtPosition({ patternIndex, 0, 0, 6, 0 })->setAsNoteOn(OpenHat, 70);
    song.noteDataAtPosition({ patternIndex, 0, 0, 8, 0 })->setAsNoteOff();
    song.noteDataAtPosition({ patternIndex, 0, 0, 10, 0 })->setAsNoteOn(ClosedHat, 60);
}

Song::ColumnSplit openHatSplit(bool keepNoteLengths)
{
    Song::ColumnSplit split;
    split.trackIndex = 0;
    split.sourceColumnIndex = 0;
    split.targetColumnByNote = { { OpenHat, 1 } };
    split.keepNoteLengths = keepNoteLengths;
    return split;
}

} // namespace

void SongTest::test_splitColumn_keepNoteLengthsOff_shouldMoveOnlyNotes()
{
    Song song;
    song.addColumn(0);
    writeHats(song, 0);

    applyChanges(song, song.splitColumn(openHatSplit(false)));

    for (auto && line : { 0, 4, 10 }) {
        QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, static_cast<quint64>(line), 0 })->note().value(), ClosedHat);
    }
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 4, 0 })->delay(), 2);
    for (auto && line : { 2, 6 }) {
        QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, static_cast<quint64>(line), 0 })->type(), NoteData::Type::None);
        QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, static_cast<quint64>(line), 0 })->note().value(), OpenHat);
    }
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, 2, 0 })->velocity(), 90);
    // The note-off stays where it was, and the new column gets none
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 8, 0 })->type(), NoteData::Type::NoteOff);
    for (auto && line : song.lines({ 0, 0, 1, 0, 0 })) {
        QVERIFY(line->noteData()->type() != NoteData::Type::NoteOff);
    }
}

void SongTest::test_splitColumn_keepNoteLengthsOn_shouldRenderSameNotes()
{
    Song song;
    song.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 0ms });
    song.addColumn(0);
    writeHats(song, 0);
    const auto before = playedNotes(song);
    QCOMPARE(before.size(), static_cast<size_t>(10)); // Five notes, each ended

    Song unkept;
    unkept.settings().setAutoNoteOffOffset(AutoNoteOffOffset { 0ms });
    unkept.addColumn(0);
    writeHats(unkept, 0);
    applyChanges(unkept, unkept.splitColumn(openHatSplit(false)));
    QVERIFY(playedNotes(unkept) != before);

    applyChanges(song, song.splitColumn(openHatSplit(true)));

    QCOMPARE(playedNotes(song), before);
}

void SongTest::test_splitColumn_keepNoteLengthsOn_shouldMoveNoteOffWithNote()
{
    Song song;
    song.addColumn(0);
    writeHats(song, 0);

    applyChanges(song, song.splitColumn(openHatSplit(true)));

    // The note-off ending the open hat goes with it
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, 8, 0 })->type(), NoteData::Type::NoteOff);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 8, 0 })->type(), NoteData::Type::None);
    // Where a closed hat cut an open hat off, and the other way round, there is a note-off now,
    // timed as the note that did the cutting
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, 4, 0 })->type(), NoteData::Type::NoteOff);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, 4, 0 })->delay(), 2);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 2, 0 })->type(), NoteData::Type::NoteOff);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 6, 0 })->type(), NoteData::Type::NoteOff);
}

void SongTest::test_splitColumn_patternSet_shouldLeaveOtherPatterns()
{
    Song song;
    song.addColumn(0);
    song.createPattern(1);
    writeHats(song, 0);
    writeHats(song, 1);

    auto split = openHatSplit(false);
    split.patternIndex = 1;
    const auto changes = song.splitColumn(split);

    QVERIFY(!changes.empty());
    QVERIFY(std::ranges::all_of(changes, [](auto && change) { return change.position.pattern == 1; }));
}

void SongTest::test_splitColumn_allPatterns_shouldSplitEveryPattern()
{
    Song song;
    song.addColumn(0);
    song.createPattern(1);
    writeHats(song, 0);
    writeHats(song, 1);

    applyChanges(song, song.splitColumn(openHatSplit(false)));

    for (auto && pattern : { 0, 1 }) {
        QCOMPARE(song.noteDataAtPosition({ static_cast<quint64>(pattern), 0, 1, 2, 0 })->note().value(), OpenHat);
        QCOMPARE(song.noteDataAtPosition({ static_cast<quint64>(pattern), 0, 0, 2, 0 })->type(), NoteData::Type::None);
    }
}

void SongTest::test_splitColumn_twoTargets_shouldMoveEachNoteToItsColumn()
{
    Song song;
    song.addColumn(0);
    song.addColumn(0);
    writeHats(song, 0);
    song.noteDataAtPosition({ 0, 0, 0, 12, 0 })->setAsNoteOn(36, 100);

    auto split = openHatSplit(false);
    split.targetColumnByNote = { { OpenHat, 1 }, { 36, 2 } };
    applyChanges(song, song.splitColumn(split));

    QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, 2, 0 })->note().value(), OpenHat);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 2, 12, 0 })->note().value(), 36);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 0, 0 })->note().value(), ClosedHat);
    QCOMPARE(song.noteDataAtPosition({ 0, 0, 0, 12, 0 })->type(), NoteData::Type::None);
}

void SongTest::test_splitColumn_targetHasOldData_shouldClearIt()
{
    Song song;
    song.addColumn(0);
    writeHats(song, 0);
    song.noteDataAtPosition({ 0, 0, 1, 3, 0 })->setAsNoteOn(40, 100);

    applyChanges(song, song.splitColumn(openHatSplit(false)));

    QCOMPARE(song.noteDataAtPosition({ 0, 0, 1, 3, 0 })->type(), NoteData::Type::None);
}

void SongTest::test_columnNoteCounts_shouldCountNotesInScope()
{
    Song song;
    song.createPattern(1);
    writeHats(song, 0);
    writeHats(song, 1);

    const auto all = song.columnNoteCounts(0, 0, {});
    QCOMPARE(all.size(), static_cast<size_t>(2));
    QCOMPARE(all.at(ClosedHat), static_cast<size_t>(6));
    QCOMPARE(all.at(OpenHat), static_cast<size_t>(4));
    QCOMPARE(song.columnNoteCounts(0, 0, 1).at(ClosedHat), static_cast<size_t>(3));
}

void SongTest::test_transposePattern_drumTrackSet_shouldNotTransposeDrumTrack()
{
    Song song;

    // Setup Track 0 as Drum Track
    auto drumInstrument = std::make_shared<Instrument>("");
    auto drumSettings = drumInstrument->settings();
    drumSettings.drumTrack = true;
    drumInstrument->setSettings(drumSettings);
    song.setInstrument(0, drumInstrument);

    // Setup Track 1 as normal track
    auto normalInstrument = std::make_shared<Instrument>("");
    song.setInstrument(1, normalInstrument);

    // Add note to Track 0 (should NOT be transposed)
    const Position pos0 = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(pos0)->setAsNoteOn(60, 100);

    // Add note to Track 1 (should be transposed)
    const Position pos1 = { 0, 1, 0, 0, 0 };
    song.noteDataAtPosition(pos1)->setAsNoteOn(60, 100);

    // Transpose pattern by 1 semitone
    const auto changes = song.transposePattern({ 0, 0, 0, 0, 0 }, 1);

    // Check results
    // pos0 (Drum Track) should NOT be in changes
    const auto it0 = std::find_if(changes.begin(), changes.end(), [&](auto && change) {
        return change.position == pos0;
    });
    QVERIFY(it0 == changes.end());

    // pos1 (Normal Track) SHOULD be in changes
    const auto it1 = std::find_if(changes.begin(), changes.end(), [&](auto && change) {
        return change.position == pos1;
    });
    QVERIFY(it1 != changes.end());
    QCOMPARE(it1->newNoteData.note().value(), 61);
}

void SongTest::test_transposeSong_drumTrackSet_shouldNotTransposeDrumTrack()
{
    Song song;

    // Setup Track 0 as Drum Track
    auto drumInstrument = std::make_shared<Instrument>("");
    auto drumSettings = drumInstrument->settings();
    drumSettings.drumTrack = true;
    drumInstrument->setSettings(drumSettings);
    song.setInstrument(0, drumInstrument);

    // Setup Track 1 as normal track
    auto normalInstrument = std::make_shared<Instrument>("");
    song.setInstrument(1, normalInstrument);

    // Create a second pattern
    song.createPattern(1);

    // Add note to Track 0 (should NOT be transposed) in pattern 0
    const Position pos0p0 = { 0, 0, 0, 0, 0 };
    song.noteDataAtPosition(pos0p0)->setAsNoteOn(60, 100);

    // Add note to Track 1 (should be transposed) in pattern 1
    const Position pos1p1 = { 1, 1, 0, 0, 0 };
    song.noteDataAtPosition(pos1p1)->setAsNoteOn(60, 100);

    // Transpose song by 1 semitone
    const auto changes = song.transposeSong(1);

    // Check results
    // pos0p0 (Drum Track) should NOT be in changes
    const auto it0 = std::find_if(changes.begin(), changes.end(), [&](auto && change) {
        return change.position == pos0p0;
    });
    QVERIFY(it0 == changes.end());

    // pos1p1 (Normal Track) SHOULD be in changes
    const auto it1 = std::find_if(changes.begin(), changes.end(), [&](auto && change) {
        return change.position == pos1p1;
    });
    QVERIFY(it1 != changes.end());
    QCOMPARE(it1->newNoteData.note().value(), 61);
}

void SongTest::test_renderToEvents_noteOn_shouldCarryItsNoteOffTick()
{
    // A note's length in a tracker is the distance to whatever ends it, and only the rendered list
    // knows where that landed. A device that has to fit something inside the note -- a spoken line
    // -- needs it at the moment the note starts rather than when it ends.
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(8);
    song.setInstrument(0, std::make_shared<Instrument>("Instrument"));

    NoteData noteOnData;
    noteOnData.setAsNoteOn(60, 100);
    song.setNoteDataAtPosition(noteOnData, { 0, 0, 0, 0, 0 });
    NoteData noteOffData;
    noteOffData.setAsNoteOff(60);
    song.setNoteDataAtPosition(noteOffData, { 0, 0, 0, 8, 0 });

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    const auto noteOn = std::ranges::find_if(events, [](auto && event) {
        const auto noteData = event->noteData();
        return noteData && noteData->type() == NoteData::Type::NoteOn;
    });
    QVERIFY(noteOn != std::ranges::end(events));
    QVERIFY((*noteOn)->noteOffTick().has_value());
    QCOMPARE(*(*noteOn)->noteOffTick() - (*noteOn)->tick(), 8 * song.ticksPerLine());
}

void SongTest::test_renderToEvents_danglingNote_shouldCarryNoLength()
{
    // A note nothing ends is still closed by the dangling-note pass, so nothing is left hanging,
    // but that note-off lands past the last line and says nothing about how long the note was
    // meant to be. Reported as a length it would stretch whatever a device fits inside the note --
    // a spoken line -- across all the rest of the song.
    Song song;
    song.setInstrument(0, std::make_shared<Instrument>("Instrument"));
    NoteData noteData;
    noteData.setAsNoteOn(60, 100);
    song.setNoteDataAtPosition(noteData, { 0, 0, 0, 0, 0 });

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    const auto noteOn = std::ranges::find_if(events, [](auto && event) {
        const auto noteData = event->noteData();
        return noteData && noteData->type() == NoteData::Type::NoteOn;
    });
    QVERIFY(noteOn != std::ranges::end(events));
    QVERIFY(!(*noteOn)->noteOffTick().has_value());

    // Closed all the same: the note-off is there, it is simply not the note's length.
    const auto noteOff = std::ranges::find_if(events, [](auto && event) {
        const auto noteData = event->noteData();
        return noteData && noteData->type() == NoteData::Type::NoteOff;
    });
    QVERIFY(noteOff != std::ranges::end(events));
    QVERIFY((*noteOff)->isAutoNoteOff());
}

void SongTest::test_countNoteOnsByPort_shouldCountPerPort()
{
    // What places a counting device when playback starts from the middle of a song: the notes it
    // would already have been given by then, gathered by the port they were played through.
    Song song;
    const auto instrument1 = std::make_shared<Instrument>("PortA");
    const auto instrument2 = std::make_shared<Instrument>("PortA");
    const auto instrument3 = std::make_shared<Instrument>("PortB");
    song.setInstrument(0, instrument1);
    song.setInstrument(1, instrument2);
    song.setInstrument(2, instrument3);

    // Set through the song so that the note data gets stamped with the track it lands on, which is
    // how the render knows which instrument -- and so which port -- played it.
    const auto noteOnAt = [&song](const Position & position, uint8_t note) {
        NoteData noteData;
        noteData.setAsNoteOn(note, 100);
        song.setNoteDataAtPosition(noteData, position);
    };

    // Two tracks sharing a port add up, because the device they reach is the one that counted them.
    noteOnAt({ 0, 0, 0, 0, 0 }, 60);
    noteOnAt({ 0, 0, 0, 4, 0 }, 62);
    noteOnAt({ 0, 1, 0, 2, 0 }, 64);
    noteOnAt({ 0, 2, 0, 0, 0 }, 65);

    const auto events = song.renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);
    const auto counts = Song::countNoteOnsByPort(events);
    QCOMPARE(counts.at("PortA"), size_t { 3 });
    QCOMPARE(counts.at("PortB"), size_t { 1 });
}

void SongTest::test_duration_skippedPattern_shouldReturnCorrectDuration()
{
    Song song;
    song.setBeatsPerMinute(120);
    song.setLinesPerBeat(8); // 120 BPM, 8 LPB => 16 lines per second
    song.setLineCount(0, 64); // 4 seconds
    song.setLength(2);
    song.setPatternAtSongPosition(1, 0);

    const auto fullDuration = song.duration();
    QCOMPARE(fullDuration.count(), 8000); // 2 * 4 seconds

    song.setSkipped(1, true);
    const auto skippedDuration = song.duration();
    QCOMPARE(skippedDuration.count(), 4000); // 1 * 4 seconds
}

void SongTest::test_deleteUnusedPatterns_shouldRemoveUnusedPatterns()
{
    Song song;
    song.createPattern(1);
    song.createPattern(2);
    QCOMPARE(song.patternCount(), 3);

    song.setLength(2);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 2);

    // Pattern 1 is unused, 0 and 2 are used
    song.deleteUnusedPatterns();

    QCOMPARE(song.patternCount(), 2);
    QVERIFY(song.hasPattern(0));
    QVERIFY(song.hasPattern(2));
    QVERIFY(!song.hasPattern(1));
}

void SongTest::test_deleteUnusedPatterns_skippedButUsed_shouldNotBeRemoved()
{
    Song song;
    song.setLength(1);
    song.setPatternAtSongPosition(0, 0);
    song.setSkipped(0, true);

    QCOMPARE(song.patternCount(), 1);
    song.deleteUnusedPatterns();
    QCOMPARE(song.patternCount(), 1);
    QVERIFY(song.hasPattern(0));
}

void SongTest::test_hasPatternInPlayOrder_shouldReturnCorrectValue()
{
    Song song;
    song.createPattern(1);
    song.setLength(2);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 0);

    QVERIFY(song.hasPatternInPlayOrder(0));
    QVERIFY(!song.hasPatternInPlayOrder(1));

    song.setPatternAtSongPosition(1, 1);
    QVERIFY(song.hasPatternInPlayOrder(1));
}

void SongTest::test_duration_allPatternsSkipped_shouldReturnZero()
{
    Song song;
    song.setLength(2);
    song.setSkipped(0, true);
    song.setSkipped(1, true);

    QCOMPARE(song.duration().count(), 0);
}

void SongTest::test_insertPatternToPlayOrder_atEnd_shouldIncreaseLengthByOne()
{
    Song song;
    QCOMPARE(song.length(), 1);

    song.insertPatternToPlayOrder(1);
    QCOMPARE(song.length(), 2);
    QCOMPARE(song.patternAtSongPosition(0), 0);
    QCOMPARE(song.patternAtSongPosition(1), 0);
}

void SongTest::test_insertPatternToPlayOrder_inMiddle_shouldIncreaseLengthByOne()
{
    Song song;
    song.setLength(2);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 1);
    QCOMPARE(song.length(), 2);

    song.insertPatternToPlayOrder(1); // Inserts pattern 0 at pos 1
    QCOMPARE(song.length(), 3);
    QCOMPARE(song.patternAtSongPosition(0), 0);
    QCOMPARE(song.patternAtSongPosition(1), 0);
    QCOMPARE(song.patternAtSongPosition(2), 1);
}

void SongTest::test_removePatternFromPlayOrder_shouldDecreaseLengthByOne()
{
    Song song;
    song.setLength(2);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 1);
    QCOMPARE(song.length(), 2);

    song.removePatternFromPlayOrder(0);
    QCOMPARE(song.length(), 1);
    QCOMPARE(song.patternAtSongPosition(0), 1);
}

void SongTest::test_deleteUnusedPatterns_recreatedPatternHasNoNoteData()
{
    Song song;
    song.createPattern(1);
    song.createPattern(2);
    QCOMPARE(song.patternCount(), 3);

    Position pos { 2, 0, 0, 0 }; // pattern 2, track 0, column 0, line 0
    NoteData note;
    note.setAsNoteOn(60, 100);
    song.pattern(2)->setNoteDataAtPosition(note, pos);
    QVERIFY(song.pattern(2)->hasData());

    song.setLength(2);
    song.setPatternAtSongPosition(0, 0);
    song.setPatternAtSongPosition(1, 1);

    // Pattern 2 is unused, 0 and 1 are used
    song.deleteUnusedPatterns();

    QCOMPARE(song.patternCount(), 2);
    QVERIFY(!song.hasPattern(2));

    // Recreate pattern 2
    song.createPattern(2);
    QVERIFY(song.hasPattern(2));
    QVERIFY(!song.pattern(2)->hasData()); // This should be empty, without the note data!
}

namespace {

using Chord = std::vector<uint8_t>;

constexpr uint8_t C4 = 48;
const Chord CMajor { C4, C4 + 4, C4 + 7 };
const Chord FMajor { C4 + 5, C4 + 9, C4 + 12 };
const Chord GMajor { C4 + 7, C4 + 11, C4 + 14 };
const Chord DMajor { C4 + 2, C4 + 6, C4 + 9 };
const Chord AbMajor { C4 + 8, C4 + 12, C4 + 15 };
const Chord AMinor { C4 + 9, C4 + 12, C4 + 16 };
const Chord DMinor { C4 + 2, C4 + 5, C4 + 9 };
const Chord EMajor { C4 + 4, C4 + 8, C4 + 11 };

//! Writes @p chords one after another into the pattern, a voice per track from track 0, each chord
//! as long as the others.
void writeChords(Song & song, size_t patternIndex, const std::vector<Chord> & chords)
{
    if (!song.hasPattern(patternIndex)) {
        song.createPattern(patternIndex);
    }
    const size_t linesPerChord = song.lineCount(patternIndex) / chords.size();
    for (size_t chordIndex = 0; chordIndex < chords.size(); chordIndex++) {
        for (size_t voice = 0; voice < chords.at(chordIndex).size(); voice++) {
            song.noteDataAtPosition({ .pattern = patternIndex, .track = voice, .column = 0, .line = chordIndex * linesPerChord })->setAsNoteOn(chords.at(chordIndex).at(voice), 100);
        }
    }
}

//! Plays @p patterns in this order.
void setPlayOrder(Song & song, const std::vector<size_t> & patterns)
{
    for (size_t position = 0; position < patterns.size(); position++) {
        song.setPatternAtSongPosition(position, patterns.at(position));
    }
    song.setLength(patterns.size());
}

} // namespace

void SongTest::test_musicalKey_name_shouldFollowKeySignature()
{
    QCOMPARE(MusicalKey(0, MusicalKey::Mode::Major).name(), std::string { "C" });
    QCOMPARE(MusicalKey(3, MusicalKey::Mode::Major).name(), std::string { "Eb" });
    QCOMPARE(MusicalKey(6, MusicalKey::Mode::Major).name(), std::string { "F#" });
    QCOMPARE(MusicalKey(9, MusicalKey::Mode::Minor).name(), std::string { "Am" });
    QCOMPARE(MusicalKey(1, MusicalKey::Mode::Minor).name(), std::string { "C#m" });
    QCOMPARE(MusicalKey(3, MusicalKey::Mode::Minor).name(), std::string { "Ebm" });
    QCOMPARE(MusicalKey(2, MusicalKey::Mode::Minor).name(), std::string { "Dm" });
}

void SongTest::test_musicalKey_spell_shouldUseKeyAccidentals()
{
    // Written as the editor writes notes, a natural padded to the width of an accidental
    const MusicalKey eFlatMajor { 3, MusicalKey::Mode::Major };
    const MusicalKey aMajor { 9, MusicalKey::Mode::Major };
    QCOMPARE(eFlatMajor.spell(61), std::string { "Db5" });
    QCOMPARE(aMajor.spell(61), std::string { "C#5" });
    QCOMPARE(eFlatMajor.spell(60), std::string { "C-5" });
    QCOMPARE(aMajor.spell(0), std::string { "C-0" });
}

void SongTest::test_detectKeys_emptySong_shouldReturnNothing()
{
    const Song song;
    QVERIFY(song.detectKeys().empty());
}

void SongTest::test_detectKeys_majorProgression_shouldDetectMajorKey()
{
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    setPlayOrder(song, { 0 });

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 1 });
    QCOMPARE(keys.at(0).position, size_t { 0 });
    QVERIFY(keys.at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
    QVERIFY(keys.at(0).confidence > 0.9);
}

void SongTest::test_detectKeys_minorProgression_shouldNotMistakeRelativeMajor()
{
    // A minor has every note of C major in it
    Song song;
    writeChords(song, 0, { AMinor, DMinor, EMajor, AMinor });
    setPlayOrder(song, { 0 });

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 1 });
    QVERIFY(keys.at(0).key == MusicalKey(9, MusicalKey::Mode::Minor));
}

void SongTest::test_detectKeys_modulation_shouldChangeAtPosition()
{
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    writeChords(song, 1, { GMajor, CMajor, DMajor, GMajor });
    setPlayOrder(song, { 0, 0, 1, 1 });

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 2 });
    QCOMPARE(keys.at(0).position, size_t { 0 });
    QVERIFY(keys.at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
    QCOMPARE(keys.at(1).position, size_t { 2 });
    QVERIFY(keys.at(1).key == MusicalKey(7, MusicalKey::Mode::Major));
}

void SongTest::test_detectKeys_shortExcursion_shouldKeepKey()
{
    // A position of nothing but a chord from outside the key is not worth changing there and back
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    writeChords(song, 1, { AbMajor });
    setPlayOrder(song, { 0, 0, 1, 0, 0 });

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 1 });
    QVERIFY(keys.at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
}

void SongTest::test_detectKeys_drumTrack_shouldBeIgnored()
{
    // The drums are all on G# here, which would pull C major to Ab major or C minor
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    for (size_t line = 0; line < song.lineCount(0); line += 2) {
        song.noteDataAtPosition({ .pattern = 0, .track = 3, .column = 0, .line = line })->setAsNoteOn(C4 + 8, 127);
    }
    setPlayOrder(song, { 0 });
    QVERIFY(song.detectKeys().at(0).key != MusicalKey(0, MusicalKey::Mode::Major));

    const auto drums = std::make_shared<Instrument>("Drums");
    auto settings = drums->settings();
    settings.drumTrack = true;
    drums->setSettings(settings);
    song.setInstrument(3, drums);

    QVERIFY(song.detectKeys().at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
}

void SongTest::test_detectKeys_excludedTrack_shouldBeIgnored()
{
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    for (size_t line = 0; line < song.lineCount(0); line += 2) {
        song.noteDataAtPosition({ .pattern = 0, .track = 3, .column = 0, .line = line })->setAsNoteOn(C4 + 8, 127);
    }
    setPlayOrder(song, { 0 });

    const auto keys = song.detectKeys({ .excludedTracks = { 3 } });

    QVERIFY(keys.at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
}

void SongTest::test_detectKeys_skippedPosition_shouldBeIgnored()
{
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    writeChords(song, 1, { GMajor, CMajor, DMajor, GMajor });
    setPlayOrder(song, { 0, 0, 1, 1 });
    song.setSkipped(2, true);
    song.setSkipped(3, true);

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 1 });
    QVERIFY(keys.at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
}

void SongTest::test_detectKeys_mutedTracks_shouldBeIgnored()
{
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    writeChords(song, 1, { GMajor, CMajor, DMajor, GMajor });
    setPlayOrder(song, { 0, 0, 1, 1 });
    for (const size_t position : { 2, 3 }) {
        for (const size_t track : { 0, 1, 2 }) {
            song.setTrackMutedAtPosition(position, track, true);
        }
    }

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 1 });
    QVERIFY(keys.at(0).key == MusicalKey(0, MusicalKey::Mode::Major));
}

void SongTest::test_detectKeys_chromatic_shouldLeaveKeyUndecided()
{
    Song song;
    std::vector<Chord> chromatic;
    for (uint8_t note = C4; note < C4 + 12; note++) {
        chromatic.push_back({ note });
    }
    // All twelve equally long
    song.setLineCount(0, 48);
    writeChords(song, 0, chromatic);
    setPlayOrder(song, { 0 });

    const auto keys = song.detectKeys();

    QCOMPARE(keys.size(), size_t { 1 });
    QVERIFY(!keys.at(0).key.has_value());
}

void SongTest::test_detectKeys_transposedInstrument_shouldDetectSoundingKey()
{
    // Written in C, played a fifth up
    Song song;
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    setPlayOrder(song, { 0 });
    for (const size_t track : { 0, 1, 2 }) {
        const auto instrument = std::make_shared<Instrument>("Synth");
        auto settings = instrument->settings();
        settings.transpose = 7;
        instrument->setSettings(settings);
        song.setInstrument(track, instrument);
    }

    QVERIFY(song.detectKeys().at(0).key == MusicalKey(7, MusicalKey::Mode::Major));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(song_test, noteahead::SongTest)
