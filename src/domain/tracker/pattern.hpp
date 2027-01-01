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

#ifndef PATTERN_HPP
#define PATTERN_HPP

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "audio_clip.hpp"
#include "note_data.hpp"

namespace noteahead {

class AutomationService;
class ColumnSettings;
class Event;
class Instrument;
class InstrumentSettings;
class Line;
class ProjectReader;
class ProjectWriter;
class Track;
struct Position;

class Pattern
{
public:
    Pattern(size_t index, size_t lineCount, size_t trackCount);

    using ColumnIndexList = std::vector<size_t>;

    //! A track and its columns, as they are laid out. Both keep their indices and their order over
    //! the patterns, so this is a list rather than a map: sorting it by index would lose the order.
    struct TrackConfig
    {
        size_t trackIndex = 0;

        ColumnIndexList columnIndices;
    };

    struct PatternConfig
    {
        size_t lineCount = 0;

        std::vector<TrackConfig> trackConfigs;
    };

    Pattern(size_t index, const PatternConfig & config);

    size_t index() const;

    void addColumn(size_t trackIndex);
    bool addColumnToLeftOf(size_t trackIndex, size_t columnIndex);
    bool addColumnToRightOf(size_t trackIndex, size_t columnIndex);
    bool deleteColumn(size_t trackIndex);
    bool deleteColumn(size_t trackIndex, size_t columnIndex);
    bool moveColumnLeft(size_t trackIndex, size_t columnIndex);
    bool moveColumnRight(size_t trackIndex, size_t columnIndex);
    size_t columnCount(size_t trackIndex) const;
    ColumnIndexList columnIndices(size_t trackIndex) const;
    std::optional<size_t> columnPositionByIndex(size_t trackIndex, size_t columnIndex) const;
    std::optional<size_t> columnIndexByPosition(size_t trackIndex, size_t columnPosition) const;

    size_t lineCount() const;
    void setLineCount(size_t lineCount);
    using LineS = std::shared_ptr<Line>;
    using LineList = std::vector<LineS>;
    LineList lines(const Position & position) const;

    size_t trackCount() const;
    using TrackIndexList = std::vector<size_t>;
    TrackIndexList trackIndices() const;
    std::optional<size_t> trackPositionByIndex(size_t trackIndex) const;
    std::optional<size_t> trackIndexByPosition(size_t track) const;

    bool hasData() const;
    bool hasData(size_t trackIndex, size_t columnIndex) const;
    bool hasPosition(const Position & position) const;

    std::string name() const;
    void setName(std::string name);
    std::string trackName(size_t trackIndex) const;
    void setTrackName(size_t trackIndex, std::string name);
    std::string columnName(size_t trackIndex, size_t columnIndex) const;
    void setColumnName(size_t trackIndex, size_t columnIndex, std::string name);
    std::optional<size_t> trackByName(std::string_view name) const;
    std::optional<size_t> columnByName(size_t trackIndex, std::string_view name) const;

    using TrackS = std::shared_ptr<Track>;
    void setTrackAtPosition(size_t position, TrackS track);
    size_t addTrackToRightOf(size_t trackIndex);
    size_t addTrackToLeftOf(size_t trackIndex);
    void deleteTrack(size_t trackIndex);
    bool moveTrackLeft(size_t trackIndex);
    bool moveTrackRight(size_t trackIndex);

    using InstrumentS = std::shared_ptr<Instrument>;
    InstrumentS instrument(size_t trackIndex) const;
    void setInstrument(size_t trackIndex, InstrumentS instrument);
    QString audioPortName(size_t trackIndex) const;
    void setAudioPortName(size_t trackIndex, const QString & portName);

    using ColumnSettingsS = std::shared_ptr<ColumnSettings>;
    ColumnSettingsS columnSettings(size_t trackIndex, size_t columnIndex) const;
    void setColumnSettings(size_t trackIndex, size_t columnIndex, ColumnSettingsS settings);

    AudioClipList audioClips(size_t trackIndex, size_t columnIndex) const;
    void setAudioClips(size_t trackIndex, size_t columnIndex, AudioClipList audioClips);
    void visitAudioClips(const AudioClipVisitor & visitor);

    using NoteDataS = std::shared_ptr<NoteData>;
    NoteDataS noteDataAtPosition(const Position & position) const;
    void setNoteDataAtPosition(const NoteData & noteData, const Position & position) const;

    using InstrumentSettingsS = std::shared_ptr<InstrumentSettings>;
    InstrumentSettingsS instrumentSettingsAtPosition(const Position & position) const;
    void setInstrumentSettingsAtPosition(const Position & position, InstrumentSettingsS instrumentSettings);

    using PositionList = std::vector<Position>;
    PositionList deleteNoteDataAtPosition(const Position & position);
    PositionList insertNoteDataAtPosition(const NoteData & noteData, const Position & position);

    using DrumTracks = std::set<size_t>;
    NoteChangeList transposePattern(const Position & position, int semitones, const DrumTracks & drumTracks = {}) const;
    NoteChangeList transposeTrack(const Position & position, int semitones) const;
    NoteChangeList transposeColumn(const Position & position, int semitones) const;

    Position nextNoteDataOnSameColumn(const Position & position) const;
    Position prevNoteDataOnSameColumn(const Position & position) const;

    using EventS = std::shared_ptr<Event>;
    using EventList = std::vector<EventS>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;
    EventList renderToEvents(AutomationServiceS automationService, size_t startTick, size_t ticksPerLine, size_t linesPerBeat) const;

    void serializeToXml(ProjectWriter & writer) const;
    using PatternU = std::unique_ptr<Pattern>;
    static PatternU deserializeFromXml(ProjectReader & reader);

    std::unique_ptr<Pattern> copyWithoutData(size_t newPatternIndex) const;
    void copySettingsFrom(const Pattern & other);

    PatternConfig patternConfig() const;

private:
    static void deserializeTracks(ProjectReader & reader, Pattern & pattern);

    void initialize(size_t lineCount, size_t trackCount);
    void initialize(const PatternConfig & config);

    size_t nextFreeTrackIndex() const;
    size_t maxIndex() const;
    TrackS trackByIndex(size_t index) const;
    TrackS trackByIndexThrow(size_t index) const;
    TrackS trackByPosition(size_t position) const;
    TrackS trackByPositionThrow(size_t position) const;

    size_t m_index = 0;

    std::string m_name;

    std::vector<TrackS> m_trackOrder;
};

} // namespace noteahead

#endif // PATTERN_HPP
