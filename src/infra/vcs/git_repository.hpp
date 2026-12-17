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

#ifndef GIT_REPOSITORY_HPP
#define GIT_REPOSITORY_HPP

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace noteahead {

//! The history of one file in the Git repository it is in, through the git command line.
//!
//! Every call names the file and touches nothing else in the repository: a commit commits that file
//! alone, whatever else is staged or changed. Runs git in the file's folder, so the repository is
//! whichever one that folder belongs to.
class GitRepository
{
public:
    struct Commit
    {
        QString hash;
        QString shortHash;
        QDateTime date;
        QString author;
        QString subject;
        QString body;
    };

    //! What a command did: whether it succeeded and, if not, what git said.
    struct Result
    {
        bool ok = false;
        QString error;
    };

    //! Uses @p executable, or the git found on the path when empty.
    explicit GitRepository(QString executable = {});
    virtual ~GitRepository();

    //! Whether there is a git to run.
    virtual bool isAvailable() const;
    //! Whether @p filePath is inside a work tree.
    virtual bool isInRepository(const QString & filePath) const;
    //! Starts a repository in the folder of @p filePath.
    virtual Result init(const QString & filePath) const;
    //! Whether @p filePath differs from its last commit, or has none.
    virtual bool hasChanges(const QString & filePath) const;
    //! The contents of @p filePath at @p revision, or nothing if it did not exist there.
    virtual std::optional<QByteArray> fileAt(const QString & filePath, const QString & revision) const;
    //! The commits of @p filePath, the latest first, following renames.
    virtual std::vector<Commit> log(const QString & filePath, int maxCount) const;
    //! Commits @p filePath alone, with @p message.
    virtual Result commit(const QString & filePath, const QString & message) const;

private:
    struct Output
    {
        bool ok = false;
        QByteArray standardOutput;
        QString error;
    };

    Output run(const QString & filePath, const QStringList & arguments, const QByteArray & input = {}) const;

    QString m_executable;
};

} // namespace noteahead

#endif // GIT_REPOSITORY_HPP
