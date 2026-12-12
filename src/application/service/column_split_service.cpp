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

#include "column_split_service.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/tracker/song.hpp"
#include "../note_converter.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"

#include <algorithm>
#include <set>

namespace noteahead {

static const auto TAG = "ColumnSplitService";

ColumnSplitService::ColumnSplitService(EditorServiceS editorService, DeviceServiceS deviceService, QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
  , m_deviceService { std::move(deviceService) }
{
}

std::optional<quint64> ColumnSplitService::patternScope(bool allPatterns) const
{
    return allPatterns ? std::optional<quint64> {} : m_editorService->currentPattern();
}

ColumnSplitNaming::NoteSound ColumnSplitService::noteSound(quint64 trackIndex, uint8_t note) const
{
    // An external device's notes are pitches as far as anyone here knows
    const auto portName = m_editorService->instrumentPortName(trackIndex);
    if (m_deviceService && m_deviceService->isInternalDevice(portName)) {
        return { note, m_deviceService->noteSoundName(portName, note) };
    }
    return { note, {} };
}

QVariantList ColumnSplitService::notes(quint64 trackIndex, quint64 columnIndex, bool allPatterns) const
{
    QVariantList list;
    for (auto && [note, count] : m_editorService->song()->columnNoteCounts(trackIndex, columnIndex, patternScope(allPatterns))) {
        const auto sound = noteSound(trackIndex, note);
        QVariantMap map;
        map["note"] = static_cast<int>(note);
        map["name"] = QString::fromStdString(NoteConverter::midiToString(note));
        map["sound"] = QString::fromStdString(sound.soundName.value_or(std::string {}));
        map["count"] = static_cast<int>(count);
        list.push_back(map);
    }
    return list;
}

std::vector<std::vector<uint8_t>> ColumnSplitService::noteGroups(quint64 trackIndex, quint64 columnIndex, const QVariantList & movedNotes, bool columnPerNote, bool allPatterns) const
{
    std::set<uint8_t> notes;
    for (auto && note : movedNotes) {
        if (const auto value = note.toInt(); value >= 0 && value <= 127) {
            notes.insert(static_cast<uint8_t>(value));
        }
    }
    std::vector<std::vector<uint8_t>> groups;
    if (columnPerNote) {
        std::ranges::transform(notes, std::back_inserter(groups), [](uint8_t note) { return std::vector<uint8_t> { note }; });
    } else if (!notes.empty()) {
        groups.emplace_back(notes.begin(), notes.end());
    }
    // Moving every note would leave the column empty between the new ones, so the first group
    // stays where it is: with a column for each note, the lowest note keeps the column
    const auto counts = m_editorService->song()->columnNoteCounts(trackIndex, columnIndex, patternScope(allPatterns));
    if (!groups.empty() && std::ranges::all_of(counts, [&notes](auto && entry) { return notes.contains(entry.first); })) {
        groups.erase(groups.begin());
    }
    return groups;
}

QVariantMap ColumnSplitService::suggestedNames(quint64 trackIndex, quint64 columnIndex, const QVariantList & movedNotes, bool columnPerNote, bool allPatterns) const
{
    const auto currentName = m_editorService->columnName(trackIndex, columnIndex).toStdString();
    QStringList newColumns;
    std::set<uint8_t> moved;
    for (auto && group : noteGroups(trackIndex, columnIndex, movedNotes, columnPerNote, allPatterns)) {
        ColumnSplitNaming::NoteSoundList sounds;
        for (auto && note : group) {
            sounds.push_back(noteSound(trackIndex, note));
            moved.insert(note);
        }
        newColumns.push_back(QString::fromStdString(ColumnSplitNaming::columnName(sounds, currentName)));
    }
    ColumnSplitNaming::NoteSoundList remaining;
    for (auto && [note, count] : m_editorService->song()->columnNoteCounts(trackIndex, columnIndex, patternScope(allPatterns))) {
        if (!moved.contains(note)) {
            remaining.push_back(noteSound(trackIndex, note));
        }
    }
    QVariantMap names;
    names["source"] = QString::fromStdString(ColumnSplitNaming::sourceColumnName(remaining, currentName).value_or(currentName));
    names["newColumns"] = newColumns;
    return names;
}

bool ColumnSplitService::split(quint64 trackIndex, quint64 columnIndex, const QVariantList & movedNotes, bool allPatterns, bool columnPerNote, bool keepNoteLengths, const QString & sourceName, const QStringList & newColumnNames)
{
    EditorService::ColumnSplitRequest request;
    request.trackIndex = trackIndex;
    request.columnIndex = columnIndex;
    request.noteGroups = noteGroups(trackIndex, columnIndex, movedNotes, columnPerNote, allPatterns);
    request.patternIndex = patternScope(allPatterns);
    request.keepNoteLengths = keepNoteLengths;
    request.sourceColumnName = sourceName;
    request.newColumnNames = newColumnNames;
    if (request.noteGroups.empty()) {
        juzzlin::L(TAG).info() << "Nothing to split";
        return false;
    }
    return m_editorService->requestColumnSplitByNote(request);
}

} // namespace noteahead
