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

#include "application_attributes.hpp"

#include "../constants/application_keys.hpp"
#include "../constants/project_keys.hpp"
#include "project_writer.hpp"

#include <QString>

namespace noteahead {

void writeApplicationAttributes(ProjectWriter & writer)
{
    writer.writeAttribute(Constants::NahdXml::xmlKeyApplicationName(), Constants::applicationName());
    writer.writeAttribute(Constants::NahdXml::xmlKeyApplicationVersion(), Constants::applicationVersion());
    if (const auto commit = Constants::applicationCommit(); commit.has_value()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeyApplicationCommit(), *commit);
        if (Constants::applicationCommitDirty()) {
            writer.writeAttribute(Constants::NahdXml::xmlKeyApplicationCommitDirty(), "true");
        }
    }
}

} // namespace noteahead
