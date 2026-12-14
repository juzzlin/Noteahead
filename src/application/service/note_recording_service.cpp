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

#include "note_recording_service.hpp"

#include "../note_converter.hpp"
#include "editor_service.hpp"
#include "settings_service.hpp"

#include <algorithm>

namespace noteahead {

NoteRecordingService::NoteRecordingService(std::shared_ptr<EditorService> editorService,
                                           std::shared_ptr<SettingsService> settingsService,
                                           QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
  , m_settingsService { std::move(settingsService) }
{
}

NoteRecordingService::~NoteRecordingService() = default;

quint64 NoteRecordingService::allocateColumn(quint64 track, quint64 anchorColumn, quint8 midiNote, const std::set<quint64> & usedOnLine)
{
    if (const auto it { m_heldNotes.find(midiNote) }; it != m_heldNotes.end() && it->second.track == track) {
        return it->second.column;
    }

    const auto count { m_editorService->columnCount(track) };
    if (count == 0) {
        return anchorColumn;
    }

    const auto startPos { m_editorService->columnPositionByIndex(track, anchorColumn) };
    const auto isColumnOccupied { [&](quint64 col) {
        if (usedOnLine.contains(col)) {
            return true;
        }
        return std::ranges::any_of(m_heldNotes, [track, col](const auto & entry) {
            return entry.second.track == track && entry.second.column == col;
        });
    } };

    for (quint64 colPos = startPos; colPos < count; colPos++) {
        const auto colIndex { m_editorService->columnIndexByPosition(track, colPos) };
        if (!isColumnOccupied(colIndex)) {
            return colIndex;
        }
    }

    const auto maxCols { static_cast<quint64>(std::max(1, m_settingsService->maxAutoAddColumns())) };
    if (count < maxCols) {
        m_editorService->requestNewColumn(track);
        const auto newCount { m_editorService->columnCount(track) };
        if (newCount > 0) {
            return m_editorService->columnIndexByPosition(track, newCount - 1);
        }
    }

    return m_editorService->columnIndexByPosition(track, count - 1);
}

bool NoteRecordingService::recordNoteOn(quint8 key, quint8 octave, quint8 velocity, bool isLive)
{
    if (!m_editorService || !m_settingsService || !m_editorService->isAtNoteColumn()) {
        return false;
    }

    const auto midiNote { NoteConverter::keyAndOctaveToMidiNote(key, octave) };
    if (!midiNote.has_value()) {
        return false;
    }
    const auto noteNum { midiNote->second };

    if (isLive) {
        if (!m_settingsService->autoAddColumnsOnLiveRecording()) {
            return m_editorService->requestNoteOnAtCurrentPosition(key, octave, velocity);
        }

        const auto pos { m_editorService->position() };
        const auto lineKey { std::tuple { pos.pattern, pos.track, pos.line } };
        if (!m_liveLastLine.has_value() || *m_liveLastLine != lineKey) {
            m_liveLastLine = lineKey;
            m_liveUsedColumnsOnLine.clear();
        }

        const auto targetCol { allocateColumn(pos.track, pos.column, noteNum, m_liveUsedColumnsOnLine) };
        Position targetPos { pos };
        targetPos.column = targetCol;
        targetPos.lineColumn = 0;

        if (m_editorService->requestNoteOnAtPosition(targetPos, key, octave, velocity)) {
            m_heldNotes[noteNum] = { pos.track, targetCol };
            m_liveUsedColumnsOnLine.insert(targetCol);
            return true;
        }
        return false;
    }

    if (!m_settingsService->autoAddColumnsOnStepRecording()) {
        if (m_editorService->requestNoteOnAtCurrentPosition(key, octave, velocity)) {
            m_editorService->requestScroll(m_settingsService->step());
            return true;
        }
        return false;
    }

    if (!m_stepChordActive) {
        m_stepAnchorPosition = m_editorService->position();
        m_stepAnchorPosition.lineColumn = 0;
        m_stepUsedColumns.clear();
        m_heldNotes.clear();
        m_stepChordActive = true;
    }

    const auto targetCol { allocateColumn(m_stepAnchorPosition.track, m_stepAnchorPosition.column, noteNum, m_stepUsedColumns) };
    Position targetPos { m_stepAnchorPosition };
    targetPos.column = targetCol;
    targetPos.lineColumn = 0;

    if (m_editorService->requestNoteOnAtPosition(targetPos, key, octave, velocity)) {
        m_heldNotes[noteNum] = { m_stepAnchorPosition.track, targetCol };
        m_stepUsedColumns.insert(targetCol);
        return true;
    }

    if (m_heldNotes.empty()) {
        m_stepChordActive = false;
    }
    return false;
}

void NoteRecordingService::recordNoteOff(quint8 midiNote, bool isLive)
{
    const bool erased { m_heldNotes.erase(midiNote) > 0 };
    if (!isLive && erased && m_stepChordActive && m_heldNotes.empty()) {
        m_stepChordActive = false;
        m_stepUsedColumns.clear();
        if (m_editorService && m_settingsService) {
            m_editorService->requestScroll(m_settingsService->step());
        }
    }
}

void NoteRecordingService::onPositionChanged(const Position & newPosition, const Position & oldPosition, bool isLive)
{
    if (newPosition.track != oldPosition.track || newPosition.column != oldPosition.column) {
        reset();
    } else if (!isLive && m_stepChordActive && (newPosition.pattern != m_stepAnchorPosition.pattern || newPosition.line != m_stepAnchorPosition.line)) {
        reset();
    }
}

void NoteRecordingService::reset()
{
    m_heldNotes.clear();
    m_stepChordActive = false;
    m_stepUsedColumns.clear();
    m_liveLastLine.reset();
    m_liveUsedColumnsOnLine.clear();
}

} // namespace noteahead
