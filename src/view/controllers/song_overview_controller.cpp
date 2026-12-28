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

#include "song_overview_controller.hpp"

#include "../../application/note_converter.hpp"
#include "../../application/position.hpp"
#include "../../application/service/audio_clip_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/key_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/player_service.hpp"
#include "../../domain/tracker/song.hpp"

#include <QTimer>

#include <algorithm>
#include <cmath>

namespace noteahead {

SongOverviewController::SongOverviewController(EditorServiceS editorService, PlayerServiceS playerService, MixerServiceS mixerService, AutomationServiceS automationService, KeyServiceS keyService, AudioClipServiceS audioClipService, QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
  , m_playerService { std::move(playerService) }
  , m_mixerService { std::move(mixerService) }
  , m_automationService { std::move(automationService) }
  , m_keyService { std::move(keyService) }
  , m_audioClipService { std::move(audioClipService) }
{
    if (m_editorService) {
        // Everything that changes what is drawn. Each only asks for a rebuild, which an inactive
        // overview ignores.
        const auto editor = m_editorService.get();
        const auto refresh = [this] { scheduleRefresh(); };
        connect(editor, &EditorService::songChanged, this, refresh);
        connect(editor, &EditorService::noteDataAtPositionChanged, this, refresh);
        connect(editor, &EditorService::lineDataChanged, this, refresh);
        connect(editor, &EditorService::songLengthChanged, this, refresh);
        connect(editor, &EditorService::skippedChanged, this, refresh);
        connect(editor, &EditorService::positionMutesChanged, this, refresh);
        connect(editor, &EditorService::patternAtCurrentSongPositionChanged, this, refresh);
        connect(editor, &EditorService::currentLineCountChanged, this, refresh);
        connect(editor, &EditorService::patternCreated, this, refresh);
        connect(editor, &EditorService::patternsDeleted, this, refresh);
        connect(editor, &EditorService::linesPerBeatChanged, this, refresh);
        // The tempo is what says how many lines a clip covers
        connect(editor, &EditorService::beatsPerMinuteChanged, this, refresh);
        connect(editor, &EditorService::audioClipsChanged, this, refresh);
        connect(editor, &EditorService::trackAdded, this, refresh);
        connect(editor, &EditorService::trackDeleted, this, refresh);
        connect(editor, &EditorService::trackMoved, this, refresh);
        connect(editor, &EditorService::trackNameChanged, this, refresh);
        connect(editor, &EditorService::columnAdded, this, refresh);
        connect(editor, &EditorService::columnDeleted, this, refresh);
        connect(editor, &EditorService::columnMoved, this, refresh);

        connect(editor, &EditorService::songPositionChanged, this, &SongOverviewController::updatePlayheadFromEditor);
        connect(editor, &EditorService::positionChanged, this, &SongOverviewController::updatePlayheadFromEditor);
    }
    if (m_automationService) {
        // An automation added, edited, enabled or deleted
        connect(m_automationService.get(), &AutomationService::lineDataChanged, this, [this] { scheduleRefresh(); });
    }
    if (m_audioClipService) {
        const auto clips = m_audioClipService.get();
        connect(clips, &AudioClipService::waveformsChanged, this, &SongOverviewController::clipsChanged);
        connect(clips, &AudioClipService::shownAudioClipsChanged, this, &SongOverviewController::updateClips);
        connect(clips, &AudioClipService::recordingShown, this, &SongOverviewController::updateClips);
    }
    if (m_keyService) {
        connect(m_keyService.get(), &KeyService::keysChanged, this, [this] { scheduleRefresh(); });
    }
    if (m_playerService) {
        connect(m_playerService.get(), &PlayerService::tickUpdated, this, &SongOverviewController::updatePlayheadFromTick);
        connect(m_playerService.get(), &PlayerService::isPlayingChanged, this, [this] {
            m_lastTickedLine.reset();
            updatePlayheadFromEditor();
        });
    }
    if (m_mixerService) {
        const auto mixer = m_mixerService.get();
        connect(mixer, &MixerService::trackMuted, this, &SongOverviewController::mixChanged);
        connect(mixer, &MixerService::trackSoloed, this, &SongOverviewController::mixChanged);
        connect(mixer, &MixerService::columnMuted, this, &SongOverviewController::mixChanged);
        connect(mixer, &MixerService::columnSoloed, this, &SongOverviewController::mixChanged);
        connect(mixer, &MixerService::cleared, this, &SongOverviewController::mixChanged);
        connect(mixer, &MixerService::configurationChanged, this, &SongOverviewController::mixChanged);
    }
}

bool SongOverviewController::active() const
{
    return m_active;
}

void SongOverviewController::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    if (m_active) {
        refresh();
        updatePlayheadFromEditor();
    } else {
        // Nothing kept for a closed view
        m_overview = {};
        emit overviewChanged();
        clearSelection();
    }
    emit activeChanged();
}

int SongOverviewController::rowCount() const
{
    return static_cast<int>(m_overview.rows.size());
}

int SongOverviewController::trackCount() const
{
    return static_cast<int>(m_overview.tracks.size());
}

int SongOverviewController::playheadRow() const
{
    return m_playheadRow;
}

double SongOverviewController::playheadLine() const
{
    return m_playheadLine;
}

double SongOverviewController::playheadSongLine() const
{
    return rowStartLine(m_playheadRow) + m_playheadLine;
}

double SongOverviewController::rowStartLine(int row) const
{
    return row >= 0 && static_cast<size_t>(row) < m_overview.rows.size() ? static_cast<double>(m_overview.rows.at(static_cast<size_t>(row)).startLine) : 0.0;
}

double SongOverviewController::rowLineCount(int row) const
{
    return row >= 0 && static_cast<size_t>(row) < m_overview.rows.size() ? static_cast<double>(m_overview.rows.at(static_cast<size_t>(row)).lineCount) : 0.0;
}

const SongOverview & SongOverviewController::overview() const
{
    return m_overview;
}

bool SongOverviewController::isColumnAudible(size_t track, size_t column) const
{
    return !m_mixerService || m_mixerService->shouldColumnPlay(track, column);
}

AudioClipShape SongOverviewController::clipShape(const SongOverview::Clip & clip) const
{
    const auto startFrame = static_cast<double>(clip.audio.startFrame);
    return { m_audioClipService ? m_audioClipService->waveform(clip.audio.filePath) : nullptr,
             startFrame,
             startFrame + clip.lengthLines * clip.framesPerLine,
             clip.audio.sampleRate,
             clip.audio.gain(),
             static_cast<double>(clip.audio.fadeInFrames),
             static_cast<double>(clip.audio.fadeOutFrames) };
}

QVariantList SongOverviewController::rowStartLinesOfPattern(int pattern) const
{
    QVariantList startLines;
    for (auto && row : m_overview.rows) {
        if (static_cast<int>(row.pattern) == pattern) {
            startLines.append(static_cast<double>(row.startLine));
        }
    }
    return startLines;
}

QVariantMap SongOverviewController::targetAt(int row, int lane, double line, double pitch, double pitchTolerance, double laneFraction) const
{
    if (row < 0 || static_cast<size_t>(row) >= m_overview.rows.size() || lane >= static_cast<int>(m_overview.tracks.size())) {
        return { { "valid", false } };
    }
    const auto & overviewRow = m_overview.rows.at(static_cast<size_t>(row));
    if (!m_overview.patterns.contains(overviewRow.pattern) || line < 0.0 || line >= static_cast<double>(overviewRow.lineCount)) {
        return { { "valid", false } };
    }

    QVariantMap target {
        { "valid", true },
        { "position", static_cast<quint64>(overviewRow.position) },
        { "pattern", static_cast<quint64>(overviewRow.pattern) },
        { "line", static_cast<quint64>(std::floor(line)) },
        { "isNote", false }
    };
    const auto cursor = m_editorService ? m_editorService->position() : Position {};
    if (lane < 0) {
        // The play order strip: the cursor stays on its track
        target["track"] = cursor.track;
        target["column"] = cursor.column;
        target["isStrip"] = true;
        target["stripToolTip"] = stripToolTip(overviewRow);
        return target;
    }

    const auto & track = m_overview.tracks.at(static_cast<size_t>(lane));
    if (const auto note = m_overview.noteAt(static_cast<size_t>(row), track.index, line, pitch, pitchTolerance); note.has_value()) {
        target["track"] = static_cast<quint64>(note->track);
        target["column"] = static_cast<quint64>(note->column);
        // The note's own line: a click on the middle of a long bar goes to where it starts
        target["line"] = static_cast<quint64>(std::floor(note->startLine));
        target["isNote"] = true;
        target["trackName"] = QString::fromStdString(track.name);
        const auto spellingKey = m_keyService ? m_keyService->spellingKeyAtPosition(static_cast<size_t>(row)) : std::nullopt;
        target["noteName"] = QString::fromStdString(spellingKey ? spellingKey->spell(note->pitch) : NoteConverter::midiToString(note->pitch));
        target["pitch"] = static_cast<int>(note->pitch);
        target["noteStartLine"] = note->startLine;
        target["noteLengthLines"] = note->lengthLines;
        target["noteLimitLine"] = static_cast<double>(note->limitLine);
        addPositionMutes(target, overviewRow, note->track, note->column);
        return target;
    }

    if (const auto clip = m_overview.clipAt(static_cast<size_t>(row), track.index, line, laneFraction); clip) {
        target["track"] = static_cast<quint64>(clip->track);
        target["column"] = static_cast<quint64>(clip->column);
        target["isClip"] = true;
        target["clipName"] = QString::fromStdString(clip->audio.name);
        addPositionMutes(target, overviewRow, clip->track, clip->column);
        return target;
    }

    // Empty space: the lane's track, on the cursor's column if the cursor is on it already
    target["track"] = static_cast<quint64>(track.index);
    quint64 column = 0;
    if (cursor.track == track.index) {
        column = cursor.column;
    } else if (m_editorService && m_editorService->song()) {
        if (const auto columns = m_editorService->song()->columnIndices(track.index); !columns.empty()) {
            column = columns.front();
        }
    }
    target["column"] = column;
    addPositionMutes(target, overviewRow, track.index, column);
    return target;
}

QString SongOverviewController::stripToolTip(const SongOverview::Row & row) const
{
    QStringList lines;
    lines << tr("Position %1").arg(row.position);
    const auto pattern = m_overview.patterns.find(row.pattern);
    const auto name = pattern != m_overview.patterns.end() ? QString::fromStdString(pattern->second.name) : QString {};
    lines << (name.isEmpty() ? tr("Pattern %1").arg(row.pattern) : tr("Pattern %1: %2").arg(row.pattern).arg(name));
    lines << tr("Lines: %1").arg(row.lineCount);
    if (row.skipped) {
        // Not played, so not in any key either
        lines << tr("Skipped");
    } else if (const auto key = m_keyService ? m_keyService->keyAtPosition(row.position) : std::nullopt; key) {
        const auto keyName = QString::fromStdString(key->name());
        lines << (row.keyChange ? tr("Key: %1, from this position").arg(keyName) : tr("Key: %1").arg(keyName));
    }
    if (row.hasMutes()) {
        QStringList muted;
        for (auto && track : row.mutedTracks) {
            if (const auto lane = m_overview.trackPosition(track); lane) {
                muted << QString::fromStdString(m_overview.tracks.at(*lane).name);
            }
        }
        if (!row.mutedColumns.empty()) {
            muted << tr("columns: %1").arg(row.mutedColumns.size());
        }
        lines << tr("Muted here: %1").arg(muted.join(", "));
    }
    return lines.join("\n");
}

void SongOverviewController::addPositionMutes(QVariantMap & target, const SongOverview::Row & row, size_t track, size_t column) const
{
    if (const auto lane = m_overview.trackPosition(track); lane) {
        target["trackName"] = QString::fromStdString(m_overview.tracks.at(*lane).name);
    }
    target["trackMutedAtPosition"] = row.mutedTracks.contains(track);
    target["columnMutedAtPosition"] = row.mutedColumns.contains({ track, column });
    if (m_editorService && m_editorService->song()) {
        target["columnCount"] = static_cast<int>(m_editorService->song()->columnCount(track));
    }
    target["columnNumber"] = columnNumber(track, column);
}

int SongOverviewController::columnNumber(size_t track, size_t column) const
{
    if (m_editorService && m_editorService->song()) {
        if (const auto position = m_editorService->song()->columnPositionByIndex(track, column); position) {
            return static_cast<int>(*position) + 1;
        }
    }
    return 1;
}

QVariantList SongOverviewController::notesStartingIn(int row, double fromLine, double toLine) const
{
    QVariantList notes;
    if (row < 0 || static_cast<size_t>(row) >= m_overview.rows.size()) {
        return notes;
    }
    const auto & overviewRow = m_overview.rows.at(static_cast<size_t>(row));
    const auto pattern = m_overview.patterns.find(overviewRow.pattern);
    if (overviewRow.skipped || pattern == m_overview.patterns.end()) {
        return notes;
    }
    for (auto && note : pattern->second.notes) {
        if (note.startLine < fromLine || note.startLine >= toLine || !isColumnAudible(note.track, note.column) || overviewRow.isSilenced(note.track, note.column)) {
            continue;
        }
        if (const auto lane = m_overview.trackPosition(note.track); lane.has_value()) {
            notes.append(QVariantMap {
              { "lane", static_cast<int>(*lane) },
              { "pitch", static_cast<int>(note.pitch) },
              { "velocity", static_cast<int>(note.velocity) },
              { "songLine", static_cast<double>(overviewRow.startLine) + note.startLine } });
        }
    }
    return notes;
}

void SongOverviewController::refresh()
{
    m_refreshScheduled = false;
    if (!m_active || !m_editorService || !m_editorService->song()) {
        return;
    }
    m_overview = m_automationService ? SongOverview::build(*m_editorService->song(), *m_automationService) : SongOverview::build(*m_editorService->song());
    if (m_keyService) {
        m_overview.setKeyChanges(m_keyService->keyChanges());
    }
    updateClips();
    pruneSelection();
    emit overviewChanged();
    // The playhead's place on the timeline moves with the rows before it
    emit playheadChanged();
}

void SongOverviewController::updateClips()
{
    if (!m_active || !m_editorService || !m_editorService->song()) {
        return;
    }
    const auto song = m_editorService->song();
    m_overview.setClips(*song, [this, &song](size_t pattern, size_t track, size_t column) {
        return m_audioClipService ? m_audioClipService->shownAudioClips({ pattern, track, column }) : song->audioClips(pattern, track, column);
    });
    emit clipsChanged();
}

int SongOverviewController::selectionCount() const
{
    return static_cast<int>(m_selection.size());
}

bool SongOverviewController::isSelected(const Position & position) const
{
    return m_selection.contains(position);
}

void SongOverviewController::selectNotes(const std::vector<Position> & notes, bool extend)
{
    std::set<Position> selection;
    if (extend) {
        selection = m_selection;
    }
    selection.insert(notes.begin(), notes.end());
    if (selection != m_selection) {
        m_selection = std::move(selection);
        emit selectionChanged();
    }
}

namespace {

Position notePosition(quint64 pattern, quint64 track, quint64 column, quint64 line)
{
    Position position;
    position.pattern = pattern;
    position.track = track;
    position.column = column;
    position.line = line;
    return position;
}

} // namespace

bool SongOverviewController::isNoteSelected(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    return isSelected(notePosition(pattern, track, column, line));
}

void SongOverviewController::toggleNote(quint64 pattern, quint64 track, quint64 column, quint64 line)
{
    if (const auto position = notePosition(pattern, track, column, line); !m_selection.erase(position)) {
        if (!m_overview.hasNote(position)) {
            return;
        }
        m_selection.insert(position);
    }
    emit selectionChanged();
}

void SongOverviewController::selectAll(const QVariantList & tracks)
{
    std::set<size_t> shown;
    for (auto && track : tracks) {
        shown.insert(track.toULongLong());
    }
    std::vector<Position> notes;
    for (auto && [patternIndex, pattern] : m_overview.patterns) {
        for (auto && note : pattern.notes) {
            if (shown.empty() || shown.contains(note.track)) {
                notes.push_back(SongOverview::notePosition(patternIndex, note));
            }
        }
    }
    selectNotes(notes, false);
}

void SongOverviewController::clearSelection()
{
    if (!m_selection.empty()) {
        m_selection.clear();
        emit selectionChanged();
    }
}

std::vector<Position> SongOverviewController::selection() const
{
    return { m_selection.begin(), m_selection.end() };
}

bool SongOverviewController::deleteSelection()
{
    if (!m_editorService || m_selection.empty() || (m_playerService && m_playerService->isPlaying())) {
        return false;
    }
    const auto deleted = m_editorService->requestNotesDelete(selection());
    clearSelection();
    return deleted;
}

bool SongOverviewController::transposeSelection(int semitones)
{
    if (!m_editorService || m_selection.empty() || (m_playerService && m_playerService->isPlaying())) {
        return false;
    }
    return m_editorService->requestNotesTranspose(selection(), semitones);
}

void SongOverviewController::pruneSelection()
{
    if (std::erase_if(m_selection, [this](auto && position) { return !m_overview.hasNote(position); })) {
        emit selectionChanged();
    }
}

void SongOverviewController::scheduleRefresh()
{
    if (!m_active || m_refreshScheduled) {
        return;
    }
    m_refreshScheduled = true;
    QTimer::singleShot(0, this, &SongOverviewController::refresh);
}

void SongOverviewController::updatePlayheadFromEditor()
{
    // During playback the ticks say where the song is; the cursor may have been left behind
    if (!m_active || !m_editorService || (m_playerService && m_playerService->isPlaying())) {
        return;
    }
    setPlayhead(static_cast<int>(m_editorService->songPosition()), static_cast<double>(m_editorService->position().line));
}

void SongOverviewController::updatePlayheadFromTick(quint64 tick)
{
    if (!m_active || !m_editorService || !m_editorService->song()) {
        return;
    }
    const auto song = m_editorService->song();
    const auto ticksPerLine = std::max<size_t>(song->ticksPerLine(), 1);
    if (const auto songPosition = song->songPositionByTick((tick / ticksPerLine) * ticksPerLine); songPosition.has_value()) {
        const int row = static_cast<int>(songPosition->position);
        const double line = static_cast<double>(songPosition->line);
        // From the line after the last one reached, so a line the ticks skipped still lights up;
        // after a jump or a loop, only this line
        double fromLine = line;
        if (m_lastTickedLine && m_lastTickedLine->first == row && m_lastTickedLine->second < line) {
            fromLine = m_lastTickedLine->second + 1.0;
        }
        m_lastTickedLine = { row, line };
        setPlayhead(row, line);
        if (auto notes = notesStartingIn(row, fromLine, line + 1.0); !notes.isEmpty()) {
            emit notesStarted(notes);
        }
    }
}

void SongOverviewController::setPlayhead(int row, double line)
{
    if (m_playheadRow == row && m_playheadLine == line) {
        return;
    }
    m_playheadRow = row;
    m_playheadLine = line;
    emit playheadChanged();
}

} // namespace noteahead
