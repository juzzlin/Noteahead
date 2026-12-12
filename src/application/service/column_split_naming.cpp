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

#include "column_split_naming.hpp"

#include "../note_converter.hpp"

#include <algorithm>

namespace noteahead::ColumnSplitNaming {

//! Three or more pitches go by their range, which says more than a list of them
static constexpr size_t MinNotesForRange = 3;

static constexpr auto NoteSeparator = " + ";

std::string noteLabel(const NoteSound & noteSound)
{
    return noteSound.soundName.value_or(NoteConverter::midiToString(noteSound.note));
}

std::string columnName(const NoteSoundList & notes, const std::string & sourceName)
{
    if (notes.empty()) {
        return sourceName;
    }
    // A drum or a sample says what the column plays by itself; a bare note does not, so it keeps
    // the name of the column it came from in front of it.
    const bool anySound = std::ranges::any_of(notes, [](auto && noteSound) { return noteSound.soundName.has_value(); });
    std::string name;
    if (!anySound && notes.size() >= MinNotesForRange) {
        const auto [lowest, highest] = std::ranges::minmax(notes, {}, &NoteSound::note);
        name = NoteConverter::midiToString(lowest.note) + ".." + NoteConverter::midiToString(highest.note);
    } else {
        for (auto && noteSound : notes) {
            name += (name.empty() ? "" : NoteSeparator) + noteLabel(noteSound);
        }
    }
    return !anySound && !sourceName.empty() ? sourceName + " " + name : name;
}

std::optional<std::string> sourceColumnName(const NoteSoundList & remainingNotes, const std::string & currentName)
{
    if (!currentName.empty() || remainingNotes.size() != 1) {
        return {};
    }
    return noteLabel(remainingNotes.front());
}

} // namespace noteahead::ColumnSplitNaming
