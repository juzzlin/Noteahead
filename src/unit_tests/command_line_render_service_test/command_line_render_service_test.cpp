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

#include "command_line_render_service_test.hpp"

#include "../../application/service/automation_service.hpp"
#include "../../application/service/command_line_render_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/render_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../domain/devices/device_factory.hpp"
#include "../../domain/effects/effect_factory.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/kick_808/kick_808_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <cmath>
#include <memory>
#include <sndfile.h>
#include <vector>

namespace noteahead {

//! The services a project needs to load, save and render, connected the way Application does it.
struct Services
{
    Services()
    {
        editorService->setMixerService(mixerService);
        QObject::connect(editorService.get(), &EditorService::aboutToChangeSong, mixerService.get(), &MixerService::clear);
        QObject::connect(editorService.get(), &EditorService::aboutToChangeSong, deviceService.get(), &DeviceService::reset);
        QObject::connect(editorService.get(), &EditorService::devicesSerializationRequested, deviceService.get(), &DeviceService::serializeToXml);
        QObject::connect(editorService.get(), &EditorService::devicesDeserializationRequested, deviceService.get(), &DeviceService::deserializeFromXml);
        QObject::connect(editorService.get(), &EditorService::mixerSerializationRequested, mixerService.get(), &MixerService::serializeToXml);
        QObject::connect(editorService.get(), &EditorService::mixerDeserializationRequested, mixerService.get(), &MixerService::deserializeFromXml);
        QObject::connect(editorService.get(), &EditorService::automationSerializationRequested, automationService.get(), &AutomationService::serializeToXml);
        QObject::connect(editorService.get(), &EditorService::automationDeserializationRequested, automationService.get(), &AutomationService::deserializeFromXml);
        QObject::connect(mixerService.get(), &MixerService::trackIndicesRequested, mixerService.get(), [this] {
            mixerService->setTrackIndices(editorService->trackIndices());
        });
        QObject::connect(mixerService.get(), &MixerService::columnIndicesOfTrackRequested, mixerService.get(), [this](size_t trackIndex) {
            const auto columnIndices = editorService->columnIndices(trackIndex);
            mixerService->setColumnIndices(trackIndex, { columnIndices.begin(), columnIndices.end() });
        });
    }

    std::shared_ptr<AudioEngine> audioEngine = std::make_shared<AudioEngine>();
    std::shared_ptr<DataService> dataService = std::make_shared<DataService>();
    std::shared_ptr<AutomationService> automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    std::shared_ptr<EditorService> editorService = std::make_shared<EditorService>(std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), automationService, dataService);
    std::shared_ptr<DeviceService> deviceService = std::make_shared<DeviceService>(audioEngine, dataService);
    std::shared_ptr<MixerService> mixerService = std::make_shared<MixerService>();
    std::shared_ptr<SideChainService> sideChainService = std::make_shared<SideChainService>();
    std::shared_ptr<RenderService> renderService = std::make_shared<RenderService>(audioEngine, deviceService, mixerService, editorService, automationService, sideChainService);
    CommandLineRenderService service { editorService, deviceService, renderService };
};

//! A short project of a kick on each of the given tracks, each track playing its own device, saved
//! where the test asks. Track indices without a port play an external MIDI port instead.
static void writeProject(const QString & fileName, const std::vector<QString> & portNames)
{
    Services services;
    auto & editorService = *services.editorService;
    editorService.setCurrentLineCount(8);
    for (size_t track = 0; track < portNames.size(); track++) {
        editorService.setInstrument(track, std::make_shared<Instrument>(portNames.at(track)));
        if (services.deviceService->isInternalDevice(portNames.at(track))) {
            services.deviceService->addDevice(track, DeviceFactory::createDevice(Kick808Device::typeIdString(), "Kick 808"));
        }
        QVERIFY(editorService.requestPosition(0, track, 0, 0, 0));
        QVERIFY(editorService.requestNoteOnAtCurrentPosition(1, 3, 100));
    }
    editorService.song()->metadata().renderSettings().setOversampleFactor(1);
    editorService.saveAs(fileName);
}

static QString internalPort(int number)
{
    return Constants::internalDevicePortPrefix() + " " + QString::number(number);
}

static void waitForFinished(const QSignalSpy & spy)
{
    while (spy.isEmpty()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    }
}

static double peakOf(const QString & fileName)
{
    SF_INFO info {};
    const auto file = sf_open(fileName.toStdString().c_str(), SFM_READ, &info);
    if (!file) {
        return -1.0;
    }
    std::vector<float> samples(static_cast<size_t>(info.frames * info.channels));
    sf_readf_float(file, samples.data(), info.frames);
    sf_close(file);
    double peak = 0.0;
    for (auto && sample : samples) {
        peak = std::max(peak, static_cast<double>(std::fabs(sample)));
    }
    return peak;
}

static QStringList audioFilesIn(const QString & directory)
{
    return QDir { directory }.entryList({ "*.flac", "*.wav" }, QDir::Files, QDir::Name);
}

void CommandLineRenderServiceTest::initTestCase()
{
    DeviceFactory::init();
    EffectFactory::init();
}

void CommandLineRenderServiceTest::test_start_master_shouldRenderToOutputFile()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("song.nahd");
    writeProject(projectFileName, { internalPort(1) });

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    const auto outputFileName = directory.filePath("out.flac");
    services.service.start({ projectFileName, outputFileName, {} });
    waitForFinished(spy);

    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    QVERIFY(spy.at(0).at(1).toString().endsWith("Rendered to " + outputFileName));
    QVERIFY(spy.at(0).at(1).toString().contains("Integrated loudness:"));
    QVERIFY(peakOf(outputFileName) > 0.01);
}

void CommandLineRenderServiceTest::test_start_master_noOutput_shouldUseTheDialogsNameNextToTheProject()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("song.nahd");
    writeProject(projectFileName, { internalPort(1) });

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    services.service.start({ projectFileName, {}, {} });
    waitForFinished(spy);

    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    const auto files = audioFilesIn(directory.path());
    QCOMPARE(files.size(), 1);
    QVERIFY2(files.at(0).startsWith("song.nahd_48k_"), qPrintable(files.at(0)));
    QVERIFY(files.at(0).endsWith(Constants::applicationVersionWithCommit() + ".flac"));
}

void CommandLineRenderServiceTest::test_start_master_wrongSuffix_shouldFailWithoutRendering()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("song.nahd");
    writeProject(projectFileName, { internalPort(1) });

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    services.service.start({ projectFileName, directory.filePath("out.wav"), {} });

    // Refused before anything is rendered, so without waiting
    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(spy.at(0).at(1).toString().contains(".flac"));
    QVERIFY(!services.renderService->isRendering());
    QVERIFY(audioFilesIn(directory.path()).isEmpty());
}

void CommandLineRenderServiceTest::test_start_stems_shouldRenderEveryInternalTrack()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("song.nahd");
    writeProject(projectFileName, { internalPort(1), "External MIDI Port", internalPort(3) });

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    const auto stemsDirectory = directory.filePath("stems/new");
    services.service.start({ projectFileName, {}, stemsDirectory });
    waitForFinished(spy);

    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    const auto files = audioFilesIn(stemsDirectory);
    QCOMPARE(files.size(), 2);
    for (auto && file : files) {
        QVERIFY2(peakOf(QDir { stemsDirectory }.filePath(file)) > 0.01, qPrintable(file));
    }
}

void CommandLineRenderServiceTest::test_start_missingProject_shouldFail()
{
    QTemporaryDir directory;
    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    services.service.start({ directory.filePath("missing.nahd"), {}, {} });

    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(spy.at(0).at(1).toString().contains("missing.nahd"));
}

void CommandLineRenderServiceTest::test_start_corruptProject_shouldFail()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("corrupt.nahd");
    QFile file { projectFileName };
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("<?xml version=\"1.0\"?><Project><Song");
    file.close();

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    services.service.start({ projectFileName, directory.filePath("out.flac"), {} });

    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY2(spy.at(0).at(1).toString().contains("Invalid XML"), qPrintable(spy.at(0).at(1).toString()));
    QVERIFY(!services.renderService->isRendering());
}

void CommandLineRenderServiceTest::test_start_externalMidiOnly_shouldFailWithoutRendering()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("song.nahd");
    writeProject(projectFileName, { "External MIDI Port" });

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    services.service.start({ projectFileName, directory.filePath("out.flac"), {} });

    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(spy.at(0).at(1).toString().contains("internal device"));
    QVERIFY(!services.renderService->isRendering());
    QVERIFY(audioFilesIn(directory.path()).isEmpty());
}

void CommandLineRenderServiceTest::test_cancel_duringRender_shouldFinishAsFailed()
{
    QTemporaryDir directory;
    const auto projectFileName = directory.filePath("song.nahd");
    writeProject(projectFileName, { internalPort(1) });

    Services services;
    QSignalSpy spy { &services.service, &CommandLineRenderService::finished };
    services.service.start({ projectFileName, directory.filePath("out.flac"), {} });
    QVERIFY(services.service.cancel());
    waitForFinished(spy);

    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(!services.renderService->isRendering());
    QCOMPARE(spy.count(), 1);
}

void CommandLineRenderServiceTest::test_cancel_whenIdle_shouldReturnFalse()
{
    Services services;
    QVERIFY(!services.service.cancel());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(command_line_render_service_test, noteahead::CommandLineRenderServiceTest)
