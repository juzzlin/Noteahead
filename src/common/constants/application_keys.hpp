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

#ifndef APPLICATION_KEYS_HPP
#define APPLICATION_KEYS_HPP

#include <chrono>
#include <optional>

#include <QString>

namespace noteahead::Constants {

QString applicationName();

//! Resource path of the example song embedded in the binary.
QString exampleSongPath();
//! Resource path of the song template @p name embedded in the binary, e.g. "Template-EDM".
QString templatePath(QString name);
QString applicationVersion();
//! The Git commit this build was made from, in full, if the build could find it out
std::optional<QString> applicationCommit();
//! Whether this build had uncommitted changes on top of applicationCommit()
bool applicationCommitDirty();
//! The version with the build's commit, e.g. "13.0.0-e39e56a2". See versionWithCommit().
QString applicationVersionWithCommit();
//! @p version with the short hash of @p commit and, if @p dirty, a "-dirty" flag: "13.0.0-e39e56a2-dirty".
//! Just @p version when the commit is unknown.
QString versionWithCommit(const QString & version, const std::optional<QString> & commit, bool dirty);

QString copyright();

QString license();

QString fileFormatVersion();
QString fileFormatExtension();
QString deviceSettingsExtension();
//! Extension of a single exported rack effect.
QString effectSettingsExtension();
//! Extension of a whole exported effect rack. Kept apart from a single effect's so that the two
//! kinds of file cannot be handed to each other's importer, which would silently do nothing.
QString effectRackSettingsExtension();
//! Extension of a single user preset: a device's or effect's parameters under a name of the
//! user's own. Kept apart from the settings extensions above, which carry a whole device or
//! effect rather than only what a preset is allowed to write.
QString presetFileExtension();
QString midiFileExtension();

QString qSettingsCompanyName();
QString qSettingSoftwareName();
QString webSiteUrl();

//! Where the version check asks for the latest release: GitHub's API, which answers in JSON and
//! leaves drafts and pre-releases out.
QString latestReleaseApiUrl();
//! The release's page, for the user to go to.
QString releasePageUrl(QString version);

//! How long a version check is good for: at most one request a day, however often the
//! application is started.
constexpr std::chrono::hours versionCheckInterval()
{
    return std::chrono::hours { 24 };
}

//! The startup check waits this long, so that it never competes with loading the project.
constexpr std::chrono::seconds versionCheckStartupDelay()
{
    return std::chrono::seconds { 5 };
}

constexpr const char * smokeTestOption()
{
    return "--smoke-test";
}

//! Renders a project without the UI and exits; see CommandLineRenderService.
constexpr const char * renderOption()
{
    return "--render";
}

//! How long --smoke-test keeps the UI running before it quits.
constexpr std::chrono::seconds smokeTestDuration()
{
    return std::chrono::seconds { 3 };
}

constexpr std::chrono::seconds versionCheckTimeout()
{
    return std::chrono::seconds { 10 };
}

//! Directory holding the user's own presets, under the application's configuration directory. One
//! subdirectory per device or effect type, so that no type can ever be offered another's presets.
QString userPresetDirectoryName();
QString magicMasterProfileDirectoryName();

//! Appended to a user preset's name in a preset dropdown. The user's own patches sit in the same
//! numbering as the factory ones, so this is what tells the two apart.
QString userPresetMarker();

} // namespace noteahead::Constants

#endif // APPLICATION_KEYS_HPP
