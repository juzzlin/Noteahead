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

#include "recording_files_model_test.hpp"

#include "../../application/models/recording_files_model.hpp"
#include "../../application/service/audio_clip_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/sampler/sampler_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <sndfile.h>

namespace noteahead {

namespace {

const QString bass { "song.nahd_Bass_20261223_132451_14.1.0-2f3159af.wav" };
const QString mix { "song.nahd_Track_1_Track_2_20261102_115543.wav" };
const QString keys { "song.nahd_Keys_20261223_140000_14.1.0_2.wav" };

struct Fixture
{
    std::shared_ptr<EditorService> editorService { std::make_shared<EditorService>(std::make_shared<SelectionService>(), std::make_shared<SettingsService>(),
                                                                                   std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>()) };
    std::shared_ptr<DeviceService> deviceService { std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>()) };
    AudioClipService clipService { editorService };
    RecordingFilesModel model { editorService, deviceService, nullptr };
    QTemporaryDir directory;
    QStringList trashed;

    Fixture()
    {
        model.setTrash([this](const QString & filePath) {
            trashed << QFileInfo { filePath }.fileName();
            return QFile::remove(filePath);
        });
        for (auto && name : { bass, mix, keys }) {
            write(name);
        }
        editorService->saveAs(directory.filePath("song.nahd"));
    }

    QString write(const QString & name)
    {
        const auto filePath = directory.filePath(name);
        SndFileReader writer;
        AudioFileReader::Info info {};
        info.samplerate = 48000;
        info.channels = 1;
        info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_24;
        writer.open(filePath.toStdString(), AudioFileReader::Mode::Write, info);
        writer.writeFloat(std::vector<float>(4800, 0.5f));
        writer.close();
        return filePath;
    }

    QStringList listed() const
    {
        QStringList names;
        for (int row = 0; row < model.rowCount(); row++) {
            names << text(row, RecordingFilesModel::Role::FileName);
        }
        names.sort();
        return names;
    }

    QString text(int row, RecordingFilesModel::Role role) const
    {
        return model.data(model.index(row), static_cast<int>(role)).toString();
    }

    void select(const QString & name)
    {
        for (int row = 0; row < model.rowCount(); row++) {
            if (text(row, RecordingFilesModel::Role::FileName) == name) {
                model.setSelected(row, true);
            }
        }
    }
};

} // namespace

void RecordingFilesModelTest::test_refresh_shouldListOnlyRecordingsOfTheProject()
{
    Fixture f;
    f.write("song.wav");
    f.write("song.nahd_notes.wav");
    f.write("kick.wav");
    f.write("song2.nahd_Bass_20261223_132451_14.1.0.wav");
    f.write("songXnahd_Bass_20261223_132451_14.1.0.wav");
    f.model.refresh();
    QCOMPARE(f.listed(), (QStringList { bass, keys, mix }));
    QCOMPARE(f.model.selectedCount(), 0);
}

void RecordingFilesModelTest::test_refresh_usedFiles_shouldBeLeftOut()
{
    Fixture f;
    QVERIFY(f.clipService.addAudioClip({ 0, 0, 0 }, 0, f.directory.filePath(bass)));
    const auto sampler = std::make_shared<SamplerDevice>("Sampler");
    f.deviceService->addDevice(0, sampler);
    sampler->loadSample(60, f.directory.filePath(keys).toStdString());
    f.model.refresh();
    QCOMPARE(f.listed(), QStringList { mix });
}

void RecordingFilesModelTest::test_refresh_audioInTheProject_shouldBeListedAsSuch()
{
    Fixture f;
    QVERIFY(f.clipService.addAudioClip({ 0, 0, 0 }, 0, f.directory.filePath(bass)));
    const auto project = f.directory.filePath("song.nahd");
    f.editorService->saveAs(project);
    f.editorService->load(project);
    f.model.refresh();
    QCOMPARE(f.listed(), (QStringList { bass, keys, mix }));
    for (int row = 0; row < f.model.rowCount(); row++) {
        const bool isBass = f.text(row, RecordingFilesModel::Role::FileName) == bass;
        QCOMPARE(f.text(row, RecordingFilesModel::Role::Details).endsWith("saved in the project"), isBass);
    }

    // And the clip is whole without the file
    f.select(bass);
    f.model.moveSelectedToTrash();
    QCOMPARE(f.trashed, QStringList { bass });
    f.editorService->load(project);
    QVERIFY(QFile::exists(QString::fromStdString(f.editorService->audioClips({ 0, 0, 0 }).at(0).filePath)));
}

void RecordingFilesModelTest::test_moveSelectedToTrash_shouldMoveOnlyTheSelected()
{
    Fixture f;
    f.model.refresh();
    f.model.moveSelectedToTrash();
    QVERIFY(f.trashed.isEmpty());

    f.select(mix);
    QCOMPARE(f.model.selectedCount(), 1);
    f.model.moveSelectedToTrash();
    QCOMPARE(f.trashed, QStringList { mix });
    QCOMPARE(f.listed(), (QStringList { bass, keys }));
    QCOMPARE(f.model.selectedCount(), 0);

    f.model.setAllSelected(true);
    QCOMPARE(f.model.selectedCount(), 2);
}

void RecordingFilesModelTest::test_moveSelectedToTrash_takenIntoUse_shouldLeaveTheFile()
{
    Fixture f;
    f.model.refresh();
    f.model.setAllSelected(true);
    QVERIFY(f.clipService.addAudioClip({ 0, 0, 0 }, 0, f.directory.filePath(bass)));
    f.model.moveSelectedToTrash();
    QVERIFY(!f.trashed.contains(bass));
    QVERIFY(QFile::exists(f.directory.filePath(bass)));
}

void RecordingFilesModelTest::test_moveSelectedToTrash_failing_shouldKeepTheFileAndTell()
{
    Fixture f;
    f.model.setTrash([](const QString &) { return false; });
    QSignalSpy errorSpy { &f.model, &RecordingFilesModel::errorTextRequested };
    f.model.refresh();
    f.select(bass);
    f.model.moveSelectedToTrash();
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(errorSpy.at(0).at(0).toString().contains(bass));
    QVERIFY(QFile::exists(f.directory.filePath(bass)));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(recording_files_model_test, noteahead::RecordingFilesModelTest)
