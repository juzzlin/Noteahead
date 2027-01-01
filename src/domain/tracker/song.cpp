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

#include "song.hpp"

#include "../../application/position.hpp"
#include "../../application/service/copy_manager.hpp"
#include "../../application/service/random_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/utils.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "audio_clip_layout.hpp"
#include "column.hpp"
#include "event.hpp"
#include "instrument.hpp"
#include "instrument_settings.hpp"
#include "line.hpp"
#include "line_event.hpp"
#include "note_data.hpp"
#include "pattern.hpp"
#include "play_order.hpp"
#include "track.hpp"

#include <algorithm>
#include <filesystem>
#include <numeric>
#include <set>
#include <tuple>

namespace noteahead {

static const auto TAG = "Song";

Song::Song()
{
    initialize();
}

Song::ChangedPositions Song::cutColumn(size_t patternIndex, size_t trackIndex, size_t columnIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    if (m_patterns.contains(patternIndex)) {
        const auto sourcePattern = m_patterns.at(patternIndex);
        const auto changedPositions = copyManager.pushSourceColumn(*sourcePattern, trackIndex, columnIndex, automationService);
        for (auto && changedPosition : changedPositions) {
            sourcePattern->setNoteDataAtPosition(NoteData {}, changedPosition);
        }
        return changedPositions;
    } else {
        return {};
    }
}

Song::ChangedPositions Song::copyColumn(size_t patternIndex, size_t trackIndex, size_t columnIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    return m_patterns.contains(patternIndex) ? copyManager.pushSourceColumn(*m_patterns.at(patternIndex), trackIndex, columnIndex, automationService) : Song::ChangedPositions {};
}

Song::ChangedPositions Song::pasteColumn(size_t patternIndex, size_t trackIndex, size_t columnIndex, CopyManager & copyManager) const
{
    return m_patterns.contains(patternIndex) ? copyManager.pasteColumn(m_patterns.at(patternIndex), trackIndex, columnIndex) : Song::ChangedPositions {};
}

Song::ChangedPositions Song::copyColumnAllPatterns(size_t trackIndex, size_t columnIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    CopyManager::PatternList patterns;
    for (auto && [index, pattern] : m_patterns) {
        // Skipped rather than asked, for the same reason as in transposeColumnAllPatterns()
        const auto trackIndices = pattern->trackIndices();
        if (std::ranges::find(trackIndices, trackIndex) == trackIndices.end()) {
            continue;
        }
        const auto columnIndices = pattern->columnIndices(trackIndex);
        if (std::ranges::find(columnIndices, columnIndex) == columnIndices.end()) {
            continue;
        }
        patterns.push_back(std::cref(*pattern));
    }
    return copyManager.pushSourceColumnAllPatterns(patterns, trackIndex, columnIndex, automationService);
}

NoteChangeList Song::transposeColumn(const Position & position, int semitones) const
{
    return m_patterns.contains(position.pattern) ? m_patterns.at(position.pattern)->transposeColumn(position, semitones) : NoteChangeList {};
}

NoteChangeList Song::transposeColumnAllPatterns(const Position & position, int semitones) const
{
    NoteChangeList changes;
    for (auto && [index, pattern] : m_patterns) {
        // A pattern that does not have the track or the column is skipped rather than asked: the
        // layout is the same in every pattern, so this cannot happen for a song built by the editor,
        // but Pattern's accessors throw and a hand-edited project must not bring the transpose down.
        const auto trackIndices = pattern->trackIndices();
        if (std::ranges::find(trackIndices, position.track) == trackIndices.end()) {
            continue;
        }
        const auto columnIndices = pattern->columnIndices(position.track);
        if (std::ranges::find(columnIndices, position.column) == columnIndices.end()) {
            continue;
        }
        auto patternPosition = position;
        patternPosition.pattern = index;
        auto patternChanges = pattern->transposeColumn(patternPosition, semitones);
        changes.insert(changes.end(), patternChanges.begin(), patternChanges.end());
    }
    return changes;
}

//! Whether two note data put the same thing on a line, whatever column they were made for.
static bool isSameNoteData(const NoteData & a, const NoteData & b)
{
    return a.type() == b.type() && a.note() == b.note() && a.velocity() == b.velocity() && a.delay() == b.delay() && a.pan() == b.pan();
}

NoteChangeList Song::splitColumn(const ColumnSplit & split) const
{
    NoteChangeList changes;
    std::set<size_t> targetColumns;
    for (auto && [note, column] : split.targetColumnByNote) {
        if (column != split.sourceColumnIndex) {
            targetColumns.insert(column);
        }
    }
    if (targetColumns.empty()) {
        return changes;
    }
    const auto columnOf = [&split](uint8_t note) {
        const auto target = split.targetColumnByNote.find(note);
        return target != split.targetColumnByNote.end() ? target->second : split.sourceColumnIndex;
    };

    for (auto && patternIndex : patternIndices()) {
        if (split.patternIndex && *split.patternIndex != patternIndex) {
            continue;
        }
        const auto sourceLines = lines({ patternIndex, split.trackIndex, split.sourceColumnIndex, 0, 0 });
        if (sourceLines.empty() || std::ranges::any_of(targetColumns, [&](size_t column) { return lines({ patternIndex, split.trackIndex, column, 0, 0 }).size() != sourceLines.size(); })) {
            continue; // A hand-edited project without the columns; the editor never makes one
        }

        // What every column involved ends up with, line by line: the source column as it is, and
        // the target columns empty, as anything a column brought back from a deletion had is not
        // part of the split.
        std::map<size_t, std::vector<NoteData>> result;
        result[split.sourceColumnIndex].reserve(sourceLines.size());
        for (auto && line : sourceLines) {
            result[split.sourceColumnIndex].push_back(*line->noteData());
        }
        for (auto && column : targetColumns) {
            result[column] = std::vector<NoteData>(sourceLines.size());
        }

        // The column whose note is sounding: a note sounds in its column until the next note or
        // note-off of the source column, as all of them shared one column.
        std::optional<size_t> soundingColumn;
        for (size_t line = 0; line < sourceLines.size(); line++) {
            const auto noteData = *sourceLines.at(line)->noteData();
            if (noteData.type() == NoteData::Type::NoteOn && noteData.note()) {
                const auto column = columnOf(*noteData.note());
                if (column != split.sourceColumnIndex) {
                    result[column].at(line) = noteData;
                    result[split.sourceColumnIndex].at(line) = NoteData {};
                }
                if (split.keepNoteLengths && soundingColumn && *soundingColumn != column) {
                    // This note used to cut the one before it off
                    NoteData noteOff;
                    noteOff.setAsNoteOff();
                    noteOff.setDelay(noteData.delay());
                    result[*soundingColumn].at(line) = noteOff;
                }
                soundingColumn = column;
            } else if (noteData.type() == NoteData::Type::NoteOff) {
                // A note-off ends the note before it, so it goes where that note went
                if (split.keepNoteLengths && soundingColumn && *soundingColumn != split.sourceColumnIndex) {
                    result[*soundingColumn].at(line) = noteData;
                    result[split.sourceColumnIndex].at(line) = NoteData {};
                }
                soundingColumn.reset();
            }
        }

        for (auto && [column, noteDataList] : result) {
            const auto columnLines = column == split.sourceColumnIndex ? sourceLines : lines({ patternIndex, split.trackIndex, column, 0, 0 });
            for (size_t line = 0; line < noteDataList.size(); line++) {
                if (const auto oldNoteData = *columnLines.at(line)->noteData(); !isSameNoteData(oldNoteData, noteDataList.at(line))) {
                    changes.push_back({ { patternIndex, split.trackIndex, column, line, 0 }, oldNoteData, noteDataList.at(line) });
                }
            }
        }
    }
    return changes;
}

std::map<uint8_t, size_t> Song::columnNoteCounts(size_t trackIndex, size_t columnIndex, std::optional<size_t> patternIndex) const
{
    std::map<uint8_t, size_t> counts;
    for (auto && index : patternIndices()) {
        if (patternIndex && *patternIndex != index) {
            continue;
        }
        for (auto && line : lines({ index, trackIndex, columnIndex, 0, 0 })) {
            if (const auto noteData = line->noteData(); noteData->type() == NoteData::Type::NoteOn && noteData->note()) {
                counts[*noteData->note()]++;
            }
        }
    }
    return counts;
}

Song::ChangedPositions Song::cutTrack(size_t patternIndex, size_t trackIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    if (m_patterns.contains(patternIndex)) {
        const auto sourcePattern = m_patterns.at(patternIndex);
        const auto changedPositions = copyManager.pushSourceTrack(*sourcePattern, trackIndex, automationService);
        for (auto && changedPosition : changedPositions) {
            sourcePattern->setNoteDataAtPosition(NoteData {}, changedPosition);
        }
        return changedPositions;
    } else {
        return {};
    }
}

Song::ChangedPositions Song::copyTrack(size_t patternIndex, size_t trackIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    return m_patterns.contains(patternIndex) ? copyManager.pushSourceTrack(*m_patterns.at(patternIndex), trackIndex, automationService) : Song::ChangedPositions {};
}

Song::ChangedPositions Song::pasteTrack(size_t patternIndex, size_t trackIndex, CopyManager & copyManager) const
{
    return m_patterns.contains(patternIndex) ? copyManager.pasteTrack(m_patterns.at(patternIndex), trackIndex) : Song::ChangedPositions {};
}

Song::ChangedPositions Song::copyTrackAllPatterns(size_t trackIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    CopyManager::PatternList patterns;
    for (auto && [index, pattern] : m_patterns) {
        // Skipped rather than asked, for the same reason as in transposeColumnAllPatterns()
        if (const auto trackIndices = pattern->trackIndices(); std::ranges::find(trackIndices, trackIndex) != trackIndices.end()) {
            patterns.push_back(std::cref(*pattern));
        }
    }
    return copyManager.pushSourceTrackAllPatterns(patterns, trackIndex, automationService);
}

NoteChangeList Song::transposeTrack(const Position & position, int semitones) const
{
    return m_patterns.contains(position.pattern) ? m_patterns.at(position.pattern)->transposeTrack(position, semitones) : NoteChangeList {};
}

NoteChangeList Song::transposeTrackAllPatterns(const Position & position, int semitones) const
{
    NoteChangeList changes;
    for (auto && [index, pattern] : m_patterns) {
        // Skipped rather than asked, for the same reason as in transposeColumnAllPatterns().
        const auto trackIndices = pattern->trackIndices();
        if (std::ranges::find(trackIndices, position.track) == trackIndices.end()) {
            continue;
        }
        auto patternPosition = position;
        patternPosition.pattern = index;
        auto patternChanges = pattern->transposeTrack(patternPosition, semitones);
        changes.insert(changes.end(), patternChanges.begin(), patternChanges.end());
    }
    return changes;
}

Song::ChangedPositions Song::cutPattern(size_t patternIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    if (m_patterns.contains(patternIndex)) {
        const auto sourcePattern = m_patterns.at(patternIndex);
        const auto changedPositions = copyManager.pushSourcePattern(*sourcePattern, automationService);
        for (auto && changedPosition : changedPositions) {
            sourcePattern->setNoteDataAtPosition(NoteData {}, changedPosition);
        }
        return changedPositions;
    } else {
        return {};
    }
}

Song::ChangedPositions Song::copyPattern(size_t patternIndex, CopyManager & copyManager, const AutomationService & automationService) const
{
    return m_patterns.contains(patternIndex) ? copyManager.pushSourcePattern(*m_patterns.at(patternIndex), automationService) : Song::ChangedPositions {};
}

Song::ChangedPositions Song::pastePattern(size_t patternIndex, CopyManager & copyManager) const
{
    return m_patterns.contains(patternIndex) ? copyManager.pastePattern(m_patterns.at(patternIndex)) : Song::ChangedPositions {};
}

NoteChangeList Song::transposePattern(const Position & position, int semitones) const
{
    Pattern::DrumTracks drumTracks;
    for (size_t trackIndex : masterPattern()->trackIndices()) {
        if (isDrumTrack(trackIndex)) {
            drumTracks.insert(trackIndex);
        }
    }
    return m_patterns.contains(position.pattern) ? m_patterns.at(position.pattern)->transposePattern(position, semitones, drumTracks) : NoteChangeList {};
}

NoteChangeList Song::transposeSong(int semitones) const
{
    Pattern::DrumTracks drumTracks;
    for (size_t trackIndex : masterPattern()->trackIndices()) {
        if (isDrumTrack(trackIndex)) {
            drumTracks.insert(trackIndex);
        }
    }

    NoteChangeList changes;
    for (auto && [index, pattern] : m_patterns) {
        Position position;
        position.pattern = index;
        auto patternChanges = pattern->transposePattern(position, semitones, drumTracks);
        changes.insert(changes.end(), patternChanges.begin(), patternChanges.end());
    }
    return changes;
}

Song::ChangedPositions Song::cutSelection(PositionListCR positions, CopyManager & copyManager, const AutomationService & automationService) const
{
    if (!positions.empty()) {
        if (const auto patternIndex = positions.at(0).pattern; m_patterns.contains(patternIndex)) {
            const auto sourcePattern = m_patterns.at(patternIndex);
            const auto changedPositions = copyManager.pushSourceSelection(*sourcePattern, positions, automationService);
            for (auto && changedPosition : changedPositions) {
                sourcePattern->setNoteDataAtPosition(NoteData {}, changedPosition);
            }
            return changedPositions;
        }
    }
    return {};
}

Song::ChangedPositions Song::copySelection(PositionListCR positions, CopyManager & copyManager, const AutomationService & automationService) const
{
    if (!positions.empty()) {
        if (const auto patternIndex = positions.at(0).pattern; m_patterns.contains(patternIndex)) {
            return copyManager.pushSourceSelection(*m_patterns.at(patternIndex), positions, automationService);
        }
    }
    return {};
}

Song::ChangedPositions Song::pasteSelection(const Position & position, CopyManager & copyManager) const
{
    return m_patterns.contains(position.pattern) ? copyManager.pasteSelection(m_patterns.at(position.pattern), position) : Song::ChangedPositions {};
}

void Song::createPattern(size_t patternIndex)
{
    if (m_patterns.empty()) {
        initialize();
    } else {
        const auto previousPatternIndex = m_patterns.rbegin()->first;
        juzzlin::L(TAG).debug() << "Copying pattern index=" << patternIndex << " from pattern index=" << previousPatternIndex;
        const auto previousPattern = m_patterns.at(previousPatternIndex);
        m_patterns[patternIndex] = previousPattern->copyWithoutData(patternIndex);
    }
}

bool Song::hasPattern(size_t patternIndex) const
{
    return m_patterns.contains(patternIndex);
}

bool Song::hasPatternInPlayOrder(size_t patternIndex) const
{
    return m_playOrder->hasPattern(patternIndex);
}

bool Song::hasPosition(const Position & position) const
{
    if (m_patterns.contains(position.pattern)) {
        return m_patterns.at(position.pattern)->hasPosition(position);
    }

    return false;
}

bool Song::hasTrack(size_t trackIndex) const
{
    const auto _trackIndices = trackIndices();
    return std::ranges::find(_trackIndices, trackIndex) != _trackIndices.end();
}

void Song::addColumn(size_t trackIndex)
{
    std::ranges::for_each(m_patterns, [=](const auto & pattern) {
        pattern.second->addColumn(trackIndex);
    });
}

bool Song::addColumnToLeftOf(size_t trackIndex, size_t columnIndex)
{
    // Applied over every pattern, as the columns of a track are the same ones in all of them
    bool added = false;
    std::ranges::for_each(m_patterns, [=, &added](const auto & pattern) {
        added = pattern.second->addColumnToLeftOf(trackIndex, columnIndex) || added;
    });
    return added;
}

bool Song::addColumnToRightOf(size_t trackIndex, size_t columnIndex)
{
    // Applied over every pattern, as the columns of a track are the same ones in all of them
    bool added = false;
    std::ranges::for_each(m_patterns, [=, &added](const auto & pattern) {
        added = pattern.second->addColumnToRightOf(trackIndex, columnIndex) || added;
    });
    return added;
}

bool Song::deleteColumn(size_t trackIndex)
{
    if (columnCount(trackIndex) > 1) {
        std::ranges::for_each(m_patterns, [=](const auto & pattern) {
            pattern.second->deleteColumn(trackIndex);
        });
        removeMissingPositionMutes();
        return true;
    }
    return false;
}

bool Song::deleteColumn(size_t trackIndex, size_t columnIndex)
{
    // Applied over every pattern, as the columns of a track are the same ones in all of them
    if (columnCount(trackIndex) > 1) {
        std::ranges::for_each(m_patterns, [=](const auto & pattern) {
            pattern.second->deleteColumn(trackIndex, columnIndex);
        });
        removeMissingPositionMutes();
        return true;
    }
    return false;
}

bool Song::moveColumnLeft(size_t trackIndex, size_t columnIndex)
{
    bool moved = false;
    std::ranges::for_each(m_patterns, [&](const auto & pattern) {
        moved = pattern.second->moveColumnLeft(trackIndex, columnIndex) || moved;
    });
    return moved;
}

bool Song::moveColumnRight(size_t trackIndex, size_t columnIndex)
{
    bool moved = false;
    std::ranges::for_each(m_patterns, [&](const auto & pattern) {
        moved = pattern.second->moveColumnRight(trackIndex, columnIndex) || moved;
    });
    return moved;
}

Song::ColumnIndexList Song::columnIndices(size_t trackIndex) const
{
    return !m_patterns.empty() ? masterPattern()->columnIndices(trackIndex) : ColumnIndexList { 0 };
}

std::optional<size_t> Song::columnPositionByIndex(size_t trackIndex, size_t columnIndex) const
{
    return !m_patterns.empty() ? masterPattern()->columnPositionByIndex(trackIndex, columnIndex) : std::optional<size_t> {};
}

std::optional<size_t> Song::columnIndexByPosition(size_t trackIndex, size_t columnPosition) const
{
    return !m_patterns.empty() ? masterPattern()->columnIndexByPosition(trackIndex, columnPosition) : std::optional<size_t> {};
}

size_t Song::columnCount(size_t trackIndex) const
{
    return !m_patterns.empty() ? masterPattern()->columnCount(trackIndex) : 1;
}

size_t Song::columnCount(size_t patternIndex, size_t trackIndex) const
{
    return m_patterns.contains(patternIndex) ? m_patterns.at(patternIndex)->columnCount(trackIndex) : columnCount(trackIndex);
}

size_t Song::lineCount(size_t patternIndex) const
{
    return m_patterns.contains(patternIndex) ? m_patterns.at(patternIndex)->lineCount() : Constants::defaultPatternLineCount();
}

void Song::setLineCount(size_t patternIndex, size_t lineCount)
{
    m_patterns.at(patternIndex)->setLineCount(lineCount);
}

Song::LineList Song::lines(const Position & position) const
{
    return hasPosition(position) ? m_patterns.at(position.pattern)->lines(position) : Song::LineList {};
}

Song::PatternS Song::pattern(size_t patternIndex) const
{
    return m_patterns.at(patternIndex);
}

Song::PatternS Song::masterPattern() const
{
    return m_patterns.at(m_masterPatternIndex);
}

bool Song::isDrumTrack(size_t trackIndex) const
{
    if (m_patterns.empty()) {
        return false;
    }
    const auto instrument = masterPattern()->instrument(trackIndex);
    return instrument && instrument->settings().drumTrack;
}

size_t Song::patternCount() const
{
    return static_cast<size_t>(m_patterns.size());
}

Song::PatternIndexList Song::patternIndices() const
{
    Song::PatternIndexList indices;
    for (auto && [index, pattern] : m_patterns) {
        indices.push_back(index);
    }
    return indices;
}

std::set<size_t> Song::unusedPatternIndices() const
{
    std::set<size_t> usedPatterns;
    for (size_t i = 0; i < length(); i++) {
        usedPatterns.insert(m_playOrder->positionToPattern(i));
    }

    usedPatterns.insert(m_masterPatternIndex);

    std::set<size_t> unusedPatterns;
    for (auto && [index, pattern] : m_patterns) {
        if (!usedPatterns.contains(index)) {
            unusedPatterns.insert(index);
        }
    }
    return unusedPatterns;
}

void Song::deleteUnusedPatterns()
{
    for (const auto index : unusedPatternIndices()) {
        juzzlin::L(TAG).info() << "Deleting unused pattern: " << index;
        m_patterns.erase(index);
    }

    if (m_patterns.empty()) {
        initialize();
    }
}

void Song::deletePatterns(const std::set<size_t> & patternIndices)
{
    for (const auto index : patternIndices) {
        if (index != m_masterPatternIndex) {
            m_patterns.erase(index);
        }
    }
}

size_t Song::patternAtSongPosition(size_t position) const
{
    return m_playOrder->positionToPattern(position);
}

void Song::setPatternAtSongPosition(size_t position, size_t pattern)
{
    m_playOrder->setPatternAtPosition(position, pattern);
}

bool Song::isSkipped(size_t position) const
{
    return m_playOrder->isSkipped(position);
}

void Song::setSkipped(size_t position, bool skipped)
{
    m_playOrder->setSkipped(position, skipped);
}

void Song::insertPatternToPlayOrder(size_t position)
{
    m_playOrder->insertPattern(position, m_masterPatternIndex);
}

void Song::removePatternFromPlayOrder(size_t position)
{
    m_playOrder->removePattern(position);
}

bool Song::isTrackMutedAtPosition(size_t position, size_t trackIndex) const
{
    return m_playOrder->isTrackMuted(position, trackIndex);
}

void Song::setTrackMutedAtPosition(size_t position, size_t trackIndex, bool muted)
{
    m_playOrder->setTrackMuted(position, trackIndex, muted);
}

bool Song::isColumnMutedAtPosition(size_t position, size_t trackIndex, size_t columnIndex) const
{
    return m_playOrder->isColumnMuted(position, trackIndex, columnIndex);
}

void Song::setColumnMutedAtPosition(size_t position, size_t trackIndex, size_t columnIndex, bool muted)
{
    m_playOrder->setColumnMuted(position, trackIndex, columnIndex, muted);
}

bool Song::isColumnSilencedAtPosition(size_t position, size_t trackIndex, size_t columnIndex) const
{
    return m_playOrder->isTrackMuted(position, trackIndex) || m_playOrder->isColumnMuted(position, trackIndex, columnIndex);
}

bool Song::hasMutesAtPosition(size_t position) const
{
    return m_playOrder->hasMutes(position);
}

PlayOrder::TrackSet Song::mutedTracksAtPosition(size_t position) const
{
    return m_playOrder->mutedTracks(position);
}

PlayOrder::ColumnSet Song::mutedColumnsAtPosition(size_t position) const
{
    return m_playOrder->mutedColumns(position);
}

PitchClassHistogram Song::pitchClassHistogram(size_t position, const KeyDetectionOptions & options) const
{
    PitchClassHistogram histogram {};
    const size_t patternIndex = patternAtSongPosition(position);
    if (!hasPattern(patternIndex)) {
        return histogram;
    }
    const auto songPattern = pattern(patternIndex);
    for (const size_t trackIndex : trackIndices()) {
        if (options.excludedTracks.contains(trackIndex)) {
            continue;
        }
        const auto trackInstrument = instrument(trackIndex);
        if (trackInstrument && trackInstrument->settings().drumTrack) {
            continue;
        }
        // What sounds, which is what the key is of
        const int transpose = trackInstrument ? trackInstrument->settings().transpose : 0;
        for (const size_t columnIndex : songPattern->columnIndices(trackIndex)) {
            if (isColumnSilencedAtPosition(position, trackIndex, columnIndex)) {
                continue;
            }
            // A note sounds until the next note or note-off of its column, or the pattern's end,
            // and counts by how long and how loud it is
            const auto columnLines = lines({ .pattern = patternIndex, .track = trackIndex, .column = columnIndex });
            std::optional<std::pair<size_t, NoteDataS>> open;
            const auto close = [&](size_t endLine) {
                if (open) {
                    const auto & [startLine, noteData] = *open;
                    const int pitch = static_cast<int>(*noteData->note()) + transpose;
                    histogram.at(static_cast<size_t>((pitch % 12 + 12) % 12)) += static_cast<double>(endLine - startLine) * static_cast<double>(noteData->velocity());
                    open.reset();
                }
            };
            for (size_t lineIndex = 0; lineIndex < columnLines.size(); lineIndex++) {
                const auto noteData = columnLines.at(lineIndex) ? columnLines.at(lineIndex)->noteData() : nullptr;
                if (!noteData || noteData->type() == NoteData::Type::None) {
                    continue;
                }
                close(lineIndex);
                if (noteData->type() == NoteData::Type::NoteOn && noteData->note().has_value()) {
                    open = { lineIndex, noteData };
                }
            }
            close(columnLines.size());
        }
    }
    return histogram;
}

KeyChangeList Song::detectKeys(const KeyDetectionOptions & options) const
{
    // What it costs to change key, against the 0 to 1 a position's fit adds up to. A chord or two
    // from outside the key does not pay for changing there and back, while a section that stays in
    // another key does.
    constexpr double SwitchPenalty = 0.5;
    // Below this mean fit the notes are too ambiguous, or too chromatic, to name a key.
    constexpr double MinConfidence = 0.5;

    const auto keys = MusicalKey::all();
    const size_t keyCount = keys.size();

    struct Step
    {
        size_t position = 0;
        bool hasNotes = false;
        std::vector<double> fits;
    };

    std::vector<Step> steps;
    for (size_t position = 0; position < length(); position++) {
        if (isSkipped(position)) {
            continue;
        }
        const auto histogram = pitchClassHistogram(position, options);
        Step step { .position = position, .hasNotes = std::ranges::any_of(histogram, [](double weight) { return weight > 0.0; }), .fits = std::vector<double>(keyCount, 0.0) };
        if (step.hasNotes) {
            std::ranges::transform(keys, step.fits.begin(), [&histogram](const MusicalKey & key) { return key.fit(histogram); });
        }
        steps.push_back(std::move(step));
    }
    if (std::ranges::none_of(steps, &Step::hasNotes)) {
        return {};
    }

    // Viterbi: the sequence of keys that fits best, each change paying the penalty. Staying wins a
    // tie, so that positions without notes keep the key they are in.
    std::vector<double> score(keyCount, 0.0);
    std::vector<std::vector<size_t>> cameFrom(steps.size(), std::vector<size_t>(keyCount, 0));
    for (size_t stepIndex = 0; stepIndex < steps.size(); stepIndex++) {
        const auto best = static_cast<size_t>(std::distance(score.begin(), std::ranges::max_element(score)));
        std::vector<double> next(keyCount, 0.0);
        for (size_t key = 0; key < keyCount; key++) {
            const bool switches = stepIndex > 0 && score.at(best) - SwitchPenalty > score.at(key);
            cameFrom.at(stepIndex).at(key) = switches ? best : key;
            next.at(key) = (switches ? score.at(best) - SwitchPenalty : score.at(key)) + steps.at(stepIndex).fits.at(key);
        }
        score = std::move(next);
    }
    std::vector<size_t> path(steps.size(), 0);
    path.back() = static_cast<size_t>(std::distance(score.begin(), std::ranges::max_element(score)));
    for (size_t stepIndex = steps.size() - 1; stepIndex > 0; stepIndex--) {
        path.at(stepIndex - 1) = cameFrom.at(stepIndex).at(path.at(stepIndex));
    }

    // The runs of one key, each named only when its notes fit it well enough
    KeyChangeList changes;
    for (size_t first = 0; first < steps.size();) {
        size_t last = first;
        while (last + 1 < steps.size() && path.at(last + 1) == path.at(first)) {
            last++;
        }
        double fitSum = 0.0;
        size_t fitCount = 0;
        for (size_t stepIndex = first; stepIndex <= last; stepIndex++) {
            if (steps.at(stepIndex).hasNotes) {
                fitSum += steps.at(stepIndex).fits.at(path.at(first));
                fitCount++;
            }
        }
        const double confidence = fitCount > 0 ? std::max(fitSum / static_cast<double>(fitCount), 0.0) : 0.0;
        const auto key = confidence >= MinConfidence ? std::optional { keys.at(path.at(first)) } : std::nullopt;
        if (changes.empty() || changes.back().key != key) {
            changes.push_back({ .position = steps.at(first).position, .key = key, .confidence = confidence });
        }
        first = last + 1;
    }
    return changes;
}

void Song::removeMissingPositionMutes()
{
    PlayOrder::TrackSet tracks;
    PlayOrder::ColumnSet columns;
    for (auto && trackIndex : trackIndices()) {
        tracks.insert(trackIndex);
        for (auto && columnIndex : columnIndices(trackIndex)) {
            columns.insert({ trackIndex, columnIndex });
        }
    }
    m_playOrder->removeMissingMutes(tracks, columns);
}

size_t Song::addTrackToRightOf(size_t trackIndex)
{
    size_t newIndex = 0;
    std::ranges::for_each(m_patterns, [trackIndex, &newIndex](const auto & pattern) {
        newIndex = pattern.second->addTrackToRightOf(trackIndex);
    });
    return newIndex;
}

size_t Song::addTrackToLeftOf(size_t trackIndex)
{
    size_t newIndex = 0;
    std::ranges::for_each(m_patterns, [trackIndex, &newIndex](const auto & pattern) {
        newIndex = pattern.second->addTrackToLeftOf(trackIndex);
    });
    return newIndex;
}

bool Song::deleteTrack(size_t trackIndex)
{
    if (trackCount(0) > 1) {
        std::ranges::for_each(m_patterns, [trackIndex](const auto & pattern) {
            pattern.second->deleteTrack(trackIndex);
        });
        removeMissingPositionMutes();
        return true;
    }
    return false;
}

bool Song::moveTrackLeft(size_t trackIndex)
{
    // Applied over every pattern, as the tracks are the same ones in all of them
    bool moved = false;
    std::ranges::for_each(m_patterns, [&](const auto & pattern) {
        moved = pattern.second->moveTrackLeft(trackIndex) || moved;
    });
    return moved;
}

bool Song::moveTrackRight(size_t trackIndex)
{
    bool moved = false;
    std::ranges::for_each(m_patterns, [&](const auto & pattern) {
        moved = pattern.second->moveTrackRight(trackIndex) || moved;
    });
    return moved;
}

size_t Song::trackCount() const
{
    return masterPattern()->trackCount();
}

size_t Song::trackCount(size_t patternIndex) const
{
    return m_patterns.at(patternIndex)->trackCount();
}

Song::TrackIndexList Song::trackIndices() const
{
    return masterPattern()->trackIndices();
}

std::optional<size_t> Song::trackPositionByIndex(size_t trackIndex) const
{
    return masterPattern()->trackPositionByIndex(trackIndex);
}

std::optional<size_t> Song::trackIndexByPosition(size_t trackPosition) const
{
    return masterPattern()->trackIndexByPosition(trackPosition);
}

bool Song::isFirstTrack(size_t trackIndex) const
{
    const auto position = trackPositionByIndex(trackIndex);
    return position.has_value() && position.value() == 0;
}

bool Song::hasData() const
{
    return std::ranges::any_of(m_patterns, [](auto && pattern) {
        return pattern.second->hasData();
    });
}

bool Song::hasData(size_t patternIndex, size_t trackIndex, size_t columnIndex) const
{
    return m_patterns.at(patternIndex)->hasData(trackIndex, columnIndex);
}

std::string Song::patternName(size_t patternIndex) const
{
    return m_patterns.at(patternIndex)->name();
}

void Song::setPatternName(size_t patternIndex, std::string name)
{
    m_patterns.at(patternIndex)->setName(name);
}

std::string Song::trackName(size_t trackIndex) const
{
    return masterPattern()->trackName(trackIndex);
}

void Song::setTrackName(size_t trackIndex, std::string name)
{
    masterPattern()->setTrackName(trackIndex, name);
}

std::string Song::columnName(size_t trackIndex, size_t columnIndex) const
{
    return masterPattern()->columnName(trackIndex, columnIndex);
}

void Song::setColumnName(size_t trackIndex, size_t columnIndex, std::string name)
{
    return masterPattern()->setColumnName(trackIndex, columnIndex, name);
}

std::optional<size_t> Song::trackByName(std::string_view name) const
{
    return !name.empty() ? masterPattern()->trackByName(name) : std::optional<size_t> {};
}

std::optional<size_t> Song::columnByName(size_t trackIndex, std::string_view name) const
{
    return !name.empty() ? masterPattern()->columnByName(trackIndex, name) : std::optional<size_t> {};
}

Song::InstrumentS Song::instrument(size_t trackIndex) const
{
    return masterPattern()->instrument(trackIndex);
}

void Song::setInstrument(size_t trackIndex, InstrumentS instrument)
{
    masterPattern()->setInstrument(trackIndex, instrument);
}

QString Song::audioPortName(size_t trackIndex) const
{
    if (const auto portName = masterPattern()->audioPortName(trackIndex); !portName.isEmpty()) {
        return portName;
    }
    const auto instrument = this->instrument(trackIndex);
    return instrument ? instrument->midiAddress().portName() : QString {};
}

void Song::setAudioPortName(size_t trackIndex, const QString & portName)
{
    masterPattern()->setAudioPortName(trackIndex, portName);
}

Song::ColumnSettingsS Song::columnSettings(size_t trackIndex, size_t columnIndex) const
{
    return masterPattern()->columnSettings(trackIndex, columnIndex);
}

void Song::setColumnSettings(size_t trackIndex, size_t columnIndex, ColumnSettingsS settings)
{
    masterPattern()->setColumnSettings(trackIndex, columnIndex, settings);
}

AudioClipList Song::audioClips(size_t patternIndex, size_t trackIndex, size_t columnIndex) const
{
    const auto it = m_patterns.find(patternIndex);
    return it != m_patterns.end() ? it->second->audioClips(trackIndex, columnIndex) : AudioClipList {};
}

void Song::setAudioClips(size_t patternIndex, size_t trackIndex, size_t columnIndex, AudioClipList audioClips)
{
    if (const auto it = m_patterns.find(patternIndex); it != m_patterns.end()) {
        it->second->setAudioClips(trackIndex, columnIndex, std::move(audioClips));
    }
}

void Song::visitAudioClips(const AudioClipVisitor & visitor)
{
    for (auto && [index, pattern] : m_patterns) {
        pattern->visitAudioClips(visitor);
    }
}

uint64_t Song::nextFreeAudioClipId()
{
    uint64_t nextId = 1;
    visitAudioClips([&nextId](AudioClip & clip) { nextId = std::max(nextId, clip.id + 1); });
    return nextId;
}

void Song::replaceAudioClipPaths(const std::map<std::string, std::string> & paths)
{
    visitAudioClips([&paths](AudioClip & clip) {
        if (const auto it = paths.find(clip.filePath); it != paths.end()) {
            clip.filePath = it->second;
        }
    });
}

void Song::makeAudioClipPathsRelative(const std::string & projectDirectory)
{
    visitAudioClips([&projectDirectory](AudioClip & clip) {
        if (std::filesystem::path { clip.filePath }.is_absolute()) {
            // Empty when there is no way from one to the other, as between two drives
            if (const auto relative = std::filesystem::path { clip.filePath }.lexically_relative(projectDirectory); !relative.empty()) {
                clip.filePath = relative.generic_string();
            }
        }
    });
}

void Song::makeAudioClipPathsAbsolute(const std::string & projectDirectory)
{
    visitAudioClips([&projectDirectory](AudioClip & clip) {
        // Audio that should have been in the project but is not has no place on the disk either
        const auto embedded = clip.filePath.starts_with(Constants::NahdXml::embeddedDataPathPrefix().toStdString());
        if (!clip.filePath.empty() && !embedded && std::filesystem::path { clip.filePath }.is_relative()) {
            clip.filePath = (std::filesystem::path { projectDirectory } / clip.filePath).lexically_normal().generic_string();
        }
    });
}

std::string Song::fileName() const
{
    return m_fileName;
}

void Song::setFileName(std::string fileName)
{
    m_fileName = fileName;
}

Song::InstrumentSettingsS Song::instrumentSettingsAtPosition(const Position & position) const
{
    return m_patterns.at(position.pattern)->instrumentSettingsAtPosition(position);
}

void Song::setInstrumentSettingsAtPosition(const Position & position, InstrumentSettingsS instrumentSettings)
{
    m_patterns.at(position.pattern)->setInstrumentSettingsAtPosition(position, instrumentSettings);
}

Song::NoteDataS Song::noteDataAtPosition(const Position & position) const
{
    return m_patterns.at(position.pattern)->noteDataAtPosition(position);
}

void Song::setNoteDataAtPosition(const NoteData & noteData, const Position & position)
{
    juzzlin::L(TAG).trace() << "Set note data at position: " << noteData.toString() << " @ " << position.toString();
    m_patterns.at(position.pattern)->setNoteDataAtPosition(noteData, position);
}

Song::PositionList Song::deleteNoteDataAtPosition(const Position & position)
{
    juzzlin::L(TAG).trace() << "Delete note data at position: " << position.toString();
    return m_patterns.at(position.pattern)->deleteNoteDataAtPosition(position);
}

Song::PositionList Song::insertNoteDataAtPosition(const NoteData & noteData, const Position & position)
{
    juzzlin::L(TAG).trace() << "Insert note data at position: " << noteData.toString() << " @ " << position.toString();
    return m_patterns.at(position.pattern)->insertNoteDataAtPosition(noteData, position);
}

Position Song::nextNoteDataOnSameColumn(const Position & position) const
{
    return m_patterns.at(position.pattern)->nextNoteDataOnSameColumn(position);
}

Position Song::prevNoteDataOnSameColumn(const Position & position) const
{
    return m_patterns.at(position.pattern)->prevNoteDataOnSameColumn(position);
}

void Song::initialize()
{
    m_patterns.clear();
    m_playOrder = std::make_unique<PlayOrder>(m_masterPatternIndex);
    m_patterns[m_masterPatternIndex] = std::make_shared<Pattern>(m_masterPatternIndex, Constants::defaultPatternLineCount(), Constants::defaultTrackCount());
}

size_t Song::linesPerBeat() const
{
    return m_linesPerBeat;
}

void Song::setLinesPerBeat(size_t lpb)
{
    m_linesPerBeat = lpb;
}

size_t Song::ticksPerLine() const
{
    return m_ticksPerLine;
}

Song::SongPositionOpt Song::songPositionByTick(size_t tick) const
{
    if (const auto iter = m_tickToSongPositionMap.find(tick); iter != m_tickToSongPositionMap.end()) {
        return iter->second;
    } else {
        return {};
    }
}

size_t Song::beatsPerMinute() const
{
    return m_beatsPerMinute;
}

void Song::setBeatsPerMinute(size_t bpm)
{
    m_beatsPerMinute = bpm;
}

const SongSettings & Song::settings() const
{
    return m_settings;
}

SongSettings & Song::settings()
{
    return m_settings;
}

size_t Song::autoNoteOffOffsetTicks() const
{
    static const AutoNoteOffOffset defaultOffset;
    return autoNoteOffOffsetTicks(m_settings.autoNoteOffOffset().value_or(defaultOffset));
}

size_t Song::autoNoteOffOffsetTicks(const AutoNoteOffOffset & offset) const
{
    return offset.ticks(m_beatsPerMinute, m_linesPerBeat, m_ticksPerLine);
}

Song::EventList Song::generateNoteOffsForActiveNotes(TrackAndColumn trackAndColumn, size_t tick, ActiveNoteMap & activeNotes) const
{
    Song::EventList processedEvents;
    if (activeNotes.contains(trackAndColumn)) {
        const auto _activeNotes = activeNotes[trackAndColumn];
        for (auto && activeNote : _activeNotes) {
            NoteData noteData { static_cast<size_t>(trackAndColumn.first), static_cast<size_t>(trackAndColumn.second) };
            noteData.setAsNoteOff(static_cast<uint8_t>(activeNote));
            activeNotes[trackAndColumn].erase(activeNote);
            processedEvents.push_back(std::make_shared<Event>(tick, noteData));
        }
    }
    return processedEvents;
}

Song::EventList Song::generateAutoNoteOffsForDanglingNotes(size_t tick, ActiveNoteMap & activeNotes) const
{
    Song::EventList processedEvents;
    for (const auto & [trackAndColumn, notes] : activeNotes) {
        const auto noteOffEvents = generateNoteOffsForActiveNotes(trackAndColumn, tick, activeNotes);
        // Marked as invented here rather than where they are made, because the same maker also
        // produces the note-offs that a following note or a written one asks for, and those are
        // the song's own.
        for (auto && noteOffEvent : noteOffEvents) {
            noteOffEvent->setAsAutoNoteOff();
        }
        std::ranges::copy(noteOffEvents, std::back_inserter(processedEvents));
    }
    return processedEvents;
}

Song::EventList Song::applyMidiDelay(EventListCR events) const
{
    Song::EventList processedEventList;
    const size_t maxTick = totalTicks();

    for (auto && event : events) {
        processedEventList.push_back(event);

        if (event->type() != Event::Type::NoteData) {
            continue;
        }

        const auto noteData = event->noteData();
        if (!noteData || noteData->type() != NoteData::Type::NoteOn) {
            continue;
        }

        const auto settings = columnSettings(noteData->track(), noteData->column());
        if (!settings || !settings->midiDelayEnabled || settings->midiDelayLines <= 0.0) {
            continue;
        }

        const size_t delayTicks = static_cast<size_t>(std::round(settings->midiDelayLines * m_ticksPerLine));
        if (delayTicks == 0) {
            continue;
        }

        for (int i = 1; i <= settings->midiDelayMaxRepetitions; i++) {
            const size_t delayedTick = event->tick() + i * delayTicks;
            if (delayedTick >= maxTick) {
                break;
            }

            NoteData delayedNoteData = *noteData;
            const double feedbackFactor = std::pow(settings->midiDelayFeedback / 100.0, i);
            const uint8_t feedbackVelocity = static_cast<uint8_t>(std::clamp(static_cast<int>(noteData->velocity() * feedbackFactor), 0, 127));

            if (feedbackVelocity == 0) {
                break;
            }

            delayedNoteData.setVelocity(feedbackVelocity);
            processedEventList.push_back(std::make_shared<Event>(delayedTick, delayedNoteData));
        }
    }

    return processedEventList;
}

Song::EventList Song::generateNoteOffs(EventListCR events) const
{
    Song::EventList processedEvents;
    using TrackAndColumn = std::pair<int, int>;
    std::map<TrackAndColumn, std::set<uint8_t>> activeNotes; // Tracks active notes (key: {track, column}, value: note)
    std::map<TrackAndColumn, size_t> lastNoteOnTick;

    const auto autoNoteOffOffset = autoNoteOffOffsetTicks();
    juzzlin::L(TAG).info() << "Default auto note-off offset: " << autoNoteOffOffset << " ticks";

    for (const auto & event : events) {
        if (const auto noteData = event->noteData(); noteData) {
            const auto trackAndColumn = std::make_pair(noteData->track(), noteData->column());
            auto instrumentAutoNoteOffOffset = autoNoteOffOffset;
            if (const auto instrument = this->instrument(trackAndColumn.first); instrument) {
                if (instrument->settings().timing.autoNoteOffOffset.has_value()) {
                    instrumentAutoNoteOffOffset = autoNoteOffOffsetTicks(*instrument->settings().timing.autoNoteOffOffset);
                    juzzlin::L(TAG).trace() << "Auto note-off offset override on track" << trackAndColumn.first << ": " << instrumentAutoNoteOffOffset << " ticks";
                }
            }
            if (noteData->type() == NoteData::Type::NoteOn) {
                // Note: Chord automation may generate multiple notes on the same column!
                std::optional<size_t> previousNoteOnTick;
                if (const auto iter = lastNoteOnTick.find(trackAndColumn); iter != lastNoteOnTick.end()) {
                    previousNoteOnTick = iter->second;
                }
                const bool isNewTick = !previousNoteOnTick.has_value() || previousNoteOnTick.value() != event->tick();
                lastNoteOnTick[trackAndColumn] = event->tick();
                if (isNewTick) {
                    size_t noteOffTick = event->tick();
                    if (noteOffTick > instrumentAutoNoteOffOffset) {
                        noteOffTick -= instrumentAutoNoteOffOffset;
                    } else {
                        noteOffTick = 0;
                    }
                    // The offset pulls the note-off ahead of the note that replaces it, but it must
                    // never land before the note it is ending actually started. Notes played closer
                    // together than the offset would otherwise be told to stop before they begin:
                    // the event map is keyed by tick, so the note-off fires first, and the note-on
                    // that follows plays forever with nothing left in activeNotes to end it.
                    if (previousNoteOnTick.has_value()) {
                        noteOffTick = std::max(noteOffTick, previousNoteOnTick.value());
                    }
                    const auto noteOffEvents = generateNoteOffsForActiveNotes(trackAndColumn, noteOffTick, activeNotes);
                    std::ranges::copy(noteOffEvents, std::back_inserter(processedEvents));
                }
                processedEvents.push_back(event); // Add original Note On event
                activeNotes[trackAndColumn].insert(*noteData->note());
            } else if (noteData->type() == NoteData::Type::NoteOff) {
                // Map anonymous note-off's to the playing notes
                const auto noteOffEvents = generateNoteOffsForActiveNotes(trackAndColumn, event->tick(), activeNotes);
                std::ranges::copy(noteOffEvents, std::back_inserter(processedEvents));
                // Do NOT add the original NoteOff event, as we've generated one.
            }
        } else {
            processedEvents.push_back(event); // Add non-NoteData events
        }
    }

    const auto noteOffEvents = generateAutoNoteOffsForDanglingNotes(events.back()->tick() + 1, activeNotes);
    std::ranges::copy(noteOffEvents, std::back_inserter(processedEvents));

    return processedEvents;
}

Song::EventList Song::removeNonMappedNoteOffs(EventListCR events) const
{
    Song::EventList processedEvents;
    for (const auto & event : events) {
        if (const auto noteData = event->noteData(); noteData) {
            if (noteData->type() != NoteData::Type::NoteOff || noteData->note().has_value()) {
                processedEvents.push_back(event);
            } else {
                juzzlin::L(TAG).debug() << "Skipping non-mapped note-off: " << noteData->toString();
            }
        } else {
            processedEvents.push_back(event);
        }
    }

    return processedEvents;
}

size_t Song::positionToTick(size_t position) const
{
    size_t tick = 0;
    for (size_t i = 0; i < position; i++) {
        tick += m_patterns.at(m_playOrder->positionToPattern(i))->lineCount() * m_ticksPerLine;
    }
    return tick;
}

std::chrono::milliseconds Song::tickToTime(size_t tick) const
{
    return std::chrono::milliseconds { tick * 60'000 / m_beatsPerMinute / m_linesPerBeat / m_ticksPerLine };
}

std::chrono::milliseconds Song::lineToTime(size_t line) const
{
    return tickToTime(line * m_ticksPerLine);
}

std::chrono::milliseconds Song::duration(size_t startPosition) const
{
    std::chrono::milliseconds d {};
    for (size_t i = startPosition; i < length(); i++) {
        if (!m_playOrder->isSkipped(i)) {
            const auto pattern = m_playOrder->positionToPattern(i);
            d += tickToTime(m_patterns.at(pattern)->lineCount() * m_ticksPerLine);
        }
    }
    return d;
}

size_t Song::length() const
{
    return m_playOrder->length();
}

void Song::setLength(size_t length)
{
    m_playOrder->setLength(length, masterPattern()->index());
}

size_t Song::timeSpentSeconds() const
{
    return m_timeSpentSeconds;
}

void Song::setTimeSpentSeconds(size_t seconds)
{
    m_timeSpentSeconds = seconds;
}

size_t Song::totalTicks() const
{
    return positionToTick(length());
}

void Song::updateTickToSongPositionMapping(size_t patternStartTick, size_t songPosition, size_t patternIndex, size_t lineCount) const
{
    for (size_t lineIndex = 0; lineIndex < lineCount; lineIndex++) {
        const auto tick = patternStartTick + lineIndex * m_ticksPerLine;
        const auto time = tickToTime(tick);
        m_tickToSongPositionMap[tick] = { songPosition, patternIndex, lineIndex, time };
    }
}

std::chrono::milliseconds Song::delayOffset() const
{
    std::chrono::milliseconds delayOffset { 0 };
    for (auto && trackIndex : trackIndices()) {
        if (const auto instrument = this->instrument(trackIndex); instrument) {
            delayOffset = std::min(delayOffset, instrument->settings().timing.delay);
        }
        for (auto && columnIndex : columnIndices(trackIndex)) {
            if (const auto colSettings = columnSettings(trackIndex, columnIndex)) {
                delayOffset = std::min(delayOffset, colSettings->delay);
            }
        }
    }
    return delayOffset;
}

double Song::msPerTick() const
{
    return 60'000.0 / static_cast<double>(m_beatsPerMinute * m_linesPerBeat * m_ticksPerLine);
}

std::chrono::milliseconds Song::audioClipDelay(size_t trackIndex, size_t columnIndex) const
{
    // Moved as the notes are, so that the clip stays where it is against them
    const auto instrument = this->instrument(trackIndex);
    auto delay = instrument ? instrument->settings().timing.delay : std::chrono::milliseconds { 0 };
    if (const auto colSettings = columnSettings(trackIndex, columnIndex)) {
        delay += colSettings->delay;
    }
    return delay;
}

size_t Song::audioClipDelayTicks(size_t trackIndex, size_t columnIndex) const
{
    // By way of an event, so that it is rounded as in playback
    Event event { 0 };
    event.applyDelay(audioClipDelay(trackIndex, columnIndex) - delayOffset(), msPerTick());
    return event.tick();
}

Song::EventList Song::applyInstrumentsOnEvents(EventListCR events) const
{
    Song::EventList processedEvents;
    const auto delayOffset = this->delayOffset();

    juzzlin::L(TAG).info() << "Delay offset: " << delayOffset.count() << " ms";

    const double msPerTick = this->msPerTick();
    for (auto && event : events) {
        if (event->type() == Event::Type::NoteData) {
            if (const auto noteData = event->noteData(); noteData) {
                event->setInstrument(instrument(noteData->track()));
                if (event->instrument()) {
                    auto totalDelay = event->instrument()->settings().timing.delay;
                    if (const auto colSettings = columnSettings(noteData->track(), noteData->column())) {
                        totalDelay += colSettings->delay;
                    }
                    event->applyDelay(totalDelay - delayOffset, msPerTick);
                    event->applyVelocityJitter(event->instrument()->settings().midiEffects.velocityJitter);
                    event->applyVelocityKeyTrack(event->instrument()->settings().midiEffects.velocityKeyTrack, event->instrument()->settings().midiEffects.velocityKeyTrackOffset);
                    const int instrumentTranspose = event->instrument()->settings().transpose;
                    const auto colSettings = columnSettings(noteData->track(), noteData->column());
                    const int columnTranspose = colSettings ? colSettings->transpose : 0;
                    event->transpose(instrumentTranspose + columnTranspose);
                }
            }
        } else if (event->type() == Event::Type::MidiCcData) {
            if (const auto data = event->midiCcData(); data) {
                event->setInstrument(instrument(data->track()));
            }
        } else if (event->type() == Event::Type::AudioClipData) {
            if (const auto data = event->audioClipData(); data) {
                const auto instrument = this->instrument(data->track);
                const auto portName = audioPortName(data->track);
                event->setInstrument(instrument && instrument->midiAddress().portName() == portName ? instrument : std::make_shared<Instrument>(portName));
                event->applyDelay(audioClipDelay(data->track, data->column) - delayOffset, msPerTick);
            }
        } else if (event->type() == Event::Type::PitchBendData) {
            if (const auto data = event->pitchBendData(); data) {
                event->setInstrument(instrument(data->track()));
            }
        } else if (event->type() == Event::Type::InstrumentSettings) {
            if (const auto instrumentSettings = event->instrumentSettings(); instrumentSettings) {
                event->setInstrument(instrument(instrumentSettings->track()));
                if (event->instrument()) {
                    event->applyDelay(event->instrument()->settings().timing.delay - delayOffset, msPerTick);
                }
            }
        }

        processedEvents.push_back(event);
    }

    return processedEvents;
}

Song::EventList Song::renderStartOfSong(size_t tick) const
{
    Song::EventList eventList;
    // Always add an anonymous Start event
    const auto event = std::make_shared<Event>(tick);
    event->setAsStartOfSong();
    eventList.push_back(event);
    // Add Start events per instrument, if enabled
    std::set<QString> processedPortNames;
    for (auto trackIndex : trackIndices()) {
        if (const auto instrument = this->instrument(trackIndex); instrument && instrument->settings().timing.sendTransport) {
            if (const auto portName = instrument->midiAddress().portName(); !processedPortNames.contains(portName)) {
                const auto event = std::make_shared<Event>(tick);
                event->setAsStartOfSong();
                event->setInstrument(instrument);
                eventList.push_back(event);
                processedPortNames.insert(portName);
            }
        }
    }
    return eventList;
}

Song::EventList Song::renderEndOfSong(EventListCR eventList, size_t tick) const
{
    Song::EventList processedEventList { eventList };
    // Always add an anonymous Stop event
    const auto event = std::make_shared<Event>(tick);
    event->setAsEndOfSong();
    processedEventList.push_back(event);
    // Add Stop events per instrument, if enabled
    std::set<QString> processedPortNames;
    for (auto trackIndex : trackIndices()) {
        if (const auto instrument = this->instrument(trackIndex); instrument && instrument->settings().timing.sendTransport) {
            if (const auto portName = instrument->midiAddress().portName(); !processedPortNames.contains(portName)) {
                const auto event = std::make_shared<Event>(tick);
                event->setAsEndOfSong();
                event->setInstrument(instrument);
                processedEventList.push_back(event);
                processedPortNames.insert(portName);
            }
        }
    }
    return processedEventList;
}

Song::EventList Song::applyPositionMutes(EventListCR events, size_t position, size_t startTick) const
{
    EventList processedEvents;
    // An unmapped note-off first, in every column the position silences: a note held over from the
    // position before stops where this one starts. generateNoteOffs() maps it onto whatever is still
    // sounding there, and removeNonMappedNoteOffs() drops it where nothing is.
    for (auto && trackIndex : trackIndices()) {
        for (auto && columnIndex : columnIndices(trackIndex)) {
            if (isColumnSilencedAtPosition(position, trackIndex, columnIndex)) {
                NoteData noteOff { trackIndex, columnIndex };
                noteOff.setAsNoteOff();
                processedEvents.push_back(std::make_shared<Event>(startTick, noteOff));
            }
        }
    }
    // Only the notes are left out, as the mixer's mute leaves them out: the column's automations
    // and settings still play, so that what follows the position starts from where it should.
    for (auto && event : events) {
        if (const auto noteData = event->noteData(); noteData && noteData->type() == NoteData::Type::NoteOn) {
            if (isColumnSilencedAtPosition(position, noteData->track(), noteData->column())) {
                continue;
            }
        }
        processedEvents.push_back(event);
    }
    return processedEvents;
}

void Song::renderAudioClips(AudioClipStartList & starts, size_t position, size_t startTick) const
{
    const AudioClipTiming timing { static_cast<double>(m_beatsPerMinute), m_linesPerBeat, m_ticksPerLine };
    const auto patternIndex = m_playOrder->positionToPattern(position);
    const auto & pattern = m_patterns.at(patternIndex);
    const size_t patternTicks = pattern->lineCount() * m_ticksPerLine;
    const auto framesInTicks = [&timing](const AudioClip & clip, size_t ticks) {
        return static_cast<uint64_t>(std::llround(static_cast<double>(ticks) * timing.secondsPerTick() * clip.sampleRate));
    };

    for (auto && trackIndex : trackIndices()) {
        for (auto && columnIndex : columnIndices(trackIndex)) {
            if (isColumnSilencedAtPosition(position, trackIndex, columnIndex)) {
                continue;
            }
            for (auto && clip : pattern->audioClips(trackIndex, columnIndex)) {
                const size_t offset = clip.line * m_ticksPerLine + clip.delayTicks;
                if (offset >= patternTicks) {
                    continue;
                }
                AudioClipEventData data { trackIndex, columnIndex, clip };
                data.clip.frameCount = std::min(clip.frameCount, framesInTicks(clip, patternTicks - offset));

                // The rest of a take that crosses into this pattern plays on without a seam
                const auto previous = std::ranges::find_if(starts.rbegin(), starts.rend(), [&](auto && start) {
                    return start.data.track == trackIndex && start.data.column == columnIndex;
                });
                if (!offset && previous != starts.rend() && isAudioContinued(previous->data.clip, startTick - previous->tick, clip, timing)) {
                    auto & previousClip = previous->data.clip;
                    previousClip.frameCount = static_cast<uint64_t>(clip.startFrame - previousClip.startFrame) + data.clip.frameCount;
                    previousClip.fadeOutFrames = clip.fadeOutFrames;
                    continue;
                }
                starts.push_back({ startTick + offset, data });
            }
        }
    }
}

Song::EventsAndTick Song::renderPatterns(AutomationServiceS automationService, EventListCR eventList, size_t tick, size_t startPosition, size_t endPosition) const
{
    m_tickToSongPositionMap.clear();
    Song::EventList processedEventList { eventList };
    AudioClipStartList audioClipStarts;
    for (size_t songPosition = startPosition; songPosition < length() && songPosition < endPosition; songPosition++) {
        if (m_playOrder->isSkipped(songPosition)) {
            continue;
        }
        const auto patternIndex = m_playOrder->positionToPattern(songPosition);
        juzzlin::L(TAG).debug() << "Rendering position " << songPosition << " as pattern " << patternIndex;
        const auto & pattern = m_patterns.at(patternIndex);
        auto patternEventList = pattern->renderToEvents(automationService, tick, m_ticksPerLine, m_linesPerBeat);
        if (m_playOrder->hasMutes(songPosition)) {
            patternEventList = applyPositionMutes(patternEventList, songPosition, tick);
        }
        std::ranges::copy(patternEventList, std::back_inserter(processedEventList));
        renderAudioClips(audioClipStarts, songPosition, tick);
        updateTickToSongPositionMapping(tick, songPosition, patternIndex, pattern->lineCount());
        tick += pattern->lineCount() * m_ticksPerLine;
    }
    for (auto && [startTick, data] : audioClipStarts) {
        processedEventList.push_back(std::make_shared<Event>(startTick, data));
    }
    return { processedEventList, tick };
}

Song::EventList Song::annotateNoteLengths(EventListCR events) const
{
    // In tick order, because the list is assembled pass by pass and a note-off can be appended
    // before the note-on it ends. Indices rather than a sorted copy of the list: the events are
    // shared and the annotation has to land on the ones the caller keeps.
    std::vector<size_t> order(events.size());
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, {}, [&](size_t i) { return events[i]->tick(); });

    // Keyed by what identifies a sounding note: which column it was written in and which note it is.
    std::map<std::tuple<size_t, size_t, uint8_t>, EventS> sounding;
    for (auto && index : order) {
        auto && event = events[index];
        const auto noteData = event->noteData();
        if (!noteData || !noteData->note().has_value()) {
            continue;
        }
        const auto key = std::make_tuple(noteData->track(), noteData->column(), *noteData->note());
        if (noteData->type() == NoteData::Type::NoteOn) {
            // A note left sounding by a note-off that never came keeps no length, which is the
            // honest answer: nothing in the render says when it ends.
            sounding[key] = event;
        } else if (noteData->type() == NoteData::Type::NoteOff) {
            if (const auto it = sounding.find(key); it != sounding.end()) {
                // An invented note-off closes the note so that nothing is left hanging, but it
                // says nothing about how long the note was meant to be: it sits past the end of
                // the song, wherever that happens to fall.
                if (!event->isAutoNoteOff()) {
                    it->second->setNoteOffTick(event->tick());
                }
                sounding.erase(it);
            }
        }
    }

    return events;
}

Song::PortNoteCounts Song::countNoteOnsByPort(const EventList & events)
{
    PortNoteCounts counts;
    for (auto && event : events) {
        const auto noteData = event->noteData();
        if (!noteData || !noteData->note().has_value() || noteData->type() != NoteData::Type::NoteOn) {
            continue;
        }
        if (const auto instrument = event->instrument(); instrument) {
            counts[instrument->midiAddress().portName()]++;
        }
    }
    return counts;
}

Song::EventList Song::generateMidiClockEvents(EventListCR eventList, size_t startTick, size_t endTick) const
{
    const size_t midiClockPulsesPerBeat = 24;
    const double ticksPerMidiClock = static_cast<double>(m_ticksPerLine * m_linesPerBeat) / midiClockPulsesPerBeat;
    double currentTick = static_cast<double>(startTick);
    std::set<QString> processedPortNames;
    Song::EventList processedEventList { eventList };
    while (static_cast<size_t>(currentTick) < endTick) {
        processedPortNames.clear();
        for (auto trackIndex : trackIndices()) {
            if (const auto instrument = this->instrument(trackIndex); instrument && instrument->settings().timing.sendMidiClock.has_value() && *instrument->settings().timing.sendMidiClock) {
                if (const auto portName = instrument->midiAddress().portName(); !processedPortNames.contains(portName)) {
                    auto midiClockEvent = std::make_shared<Event>(static_cast<size_t>(currentTick));
                    midiClockEvent->setAsMidiClockOut();
                    midiClockEvent->setInstrument(instrument);
                    processedEventList.push_back(midiClockEvent);
                    processedPortNames.insert(portName);
                }
            }
        }
        currentTick += ticksPerMidiClock;
    }
    return processedEventList;
}

Song::EventList Song::generateChordAutomations(EventListCR events) const
{
    Song::EventList processedEventList;
    const double msPerTick = 60'000.0 / static_cast<double>(m_beatsPerMinute * m_linesPerBeat * m_ticksPerLine);

    for (size_t eventIndex = 0; eventIndex < events.size(); ++eventIndex) {
        auto && event = events[eventIndex];
        const auto noteData = event->noteData();
        if (!noteData.has_value() || !noteData->note().has_value() || noteData->type() != NoteData::Type::NoteOn) {
            processedEventList.push_back(event);
            continue;
        }

        const auto track = noteData->track();
        const auto column = noteData->column();
        const auto columnSettings = masterPattern()->columnSettings(track, column);
        const auto & settings = columnSettings->chordAutomationSettings;

        if (!settings.isEnabled()) {
            processedEventList.push_back(event);
            continue;
        }

        const auto rootNote = *noteData->note();
        const auto rootVelocity = noteData->velocity();

        std::vector<Arpeggiator::NoteInfo> chordNotes;
        chordNotes.push_back({ rootNote, rootVelocity });

        auto addChordNoteInfo = [&](const ColumnSettings::ChordAutomationSettings::ChordNote & chordNote) {
            if (chordNote.offset != 0) {
                const uint8_t velocity = static_cast<uint8_t>(static_cast<float>(rootVelocity) * (static_cast<float>(chordNote.velocity) / 100.f));
                chordNotes.push_back({ static_cast<uint8_t>(rootNote + chordNote.offset), velocity });
            }
        };
        addChordNoteInfo(settings.note1);
        addChordNoteInfo(settings.note2);
        addChordNoteInfo(settings.note3);

        if (settings.arpeggiator.enabled) {
            const auto arpeggioSequence = Arpeggiator::generate(settings.arpeggiator.pattern, chordNotes);
            const size_t ticksPerBeat = m_linesPerBeat * m_ticksPerLine;
            const size_t ticksPerNote = ticksPerBeat / std::max(uint8_t(1), settings.arpeggiator.eventsPerBeat);

            size_t nextEventTick = positionToTick(length());
            for (size_t i = eventIndex + 1; i < events.size(); i++) {
                const auto nextNoteData = events[i]->noteData();
                if (nextNoteData.has_value() && nextNoteData->track() == track && nextNoteData->column() == column) {
                    nextEventTick = events[i]->tick();
                    break;
                }
            }

            size_t currentArpTick = event->tick();
            size_t arpIndex = 0;
            while (currentArpTick < nextEventTick) {
                NoteData arpNoteData = *noteData;
                arpNoteData.setAsNoteOn(arpeggioSequence[arpIndex % arpeggioSequence.size()].note, arpeggioSequence[arpIndex % arpeggioSequence.size()].velocity);
                processedEventList.push_back(std::make_shared<Event>(currentArpTick, arpNoteData));
                currentArpTick += ticksPerNote;
                arpIndex++;
            }
        } else {
            processedEventList.push_back(event);
            auto addChordNoteEvent = [&](const ColumnSettings::ChordAutomationSettings::ChordNote & chordNote) {
                if (chordNote.offset != 0) {
                    NoteData chordNoteData = *noteData;
                    const uint8_t note = static_cast<uint8_t>(rootNote + chordNote.offset);
                    const uint8_t velocity = static_cast<uint8_t>(static_cast<float>(rootVelocity) * (static_cast<float>(chordNote.velocity) / 100.f));
                    chordNoteData.setAsNoteOn(note, velocity);
                    const auto delayTicks = std::max(0.0, static_cast<double>(chordNote.delay) / msPerTick);
                    processedEventList.push_back(std::make_shared<Event>(event->tick() + static_cast<size_t>(delayTicks), chordNoteData));
                }
            };
            addChordNoteEvent(settings.note1);
            addChordNoteEvent(settings.note2);
            addChordNoteEvent(settings.note3);
        }
    }

    return processedEventList;
}

Song::EventList Song::renderContent(AutomationServiceS automationService, SideChainServiceS sideChainService, size_t startPosition, size_t endPosition) const
{
    if (endPosition >= length()) {
        endPosition = length();
    }

    juzzlin::L(TAG).info() << "Start position: " << startPosition;
    juzzlin::L(TAG).info() << "End position: " << endPosition;

    const size_t startTick = positionToTick(startPosition);
    size_t tick = startTick;

    auto eventList = renderStartOfSong(tick);
    std::tie(eventList, tick) = renderPatterns(automationService, eventList, tick, startPosition, endPosition);
    eventList = renderEndOfSong(eventList, tick);
    juzzlin::L(TAG).debug() << "Rendering side-chains";
    eventList = sideChainService->renderToEvents(*this, eventList, startPosition, endPosition);
    juzzlin::L(TAG).debug() << "Rendering chord automations";
    eventList = generateChordAutomations(eventList);
    juzzlin::L(TAG).debug() << "Applying MIDI delay";
    eventList = applyMidiDelay(eventList);
    juzzlin::L(TAG).debug() << "Rendering note-off's";
    eventList = generateNoteOffs(eventList);
    juzzlin::L(TAG).debug() << "Removing non-mapped note-off's";
    eventList = removeNonMappedNoteOffs(eventList);
    juzzlin::L(TAG).debug() << "Annotating note lengths";
    eventList = annotateNoteLengths(eventList);
    juzzlin::L(TAG).debug() << "Generating MIDI clock events";
    eventList = generateMidiClockEvents(eventList, startTick, tick);

    return eventList;
}

Song::EventList Song::renderToEvents(AutomationServiceS automationService, SideChainServiceS sideChainService, size_t startPosition) const
{
    return renderToEvents(automationService, sideChainService, startPosition, length());
}

Song::EventList Song::renderToEvents(AutomationServiceS automationService, SideChainServiceS sideChainService, size_t startPosition, size_t endPosition) const
{
    // Velocity jitter draws from the shared generator, which lives for the whole process. Without
    // this the same song rendered twice in one session gets different velocities, because the
    // generator carries on from wherever earlier playback left it. Every path that turns a song
    // into events comes through here, so this is the one place that has to do it.
    RandomService::reseed();

    auto eventList = applyInstrumentsOnEvents(renderContent(automationService, sideChainService, startPosition, endPosition));
    juzzlin::L(TAG).info() << "Rendered event list size: " << eventList.size();
    return eventList;
}

const Metadata & Song::metadata() const
{
    return m_metadata;
}

Metadata & Song::metadata()
{
    return m_metadata;
}

void Song::serializeToXml(ProjectWriter & writer, MixerSerializationCallback mixerSerializationCallback, AutomationSerializationCallback automationSerializationCallback, DevicesSerializationCallback devicesSerializationCallback, SideChainSerializationCallback sideChainSerializationCallback, AudioRecorderSerializationCallback audioRecorderSerializationCallback) const
{
    writer.writeStartElement(Constants::NahdXml::xmlKeySong());

    writer.writeAttribute(Constants::NahdXml::xmlKeyBeatsPerMinute(), QString::number(m_beatsPerMinute));
    writer.writeAttribute(Constants::NahdXml::xmlKeyLinesPerBeat(), QString::number(m_linesPerBeat));
    // Left out until there is some, so a project that never ran the timer is saved as before
    if (m_timeSpentSeconds > 0) {
        writer.writeAttribute(Constants::NahdXml::xmlKeyTimeSpent(), QString::number(m_timeSpentSeconds));
    }

    m_metadata.serializeToXml(writer);

    m_settings.serializeToXml(writer);

    m_playOrder->serializeToXml(writer);

    if (mixerSerializationCallback) {
        mixerSerializationCallback(writer);
    }

    if (automationSerializationCallback) {
        automationSerializationCallback(writer);
    }

    if (devicesSerializationCallback) {
        devicesSerializationCallback(writer);
    }

    if (sideChainSerializationCallback) {
        sideChainSerializationCallback(writer);
    }

    if (audioRecorderSerializationCallback) {
        audioRecorderSerializationCallback(writer);
    }

    writer.writeStartElement(Constants::NahdXml::xmlKeyPatterns());

    std::ranges::for_each(m_patterns, [&writer](const auto & pattern) {
        if (pattern.second) {
            pattern.second->serializeToXml(writer);
        }
    });

    writer.writeEndElement(); // Patterns
    writer.writeEndElement(); // Song
}

void Song::serializeToXmlAsTemplate(ProjectWriter & writer, MixerSerializationCallback mixerSerializationCallback, AutomationSerializationCallback automationSerializationCallback) const
{
    writer.writeStartElement(Constants::NahdXml::xmlKeySong());

    writer.writeAttribute(Constants::NahdXml::xmlKeyBeatsPerMinute(), QString::number(m_beatsPerMinute));
    writer.writeAttribute(Constants::NahdXml::xmlKeyLinesPerBeat(), QString::number(m_linesPerBeat));

    m_settings.serializeToXml(writer);

    if (mixerSerializationCallback) {
        mixerSerializationCallback(writer);
    }

    if (automationSerializationCallback) {
        automationSerializationCallback(writer);
    }

    writer.writeStartElement(Constants::NahdXml::xmlKeyPatterns());

    masterPattern()->serializeToXml(writer);

    writer.writeEndElement(); // Patterns
    writer.writeEndElement(); // Song
}

void Song::deserializeFromXml(ProjectReader & reader, MixerDeserializationCallback mixerDeserializationCallback, AutomationDeserializationCallback automationDeserializationCallback, DevicesDeserializationCallback devicesDeserializationCallback, SideChainDeserializationCallback sideChainDeserializationCallback, AudioRecorderDeserializationCallback audioRecorderDeserializationCallback)
{
    setBeatsPerMinute(*Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyBeatsPerMinute()));
    setLinesPerBeat(*Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyLinesPerBeat()));

    if (const auto length = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyLength(), false); length.has_value()) {
        setLength(length.value());
    }
    m_timeSpentSeconds = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyTimeSpent(), false).value_or(0);

    juzzlin::L(TAG).trace() << "Reading Song started";
    while (!(reader.isEndElement() && !reader.name().compare(Constants::NahdXml::xmlKeySong()))) {
        juzzlin::L(TAG).trace() << "Current element: " << reader.name().toString().toStdString();
        if (reader.isStartElement()) {
            if (!reader.name().compare(Constants::NahdXml::xmlKeyPatterns())) {
                deserializePatterns(reader);
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeyMetadata())) {
                m_metadata.deserializeFromXml(reader);
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeySongSettings())) {
                m_settings.deserializeFromXml(reader);
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeyPlayOrder())) {
                deserializePlayOrder(reader);
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeyMixer())) {
                if (mixerDeserializationCallback) {
                    mixerDeserializationCallback(reader);
                }
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeyAutomation())) {
                if (automationDeserializationCallback) {
                    automationDeserializationCallback(reader);
                }
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeyDevices())) {
                if (devicesDeserializationCallback) {
                    devicesDeserializationCallback(reader);
                }
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeySideChainSettings())) {
                if (sideChainDeserializationCallback) {
                    sideChainDeserializationCallback(reader);
                }
            } else if (!reader.name().compare(Constants::NahdXml::xmlKeyAudioRecorder())) {
                if (audioRecorderDeserializationCallback) {
                    audioRecorderDeserializationCallback(reader);
                }
            }
        }
        reader.readNext();
    }

    PlayOrder::PatternSet validPatterns;
    for (auto && [index, pattern] : m_patterns) {
        validPatterns.insert(index);
    }
    m_playOrder->removeMissingPatterns(validPatterns);

    juzzlin::L(TAG).trace() << "Reading Song ended";
}

void Song::deserializePlayOrder(ProjectReader & reader)
{
    juzzlin::L(TAG).trace() << "Reading PlayOrder started";
    std::optional<size_t> position;
    while (!(reader.isEndElement() && !reader.name().compare(Constants::NahdXml::xmlKeyPlayOrder()))) {
        juzzlin::L(TAG).trace() << "PlayOrder: Current element: " << reader.name().toString().toStdString();
        if (reader.isStartElement() && !reader.name().compare(Constants::NahdXml::xmlKeyPosition())) {
            position = deserializePosition(reader);
        } else if (reader.isStartElement() && position) {
            deserializePositionMute(reader, *position);
        }
        reader.readNext();
    }
    juzzlin::L(TAG).trace() << "Reading PlayOrder ended";
}

size_t Song::deserializePosition(ProjectReader & reader)
{
    juzzlin::L(TAG).trace() << "Reading Position started";
    const auto index = *Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyIndex());
    const auto pattern = *Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyPatternAttr());
    const auto skipped = Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeySkipped(), false).value_or(false);
    setPatternAtSongPosition(index, pattern);
    m_playOrder->setSkipped(index, skipped);
    juzzlin::L(TAG).trace() << "Reading Position ended";
    return index;
}

void Song::deserializePositionMute(ProjectReader & reader, size_t position)
{
    if (!reader.name().compare(Constants::NahdXml::xmlKeyMutedTrack())) {
        if (const auto track = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyTrackAttr()); track) {
            m_playOrder->setTrackMuted(position, *track, true);
        }
    } else if (!reader.name().compare(Constants::NahdXml::xmlKeyMutedColumn())) {
        const auto track = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyTrackAttr());
        const auto column = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyColumnAttr());
        if (track && column) {
            m_playOrder->setColumnMuted(position, *track, *column, true);
        }
    }
}

void Song::deserializePatterns(ProjectReader & reader)
{
    juzzlin::L(TAG).trace() << "Reading Patterns started";
    while (!(reader.isEndElement() && !reader.name().compare(Constants::NahdXml::xmlKeyPatterns()))) {
        juzzlin::L(TAG).trace() << "Patterns: Current element: " << reader.name().toString().toStdString();
        if (reader.isStartElement() && !reader.name().compare(Constants::NahdXml::xmlKeyPattern())) {
            auto pattern = Pattern::deserializeFromXml(reader);
            m_patterns[pattern->index()] = std::move(pattern);
        }
        reader.readNext();
    }
    juzzlin::L(TAG).trace() << "Reading Patterns ended";
}

Song::~Song() = default;

} // namespace noteahead
