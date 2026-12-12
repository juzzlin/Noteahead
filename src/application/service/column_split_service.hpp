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

#ifndef COLUMN_SPLIT_SERVICE_HPP
#define COLUMN_SPLIT_SERVICE_HPP

#include <memory>

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "column_split_naming.hpp"

namespace noteahead {

class DeviceService;
class EditorService;

//! Splits a column by note: moves the notes picked into new columns of their own, in one pattern or
//! in all of them. What the Split Column by Note dialog lists and suggests comes from here.
class ColumnSplitService : public QObject
{
    Q_OBJECT

public:
    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using EditorServiceS = std::shared_ptr<EditorService>;

    ColumnSplitService(EditorServiceS editorService, DeviceServiceS deviceService, QObject * parent = nullptr);

    //! The notes the column strikes, low to high, as maps of "note" (MIDI), "name" (as the tracker
    //! writes it), "sound" (the drum or sample, or empty) and "count".
    Q_INVOKABLE QVariantList notes(quint64 trackIndex, quint64 columnIndex, bool allPatterns) const;

    //! The suggested names, as a map of "source" (the split column's name, its own unless it gets
    //! one) and "newColumns" (one for each column the split makes).
    Q_INVOKABLE QVariantMap suggestedNames(quint64 trackIndex, quint64 columnIndex, const QVariantList & movedNotes, bool columnPerNote, bool allPatterns) const;

    //! Moves @p movedNotes out of the column, into one new column or, with @p columnPerNote, into a
    //! column for each. When every note of the column is picked, the first column's notes stay
    //! where they are instead of leaving the column empty. False when there is nothing to move.
    Q_INVOKABLE bool split(quint64 trackIndex, quint64 columnIndex, const QVariantList & movedNotes, bool allPatterns, bool columnPerNote, bool keepNoteLengths, const QString & sourceName, const QStringList & newColumnNames);

private:
    std::optional<quint64> patternScope(bool allPatterns) const;
    ColumnSplitNaming::NoteSound noteSound(quint64 trackIndex, uint8_t note) const;
    std::vector<std::vector<uint8_t>> noteGroups(quint64 trackIndex, quint64 columnIndex, const QVariantList & movedNotes, bool columnPerNote, bool allPatterns) const;

    EditorServiceS m_editorService;
    DeviceServiceS m_deviceService;
};

} // namespace noteahead

#endif // COLUMN_SPLIT_SERVICE_HPP
