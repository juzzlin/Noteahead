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

#include "application_keys.hpp"

#include "../git_revision.hpp"

namespace noteahead::Constants {

QString applicationName()
{
    return "Noteahead";
}

QString exampleSongPath()
{
    return ":/examples/Example.nahd";
}

QString templatePath(QString name)
{
    return ":/templates/" + name + ".nahd";
}

QString applicationVersion()
{
    return VERSION;
}

std::optional<QString> applicationCommit()
{
    if (const QString commit = GitRevision::commit(); !commit.isEmpty()) {
        return commit;
    }
    return {};
}

bool applicationCommitDirty()
{
    return applicationCommit().has_value() && GitRevision::isDirty();
}

QString applicationVersionWithCommit()
{
    return versionWithCommit(applicationVersion(), applicationCommit(), applicationCommitDirty());
}

QString versionWithCommit(const QString & version, const std::optional<QString> & commit, bool dirty)
{
    // The length git log --oneline shows, and enough to find the commit again
    constexpr qsizetype shortHashLength = 8;
    if (!commit.has_value() || commit->isEmpty()) {
        return version;
    }
    return version + "-" + commit->left(shortHashLength) + (dirty ? "-dirty" : "");
}

QString copyright()
{
    return "Copyright (c) 2020-2026 Jussi Lind <jussi.lind@iki.fi>";
}

QString license()
{
    return "The GNU General Public License v3.0";
}

QString fileFormatVersion()
{
    return "1.0";
}

QString fileFormatExtension()
{
    return ".nahd";
}

QString deviceSettingsExtension()
{
    return ".nahddev";
}

QString effectSettingsExtension()
{
    return ".nahdeff";
}

QString effectRackSettingsExtension()
{
    return ".nahdrack";
}

QString presetFileExtension()
{
    return ".nahdpre";
}

QString midiFileExtension()
{
    return ".mid";
}

QString qSettingsCompanyName()
{
    return applicationName();
}

QString qSettingSoftwareName()
{
    return applicationName();
}

QString webSiteUrl()
{
    return "https://juzzlin.github.io/Noteahead";
}

QString latestReleaseApiUrl()
{
    return "https://api.github.com/repos/juzzlin/Noteahead/releases/latest";
}

QString releasePageUrl(QString version)
{
    return "https://github.com/juzzlin/Noteahead/releases/tag/" + version;
}

QString userPresetDirectoryName()
{
    return "presets";
}

QString magicMasterProfileDirectoryName()
{
    return "magic_master_profiles";
}

QString userPresetMarker()
{
    return " *";
}

} // namespace noteahead::Constants
