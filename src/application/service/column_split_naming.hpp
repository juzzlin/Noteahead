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

#ifndef COLUMN_SPLIT_NAMING_HPP
#define COLUMN_SPLIT_NAMING_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

//! The names a column split by note suggests for the columns it makes and for the one it splits.
//!
//! A note is called by what it plays where the notes choose a sound, a drum or a sample, and by the
//! note itself where it is a pitch or nobody knows what it plays.
namespace noteahead::ColumnSplitNaming {

struct NoteSound
{
    uint8_t note = 0;
    //! The drum or the sample the note plays; nothing for a pitch.
    std::optional<std::string> soundName;
};

using NoteSoundList = std::vector<NoteSound>;

//! The note as a column name calls it: its sound, or the note as the tracker writes it.
std::string noteLabel(const NoteSound & noteSound);

//! The name for a column that plays these notes, split off a column named @p sourceName.
std::string columnName(const NoteSoundList & notes, const std::string & sourceName);

//! The new name of the split column, left playing @p remainingNotes, or nothing when it keeps the
//! one it has: a column already named, or one left with more than one note, which no name fits.
std::optional<std::string> sourceColumnName(const NoteSoundList & remainingNotes, const std::string & currentName);

} // namespace noteahead::ColumnSplitNaming

#endif // COLUMN_SPLIT_NAMING_HPP
