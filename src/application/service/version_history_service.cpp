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

#include "version_history_service.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../infra/vcs/git_repository.hpp"
#include "settings_service.hpp"

#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QVariantMap>

namespace noteahead {

namespace {

const auto TAG = "VersionHistoryService";

//! More than anyone scrolls through, few enough to list at once
constexpr int MaxVersions = 1000;

QString shortHash(const QString & hash)
{
    return hash.left(8);
}

} // namespace

VersionHistoryService::VersionHistoryService(Song song, SettingsServiceS settingsService, GitRepositoryS gitRepository, SongDiff songDiff, QObject * parent)
  : QObject { parent }
  , m_song { std::move(song) }
  , m_settingsService { std::move(settingsService) }
  , m_gitRepository { std::move(gitRepository) }
  , m_songDiff { std::move(songDiff) }
{
}

VersionHistoryService::~VersionHistoryService() = default;

bool VersionHistoryService::available() const
{
    return m_gitRepository && m_gitRepository->isAvailable();
}

bool VersionHistoryService::hasFile() const
{
    return !m_fileName.isEmpty();
}

bool VersionHistoryService::inRepository() const
{
    return m_inRepository;
}

QString VersionHistoryService::fileName() const
{
    return m_fileName;
}

void VersionHistoryService::refresh()
{
    const auto fileName = m_song.fileName ? m_song.fileName() : QString {};
    m_fileName = !fileName.isEmpty() && QFile::exists(fileName) ? fileName : QString {};
    m_inRepository = available() && hasFile() && m_gitRepository->isInRepository(m_fileName);
    emit stateChanged();
}

QStringList VersionHistoryService::pendingChanges() const
{
    if (!hasFile() || !m_song.toXml) {
        return {};
    }
    if (const auto head = m_inRepository ? m_gitRepository->fileAt(m_fileName, "HEAD") : std::nullopt; head) {
        return m_songDiff.changes(QString::fromUtf8(*head), m_song.toXml());
    }
    return { SongDiff::tr("Add the song") };
}

QString VersionHistoryService::messageFor(const QString & xml) const
{
    if (const auto head = m_inRepository ? m_gitRepository->fileAt(m_fileName, "HEAD") : std::nullopt; head) {
        return SongDiff::commitMessage(m_songDiff.changes(QString::fromUtf8(*head), xml));
    }
    return tr("Add %1").arg(QFileInfo { m_fileName }.completeBaseName());
}

QString VersionHistoryService::suggestedMessage() const
{
    return hasFile() && m_song.toXml ? messageFor(m_song.toXml()) : QString {};
}

bool VersionHistoryService::commitVersion(QString message)
{
    refresh();
    if (!available() || !hasFile()) {
        return false;
    }
    if (!m_inRepository) {
        if (const auto result = m_gitRepository->init(m_fileName); !result.ok) {
            emit statusTextRequested(tr("Could not start a version history: %1").arg(result.error));
            return false;
        }
        refresh();
    }
    if (m_song.isModified && m_song.isModified() && m_song.save) {
        m_committing = true;
        m_song.save();
        m_committing = false;
    }
    if (!m_gitRepository->hasChanges(m_fileName)) {
        emit statusTextRequested(tr("No changes since the last version"));
        return false;
    }
    return commitFile(message.trimmed().isEmpty() ? suggestedMessage() : message.trimmed());
}

bool VersionHistoryService::commitFile(const QString & message)
{
    const auto result = m_gitRepository->commit(m_fileName, message);
    if (!result.ok) {
        juzzlin::L(TAG).error() << "Commit failed: " << result.error.toStdString();
        emit statusTextRequested(tr("Could not commit the song: %1").arg(result.error));
        return false;
    }
    emit statusTextRequested(tr("Committed: %1").arg(message.section('\n', 0, 0)));
    emit historyChanged();
    return true;
}

void VersionHistoryService::onProjectSaved(QString fileName)
{
    Q_UNUSED(fileName)
    refresh();
    if (m_committing || !m_settingsService || !m_settingsService->commitOnSave() || !m_inRepository) {
        return;
    }
    if (!m_gitRepository->hasChanges(m_fileName)) {
        return;
    }
    if (QFile file { m_fileName }; file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        commitFile(messageFor(QString::fromUtf8(file.readAll())));
    }
}

QVariantList VersionHistoryService::history() const
{
    QVariantList versions;
    if (!m_inRepository) {
        return versions;
    }
    const QLocale locale;
    for (auto && commit : m_gitRepository->log(m_fileName, MaxVersions)) {
        versions << QVariantMap {
            { "hash", commit.hash },
            { "shortHash", commit.shortHash },
            { "date", locale.toString(commit.date.toLocalTime(), QLocale::ShortFormat) },
            { "author", commit.author },
            { "subject", commit.subject },
            { "body", commit.body },
        };
    }
    return versions;
}

QStringList VersionHistoryService::changesIn(QString hash) const
{
    if (!m_inRepository) {
        return {};
    }
    const auto version = m_gitRepository->fileAt(m_fileName, hash);
    if (!version) {
        return {};
    }
    const auto previous = m_gitRepository->fileAt(m_fileName, hash + '^');
    if (!previous) {
        return { SongDiff::tr("Add the song") };
    }
    if (const auto changes = m_songDiff.changes(QString::fromUtf8(*previous), QString::fromUtf8(*version)); !changes.isEmpty()) {
        return changes;
    }
    return { tr("No changes to the song") };
}

void VersionHistoryService::restore(QString hash)
{
    if (const auto version = m_inRepository ? m_gitRepository->fileAt(m_fileName, hash) : std::nullopt; version && m_song.loadVersion) {
        m_song.loadVersion(QString::fromUtf8(*version));
        emit statusTextRequested(tr("Restored version %1. Save to keep it.").arg(shortHash(hash)));
    }
}

void VersionHistoryService::openAsCopy(QString hash)
{
    if (const auto version = m_inRepository ? m_gitRepository->fileAt(m_fileName, hash) : std::nullopt; version && m_song.loadUnnamed) {
        m_song.loadUnnamed(QString::fromUtf8(*version), tr("Opened version %1 as a copy").arg(shortHash(hash)));
        refresh();
    }
}

} // namespace noteahead
