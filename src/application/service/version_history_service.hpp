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

#ifndef VERSION_HISTORY_SERVICE_HPP
#define VERSION_HISTORY_SERVICE_HPP

#include "song_diff.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <functional>
#include <memory>

namespace noteahead {

class GitRepository;
class SettingsService;

//! The versions of the song's file, kept as commits in the Git repository the file is in.
//!
//! Commits the song alone, never anything else in the repository, with a message that says what
//! changed since the last version (see SongDiff). Saving commits too, when the user leaves that on.
//! Lists the song's versions with what each changed, and loads one, in place of the song or as an
//! unnamed copy.
class VersionHistoryService : public QObject
{
    Q_OBJECT

    //! Whether there is a git to keep the history with.
    Q_PROPERTY(bool available READ available CONSTANT)
    //! Whether the song has a file of its own, the one its versions are of.
    Q_PROPERTY(bool hasFile READ hasFile NOTIFY stateChanged)
    //! Whether the song's file is in a Git repository.
    Q_PROPERTY(bool inRepository READ inRepository NOTIFY stateChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY stateChanged)

public:
    //! What the service needs of the song being edited, so that tests can stand in for the editor.
    struct Song
    {
        std::function<QString()> fileName;
        std::function<bool()> isModified;
        //! The song as it would be saved now
        std::function<QString()> toXml;
        std::function<void()> save;
        std::function<void(QString xml)> loadVersion;
        std::function<void(QString xml, QString loadedMessage)> loadUnnamed;
    };

    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using GitRepositoryS = std::shared_ptr<GitRepository>;

    VersionHistoryService(Song song, SettingsServiceS settingsService, GitRepositoryS gitRepository, SongDiff songDiff, QObject * parent = nullptr);
    ~VersionHistoryService() override;

    bool available() const;
    bool hasFile() const;
    bool inRepository() const;
    QString fileName() const;

    //! Looks again at where the song's file is.
    Q_INVOKABLE void refresh();

    //! What has changed since the last version, the song as it is now included, unsaved or not.
    Q_INVOKABLE QStringList pendingChanges() const;
    //! A commit message for the pending changes.
    Q_INVOKABLE QString suggestedMessage() const;
    //! Saves the song if it is modified and commits it with @p message, starting a repository in its
    //! folder if it is in none. True when there is a new version.
    Q_INVOKABLE bool commitVersion(QString message);

    //! The song's versions, the latest first, as maps of hash, shortHash, date, author, subject and
    //! body.
    Q_INVOKABLE QVariantList history() const;
    //! What the version @p hash changed since the one before it.
    Q_INVOKABLE QStringList changesIn(QString hash) const;
    //! Loads the version @p hash in place of the song, which stays modified until saved.
    Q_INVOKABLE void restore(QString hash);
    //! Loads the version @p hash as an unnamed song.
    Q_INVOKABLE void openAsCopy(QString hash);

    //! Commits the song just saved to @p fileName, if the user wants that and it is in a repository.
    void onProjectSaved(QString fileName);

signals:
    void stateChanged();
    //! A version was added
    void historyChanged();
    void statusTextRequested(QString message);

private:
    //! The message for the change from the last version to @p xml
    QString messageFor(const QString & xml) const;
    bool commitFile(const QString & message);

    Song m_song;
    SettingsServiceS m_settingsService;
    GitRepositoryS m_gitRepository;
    SongDiff m_songDiff;

    bool m_inRepository { false };
    QString m_fileName;
    //! Set while the save of an explicit commit is under way, so that it does not commit as well
    bool m_committing { false };
};

} // namespace noteahead

#endif // VERSION_HISTORY_SERVICE_HPP
