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

#ifndef MAGIC_MASTER_PROFILE_LIBRARY_HPP
#define MAGIC_MASTER_PROFILE_LIBRARY_HPP

#include "../../../domain/effects/master_profile.hpp"

#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

namespace noteahead {

//! Persists learned MasterProfile files on disk and decodes local audio files (WAV, FLAC, MP3, OGG, AIFF) for learning.
class MagicMasterProfileLibrary
{
public:
    explicit MagicMasterProfileLibrary(QString rootDirectory = {});

    QString rootDirectory() const;
    QString profileFilePath(const QString & name) const;

    QStringList listProfileNames() const;
    std::optional<MasterProfile> loadProfile(const QString & name) const;
    bool saveProfile(const MasterProfile & profile) const;
    bool renameProfile(const QString & oldName, const QString & newName) const;
    bool deleteProfile(const QString & name) const;

    static QStringList supportedExtensions();
    static QStringList scanFolderForAudioFiles(const QString & folderPath);
    static MasterProfile learnFromFiles(
      const QString & profileName,
      const QStringList & filePaths,
      const std::function<void(int done, int total, const QString & currentFile)> & onProgress = {});

private:
    QString findProfilePath(const QString & name) const;

    QString m_rootDirectory;
};

} // namespace noteahead

#endif // MAGIC_MASTER_PROFILE_LIBRARY_HPP
