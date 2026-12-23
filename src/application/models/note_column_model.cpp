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

#include "note_column_model.hpp"

#include "../../domain/tracker/line.hpp"
#include "../note_converter.hpp"
#include "../service/editor_service.hpp"
#include "../service/settings_service.hpp"
#include "note_column_line_container_helper.hpp"

#include <QColor>

namespace noteahead {

namespace {

const QString & emptyLineString()
{
    static const QString text { QStringLiteral("--- --- -- ---") };
    return text;
}

} // namespace

NoteColumnModel::NoteColumnModel(ColumnAddressCR columnAddress, EditorServiceS editorService, NoteColumnLineContainerHelperS helper, SettingsServiceS settingsService, QObject * parent)
  : QAbstractListModel { parent }
  , m_columnAddress { columnAddress }
  , m_editorService { editorService }
  , m_helper { helper }
  , m_settingsService { settingsService }
{
    connect(m_settingsService.get(), &SettingsService::visibleLinesChanged, this, &NoteColumnModel::updateRowCount);
}

int NoteColumnModel::rowCount(const QModelIndex & parent) const
{
    // As ListView cannot scroll beyond its last line, we'll need a hack
    const int virtualLineCount = m_settingsService->visibleLines();
    return parent.isValid() ? 0 : static_cast<int>(m_lines.size()) + virtualLineCount;
}

QString NoteColumnModel::noDataString() const
{
    return "---";
}

QString NoteColumnModel::displayNote(const Line & line) const
{
    if (const auto noteData = line.noteData(); noteData->type() != NoteData::Type::None) {
        if (noteData->type() == NoteData::Type::NoteOff) {
            return "OFF";
        }
        return QString::fromStdString(m_spellingKey ? m_spellingKey->spell(*noteData->note()) : NoteConverter::midiToString(*noteData->note()));
    } else {
        return noDataString();
    }
}

QString NoteColumnModel::padVelocityToThreeDigits(const QString & velocity) const
{
    return velocity.rightJustified(3, '0', true);
}

QString NoteColumnModel::displayVelocity(const Line & line) const
{
    if (const auto noteData = line.noteData(); noteData->type() != NoteData::Type::None) {
        return noteData->type() == NoteData::Type::NoteOff ? noDataString() : padVelocityToThreeDigits(QString::number(noteData->velocity()));
    } else {
        return noDataString();
    }
}

QString NoteColumnModel::padDelayToTwoDigits(const QString & delay) const
{
    return delay.rightJustified(2, '0', true);
}

QString NoteColumnModel::displayDelay(const Line & line) const
{
    if (const auto noteData = line.noteData(); noteData->type() != NoteData::Type::None) {
        if (noteData->type() == NoteData::Type::NoteOff && noteData->delay() == 0) {
            return "--";
        }
        return padDelayToTwoDigits(QString::number(noteData->delay()));
    } else {
        return "--";
    }
}

QString NoteColumnModel::displayPan(const Line & line) const
{
    if (const auto noteData = line.noteData(); noteData->pan().has_value()) {
        return QString::number(*noteData->pan()).rightJustified(3, '0', true);
    }
    return noDataString();
}

QString NoteColumnModel::displayLine(const Line & line) const
{
    if (const auto noteData = line.noteData(); noteData->type() == NoteData::Type::None && !noteData->pan().has_value()) {
        return emptyLineString();
    }
    return displayNote(line) + " " + displayVelocity(line) + " " + displayDelay(line) + " " + displayPan(line);
}

AutomationService::AutomationCurveList NoteColumnModel::automationCurves(int startRow, int endRow) const
{
    if (endRow < startRow || m_lines.empty()) {
        return {};
    }

    const auto positionBarLine = static_cast<int>(m_editorService->positionBarLine());
    const auto lineCount = static_cast<int>(m_lines.size());
    const auto rowCount = static_cast<size_t>(endRow - startRow + 1);
    const auto [pattern, track, column] = m_columnAddress;
    const auto & automationService = *m_helper->automationService();

    AutomationService::AutomationCurveList curves;

    //! Curves of one pattern, shifted from its own line numbers into the row space the renderer
    //! indexes by. rowOfLine0 is where that pattern's line 0 falls, which is negative for the
    //! neighbor above: only the tail of it reaches into the offset area.
    const auto collect = [&](quint64 sourcePattern, int rowOfLine0, int sourceLineCount, bool isGhost) {
        const int firstLine = std::max(0, startRow - rowOfLine0);
        const int lastLine = std::min(sourceLineCount - 1, endRow - rowOfLine0);
        if (sourceLineCount <= 0 || lastLine < firstLine) {
            return;
        }
        auto sourceCurves = automationService.automationCurves(sourcePattern, track, column, static_cast<quint64>(firstLine), static_cast<quint64>(lastLine));
        const auto leadingRows = static_cast<size_t>(firstLine + rowOfLine0 - startRow);
        for (auto & curve : sourceCurves) {
            std::vector<std::optional<double>> aligned(rowCount);
            for (size_t i = 0; i < curve.values.size() && leadingRows + i < rowCount; i++) {
                aligned[leadingRows + i] = curve.values[i];
            }
            curve.values = std::move(aligned);
            curve.isGhost = isGhost;
            curves.push_back(std::move(curve));
        }
    };

    // The offset areas are not empty: they show the play order neighbors as ghosts, and an automation
    // is as much a part of a pattern as its notes are. The row mapping is the one data() uses -- the
    // top area shows the tail of the previous pattern, so its line 0 sits that many rows above the
    // position bar, and the bottom area shows the head of the next one.
    const auto previousLineCount = static_cast<int>(m_previousLines.size());
    if (m_previousPattern.has_value()) {
        collect(*m_previousPattern, positionBarLine - previousLineCount, previousLineCount, true);
    }

    collect(pattern, positionBarLine, lineCount, false);

    if (m_nextPattern.has_value()) {
        collect(*m_nextPattern, positionBarLine + lineCount, static_cast<int>(m_nextLines.size()), true);
    }

    return curves;
}

void NoteColumnModel::setAudioClipService(AudioClipServiceS audioClipService)
{
    m_audioClipService = std::move(audioClipService);
}

NoteColumnModel::AudioClipRowsList NoteColumnModel::audioClips(int startRow, int endRow) const
{
    if (endRow < startRow || m_lines.empty() || !m_audioClipService) {
        return {};
    }

    AudioClipRowsList result;
    const auto [pattern, track, column] = m_columnAddress;
    const auto bpm = static_cast<double>(m_editorService->beatsPerMinute());
    const auto linesPerBeat = m_editorService->linesPerBeat();
    const auto ticksPerLine = static_cast<double>(m_editorService->ticksPerLine());

    // Mapped to the rows as in automationCurves()
    const auto collect = [&](quint64 sourcePattern, int rowOfLine0, int sourceLineCount, bool isGhost) {
        for (const auto & clip : m_audioClipService->shownAudioClips({ sourcePattern, track, column })) {
            const double framesPerRow = clip.framesPerLine(bpm, linesPerBeat);
            if (framesPerRow <= 0.0) {
                continue;
            }
            const double start = rowOfLine0 + static_cast<double>(clip.line) + static_cast<double>(clip.delayTicks) / ticksPerLine;
            const double end = std::min(start + static_cast<double>(clip.frameCount) / framesPerRow, static_cast<double>(rowOfLine0 + sourceLineCount));
            if (end > start && end > startRow && start < endRow + 1) {
                result.push_back({ clip.id, start, end, static_cast<double>(clip.startFrame), framesPerRow, clip.sampleRate, isGhost, m_audioClipService->waveform(clip.filePath), clip.gain(), static_cast<double>(clip.fadeInFrames), static_cast<double>(clip.fadeOutFrames) });
            }
        }
    };

    const auto positionBarLine = static_cast<int>(m_editorService->positionBarLine());
    const auto lineCount = static_cast<int>(m_lines.size());
    const auto previousLineCount = static_cast<int>(m_previousLines.size());
    if (m_previousPattern.has_value()) {
        collect(*m_previousPattern, positionBarLine - previousLineCount, previousLineCount, true);
    }
    collect(pattern, positionBarLine, lineCount, false);
    if (m_nextPattern.has_value()) {
        collect(*m_nextPattern, positionBarLine + lineCount, static_cast<int>(m_nextLines.size()), true);
    }
    return result;
}

void NoteColumnModel::updateAudioClips()
{
    // All rows, as a clip can be on any of them, those of the neighboring patterns included
    if (const int rows = rowCount(); rows > 0) {
        emit dataChanged(index(0), index(rows - 1));
    }
}

QVariant NoteColumnModel::lineColor(quint64 lineIndex) const
{
    const auto [pattern, track, column] = m_columnAddress;
    return m_helper->lineColorAndBorderWidth(pattern, track, column, static_cast<size_t>(lineIndex)).at(0);
}

QVariant NoteColumnModel::borderWidth(quint64 lineIndex) const
{
    const auto [pattern, track, column] = m_columnAddress;
    return m_helper->lineColorAndBorderWidth(pattern, track, column, lineIndex).at(1);
}

QVariant NoteColumnModel::virtualLineData(int role) const
{
    using enum DataRole;
    switch (static_cast<DataRole>(role)) {
    case Border:
        return 0;
    case Color:
        return QColor { Qt::black };
    case Delay:
        return "";
    case Line:
        return "";
    case LineColumn:
        return 0;
    case Note:
        return "";
    case Pan:
        return "";
    case Velocity:
        return "";
    case IsFocused:
        return false;
    case IsGhostRow:
        return false;
    case IsVirtualRow:
        return true;
    }
    return {};
}

QVariant NoteColumnModel::ghostLineData(int role, const Line & line) const
{
    using enum DataRole;
    switch (static_cast<DataRole>(role)) {
    case Border:
        return 0;
    case Color:
        return QColor { "#0d0d0d" }; // Dark gray backdrop distinguishing the ghost from the active pattern
    case Delay:
        return displayDelay(line);
    case Line:
        return displayLine(line);
    case LineColumn:
        return 0;
    case Note:
        return displayNote(line);
    case Pan:
        return displayPan(line);
    case Velocity:
        return displayVelocity(line);
    case IsFocused:
        return false;
    case IsGhostRow:
        return true;
    case IsVirtualRow:
        return true;
    }
    return {};
}

QVariant NoteColumnModel::data(const QModelIndex & index, int role) const
{
    const int shiftedIndex = index.row() - static_cast<int>(m_editorService->positionBarLine());
    if (shiftedIndex < 0) {
        // Top offset area: show the tail of the previous play order neighbor as a ghost
        if (const int ghostIndex = static_cast<int>(m_previousLines.size()) + shiftedIndex; ghostIndex >= 0 && ghostIndex < static_cast<int>(m_previousLines.size())) {
            return ghostLineData(role, *m_previousLines.at(static_cast<size_t>(ghostIndex)));
        }
        return virtualLineData(role);
    } else if (shiftedIndex >= static_cast<int>(m_lines.size())) {
        // Bottom offset area: show the head of the next play order neighbor as a ghost
        if (const int ghostIndex = shiftedIndex - static_cast<int>(m_lines.size()); ghostIndex >= 0 && ghostIndex < static_cast<int>(m_nextLines.size())) {
            return ghostLineData(role, *m_nextLines.at(static_cast<size_t>(ghostIndex)));
        }
        return virtualLineData(role);
    } else {
        const auto & line = m_lines.at(static_cast<size_t>(shiftedIndex));
        using enum DataRole;
        switch (static_cast<DataRole>(role)) {
        case Border:
            return borderWidth(static_cast<size_t>(shiftedIndex));
        case Color:
            return lineColor(static_cast<size_t>(shiftedIndex));
        case Delay:
            return displayDelay(*line);
        case Line:
            return displayLine(*line);
        case LineColumn:
            return m_focusedLines.contains(static_cast<size_t>(index.row())) ? m_focusedLines.at(static_cast<size_t>(index.row())) : 0;
        case Note:
            return displayNote(*line);
        case Pan:
            return displayPan(*line);
        case Velocity:
            return displayVelocity(*line);
        case IsFocused:
            return m_focusedLines.contains(static_cast<size_t>(index.row()));
        case IsGhostRow:
            return false;
        case IsVirtualRow:
            return false;
        }
    }
    return {};
}

NoteColumnModel::RowPaintData NoteColumnModel::rowPaintData(int row) const
{
    const auto virtualRow = [] {
        RowPaintData data;
        data.isVirtualRow = true;
        return data;
    };

    if (row < 0 || row >= rowCount()) {
        return virtualRow();
    }

    const int shiftedIndex = row - static_cast<int>(m_editorService->positionBarLine());
    if (shiftedIndex < 0) {
        if (const int ghostIndex = static_cast<int>(m_previousLines.size()) + shiftedIndex; ghostIndex >= 0 && ghostIndex < static_cast<int>(m_previousLines.size())) {
            const auto & line = *m_previousLines.at(static_cast<size_t>(ghostIndex));
            return {
                .isVirtualRow = true,
                .isGhostRow = true,
                .isFocused = false,
                .hasNote = line.noteData()->type() != NoteData::Type::None,
                .lineColumn = 0,
                .bgColor = QColor { "#0d0d0d" },
                .lineText = displayLine(line),
            };
        }
        return virtualRow();
    }

    if (shiftedIndex >= static_cast<int>(m_lines.size())) {
        if (const int ghostIndex = shiftedIndex - static_cast<int>(m_lines.size()); ghostIndex >= 0 && ghostIndex < static_cast<int>(m_nextLines.size())) {
            const auto & line = *m_nextLines.at(static_cast<size_t>(ghostIndex));
            return {
                .isVirtualRow = true,
                .isGhostRow = true,
                .isFocused = false,
                .hasNote = line.noteData()->type() != NoteData::Type::None,
                .lineColumn = 0,
                .bgColor = QColor { "#0d0d0d" },
                .lineText = displayLine(line),
            };
        }
        return virtualRow();
    }

    const auto & line = *m_lines.at(static_cast<size_t>(shiftedIndex));
    const auto focusIt = m_focusedLines.find(static_cast<size_t>(row));
    const bool isFocused = focusIt != m_focusedLines.end();
    return {
        .isVirtualRow = false,
        .isGhostRow = false,
        .isFocused = isFocused,
        .hasNote = line.noteData()->type() != NoteData::Type::None,
        .lineColumn = isFocused ? static_cast<int>(focusIt->second) : 0,
        .bgColor = qvariant_cast<QColor>(lineColor(static_cast<size_t>(shiftedIndex))),
        .lineText = displayLine(line),
    };
}

QHash<int, QByteArray> NoteColumnModel::roleNames() const
{
    using enum DataRole;
    return {
        { static_cast<int>(Border), "border" },
        { static_cast<int>(Color), "color" },
        { static_cast<int>(Delay), "delay" },
        { static_cast<int>(IsFocused), "isFocused" },
        { static_cast<int>(IsGhostRow), "isGhostRow" },
        { static_cast<int>(IsVirtualRow), "isVirtualRow" },
        { static_cast<int>(Line), "line" },
        { static_cast<int>(LineColumn), "lineColumn" },
        { static_cast<int>(Note), "note" },
        { static_cast<int>(Pan), "pan" },
        { static_cast<int>(Velocity), "velocity" },
    };
}

void NoteColumnModel::setColumnData(LineListCR lines)
{
    beginResetModel();
    m_lines = lines;
    m_focusedLines.clear();
    endResetModel();
}

void NoteColumnModel::setGhostData(LineListCR previousLines, LineListCR nextLines, PatternIndex previousPattern, PatternIndex nextPattern)
{
    beginResetModel();
    m_previousLines = previousLines;
    m_nextLines = nextLines;
    m_previousPattern = previousPattern;
    m_nextPattern = nextPattern;
    endResetModel();
}

void NoteColumnModel::setColumnAddress(const ColumnAddress & columnAddress)
{
    m_columnAddress = columnAddress;
}

void NoteColumnModel::clear()
{
    beginResetModel();
    m_lines.clear();
    m_previousLines.clear();
    m_nextLines.clear();
    m_previousPattern.reset();
    m_nextPattern.reset();
    m_focusedLines.clear();
    endResetModel();
}

void NoteColumnModel::setSpellingKey(std::optional<MusicalKey> key)
{
    if (m_spellingKey != key) {
        m_spellingKey = key;
        if (rowCount() > 0) {
            emit dataChanged(index(0, 0), index(rowCount() - 1, 0));
        }
    }
}

void NoteColumnModel::notifyDataChanged(int startLine, int endLine, const QList<int> & roles)
{
    if (!m_lines.empty()) {
        if (startLine > endLine) {
            std::swap(startLine, endLine);
        }
        const auto topIndex = index(startLine + static_cast<int>(m_editorService->positionBarLine()), 0);
        const auto bottomIndex = index(endLine + static_cast<int>(m_editorService->positionBarLine()), 0);
        emit dataChanged(topIndex, bottomIndex, roles);
    }
}

void NoteColumnModel::updateIndexHighlights()
{
    if (!m_lines.empty()) {
        notifyDataChanged(0, static_cast<int>(m_lines.size()) - 1, { static_cast<int>(DataRole::Color), static_cast<int>(DataRole::Border) });
    }
}

void NoteColumnModel::updateIndexHighlightAtPosition(quint64 line)
{
    notifyDataChanged(static_cast<int>(line), static_cast<int>(line), { static_cast<int>(DataRole::Color), static_cast<int>(DataRole::Border) });
}

void NoteColumnModel::updateIndexHighlightRange(quint64 startLine, quint64 endLine)
{
    notifyDataChanged(static_cast<int>(startLine), static_cast<int>(endLine), { static_cast<int>(DataRole::Color), static_cast<int>(DataRole::Border) });
}

void NoteColumnModel::updateNoteDataAtPosition(quint64 line)
{
    notifyDataChanged(static_cast<int>(line), static_cast<int>(line), { static_cast<int>(DataRole::Note), static_cast<int>(DataRole::Velocity), static_cast<int>(DataRole::Delay), static_cast<int>(DataRole::Pan), static_cast<int>(DataRole::Line) });
}

void NoteColumnModel::updateRowCount()
{
    beginResetModel();
    endResetModel();
}

void NoteColumnModel::setLineFocused(quint64 line, quint64 column)
{
    if (!m_lines.empty()) {
        m_focusedLines[line + m_editorService->positionBarLine()] = column;
        notifyDataChanged(static_cast<int>(line), static_cast<int>(line), { static_cast<int>(DataRole::LineColumn), static_cast<int>(DataRole::IsFocused) });
    }
}

void NoteColumnModel::setLineUnfocused(quint64 line)
{
    if (!m_lines.empty()) {
        m_focusedLines.erase(line + m_editorService->positionBarLine());
        notifyDataChanged(static_cast<int>(line), static_cast<int>(line), { static_cast<int>(DataRole::LineColumn), static_cast<int>(DataRole::IsFocused) });
    }
}

} // namespace noteahead
