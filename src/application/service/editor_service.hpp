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

#ifndef EDITOR_SERVICE_HPP
#define EDITOR_SERVICE_HPP

#include "../../common/constants/ui_keys.hpp"
#include "../../domain/tracker/audio_clip.hpp"
#include "../../domain/tracker/audio_clip_layout.hpp"
#include "../position.hpp"
#include "copy_manager.hpp"

#include <QObject>

#include "../command/undo_stack.hpp"
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace noteahead {

class AudioService;
class AutomationService;
class ColumnSettings;
class DataService;
class Instrument;
class InstrumentRequest;
class InstrumentSettings;
class Line;
class MixerService;
class ProjectReader;
class ProjectWriter;
class SelectionService;
class SettingsService;
class Song;

class EditorService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(quint64 beatsPerMinute READ beatsPerMinute NOTIFY beatsPerMinuteChanged)
    Q_PROPERTY(quint64 linesPerBeat READ linesPerBeat NOTIFY linesPerBeatChanged)

    Q_PROPERTY(bool isModified READ isModified NOTIFY isModifiedChanged)
    Q_PROPERTY(bool canBeSaved READ canBeSaved NOTIFY canBeSavedChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY canUndoChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY canRedoChanged)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY currentFileNameChanged)

    Q_PROPERTY(quint64 currentPattern READ currentPattern NOTIFY currentPatternChanged)
    Q_PROPERTY(QString currentPatternName READ currentPatternName NOTIFY currentPatternChanged)
    Q_PROPERTY(quint64 currentLineCount READ currentLineCount NOTIFY currentLineCountChanged)
    Q_PROPERTY(QString currentPatternTime READ currentPatternTime NOTIFY currentPatternTimeChanged)
    Q_PROPERTY(QString currentTime READ currentTime NOTIFY currentTimeChanged)
    Q_PROPERTY(QString duration READ duration NOTIFY durationChanged)

    Q_PROPERTY(QString songMetadataTitle READ songMetadataTitle WRITE setSongMetadataTitle NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataComposer READ songMetadataComposer WRITE setSongMetadataComposer NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataArtist READ songMetadataArtist WRITE setSongMetadataArtist NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataAlbum READ songMetadataAlbum WRITE setSongMetadataAlbum NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataDate READ songMetadataDate WRITE setSongMetadataDate NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataComment READ songMetadataComment WRITE setSongMetadataComment NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataGenre READ songMetadataGenre WRITE setSongMetadataGenre NOTIFY songMetadataChanged)
    Q_PROPERTY(QString songMetadataTrackNumber READ songMetadataTrackNumber WRITE setSongMetadataTrackNumber NOTIFY songMetadataChanged)

    // The tags written into a rendered audio file. Separate from the song's own metadata above:
    // these are empty by default and fall back on it, so the export dialog can show the song's
    // values as placeholders and only store what the user deliberately types over.
    // A notifier of its own rather than songMetadataChanged: a TextArea bound to a property that
    // every metadata edit notifies would be reset under the user's cursor.
    Q_PROPERTY(QString songNotes READ songNotes WRITE setSongNotes NOTIFY songNotesChanged)

    //! The version and Git commit of the build that last saved the project, e.g. "13.0.0-e39e56a2"
    Q_PROPERTY(QString savedWithVersion READ savedWithVersion NOTIFY savedWithVersionChanged)

    Q_PROPERTY(QString exportMetadataTitle READ exportMetadataTitle WRITE setExportMetadataTitle NOTIFY exportMetadataChanged)
    Q_PROPERTY(QString exportMetadataArtist READ exportMetadataArtist WRITE setExportMetadataArtist NOTIFY exportMetadataChanged)
    Q_PROPERTY(QString exportMetadataAlbum READ exportMetadataAlbum WRITE setExportMetadataAlbum NOTIFY exportMetadataChanged)
    Q_PROPERTY(QString exportMetadataDate READ exportMetadataDate WRITE setExportMetadataDate NOTIFY exportMetadataChanged)
    Q_PROPERTY(QString exportMetadataComment READ exportMetadataComment WRITE setExportMetadataComment NOTIFY exportMetadataChanged)
    Q_PROPERTY(QString exportMetadataGenre READ exportMetadataGenre WRITE setExportMetadataGenre NOTIFY exportMetadataChanged)
    Q_PROPERTY(QString exportMetadataTrackNumber READ exportMetadataTrackNumber WRITE setExportMetadataTrackNumber NOTIFY exportMetadataChanged)

    Q_PROPERTY(bool hasColumnToPaste READ hasColumnToPaste NOTIFY copyManagerStateChanged)
    Q_PROPERTY(bool hasTrackToPaste READ hasTrackToPaste NOTIFY copyManagerStateChanged)
    Q_PROPERTY(bool hasColumnToPasteAllPatterns READ hasColumnToPasteAllPatterns NOTIFY copyManagerStateChanged)
    Q_PROPERTY(bool hasTrackToPasteAllPatterns READ hasTrackToPasteAllPatterns NOTIFY copyManagerStateChanged)
    Q_PROPERTY(bool hasPatternToPaste READ hasPatternToPaste NOTIFY copyManagerStateChanged)

    Q_PROPERTY(Position position READ position NOTIFY positionChanged)
    Q_PROPERTY(quint64 songPosition READ songPosition NOTIFY songPositionChanged)
    Q_PROPERTY(quint64 patternAtCurrentSongPosition READ patternAtCurrentSongPosition NOTIFY patternAtCurrentSongPositionChanged)
    Q_PROPERTY(quint64 songLength READ songLength WRITE setSongLength NOTIFY songLengthChanged)
    //! Changes whenever a mute at a play order position does, for QML bindings to depend on
    Q_PROPERTY(int positionMutesRevision READ positionMutesRevision NOTIFY positionMutesChanged)

    Q_PROPERTY(double scrollBarHandleSize READ scrollBarHandleSize NOTIFY scrollBarHandleSizeChanged)
    Q_PROPERTY(double scrollBarStepSize READ scrollBarStepSize NOTIFY scrollBarStepSizeChanged)

public:
    EditorService();
    using SelectionServiceS = std::shared_ptr<SelectionService>;
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using MixerServiceS = std::shared_ptr<MixerService>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;
    using DataServiceS = std::shared_ptr<DataService>;
    EditorService(SelectionServiceS selectionService, SettingsServiceS settingsService, AutomationServiceS automationService, DataServiceS dataService);
    ~EditorService() override;

    void initialize();

    void setMixerService(MixerServiceS mixerService);
    void setAutomationService(AutomationServiceS automationService);

    using SongS = std::shared_ptr<Song>;
    virtual SongS song() const;
    void setSong(SongS song);

    SelectionServiceS selectionService() const
    {
        return m_selectionService;
    }

    SettingsServiceS settingsService() const
    {
        return m_settingsService;
    }

    void load(QString fileName);

    //! Loads the embedded example song as an unnamed project: it has no file of its own to be
    //! saved back to, so Save has to fall through to Save As rather than trying to write into a
    //! read-only resource.
    void loadExample();
    //! Loads the embedded template at @p resourcePath, unnamed for the same reason as the example.
    void loadTemplate(QString resourcePath);
    //! Loads @p xml, an earlier version of the song's own file, in place of the song. The song keeps
    //! its file and is left modified, so that saving it makes that version the latest.
    void loadVersion(QString xml);
    //! Loads @p xml as an unnamed project, like the example: a copy that Save cannot write over the
    //! file it came from.
    void loadUnnamedXml(QString xml, QString loadedMessage);
    void save();
    void saveAs(QString fileName);
    void saveAsTemplate(QString fileName);

    //! @p projectDirectory is what the relative paths of the audio clips are relative to.
    void fromXml(QString xml, QString projectDirectory = {});
    QString toXml();
    QString toXmlAsTemplate();

    Q_INVOKABLE bool canBeSaved() const;

    virtual Q_INVOKABLE quint64 columnCount(quint64 trackIndex) const;
    //! Indices of the columns of a track, in display order. A column's index is its identity: it
    //! does not change when other columns are deleted or moved, so it is not a position.
    using ColumnIndexList = QList<quint64>;
    virtual Q_INVOKABLE ColumnIndexList columnIndices(quint64 trackIndex) const;
    virtual quint64 columnPositionByIndex(quint64 trackIndex, quint64 columnIndex) const;
    virtual quint64 columnIndexByPosition(quint64 trackIndex, quint64 columnPosition) const;
    virtual Q_INVOKABLE quint64 lineCount(quint64 patternId) const;

    virtual Q_INVOKABLE QString currentFileName() const;

    virtual Q_INVOKABLE quint64 currentLineCount() const;
    virtual Q_INVOKABLE void setCurrentLineCount(quint64 lineCount);

    virtual Q_INVOKABLE QString currentPatternTime() const;
    virtual Q_INVOKABLE QString currentTime() const;
    virtual Q_INVOKABLE QString duration() const;

    virtual Q_INVOKABLE QString songMetadataTitle() const;
    virtual Q_INVOKABLE void setSongMetadataTitle(const QString & title);
    virtual Q_INVOKABLE QString songMetadataComposer() const;
    virtual Q_INVOKABLE void setSongMetadataComposer(const QString & composer);
    virtual Q_INVOKABLE QString songMetadataArtist() const;
    virtual Q_INVOKABLE void setSongMetadataArtist(const QString & artist);
    virtual Q_INVOKABLE QString songMetadataAlbum() const;
    virtual Q_INVOKABLE void setSongMetadataAlbum(const QString & album);
    virtual Q_INVOKABLE QString songMetadataDate() const;
    virtual Q_INVOKABLE void setSongMetadataDate(const QString & date);
    virtual Q_INVOKABLE QString songMetadataComment() const;
    virtual Q_INVOKABLE void setSongMetadataComment(const QString & comment);
    virtual Q_INVOKABLE QString songMetadataGenre() const;
    virtual Q_INVOKABLE void setSongMetadataGenre(const QString & genre);
    virtual Q_INVOKABLE QString songMetadataTrackNumber() const;
    virtual Q_INVOKABLE void setSongMetadataTrackNumber(const QString & trackNumber);

    virtual Q_INVOKABLE QString songNotes() const;

    //! Empty for a project that has never been saved
    QString savedWithVersion() const;
    virtual Q_INVOKABLE void setSongNotes(const QString & notes);

    virtual Q_INVOKABLE QString exportMetadataTitle() const;
    virtual Q_INVOKABLE void setExportMetadataTitle(const QString & title);
    virtual Q_INVOKABLE QString exportMetadataArtist() const;
    virtual Q_INVOKABLE void setExportMetadataArtist(const QString & artist);
    virtual Q_INVOKABLE QString exportMetadataAlbum() const;
    virtual Q_INVOKABLE void setExportMetadataAlbum(const QString & album);
    virtual Q_INVOKABLE QString exportMetadataDate() const;
    virtual Q_INVOKABLE void setExportMetadataDate(const QString & date);
    virtual Q_INVOKABLE QString exportMetadataComment() const;
    virtual Q_INVOKABLE void setExportMetadataComment(const QString & comment);
    virtual Q_INVOKABLE QString exportMetadataGenre() const;
    virtual Q_INVOKABLE void setExportMetadataGenre(const QString & genre);
    virtual Q_INVOKABLE QString exportMetadataTrackNumber() const;
    virtual Q_INVOKABLE void setExportMetadataTrackNumber(const QString & trackNumber);

    virtual Q_INVOKABLE quint64 minLineCount() const;
    virtual Q_INVOKABLE quint64 maxLineCount() const;

    virtual Q_INVOKABLE quint64 minPatternIndex() const;
    virtual Q_INVOKABLE quint64 maxPatternIndex() const;

    virtual Q_INVOKABLE quint64 minSongPosition() const;
    virtual Q_INVOKABLE quint64 maxSongPosition() const;

    virtual Q_INVOKABLE int lineNumberAtViewLine(quint64 line) const;

    virtual QString displayNoteAtPosition(const Position & position) const;
    virtual Q_INVOKABLE QString displayNoteAtPosition(quint64 patternId, quint64 trackIndex, quint64 columnId, quint64 line) const;
    using MidiNoteList = std::vector<uint8_t>;
    virtual Q_INVOKABLE MidiNoteList midiNotesAtPosition(quint64 pattern, quint64 track, quint64 line) const;
    virtual QString displayVelocityAtPosition(const Position & position) const;
    virtual Q_INVOKABLE QString displayVelocityAtPosition(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    virtual Q_INVOKABLE QStringList displayNoteAndVelocityAtPosition(quint64 patternId, quint64 trackIndex, quint64 columnId, quint64 line) const;
    virtual Q_INVOKABLE double velocityAtPosition(quint64 pattern, quint64 track, quint64 column, quint64 line) const;

    virtual Q_INVOKABLE QString noDataString() const;

    virtual Q_INVOKABLE quint64 trackCount() const;
    using TrackIndexList = std::vector<quint64>;
    virtual Q_INVOKABLE TrackIndexList trackIndices() const;
    virtual Q_INVOKABLE quint64 trackPositionByIndex(quint64 trackIndex) const;
    virtual quint64 trackIndexByPosition(quint64 track) const;

    virtual Q_INVOKABLE QString trackName(quint64 trackIndex) const;
    virtual Q_INVOKABLE void setTrackName(quint64 trackIndex, QString name);
    virtual Q_INVOKABLE QString columnName(quint64 trackIndex, quint64 columnIndex) const;
    virtual Q_INVOKABLE void setColumnName(quint64 trackIndex, quint64 columnIndex, QString name);

    virtual Q_INVOKABLE quint64 patternCount() const;
    using PatternIndexList = std::vector<quint64>;
    virtual Q_INVOKABLE PatternIndexList patternIndices() const;
    virtual Q_INVOKABLE bool isPatternUsed(quint64 patternIndex) const;
    virtual Q_INVOKABLE quint64 currentPattern() const;
    virtual Q_INVOKABLE void setCurrentPattern(quint64 currentPattern);
    virtual Q_INVOKABLE void deleteUnusedPatterns();
    virtual Q_INVOKABLE QString patternName(quint64 patternIndex) const;
    virtual Q_INVOKABLE void setPatternName(quint64 patternIndex, QString name);
    virtual Q_INVOKABLE QString currentPatternName() const;
    virtual Q_INVOKABLE void setCurrentPatternName(QString patternName);

    virtual Q_INVOKABLE bool hasData(quint64 patternIndex, quint64 trackIndex, quint64 columnIndex) const;

    virtual Q_INVOKABLE bool isAtNoteColumn() const;
    virtual Q_INVOKABLE bool isAtVelocityColumn() const;
    virtual Q_INVOKABLE bool isAtDelayColumn() const;
    virtual Q_INVOKABLE bool isAtPanColumn() const;
    //! Index of the last sub-column of a note column: note, velocity, delay, pan.
    virtual Q_INVOKABLE quint64 maxLineColumn() const;
    virtual Q_INVOKABLE quint8 panAtCurrentPosition() const;
    virtual Q_INVOKABLE bool isColumnVisible(quint64 track, quint64 column) const;
    virtual Q_INVOKABLE bool isTrackVisible(quint64 track) const;
    virtual Q_INVOKABLE bool isModified() const;
    virtual Q_INVOKABLE void resetModified();
    virtual void setIsModified(bool isModified);

    virtual Q_INVOKABLE Position position() const;
    virtual Q_INVOKABLE quint64 positionBarLine() const;

    virtual Q_INVOKABLE void requestEventRemoval();

    virtual Q_INVOKABLE bool requestDigitSetAtCurrentPosition(quint8 digit);

    virtual Q_INVOKABLE void requestNewColumn(quint64 trackIndex);
    //! Adds a column just before the one the cursor is on.
    virtual Q_INVOKABLE void requestNewColumnToLeft();
    //! Adds a column just after the one the cursor is on.
    virtual Q_INVOKABLE void requestNewColumnToRight();
    //! Deletes the last column of the given track.
    virtual Q_INVOKABLE void requestColumnDeletion(quint64 trackIndex);
    //! Deletes the column the cursor is on.
    virtual Q_INVOKABLE void requestCurrentColumnDeletion();
    virtual Q_INVOKABLE void requestColumnMoveLeft();
    virtual Q_INVOKABLE void requestColumnMoveRight();
    virtual Q_INVOKABLE void requestNewTrackToRight();
    virtual Q_INVOKABLE void requestNewTrackToLeft();
    virtual Q_INVOKABLE void requestTrackDeletion();
    virtual Q_INVOKABLE void requestTrackMoveLeft();
    virtual Q_INVOKABLE void requestTrackMoveRight();

    virtual Q_INVOKABLE void requestNoteInsertionAtCurrentPosition();
    virtual Q_INVOKABLE void requestNoteDeletionAtCurrentPosition(bool shiftNotes);
    //! Takes the pan off the note under the cursor, rather than writing a value to it.
    //!
    //! Pan is optional in a note: with none set the note leaves the column's pan where it was, and
    //! that state had no way of being got back to once a value had been typed.
    virtual Q_INVOKABLE bool requestPanClearAtCurrentPosition();
    virtual Q_INVOKABLE bool requestNoteOnAtCurrentPosition(quint8 key, quint8 octave, quint8 velocity);
    //! Writes a note-on event directly at @p position without moving the cursor across columns.
    virtual bool requestNoteOnAtPosition(const Position & position, quint8 key, quint8 octave, quint8 velocity);
    virtual Q_INVOKABLE bool requestNoteOffAtCurrentPosition();
    virtual Q_INVOKABLE void requestNoteOffAtColumnFirstLine();
    virtual Q_INVOKABLE void requestNoteOffAtTrackFirstLine();
    virtual Q_INVOKABLE void requestNoteOffAtPatternFirstLine();

    //! Moves the note starting on @p line of the column by @p lineDelta lines and @p semitoneDelta
    //! semitones, as one undo step. It keeps its length, and a note it ended keeps its own. False,
    //! and nothing changed, when there is no note there, it would leave the pattern or the note
    //! range, or its new line is taken.
    virtual Q_INVOKABLE bool requestNoteMove(quint64 pattern, quint64 track, quint64 column, quint64 line, int lineDelta, int semitoneDelta);
    //! Makes the note starting on @p line of the column end on @p endLine, as one undo step: a
    //! note-off there, or none where the next event or the pattern's end would end it there anyway.
    //! The end is kept after the note's line and before the next note. False if nothing changed.
    virtual Q_INVOKABLE bool requestNoteLength(quint64 pattern, quint64 track, quint64 column, quint64 line, quint64 endLine);
    //! Deletes the note starting on @p line of the column and its own note-off, as one undo step.
    //! A note it ended keeps its length. False, and nothing changed, when there is no note there.
    virtual Q_INVOKABLE bool requestNoteDelete(quint64 pattern, quint64 track, quint64 column, quint64 line);
    //! Deletes the notes starting at @p notes (pattern, track, column and line) and their own
    //! note-offs, as one undo step. A note one of them ended keeps its length, unless it is deleted
    //! too. Positions without a note are passed over. False, and nothing changed, when none has one.
    virtual bool requestNotesDelete(const std::vector<Position> & notes);
    //! Transposes the notes starting at @p notes and their own note-offs by @p semitones, as one undo
    //! step. False, and nothing changed, when any of them would leave the note range or none is a note.
    virtual bool requestNotesTranspose(const std::vector<Position> & notes, int semitones);

    virtual Q_INVOKABLE void requestColumnCut();
    virtual Q_INVOKABLE void requestColumnCopy();
    virtual Q_INVOKABLE void requestColumnPaste();
    virtual Q_INVOKABLE void requestColumnTranspose(int semitones);
    //! Transposes this column in every pattern, not only in the one on screen.
    virtual Q_INVOKABLE void requestColumnTransposeAllPatterns(int semitones);

    //! How a column is split by note: each group of notes goes to a new column of its own, added to
    //! the right of the column in the order given.
    struct ColumnSplitRequest
    {
        quint64 trackIndex = 0;
        quint64 columnIndex = 0;
        std::vector<std::vector<uint8_t>> noteGroups;
        //! The one pattern to split, or all of them
        std::optional<quint64> patternIndex;
        bool keepNoteLengths = false;
        QString sourceColumnName;
        //! One for each group; an empty one leaves its column unnamed
        QStringList newColumnNames;
    };

    //! Adds the columns and moves the notes into them. The columns cannot be taken back, as no
    //! change to the columns can, but moving the notes can: undo leaves the new columns empty.
    virtual bool requestColumnSplitByNote(const ColumnSplitRequest & request);
    virtual Q_INVOKABLE bool hasColumnToPaste() const;
    //! Cut, copy and paste of this column in every pattern, each pattern's part going back into the
    //! pattern of the same index.
    virtual Q_INVOKABLE void requestColumnCutAllPatterns();
    virtual Q_INVOKABLE void requestColumnCopyAllPatterns();
    virtual Q_INVOKABLE void requestColumnPasteAllPatterns();
    virtual Q_INVOKABLE bool hasColumnToPasteAllPatterns() const;

    virtual Q_INVOKABLE void requestTrackCut();
    virtual Q_INVOKABLE void requestTrackCopy();
    virtual Q_INVOKABLE void requestTrackPaste();
    virtual Q_INVOKABLE bool hasTrackToPaste() const;
    //! Cut, copy and paste of this track in every pattern, as for a column.
    virtual Q_INVOKABLE void requestTrackCutAllPatterns();
    virtual Q_INVOKABLE void requestTrackCopyAllPatterns();
    virtual Q_INVOKABLE void requestTrackPasteAllPatterns();
    virtual Q_INVOKABLE bool hasTrackToPasteAllPatterns() const;
    virtual Q_INVOKABLE void requestTrackTranspose(int semitones);
    //! Transposes this track in every pattern, not only in the one on screen.
    virtual Q_INVOKABLE void requestTrackTransposeAllPatterns(int semitones);

    virtual Q_INVOKABLE void requestPatternCut();
    virtual Q_INVOKABLE void requestPatternCopy();
    virtual Q_INVOKABLE void requestPatternPaste();
    virtual Q_INVOKABLE void requestPatternTranspose(int semitones);
    virtual Q_INVOKABLE void requestSongTranspose(int semitones);
    virtual Q_INVOKABLE bool hasPatternToPaste() const;

    virtual Q_INVOKABLE void requestSelectionCut();
    virtual Q_INVOKABLE void requestSelectionCopy();
    virtual Q_INVOKABLE void requestSelectionPaste();
    virtual Q_INVOKABLE bool hasSelectionToPaste() const;
    virtual Q_INVOKABLE void requestSelectionTranspose(int semitones);

    //! Performs linear interpolation on velocity on current column over given lines.
    virtual Q_INVOKABLE void requestLinearVelocityInterpolationOnColumn(quint64 startLine, quint64 endLine, quint8 startValue, quint8 endValue, bool usePercentages);
    //! Performs linear interpolation on velocity on current column over given lines.
    virtual Q_INVOKABLE void requestLinearVelocityInterpolationOnTrack(quint64 startLine, quint64 endLine, quint8 startValue, quint8 endValue, bool usePercentages);
    //! Performs linear interpolation on velocity on currently selected columns.
    virtual Q_INVOKABLE void requestLinearVelocityInterpolationOnSelection(quint64 startLine, quint64 endLine, quint8 startValue, quint8 endValue, bool usePercentages);

    //! Performs linear interpolation on pan on current column over given lines.
    virtual Q_INVOKABLE void requestLinearPanInterpolationOnColumn(quint64 startLine, quint64 endLine, quint8 startValue, quint8 endValue);
    //! Performs linear interpolation on pan on all columns of the current track over given lines.
    virtual Q_INVOKABLE void requestLinearPanInterpolationOnTrack(quint64 startLine, quint64 endLine, quint8 startValue, quint8 endValue);
    //! Performs linear interpolation on pan over the selection's columns and the given lines.
    virtual Q_INVOKABLE void requestLinearPanInterpolationOnSelection(quint64 startLine, quint64 endLine, quint8 startValue, quint8 endValue);

    virtual Q_INVOKABLE void setDelayOnCurrentLine(quint8 ticks);
    virtual Q_INVOKABLE quint8 delayAtCurrentPosition() const;

    //! Scrolls sideways to the cursor if it is out of view
    void ensureFocusedColumnIsVisible();
    virtual bool requestPosition(const Position & position);
    virtual Q_INVOKABLE bool requestPosition(quint64 pattern, quint64 track, quint64 column, qint64 line, quint64 lineColumn);
    virtual Q_INVOKABLE void requestScroll(int steps);

    virtual Q_INVOKABLE quint64 ticksPerLine() const;
    virtual Q_INVOKABLE quint64 beatsPerMinute() const;
    virtual Q_INVOKABLE void setBeatsPerMinute(quint64 beatsPerMinute);
    virtual Q_INVOKABLE quint64 linesPerBeat() const;
    virtual Q_INVOKABLE void setLinesPerBeat(quint64 linesPerBeat);

    virtual Q_INVOKABLE quint64 horizontalScrollPosition() const;
    virtual Q_INVOKABLE quint64 trackWidthInUnits(quint64 trackIndex) const;
    virtual Q_INVOKABLE quint64 visibleUnitCount() const;
    virtual Q_INVOKABLE void setVisibleUnitCount(quint64 visibleUnitCount);
    virtual Q_INVOKABLE quint64 totalUnitCount() const;
    quint64 columnPositionInUnits(quint64 trackIndex, quint64 columnIndex) const;
    quint64 trackPositionInUnits(quint64 trackIndex) const;
    virtual Q_INVOKABLE int onScreenColumnPositionInUnits(quint64 trackIndex, quint64 columnIndex) const;
    virtual Q_INVOKABLE int onScreenTrackPositionInUnits(quint64 trackIndex) const;
    virtual Q_INVOKABLE double scrollBarStepSize() const;
    virtual Q_INVOKABLE double scrollBarHandleSize() const;
    virtual Q_INVOKABLE double scrollBarPosition() const;
    virtual Q_INVOKABLE void requestHorizontalScrollBarPositionChange(double scrollBarPosition);
    virtual Q_INVOKABLE void requestCursorLeft();
    virtual Q_INVOKABLE void requestCursorRight();
    virtual Q_INVOKABLE void requestTrackRight();
    virtual Q_INVOKABLE void requestColumnLeft();
    virtual Q_INVOKABLE void requestColumnRight(bool isSelecting = false);

    virtual Q_INVOKABLE quint64 songPosition() const;
    virtual Q_INVOKABLE void setSongPosition(quint64 songPosition);
    virtual Q_INVOKABLE void resetSongPosition();
    virtual Q_INVOKABLE quint64 patternAtCurrentSongPosition() const;
    virtual Q_INVOKABLE void insertPatternToPlayOrder();
    virtual Q_INVOKABLE void removePatternFromPlayOrder();
    virtual Q_INVOKABLE quint64 patternAtSongPosition(quint64 songPosition) const;
    virtual Q_INVOKABLE void setPatternAtSongPosition(quint64 songPosition, quint64 pattern);
    virtual Q_INVOKABLE bool isSkipped(quint64 songPosition) const;
    virtual Q_INVOKABLE void setSkipped(quint64 songPosition, bool skipped);

    //! Mutes stored with a play order position, apart from the mixer's: see Song. Setting one is an
    //! undoable edit.
    Q_INVOKABLE bool isTrackMutedAtPosition(quint64 songPosition, quint64 trackIndex) const;
    Q_INVOKABLE void setTrackMutedAtPosition(quint64 songPosition, quint64 trackIndex, bool muted);
    Q_INVOKABLE bool isColumnMutedAtPosition(quint64 songPosition, quint64 trackIndex, quint64 columnIndex) const;
    Q_INVOKABLE void setColumnMutedAtPosition(quint64 songPosition, quint64 trackIndex, quint64 columnIndex, bool muted);
    //! Whether the position leaves the column's notes out, by its own mute or its track's
    Q_INVOKABLE bool isColumnSilencedAtPosition(quint64 songPosition, quint64 trackIndex, quint64 columnIndex) const;
    Q_INVOKABLE bool hasMutesAtPosition(quint64 songPosition) const;
    int positionMutesRevision() const;
    virtual Q_INVOKABLE quint64 songLength() const;
    virtual Q_INVOKABLE void setSongLength(quint64 songLength);
    virtual Q_INVOKABLE quint64 maxSongLength() const;
    virtual Q_INVOKABLE quint64 totalTicks() const;

    // API V2
    using ColumnAddress = std::tuple<quint64, quint64, quint64>;
    using LineS = std::shared_ptr<Line>;
    using LineList = std::vector<LineS>;
    virtual LineList columnData(ColumnAddress columnAddress) const;

    AudioClipList audioClips(ColumnAddress columnAddress) const;
    //! Replaces the clips of a column as an undoable step.
    void setAudioClips(ColumnAddress columnAddress, AudioClipList clips);
    using ColumnAudioClips = std::vector<std::pair<ColumnAddress, AudioClipList>>;
    //! Changes several columns as one step to undo.
    void setAudioClips(const ColumnAudioClips & columnClips);

    //! A new pattern for a position of the play order, the first one after the song included
    struct NewPattern
    {
        quint64 songPosition { 0 };
        quint64 pattern { 0 };
        quint64 lineCount { 0 };
        //! The pattern it starts as a copy of, or nothing for an empty one
        std::optional<quint64> copyOf;
    };

    using NewPatternList = std::vector<NewPattern>;
    //! Makes the patterns and changes the columns as one step to undo. @p columnClips replace what a
    //! copied pattern would bring.
    void setAudioClips(const ColumnAudioClips & columnClips, const NewPatternList & newPatterns);
    //! What the song plays, in order, from @p songPosition on. Skipped positions are left out.
    PatternPositionList playedPositions(quint64 songPosition = 0) const;
    uint64_t nextFreeAudioClipId() const;
    //! The audio files the clips play, with the name of a clip of each
    std::map<QString, QString> audioClipFiles() const;
    //! The audio files the clips play and the paths they are embedded in the project under. A file
    //! that is not there is left out, so its clips keep the path it was last known by.
    std::map<QString, QString> audioClipFilesToEmbed() const;

    using InstrumentS = std::shared_ptr<Instrument>;
    virtual InstrumentS instrument(quint64 trackIndex) const;
    virtual Q_INVOKABLE QString instrumentPortName(quint64 trackIndex) const;
    //! The port the track's audio clips play through
    Q_INVOKABLE virtual QString audioPortName(quint64 trackIndex) const;
    //! Gives the track a device for its audio clips apart from its instrument
    void setAudioPortName(quint64 trackIndex, const QString & portName);
    //! Whether the track plays its notes or its audio clips through the port
    bool isTrackOnPort(quint64 trackIndex, const QString & portName) const;
    virtual void setInstrument(quint64 trackIndex, InstrumentS instrument);
    //! Points the track at @p portName and keeps everything else its instrument has, or gives it a
    //! default instrument when it has none yet.
    virtual Q_INVOKABLE void setInstrumentPortName(quint64 trackIndex, QString portName);
    using InstrumentList = std::vector<std::pair<quint64, InstrumentS>>;
    virtual InstrumentList instruments() const;

    using InstrumentSettingsS = std::shared_ptr<InstrumentSettings>;
    virtual InstrumentSettingsS instrumentSettingsAtCurrentPosition() const;
    virtual void setInstrumentSettingsAtCurrentPosition(InstrumentSettingsS instrument);
    virtual void removeInstrumentSettingsAtCurrentPosition();
    virtual Q_INVOKABLE bool hasInstrumentSettings(quint64 pattern, quint64 track, quint64 column, quint64 line) const;

    using ColumnSettingsS = std::shared_ptr<ColumnSettings>;
    virtual ColumnSettingsS columnSettings(quint64 trackIndex, quint64 columnIndex) const;
    virtual void setColumnSettings(quint64 trackIndex, quint64 columnIndex, ColumnSettingsS settings);

    virtual Q_INVOKABLE bool canUndo() const;
    virtual Q_INVOKABLE bool canRedo() const;
    virtual Q_INVOKABLE void undo();
    virtual Q_INVOKABLE void redo();

    //! Adds @p additions and takes @p deletions away as one undoable step: a recorded take.
    void requestAutomationEdit(AutomationSet additions, AutomationSet deletions);
    //! Deletes one automation, undoably. @p kind is an AutomationService::AutomationKind, as the
    //! editor's curves name it.
    Q_INVOKABLE void requestAutomationDelete(int kind, quint64 automationId);
    //! Makes an automation an add dialog has just added undoable, once it is complete: the add
    //! takes the dialog several calls. @p kind is an AutomationService::AutomationKind.
    Q_INVOKABLE void commitAutomationAdd(int kind, quint64 automationId);

    using LineListCR = const LineList &;

signals:
    void beatsPerMinuteChanged();

    void canBeSavedChanged();
    void canUndoChanged();
    void canRedoChanged();

    void columnAdded(quint64 track);
    void columnDeleted(quint64 track);
    void columnMoved(quint64 track, quint64 column);
    void columnNameChanged();

    void copyManagerStateChanged();

    void currentFileNameChanged();
    void currentLineCountChanged(); // For the pattern length widget
    void currentLineCountModified(quint64 oldLineCount, quint64 newLineCount);
    void currentPatternChanged(); // For the pattern index widget
    void patternsDeleted(const std::set<size_t> & patterns);

    void currentPatternTimeChanged();
    void currentTimeChanged();
    void durationChanged();
    void songMetadataChanged();

    void exportMetadataChanged();

    void songNotesChanged();

    void savedWithVersionChanged();

    void horizontalScrollChanged();

    void aboutToInitialize();
    void initialized();

    void instrumentRequested(const InstrumentRequest & instrumentRequest);
    void instrumentChanged(quint64 trackIndex);

    void isModifiedChanged();

    void lineDataChanged(const Position & position);
    void linesPerBeatChanged();

    void automationSerializationRequested(ProjectWriter & xmlStreamWriter);
    void automationDeserializationRequested(ProjectReader & xmlStreamReader);
    void devicesSerializationRequested(ProjectWriter & xmlStreamWriter);
    void devicesDeserializationRequested(ProjectReader & xmlStreamReader);
    void dataSerializationRequested(ProjectWriter & xmlStreamWriter);
    void mixerSerializationRequested(ProjectWriter & xmlStreamWriter);
    void mixerDeserializationRequested(ProjectReader & xmlStreamReader);
    void sideChainSerializationRequested(ProjectWriter & xmlStreamWriter);
    void sideChainDeserializationRequested(ProjectReader & xmlStreamReader);
    void audioRecorderSerializationRequested(ProjectWriter & xmlStreamWriter);
    void audioRecorderDeserializationRequested(ProjectReader & xmlStreamReader);
    void performancePanelSerializationRequested(ProjectWriter & xmlStreamWriter);
    void performancePanelDeserializationRequested(ProjectReader & xmlStreamReader);

    void noteDataAtPositionChanged(const Position & position);
    void patternAtCurrentSongPositionChanged(); // For the play order widget
    void songPositionChanged(quint64 position); // For the play order widget
    void patternCreated(quint64 patternIndex);
    void positionChanged(const Position & newPosition, const Position & oldPosition);
    void projectPathChanged(const std::string & projectPath);

    void scrollBarHandleSizeChanged();
    void scrollBarStepSizeChanged();
    void scrollBarPositionChanged();

    void aboutToChangeSong();
    void songChanged();
    void songLengthChanged();
    void skippedChanged();
    void positionMutesChanged();
    void audioClipsChanged();

    void errorTextRequested(QString text);
    void statusTextRequested(QString text);
    //! The song was written to @p fileName as itself, not as a template.
    void projectSaved(QString fileName);

    void trackAdded(quint64 trackIndex);
    void trackDeleted(quint64 trackIndex);
    void trackMoved(quint64 trackIndex);
    void trackNameChanged();

public slots:
    void requestPositionByTick(quint64 tick);

private:
    //! Loads the song embedded at @p resourcePath and leaves it unnamed. See loadExample().
    void loadUnnamed(QString resourcePath, QString loadedMessage);
    //! Gives a song that stores no settings of its own the application-wide defaults.
    void seedSongSettings();

    void clampCursorLine(quint64 oldLineCount, quint64 newLineCount);

    void setSongPositionInternal(quint64 songPosition, bool updateTime, bool allowExtend = true);
    //! Sets a position mute as it is, without an undo step: what the undo steps call.
    void applyPositionMute(size_t songPosition, size_t trackIndex, std::optional<size_t> columnIndex, bool muted);
    void notifyPositionMutesChanged();

    void createPatternIfDoesNotExist(quint64 patternIndex);

    quint64 currentTrack() const;
    quint64 currentColumn() const;

    void deleteNoteDataAtPosition(const Position & position, bool shiftNotes);

    //! Writes @p newData, line by line, to the column of @p position as one undo step.
    void pushColumnLineEdit(const Position & position, const std::map<size_t, NoteData> & newData);
    //! Adds what writing @p newData to the column of @p position changes to @p changes.
    void appendColumnLineChanges(NoteChangeList & changes, const Position & position, const std::map<size_t, NoteData> & newData) const;
    //! Pushes @p changes as one undo step.
    void pushNoteChanges(NoteChangeList changes);

    //! Pushes a note edit and the automations it adds and removes as one undo step.
    void pushNoteAndAutomationEdit(NoteChangeList changes, AutomationSet additions, AutomationSet deletions, const ColumnAudioClips & columnClips);
    //! One command for each column whose clips change
    std::vector<std::shared_ptr<Command>> audioClipCommands(const ColumnAudioClips & columnClips);
    std::shared_ptr<Command> newPatternsCommand(const NewPatternList & newPatterns);
    void addPatterns(const NewPatternList & newPatterns);
    //! @p oldPatterns are what the positions had, nothing for those the song did not have
    void removePatterns(const NewPatternList & newPatterns, const std::vector<std::optional<quint64>> & oldPatterns);
    void notifyPlayOrderChanged();

    struct Tempo
    {
        quint64 beatsPerMinute { 0 };
        quint64 linesPerBeat { 0 };

        bool operator==(const Tempo &) const = default;
    };

    Tempo tempo() const;
    //! Undoable only when it changes audio clips: those that play on over patterns are cut anew.
    void changeTempo(const Tempo & newTempo);
    void applyTempo(const Tempo & newTempo);
    //! The clips to be pasted with ids of their own
    ColumnAudioClips withNewIds(ColumnAudioClips columnClips) const;
    //! A note edit that clears @p positions, as a cut does.
    NoteChangeList clearingChanges(const CopyManager::PositionList & positions) const;
    //! A note edit that writes @p pastes over whatever is there.
    NoteChangeList pastingChanges(const CopyManager::PasteChangeList & pastes) const;
    void insertNoteAtPosition(const Position & position);

    //! The build that saved a project, as its <Project> element says
    struct SavedWith
    {
        QString version;
        std::optional<QString> commit;
        bool commitDirty = false;
    };

    SongS deserializeProject(ProjectReader & reader, QString & createdDate, SavedWith & savedWith);
    void setSavedWith(SavedWith savedWith);
    void doVersionCheck(QString fileFormatVersion);

    void logPosition() const;

    void notifyPositionChange(const Position & oldPosition);
    //! Moves the cursor off a column that has just been deleted.
    void ensureCursorIsOnLiveColumn(quint64 trackIndex);

    QString padVelocityToThreeDigits(QString velocity) const;

    void requestInstruments();

    void removeDuplicateNoteOffs();

    //! Index of the leftmost track, which is where the cursor belongs when there is nothing better.
    //! Not necessarily zero: track indices are ids, so they can be sparse and need not start at zero.
    size_t firstTrackIndex() const;

    void resetCursorPosition();
    void moveCursorToNextTrack();
    void moveCursorToPrevTrack();
    void setHorizontalScrollPosition(double position);
    void ensureFocusedTrackIsVisible();

    bool setVelocityAtCurrentPosition(uint8_t digit);
    bool setDelayAtCurrentPosition(uint8_t digit);
    bool setPanAtCurrentPosition(uint8_t digit);

    void updateTimes(std::chrono::milliseconds songTime, std::chrono::milliseconds patternTime);
    void updateTimesFromCurrentPosition();
    void setDuration(std::chrono::milliseconds duration);
    void updateDuration();

    void updateScrollBar();

    QString getTag(const QString & key) const;
    void setTag(const QString & key, const QString & value);

    QString getExportTag(const QString & key) const;
    void setExportTag(const QString & key, const QString & value);

    SongS m_song;
    std::unique_ptr<UndoStack> m_undoStack;
    int m_positionMutesRevision { 0 };

    SelectionServiceS m_selectionService;
    SettingsServiceS m_settingsService;
    MixerServiceS m_mixerService;
    AutomationServiceS m_automationService;
    DataServiceS m_dataService;

    struct State
    {
        Position cursorPosition;

        QString currentPatternTime;
        QString currentTime;
        QString duration;

        quint64 horizontalScrollPosition = 0;
        quint64 visibleUnitCount = Constants::defaultVisibleUnitCount();
        quint64 songPosition = 0;

        CopyManager copyManager;

        bool isModified = false;
    };

    State m_state;

    //! When the project was first created, as read from the file it was loaded from. Deliberately
    //! not part of State: State is the transient editor state and is reset whenever the song
    //! changes, which would lose the date and make the next save stamp the project as new.
    //! Empty for a song that has never been saved; toXml() stamps it then, once.
    QString m_createdDate;

    //! The build that last saved the project; kept apart from State for the same reason as
    //! m_createdDate. Empty for a song that has never been saved.
    SavedWith m_savedWith;
};

} // namespace noteahead

#endif // EDITOR_SERVICE_HPP
