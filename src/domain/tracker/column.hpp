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

#ifndef COLUMN_HPP
#define COLUMN_HPP

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "audio_clip.hpp"
#include "column_settings.hpp"
#include "mixer_unit.hpp"
#include "note_data.hpp"

namespace noteahead {

class Event;
class InstrumentSettings;
class Line;
class ProjectReader;
class ProjectWriter;
struct Position;

class Column : public MixerUnit
{
public:
    Column(size_t index, size_t length);

    using ColumnSettingsS = std::shared_ptr<ColumnSettings>;
    void setSettings(ColumnSettingsS settings);
    ColumnSettingsS settings() const;

    bool hasData() const;
    bool hasPosition(const Position & position) const;

    size_t lineCount() const;
    void setLineCount(size_t lineCount);
    using LineS = std::shared_ptr<Line>;
    using LineList = std::vector<LineS>;
    LineList lines() const;
    void addOrReplaceLine(LineS line);

    Position nextNoteDataOnSameColumn(const Position & position) const;
    Position prevNoteDataOnSameColumn(const Position & position) const;

    //! Pan value written on the given line, if any. The track averages these over its columns.
    std::optional<uint8_t> pan(size_t line) const;

    using NoteDataS = std::shared_ptr<NoteData>;
    NoteDataS noteDataAtPosition(const Position & position) const;
    void setNoteDataAtPosition(const NoteData & noteData, const Position & position);

    using PositionList = std::vector<Position>;
    PositionList deleteNoteDataAtPosition(const Position & position);
    PositionList insertNoteDataAtPosition(const NoteData & noteData, const Position & position);

    NoteChangeList transposeColumn(const Position & position, int semitones);

    using EventS = std::shared_ptr<Event>;
    using EventList = std::vector<EventS>;
    EventList renderToEvents(size_t startTick, size_t ticksPerLine) const;

    using InstrumentSettingsS = std::shared_ptr<InstrumentSettings>;
    InstrumentSettingsS instrumentSettings(const Position & position) const;
    void setInstrumentSettings(const Position & position, InstrumentSettingsS instrumentSettings);

    const AudioClipList & audioClips() const;
    void setAudioClips(AudioClipList audioClips);

    void serializeToXml(ProjectWriter & writer) const;
    using ColumnU = std::unique_ptr<Column>;
    static ColumnU deserializeFromXml(ProjectReader & reader, size_t trackIndex);

private:
    PositionList addChangedPosition(const Column::PositionList & changedPositions, const Position & position, size_t line) const;

    static AudioClipList deserializeAudioClips(ProjectReader & reader);
    static void deserializeLines(ProjectReader & reader, size_t trackIndex, Column & column);

    void initialize(size_t length);

    size_t m_virtualLineCount = 0;
    LineList m_lines;
    ColumnSettingsS m_settings;
    AudioClipList m_audioClips;
};

} // namespace noteahead

#endif // COLUMN_HPP
