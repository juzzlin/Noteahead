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

#ifndef SONG_HPP
#define SONG_HPP

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include <QString>

#include "../../application/position.hpp"
#include "audio_clip.hpp"
#include "instrument.hpp"
#include "metadata.hpp"
#include "musical_key.hpp"
#include "note_data.hpp"
#include "play_order.hpp"
#include "song_settings.hpp"

namespace noteahead {

class AutomationService;
class Column;
class ColumnSettings;
class CopyManager;
class Event;
class Instrument;
class InstrumentSettings;
class Line;
class LineEvent;
class NoteData;
class Pattern;
class ProjectReader;
class ProjectWriter;
class SideChainService;
class Track;

using namespace std::chrono_literals;

class Song
{
public:
    Song();
    ~Song();

    const SongSettings & settings() const;
    SongSettings & settings();

    //! The song's offset in ticks, falling back on the default when the song has none stored.
    size_t autoNoteOffOffsetTicks() const;
    //! The given offset in ticks at this song's tempo. Used for channel overrides.
    size_t autoNoteOffOffsetTicks(const AutoNoteOffOffset & offset) const;

    using ChangedPositions = std::vector<Position>;
    ChangedPositions cutColumn(size_t patternIndex, size_t trackIndex, size_t columnIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions copyColumn(size_t patternIndex, size_t trackIndex, size_t columnIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions pasteColumn(size_t patternIndex, size_t trackIndex, size_t columnIndex, CopyManager & copyManager) const;
    //! Copies this column out of every pattern that has it, for a paste into every pattern.
    ChangedPositions copyColumnAllPatterns(size_t trackIndex, size_t columnIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    //! Transposes one column. A drum track is transposed like any other: naming a single column is
    //! asking for exactly it, so only the blanket scopes below leave drum tracks out.
    NoteChangeList transposeColumn(const Position & position, int semitones) const;
    //! Transposes the column the position names in every pattern of the song, not only in the one it
    //! names. The columns of a track are the same ones in every pattern, so only the pattern index
    //! varies: the position addresses the same column everywhere.
    NoteChangeList transposeColumnAllPatterns(const Position & position, int semitones) const;

    //! How a column is split by note: which notes move, to which columns, and in which patterns.
    struct ColumnSplit
    {
        size_t trackIndex = 0;
        size_t sourceColumnIndex = 0;
        //! The column each moved note goes to; a note not in the map stays in the source column.
        //! The target columns must exist already, and are emptied of anything else in them.
        std::map<uint8_t, size_t> targetColumnByNote;
        //! The one pattern to split, or every pattern of the song when not given.
        std::optional<size_t> patternIndex;
        //! Moves a note-off with the note it ends and writes one wherever a note in another column
        //! cut the note off, so that every note still ends where it did. Without it only the notes
        //! move, and a note that another note used to cut off rings on in its new column.
        bool keepNoteLengths = false;
    };

    //! The note changes that carry out a split, for an undoable edit. Everything but the note data
    //! stays where it is: line events, automations and the column settings.
    NoteChangeList splitColumn(const ColumnSplit & split) const;
    //! How many times each note is struck in the column, in one pattern or in all of them.
    std::map<uint8_t, size_t> columnNoteCounts(size_t trackIndex, size_t columnIndex, std::optional<size_t> patternIndex) const;

    ChangedPositions cutTrack(size_t patternIndex, size_t trackIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions copyTrack(size_t patternIndex, size_t trackIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions pasteTrack(size_t patternIndex, size_t trackIndex, CopyManager & copyManager) const;
    //! Copies this track out of every pattern that has it, for a paste into every pattern.
    ChangedPositions copyTrackAllPatterns(size_t trackIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    //! Transposes one track, drum track or not, for the same reason as transposeColumn().
    NoteChangeList transposeTrack(const Position & position, int semitones) const;
    //! Transposes the track the position names in every pattern of the song, not only in the one it
    //! names. The tracks are the same ones in every pattern, as above.
    NoteChangeList transposeTrackAllPatterns(const Position & position, int semitones) const;

    ChangedPositions cutPattern(size_t patternIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions copyPattern(size_t patternIndex, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions pastePattern(size_t patternIndex, CopyManager & copyManager) const;
    //! Transposes every track of the pattern. Drum tracks are left out: this is a blanket request
    //! nobody aimed at them, and transposing one would change which drum is struck.
    NoteChangeList transposePattern(const Position & position, int semitones) const;
    //! Transposes every track of every pattern, leaving drum tracks out as transposePattern() does.
    NoteChangeList transposeSong(int semitones) const;

    using PositionList = std::vector<Position>;
    using PositionListCR = const PositionList &;
    ChangedPositions cutSelection(PositionListCR positions, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions copySelection(PositionListCR positions, CopyManager & copyManager, const AutomationService & automationService) const;
    ChangedPositions pasteSelection(const Position & position, CopyManager & copyManager) const;

    void createPattern(size_t patternIndex);
    bool hasPattern(size_t patternIndex) const;
    bool hasPatternInPlayOrder(size_t patternIndex) const;
    bool hasPosition(const Position & position) const;
    bool hasTrack(size_t trackIndex) const;

    void addColumn(size_t trackIndex);
    bool addColumnToLeftOf(size_t trackIndex, size_t columnIndex);
    bool addColumnToRightOf(size_t trackIndex, size_t columnIndex);
    bool deleteColumn(size_t trackIndex);
    bool deleteColumn(size_t trackIndex, size_t columnIndex);
    bool moveColumnLeft(size_t trackIndex, size_t columnIndex);
    bool moveColumnRight(size_t trackIndex, size_t columnIndex);
    size_t columnCount(size_t trackIndex) const;
    using ColumnIndexList = std::vector<size_t>;
    ColumnIndexList columnIndices(size_t trackIndex) const;
    std::optional<size_t> columnPositionByIndex(size_t trackIndex, size_t columnIndex) const;
    std::optional<size_t> columnIndexByPosition(size_t trackIndex, size_t columnPosition) const;
    //! For testing purposes as column counts should be consistent over patterns.
    size_t columnCount(size_t patternIndex, size_t trackIndex) const;

    size_t lineCount(size_t patternIndex) const;
    void setLineCount(size_t patternIndex, size_t lineCount);
    using LineS = std::shared_ptr<Line>;
    using LineList = std::vector<LineS>;
    LineList lines(const Position & position) const;

    using PatternS = std::shared_ptr<Pattern>;
    size_t patternCount() const;
    PatternS pattern(size_t patternIndex) const;
    using PatternIndexList = std::vector<size_t>;
    PatternIndexList patternIndices() const;
    std::set<size_t> unusedPatternIndices() const;
    void deleteUnusedPatterns();
    void deletePatterns(const std::set<size_t> & patternIndices);

    void patternsDeleted(const std::set<size_t> & patterns);
    size_t patternAtSongPosition(size_t position) const;
    void setPatternAtSongPosition(size_t position, size_t pattern);
    bool isSkipped(size_t position) const;
    void setSkipped(size_t position, bool skipped);
    void insertPatternToPlayOrder(size_t position);
    void removePatternFromPlayOrder(size_t position);

    //! Mutes stored with a position of the play order, apart from the mixer's: the notes of a muted
    //! track or column are left out of that position when the song is rendered. See PlayOrder.
    bool isTrackMutedAtPosition(size_t position, size_t trackIndex) const;
    void setTrackMutedAtPosition(size_t position, size_t trackIndex, bool muted);
    bool isColumnMutedAtPosition(size_t position, size_t trackIndex, size_t columnIndex) const;
    void setColumnMutedAtPosition(size_t position, size_t trackIndex, size_t columnIndex, bool muted);
    //! Whether the position leaves out the notes of the column, by its own mute or its track's
    bool isColumnSilencedAtPosition(size_t position, size_t trackIndex, size_t columnIndex) const;
    bool hasMutesAtPosition(size_t position) const;
    PlayOrder::TrackSet mutedTracksAtPosition(size_t position) const;
    PlayOrder::ColumnSet mutedColumnsAtPosition(size_t position) const;

    struct KeyDetectionOptions
    {
        //! Tracks to leave out besides drum tracks, e.g. the ones that play a drum machine, which
        //! only the device layer knows about.
        std::set<size_t> excludedTracks;
    };

    //! The keys the song is in, from the notes it plays: an entry for the first position and one
    //! for each position where the key changes. Skipped positions, drum tracks and whatever is muted
    //! at a position are left out. Empty for a song without any pitched notes.
    KeyChangeList detectKeys(const KeyDetectionOptions & options = {}) const;

    size_t addTrackToRightOf(size_t trackIndex);
    size_t addTrackToLeftOf(size_t trackIndex);
    bool deleteTrack(size_t trackIndex);
    bool moveTrackLeft(size_t trackIndex);
    bool moveTrackRight(size_t trackIndex);
    size_t trackCount() const;
    //! For testing purposes as track counts should be consistent over patterns.
    size_t trackCount(size_t patternIndex) const;
    using TrackIndexList = std::vector<size_t>;
    TrackIndexList trackIndices() const;
    std::optional<size_t> trackPositionByIndex(size_t trackIndex) const;
    std::optional<size_t> trackIndexByPosition(size_t trackPosition) const;
    bool isFirstTrack(size_t trackIndex) const;

    bool hasData() const;
    bool hasData(size_t pattern, size_t track, size_t column) const;

    std::string patternName(size_t patternIndex) const;
    void setPatternName(size_t patternIndex, std::string name);
    std::string trackName(size_t trackIndex) const;
    void setTrackName(size_t trackIndex, std::string name);
    std::string columnName(size_t trackIndex, size_t columnIndex) const;
    void setColumnName(size_t trackIndex, size_t columnIndex, std::string name);
    std::optional<size_t> trackByName(std::string_view name) const;
    std::optional<size_t> columnByName(size_t trackIndex, std::string_view name) const;

    using InstrumentS = std::shared_ptr<Instrument>;
    InstrumentS instrument(size_t trackIndex) const;
    void setInstrument(size_t trackIndex, InstrumentS instrument);
    //! The port the track's audio clips play through: its own for them if it has one, or the instrument's
    QString audioPortName(size_t trackIndex) const;
    void setAudioPortName(size_t trackIndex, const QString & portName);
    //! How much later than written the column's audio clips play, by the delays of the song
    size_t audioClipDelayTicks(size_t trackIndex, size_t columnIndex) const;

    using ColumnSettingsS = std::shared_ptr<ColumnSettings>;
    ColumnSettingsS columnSettings(size_t trackIndex, size_t columnIndex) const;
    void setColumnSettings(size_t trackIndex, size_t columnIndex, ColumnSettingsS settings);

    AudioClipList audioClips(size_t patternIndex, size_t trackIndex, size_t columnIndex) const;
    void setAudioClips(size_t patternIndex, size_t trackIndex, size_t columnIndex, AudioClipList audioClips);
    void visitAudioClips(const AudioClipVisitor & visitor);
    uint64_t nextFreeAudioClipId();
    //! The clips name their files relative to the project in the project file, so that the two can be
    //! moved together, and absolutely while the song is open, whatever it is then saved as.
    //! Swaps the paths of the clips for the ones they map to, leaving those that are not in the map.
    void replaceAudioClipPaths(const std::map<std::string, std::string> & paths);
    void makeAudioClipPathsRelative(const std::string & projectDirectory);
    void makeAudioClipPathsAbsolute(const std::string & projectDirectory);

    std::string fileName() const;
    void setFileName(std::string fileName);

    using NoteDataS = std::shared_ptr<NoteData>;
    NoteDataS noteDataAtPosition(const Position & position) const;
    void setNoteDataAtPosition(const NoteData & noteData, const Position & position);
    PositionList deleteNoteDataAtPosition(const Position & position);
    PositionList insertNoteDataAtPosition(const NoteData & noteData, const Position & position);

    using InstrumentSettingsS = std::shared_ptr<InstrumentSettings>;
    using InstrumentSettingsU = std::unique_ptr<InstrumentSettings>;
    InstrumentSettingsS instrumentSettingsAtPosition(const Position & position) const;
    void setInstrumentSettingsAtPosition(const Position & position, InstrumentSettingsS instrumentSettings);

    Position nextNoteDataOnSameColumn(const Position & position) const;
    Position prevNoteDataOnSameColumn(const Position & position) const;

    using EventS = std::shared_ptr<Event>;
    using EventList = std::vector<EventS>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;
    using SideChainServiceS = std::shared_ptr<SideChainService>;
    EventList renderToEvents(AutomationServiceS automationService, SideChainServiceS sideChainService, size_t startPosition) const;
    EventList renderToEvents(AutomationServiceS automationService, SideChainServiceS sideChainService, size_t startPosition, size_t endPosition) const;

    //! How many note-ons each port has seen in @p events, by the port the instrument plays through.
    //!
    //! For seeding a device that counts the notes it is given. Such a device holds a position the
    //! song does not carry, so starting playback from the middle would leave it wherever the last
    //! run left it; the player renders what comes before the start and says how far in that is.
    //!
    //! Takes a rendered list rather than rendering one, so that it is a counting function and
    //! nothing more.
    using PortNoteCounts = std::map<QString, size_t>;
    static PortNoteCounts countNoteOnsByPort(const EventList & events);

    size_t beatsPerMinute() const;
    void setBeatsPerMinute(size_t bpm);
    size_t linesPerBeat() const;
    void setLinesPerBeat(size_t lpb);

    size_t ticksPerLine() const;

    struct SongPosition
    {
        size_t position = 0;
        size_t pattern = 0;
        size_t line = 0;

        std::chrono::milliseconds currentTime;
    };

    using SongPositionOpt = std::optional<SongPosition>;
    SongPositionOpt songPositionByTick(size_t tick) const;
    std::chrono::milliseconds lineToTime(size_t line) const;
    std::chrono::milliseconds duration(size_t startPosition = 0) const;

    size_t length() const;
    void setLength(size_t length);
    size_t totalTicks() const;

    const Metadata & metadata() const;
    Metadata & metadata();

    //! Time spent working on the song, in seconds, across every session. Kept by the session
    //! timer; written only once there is some, and never with a template.
    size_t timeSpentSeconds() const;
    void setTimeSpentSeconds(size_t seconds);

    //! To decouple MiserService from Song. I don't want Song to know anything about MixerService.
    //! However, concept-wise the mixer settings should still be Song-specific as track configurations may vary.
    //! The same applies to AutomationSerializationCallback.
    using MixerSerializationCallback = std::function<void(ProjectWriter & writer)>;
    using AutomationSerializationCallback = std::function<void(ProjectWriter & writer)>;
    using DevicesSerializationCallback = std::function<void(ProjectWriter & writer)>;
    using SideChainSerializationCallback = std::function<void(ProjectWriter & writer)>;
    using AudioRecorderSerializationCallback = std::function<void(ProjectWriter & writer)>;
    void serializeToXml(ProjectWriter & writer, MixerSerializationCallback mixerSerializationCallback, AutomationSerializationCallback automationSerializationCallback, DevicesSerializationCallback devicesSerializationCallback, SideChainSerializationCallback sideChainSerializationCallback, AudioRecorderSerializationCallback audioRecorderSerializationCallback) const;
    void serializeToXmlAsTemplate(ProjectWriter & writer, MixerSerializationCallback mixerSerializationCallback, AutomationSerializationCallback automationSerializationCallback) const;
    using MixerDeserializationCallback = std::function<void(ProjectReader & reader)>;
    using AutomationDeserializationCallback = std::function<void(ProjectReader & reader)>;
    using DevicesDeserializationCallback = std::function<void(ProjectReader & reader)>;
    using SideChainDeserializationCallback = std::function<void(ProjectReader & reader)>;
    using AudioRecorderDeserializationCallback = std::function<void(ProjectReader & reader)>;
    void deserializeFromXml(ProjectReader & reader, MixerDeserializationCallback mixerDeserializationCallback, AutomationDeserializationCallback automationDeserializationCallback, DevicesDeserializationCallback devicesDeserializationCallback, SideChainDeserializationCallback sideChainDeserializationCallback, AudioRecorderDeserializationCallback audioRecorderDeserializationCallback);

    size_t positionToTick(size_t position) const;
    std::chrono::milliseconds tickToTime(size_t tick) const;
    void updateTickToSongPositionMapping(size_t patternStartTick, size_t songPosition, size_t patternIndex, size_t lineCount) const;

    void initialize();

private:
    void load(const std::string & filename);

    void deserializePlayOrder(ProjectReader & reader);
    //! @return The position read
    size_t deserializePosition(ProjectReader & reader);
    void deserializePositionMute(ProjectReader & reader, size_t position);
    //! Forgets the position mutes of tracks and columns that no longer exist
    void removeMissingPositionMutes();
    void deserializePatterns(ProjectReader & reader);

    using TrackAndColumn = std::pair<int, int>;
    using ActiveNoteMap = std::map<TrackAndColumn, std::set<uint8_t>>;
    using EventListCR = const EventList &;
    EventList applyInstrumentsOnEvents(EventListCR events) const;
    //! The most negative delay of the song, or zero: what everything is delayed by to make room for it
    std::chrono::milliseconds delayOffset() const;
    std::chrono::milliseconds audioClipDelay(size_t trackIndex, size_t columnIndex) const;
    double msPerTick() const;
    EventList generateNoteOffsForActiveNotes(TrackAndColumn trackAndcolumn, size_t tick, ActiveNoteMap & activeNotes) const;
    EventList generateAutoNoteOffsForDanglingNotes(size_t tick, ActiveNoteMap & activeNotes) const;
    EventList generateChordAutomations(EventListCR eventList) const;
    EventList applyMidiDelay(EventListCR eventList) const;
    EventList generateNoteOffs(EventListCR eventList) const;
    EventList generateMidiClockEvents(EventListCR eventList, size_t startTick, size_t endTick) const;
    EventList removeNonMappedNoteOffs(EventListCR events) const;
    //! Writes each note-on's note-off tick onto it, so that a note's length is readable at the
    //! moment it starts rather than only when it ends.
    //!
    //! Separate from generateNoteOffs(), which is where the pairing could also have gone, on
    //! purpose: that function is carefully arranged about the auto note-off offset and the order
    //! events land in, and it is on the path of every note in every song. This only reads.
    EventList annotateNoteLengths(EventListCR events) const;
    EventList renderStartOfSong(size_t tick) const;
    EventList renderEndOfSong(EventListCR eventList, size_t tick) const;

    using EventsAndTick = std::pair<EventList, size_t>;
    //! @p events, the pattern rendered at @p position from @p startTick, without the notes the
    //! position mutes, and with a note-off where each muted column starts.
    EventList applyPositionMutes(EventListCR events, size_t position, size_t startTick) const;
    PitchClassHistogram pitchClassHistogram(size_t position, const KeyDetectionOptions & options) const;

    struct AudioClipStart
    {
        size_t tick { 0 };
        AudioClipEventData data;
    };

    using AudioClipStartList = std::vector<AudioClipStart>;
    //! Adds the clips of a play order position, joining those that carry on from the position before.
    void renderAudioClips(AudioClipStartList & starts, size_t position, size_t startTick) const;
    EventsAndTick renderPatterns(AutomationServiceS automationService, EventListCR eventList, size_t tick, size_t startPosition, size_t endPosition) const;
    EventList renderContent(AutomationServiceS automationService, SideChainServiceS sideChainService, size_t startPosition, size_t endPosition) const;

    PatternS masterPattern() const;

    //! Whether the track carries a drum kit, and so is left out of the pattern- and song-wide
    //! transpositions: transposing it would change which drum is struck rather than its pitch.
    bool isDrumTrack(size_t trackIndex) const;

    size_t m_beatsPerMinute = 120;
    size_t m_linesPerBeat = 8;
    size_t m_timeSpentSeconds = 0;
    size_t m_ticksPerLine = 24;

    std::map<size_t, PatternS> m_patterns;
    std::unique_ptr<PlayOrder> m_playOrder;
    size_t m_masterPatternIndex = 0;

    mutable std::unordered_map<size_t, SongPosition> m_tickToSongPositionMap;

    std::string m_fileName;

    Metadata m_metadata;

    SongSettings m_settings;
};

} // namespace noteahead

#endif // SONG_HPP
