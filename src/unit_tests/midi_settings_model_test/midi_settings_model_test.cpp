// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "midi_settings_model_test.hpp"

#include "../../application/models/midi_settings_model.hpp"
#include "../../application/service/settings_service.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace noteahead {

namespace {

// Keeps the settings written by this test process out of the user scope shared by all
// processes. Without it, concurrent runs of this binary (parallel CI workspaces) race on the
// same settings file.
QTemporaryDir & settingsDirectory()
{
    static QTemporaryDir directory;
    return directory;
}

struct TestContext
{
    std::shared_ptr<SettingsService> settingsService;
    MidiSettingsModel model;
};

TestContext createContext()
{
    const auto settingsService = std::make_shared<SettingsService>();
    return TestContext {
        settingsService,
        MidiSettingsModel { settingsService }
    };
}

} // namespace

void MidiSettingsModelTest::initTestCase()
{
    QCoreApplication::setOrganizationName("NoteaheadTest");
    QCoreApplication::setApplicationName("MidiSettingsModelTest");

    QVERIFY(settingsDirectory().isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory().path());
}

void MidiSettingsModelTest::cleanupTestCase()
{
    QSettings settings {};
    settings.clear();
}

void MidiSettingsModelTest::test_initialState_shouldHaveExpectedDefaults()
{
    const auto context = createContext();

    QCOMPARE(context.model.midiInPorts(), QStringList {});
    QCOMPARE(context.model.controllerPort(), context.settingsService->controllerPort());
    QCOMPARE(context.model.debugData(), QString {});
}

void MidiSettingsModelTest::test_setMidiInPorts_shouldUpdateAndEmitSignal()
{
    auto context = createContext();
    QSignalSpy spy { &context.model, &MidiSettingsModel::midiInPortsChanged };

    const QStringList ports { "Port 1", "Port 2" };
    context.model.setMidiInPorts(ports);

    QCOMPARE(context.model.midiInPorts(), ports);
    QCOMPARE(spy.count(), 1);
}

void MidiSettingsModelTest::test_setControllerPort_shouldUpdateAndEmitSignalAndSaveToSettings()
{
    auto context = createContext();
    QSignalSpy spy { &context.model, &MidiSettingsModel::controllerPortChanged };

    const QString portName = "Test Port";
    context.model.setControllerPort(portName);

    QCOMPARE(context.model.controllerPort(), portName);
    QCOMPARE(context.settingsService->controllerPort(), portName);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toString(), portName);
}

void MidiSettingsModelTest::test_setDebugData_shouldUpdateAndEmitSignal()
{
    auto context = createContext();
    QSignalSpy spy { &context.model, &MidiSettingsModel::debugDataChanged };

    const QString debugData = "Some debug data";
    context.model.setDebugData(debugData);

    QCOMPARE(context.model.debugData(), debugData);
    QCOMPARE(spy.count(), 1);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(midi_settings_model_test, noteahead::MidiSettingsModelTest)
