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

#include "position_mute_command.hpp"

#include <utility>

namespace noteahead {

PositionMuteCommand::PositionMuteCommand(Setter setter, size_t position, size_t track, std::optional<size_t> column, bool muted)
  : m_setter { std::move(setter) }
  , m_position { position }
  , m_track { track }
  , m_column { column }
  , m_muted { muted }
{
}

void PositionMuteCommand::undo()
{
    m_setter(m_position, m_track, m_column, !m_muted);
}

void PositionMuteCommand::redo()
{
    m_setter(m_position, m_track, m_column, m_muted);
}

} // namespace noteahead
