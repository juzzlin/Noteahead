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

#ifndef PLAY_ORDER_HPP
#define PLAY_ORDER_HPP

#include <cstddef>
#include <set>
#include <utility>
#include <vector>

namespace noteahead {
class ProjectWriter;
}

namespace noteahead {

class PlayOrder
{
public:
    PlayOrder(size_t defaultPatternIndex = 0);

    size_t length() const;

    using PatternList = std::vector<size_t>;
    PatternList getPatterns(size_t songLength, size_t startPosition = 0) const;

    void insertPattern(size_t position, size_t pattern);
    void removePattern(size_t position);
    bool hasPattern(size_t pattern) const;

    void setLength(size_t length, size_t defaultPattern);

    void setPatternAtPosition(size_t position, size_t pattern);
    size_t positionToPattern(size_t position) const;

    bool isSkipped(size_t position) const;
    void setSkipped(size_t position, bool skipped);

    using PatternSet = std::set<size_t>;
    void removeMissingPatterns(const PatternSet & validPatterns);

    //! A track or a column muted at one position only, whatever the mixer says. Each position has
    //! its own: nothing carries over to the next, and inserting, removing or moving positions takes
    //! their mutes along. A position past the end has none.
    using TrackSet = std::set<size_t>;
    using TrackAndColumn = std::pair<size_t, size_t>;
    using ColumnSet = std::set<TrackAndColumn>;
    bool isTrackMuted(size_t position, size_t track) const;
    void setTrackMuted(size_t position, size_t track, bool muted);
    bool isColumnMuted(size_t position, size_t track, size_t column) const;
    void setColumnMuted(size_t position, size_t track, size_t column, bool muted);
    TrackSet mutedTracks(size_t position) const;
    ColumnSet mutedColumns(size_t position) const;
    //! Whether the position mutes anything
    bool hasMutes(size_t position) const;
    //! Forgets the mutes of tracks and columns that are gone, everywhere. Track and column indices
    //! are identities that a new track or column may take again, so a stale mute would silence it.
    void removeMissingMutes(const TrackSet & validTracks, const ColumnSet & validColumns);

    void serializeToXml(ProjectWriter & writer) const;
    void serializeToXml(ProjectWriter & writer, size_t lastPosition) const;

private:
    void serializePosition(ProjectWriter & writer, size_t position) const;
    void extendTo(size_t position);

    size_t m_defaultPatternIndex;

    struct PlayOrderItem
    {
        size_t pattern = 0;
        bool skipped = false;
        TrackSet mutedTracks {};
        ColumnSet mutedColumns {};
    };

    std::vector<PlayOrderItem> m_playOrder;
};

} // namespace noteahead

#endif // PLAY_ORDER_HPP
