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

#include "git_repository.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace noteahead {

namespace {

const auto TAG = "GitRepository";

//! Long enough for a commit hook, short enough not to hang the editor on one that waits for input
constexpr int TimeoutMs = 30000;

const auto FieldSeparator = QChar { 0x1f };
const auto RecordSeparator = QChar { 0x1e };

//! The file as git sees it from its own folder, which is where git runs
QString fileName(const QString & filePath)
{
    return QFileInfo { filePath }.fileName();
}

} // namespace

GitRepository::GitRepository(QString executable)
  : m_executable { executable.isEmpty() ? QStandardPaths::findExecutable("git") : std::move(executable) }
{
}

GitRepository::~GitRepository() = default;

bool GitRepository::isAvailable() const
{
    return !m_executable.isEmpty();
}

GitRepository::Output GitRepository::run(const QString & filePath, const QStringList & arguments, const QByteArray & input) const
{
    if (!isAvailable()) {
        return { false, {}, "git not found" };
    }

    QProcess process;
    process.setWorkingDirectory(QFileInfo { filePath }.absolutePath());
    auto environment = QProcessEnvironment::systemEnvironment();
    // Never wait on a prompt nobody sees, and keep the output in the form parsed here
    environment.insert("GIT_TERMINAL_PROMPT", "0");
    environment.insert("LC_ALL", "C");
    process.setProcessEnvironment(environment);
    process.start(m_executable, QStringList { "-c", "core.quotepath=off" } + arguments);
    if (!process.waitForStarted(TimeoutMs)) {
        return { false, {}, process.errorString() };
    }
    if (!input.isEmpty()) {
        process.write(input);
    }
    process.closeWriteChannel();
    if (!process.waitForFinished(TimeoutMs)) {
        process.kill();
        process.waitForFinished();
        return { false, {}, "git timed out" };
    }
    const auto ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    const auto standardOutput = process.readAllStandardOutput();
    // Some failures, such as a commit with nothing in it, are told on the standard output
    auto error = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (!ok && error.isEmpty()) {
        error = QString::fromUtf8(standardOutput).trimmed();
    }
    if (!ok) {
        juzzlin::L(TAG).debug() << "git " << arguments.join(' ').toStdString() << ": " << error.toStdString();
    }
    return { ok, standardOutput, error };
}

bool GitRepository::isInRepository(const QString & filePath) const
{
    const auto output = run(filePath, { "rev-parse", "--is-inside-work-tree" });
    return output.ok && output.standardOutput.trimmed() == "true";
}

GitRepository::Result GitRepository::init(const QString & filePath) const
{
    const auto output = run(filePath, { "init" });
    return { output.ok, output.error };
}

bool GitRepository::hasChanges(const QString & filePath) const
{
    const auto output = run(filePath, { "status", "--porcelain", "--", fileName(filePath) });
    return output.ok && !output.standardOutput.trimmed().isEmpty();
}

std::optional<QByteArray> GitRepository::fileAt(const QString & filePath, const QString & revision) const
{
    // ./ makes the path relative to the folder git runs in, not to the root of the repository
    if (const auto output = run(filePath, { "show", revision + ":./" + fileName(filePath) }); output.ok) {
        return output.standardOutput;
    }
    return {};
}

std::vector<GitRepository::Commit> GitRepository::log(const QString & filePath, int maxCount) const
{
    const auto format = QString { "--format=%H%x1f%h%x1f%aI%x1f%an%x1f%s%x1f%b%x1e" };
    const auto output = run(filePath, { "log", "--follow", format, "-n", QString::number(maxCount), "--", fileName(filePath) });
    std::vector<Commit> commits;
    if (!output.ok) {
        return commits;
    }
    for (auto && record : QString::fromUtf8(output.standardOutput).split(RecordSeparator, Qt::SkipEmptyParts)) {
        const auto fields = record.trimmed().split(FieldSeparator);
        if (fields.size() >= 6) {
            commits.push_back({ fields.at(0), fields.at(1), QDateTime::fromString(fields.at(2), Qt::ISODate), fields.at(3), fields.at(4), fields.at(5).trimmed() });
        }
    }
    return commits;
}

GitRepository::Result GitRepository::commit(const QString & filePath, const QString & message) const
{
    const auto name = fileName(filePath);
    if (const auto added = run(filePath, { "add", "--", name }); !added.ok) {
        return { false, added.error };
    }
    // With a path, commit takes that file alone and leaves whatever else is staged as it is
    const auto output = run(filePath, { "commit", "--file=-", "--", name }, message.toUtf8());
    return { output.ok, output.error };
}

} // namespace noteahead
