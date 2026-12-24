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

#ifndef SONG_KEYS_HPP
#define SONG_KEYS_HPP

#include <chrono>
#include <cstddef>

#include <QString>

namespace noteahead::Constants {

using namespace std::chrono_literals;

size_t defaultPatternLineCount();
size_t defaultTrackCount();

// A song always keeps at least this many tracks, regardless of how many of them fit on screen.
quint64 minTrackCount();

size_t deviceRackSize();
size_t effectRackSize();

//! Milliseconds a note-off precedes the next note-on on the same column, unless the song or the
//! channel says otherwise. Real MIDI hardware needs the gap to retrigger. This is both the fallback
//! for a song that stores no offset and the value new songs are seeded with, so the two cannot drift
//! apart. Long enough for hardware to notice, short enough to stay well inside a single line.
constexpr std::chrono::milliseconds defaultAutoNoteOffOffset()
{
    return 25ms;
}

} // namespace noteahead::Constants

#endif // SONG_KEYS_HPP
