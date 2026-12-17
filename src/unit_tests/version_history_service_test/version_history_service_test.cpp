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

#include "version_history_service_test.hpp"

#include "../../application/service/settings_service.hpp"
#include "../../application/service/version_history_service.hpp"
#include "../../infra/vcs/git_repository.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <memory>

namespace noteahead {

namespace {

//! Leaves the user's own settings alone
class FakeSettingsService : public SettingsService
{
public:
    bool commitOnSave() const override
    {
        return m_commitOnSave;
    }

    void setCommitOnSave(bool enabled) override
    {
        m_commitOnSave = enabled;
    }

private:
    bool m_commitOnSave = true;
};

QString songXml(int beatsPerMinute)
{
    return QString { R"(<?xml version="1.0"?>
<Project fileFormatVersion="1.0">
 <Song beatsPerMinute="%1" linesPerBeat="4"/>
</Project>
)" }
      .arg(beatsPerMinute);
}

void writeFile(const QString & path, const QString & content)
{
    QFile file { path };
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
    file.write(content.toUtf8());
}

QString git(const QString & directory, const QStringList & arguments)
{
    QProcess process;
    process.setWorkingDirectory(directory);
    process.start("git", arguments);
    process.waitForFinished();
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}

//! A song in a folder of its own, standing in for the editor
struct Fixture
{
    Fixture(bool hasFile = true)
    {
        path = QDir { directory.path() }.filePath("Song.nahd");
        // Never find a repository the temporary folder happens to be in
        qputenv("GIT_CEILING_DIRECTORIES", QFileInfo { directory.path() }.absolutePath().toUtf8());
        if (hasFile) {
            writeFile(path, content);
        }

        VersionHistoryService::Song song;
        song.fileName = [this, hasFile]() { return hasFile ? path : QString {}; };
        song.isModified = [this]() { return modified; };
        song.toXml = [this]() { return content; };
        song.save = [this]() {
            writeFile(path, content);
            modified = false;
            saves++;
            service->onProjectSaved(path);
        };
        song.loadVersion = [this](QString xml) { loadedVersion = xml; };
        song.loadUnnamed = [this](QString xml, QString) { loadedCopy = xml; };
        service = std::make_unique<VersionHistoryService>(song, settings, std::make_shared<GitRepository>(), SongDiff {});
        service->refresh();
    }

    //! The song edited and saved, as the editor does it
    void save(int beatsPerMinute)
    {
        content = songXml(beatsPerMinute);
        writeFile(path, content);
        service->onProjectSaved(path);
    }

    QTemporaryDir directory;
    QString path;
    QString content = songXml(120);
    bool modified = false;
    int saves = 0;
    QString loadedVersion;
    QString loadedCopy;
    std::shared_ptr<FakeSettingsService> settings = std::make_shared<FakeSettingsService>();
    std::unique_ptr<VersionHistoryService> service;
};

} // namespace

void VersionHistoryServiceTest::initTestCase()
{
    if (!GitRepository {}.isAvailable()) {
        QSKIP("git not found");
    }
    // Commit as nobody in particular, whatever the machine's own configuration says
    qputenv("GIT_CONFIG_GLOBAL", "/dev/null");
    qputenv("GIT_CONFIG_NOSYSTEM", "1");
    qputenv("GIT_AUTHOR_NAME", "Test");
    qputenv("GIT_AUTHOR_EMAIL", "test@example.com");
    qputenv("GIT_COMMITTER_NAME", "Test");
    qputenv("GIT_COMMITTER_EMAIL", "test@example.com");
}

void VersionHistoryServiceTest::test_refresh_unsavedSong_shouldHaveNoFile()
{
    Fixture fixture { false };

    QVERIFY(!fixture.service->hasFile());
    QVERIFY(!fixture.service->commitVersion("Nothing to commit"));
}

void VersionHistoryServiceTest::test_commitVersion_notInRepository_shouldStartOneAndCommit()
{
    Fixture fixture;
    QVERIFY(!fixture.service->inRepository());
    QCOMPARE(fixture.service->suggestedMessage(), QString { "Add Song" });

    QVERIFY(fixture.service->commitVersion("First version"));

    QVERIFY(fixture.service->inRepository());
    const auto history = fixture.service->history();
    QCOMPARE(history.size(), 1);
    QCOMPARE(history.first().toMap()["subject"].toString(), QString { "First version" });
}

void VersionHistoryServiceTest::test_commitVersion_modifiedSong_shouldSaveFirstAndNotCommitTwice()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    fixture.content = songXml(124);
    fixture.modified = true;

    QVERIFY(fixture.service->commitVersion("Faster"));

    QCOMPARE(fixture.saves, 1);
    const auto history = fixture.service->history();
    QCOMPARE(history.size(), 2);
    QCOMPARE(history.first().toMap()["subject"].toString(), QString { "Faster" });
}

void VersionHistoryServiceTest::test_commitVersion_noChanges_shouldNotCommit()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));

    QVERIFY(!fixture.service->commitVersion("Again"));

    QCOMPARE(fixture.service->history().size(), 1);
}

void VersionHistoryServiceTest::test_commitVersion_otherFiles_shouldCommitTheSongAlone()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    const auto other = QDir { fixture.directory.path() }.filePath("Render.wav");
    writeFile(other, "audio");
    git(fixture.directory.path(), { "add", "Render.wav" });
    fixture.save(124);

    QCOMPARE(git(fixture.directory.path(), { "show", "--name-only", "--format=", "HEAD" }), QString { "Song.nahd" });
    QCOMPARE(git(fixture.directory.path(), { "diff", "--cached", "--name-only" }), QString { "Render.wav" });
}

void VersionHistoryServiceTest::test_onProjectSaved_settingOn_shouldCommitWithGeneratedMessage()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    QSignalSpy historySpy { fixture.service.get(), &VersionHistoryService::historyChanged };

    fixture.save(124);

    QCOMPARE(historySpy.count(), 1);
    QCOMPARE(fixture.service->history().first().toMap()["subject"].toString(), QString { "Tempo 120 → 124 BPM" });
}

void VersionHistoryServiceTest::test_onProjectSaved_settingOff_shouldNotCommit()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    fixture.settings->setCommitOnSave(false);

    fixture.save(124);

    QCOMPARE(fixture.service->history().size(), 1);
}

void VersionHistoryServiceTest::test_onProjectSaved_notInRepository_shouldNotStartOne()
{
    Fixture fixture;

    fixture.save(124);

    QVERIFY(!fixture.service->inRepository());
    QVERIFY(!QFileInfo::exists(QDir { fixture.directory.path() }.filePath(".git")));
}

void VersionHistoryServiceTest::test_pendingChanges_shouldCompareTheSongWithTheLastVersion()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    QVERIFY(fixture.service->pendingChanges().isEmpty());

    fixture.content = songXml(124);

    QCOMPARE(fixture.service->pendingChanges(), QStringList { "Tempo 120 → 124 BPM" });
    QCOMPARE(fixture.service->suggestedMessage(), QString { "Tempo 120 → 124 BPM" });
}

void VersionHistoryServiceTest::test_changesIn_shouldCompareWithThePreviousVersion()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    fixture.save(124);
    const auto history = fixture.service->history();
    QCOMPARE(history.size(), 2);

    QCOMPARE(fixture.service->changesIn(history.at(0).toMap()["hash"].toString()), QStringList { "Tempo 120 → 124 BPM" });
    QCOMPARE(fixture.service->changesIn(history.at(1).toMap()["hash"].toString()), QStringList { "Add the song" });
}

void VersionHistoryServiceTest::test_restore_shouldLoadTheVersion()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    fixture.save(124);
    const auto first = fixture.service->history().at(1).toMap()["hash"].toString();

    fixture.service->restore(first);

    QCOMPARE(fixture.loadedVersion, songXml(120));
}

void VersionHistoryServiceTest::test_openAsCopy_shouldLoadTheVersionUnnamed()
{
    Fixture fixture;
    QVERIFY(fixture.service->commitVersion("First version"));
    fixture.save(124);
    const auto first = fixture.service->history().at(1).toMap()["hash"].toString();

    fixture.service->openAsCopy(first);

    QCOMPARE(fixture.loadedCopy, songXml(120));
    QVERIFY(fixture.loadedVersion.isEmpty());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(version_history_service_test, noteahead::VersionHistoryServiceTest)
