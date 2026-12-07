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

#ifndef APPLICATION_ATTRIBUTES_HPP
#define APPLICATION_ATTRIBUTES_HPP

namespace noteahead {

class ProjectWriter;

//! Writes the name, version and Git commit of this build on the element just started, as every
//! file Noteahead saves carries them. The commit attributes are left out when the commit is unknown,
//! and the dirty flag when the build had no uncommitted changes.
void writeApplicationAttributes(ProjectWriter & writer);

} // namespace noteahead

#endif // APPLICATION_ATTRIBUTES_HPP
