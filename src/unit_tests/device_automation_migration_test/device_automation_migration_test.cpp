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

#include "device_automation_migration_test.hpp"

#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../domain/devices/device_factory.hpp"
#include "../../domain/effects/effect_factory.hpp"
#include "../../domain/tracker/parameter_automation.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/bass_synth_td_v2/bass_synth_td_v2_device.hpp"
#include "../../plugins/devices/lfo/lfo_device.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/devices/synth_5/synth_5_device.hpp"
#include "../../plugins/devices/xy_pad/xy_pad_device.hpp"
#include "../../plugins/effects/gain/gain.hpp"
#include "../../view/controllers/device_rack_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

namespace noteahead {

namespace {

struct TestHarness
{
    std::shared_ptr<AudioEngine> audioEngine { std::make_shared<AudioEngine>() };
    std::shared_ptr<DataService> dataService { std::make_shared<DataService>() };
    std::shared_ptr<DeviceService> deviceService { std::make_shared<DeviceService>(audioEngine, dataService) };
    std::shared_ptr<PropertyService> propertyService { std::make_shared<PropertyService>() };
    std::shared_ptr<AutomationService> automationService { std::make_shared<AutomationService>(propertyService) };
    std::shared_ptr<SelectionService> selectionService { std::make_shared<SelectionService>() };
    std::shared_ptr<SettingsService> settingsService { std::make_shared<SettingsService>() };
    std::shared_ptr<EditorService> editorService { std::make_shared<EditorService>(selectionService, settingsService, automationService, dataService) };
    std::shared_ptr<DeviceRackController> controller { std::make_shared<DeviceRackController>(deviceService, DeviceRackController::DialogModelList {}, editorService, automationService) };

    TestHarness()
    {
        editorService->setAutomationService(automationService);
    }
};

std::optional<ParameterAutomation> findByComment(const AutomationService::ParameterAutomationList & list, const QString & comment)
{
    for (const auto & item : list) {
        if (item.comment() == comment) {
            return item;
        }
    }
    return std::nullopt;
}

} // namespace

void DeviceAutomationMigrationTest::initTestCase()
{
    EffectFactory::init();
    DeviceFactory::init();
}

void DeviceAutomationMigrationTest::cleanupTestCase()
{
    EffectFactory::clear();
    DeviceFactory::clear();
}

void DeviceAutomationMigrationTest::test_resolveAutomatableParameter_shouldHandleExactLegacyAliasAndInvalid()
{
    namespace C = Constants::NahdXml;

    BassSynthTdV2Device bassSynth { "Bass" };
    Synth5Device synth5 { "Synth 5" };

    QCOMPARE(bassSynth.resolveAutomatableParameter(C::xmlKeyFader().toStdString()), std::optional<std::string> { C::xmlKeyFader().toStdString() });
    QCOMPARE(bassSynth.resolveAutomatableParameter(C::xmlKeyVolume().toStdString()), std::optional<std::string> { C::xmlKeyFader().toStdString() });
    QCOMPARE(bassSynth.resolveAutomatableParameter(C::xmlKeyCutoff().toStdString()), std::optional<std::string> { C::xmlKeyLpfCutoff().toStdString() });
    QCOMPARE(bassSynth.resolveAutomatableParameter(C::xmlKeyResonance().toStdString()), std::optional<std::string> { C::xmlKeyLpfResonance().toStdString() });
    QCOMPARE(bassSynth.resolveAutomatableParameter("noSuchParameter"), std::nullopt);
    QCOMPARE(bassSynth.resolveAutomatableParameter(C::xmlKeyWaveform().toStdString()), std::nullopt);

    QCOMPARE(synth5.resolveAutomatableParameter(C::xmlKeyLpfCutoff().toStdString()), std::optional<std::string> { C::xmlKeyLpfCutoff().toStdString() });
    QCOMPARE(synth5.resolveAutomatableParameter(C::xmlKeyCutoff().toStdString()), std::optional<std::string> { C::xmlKeyCutoff().toStdString() });
    QCOMPARE(synth5.resolveAutomatableParameter(C::xmlKeyLpfResonance().toStdString()), std::optional<std::string> { C::xmlKeyResonance().toStdString() });
    QCOMPARE(synth5.resolveAutomatableParameter(C::xmlKeyAccent().toStdString()), std::nullopt);
}

void DeviceAutomationMigrationTest::test_replaceDevice_withNoAutomations_shouldNotEmitMigrationSignal()
{
    TestHarness h {};
    h.deviceService->setDevice(0, std::make_shared<BassSynthTdV2Device>("Port 1"));

    QSignalSpy spy { h.controller.get(), &DeviceRackController::automationMigrationRequested };
    h.controller->replaceDevice(0, QString::fromStdString(Synth5Device::typeIdString()));

    QCOMPARE(spy.count(), 0);
}

void DeviceAutomationMigrationTest::test_replaceDevice_withOnlyUnmatchedAutomations_shouldNotEmitMigrationSignal()
{
    TestHarness h {};
    const auto oldDevice { std::make_shared<BassSynthTdV2Device>("Port 1") };
    const auto oldUuid { oldDevice->uuid() };
    h.deviceService->setDevice(0, oldDevice);

    h.automationService->addParameterAutomation(0, 0, 0, "device", QString::fromStdString(oldUuid), Constants::NahdXml::xmlKeyAccent(), 0, 0, 8, 0.2, 0.8, 0, "accent", 0, 0);

    QSignalSpy spy { h.controller.get(), &DeviceRackController::automationMigrationRequested };
    h.controller->replaceDevice(0, QString::fromStdString(Synth5Device::typeIdString()));

    QCOMPARE(spy.count(), 0);
}

void DeviceAutomationMigrationTest::test_replaceDevice_migratesMatchingAndAliasAutomations_leavesUnmatchedAndSupportsUndoRedo()
{
    namespace C = Constants::NahdXml;

    TestHarness h {};
    const auto oldDevice { std::make_shared<BassSynthTdV2Device>("Port 1") };
    const auto oldUuid { oldDevice->uuid() };
    const auto gainEffect { std::make_shared<Gain>() };
    const auto effectId { gainEffect->id() };
    oldDevice->insertEffectRack().setEffect(0, gainEffect);
    h.deviceService->setDevice(0, oldDevice);

    const auto otherDevice { std::make_shared<SynthDevice>("Port 2") };
    const auto otherUuid { otherDevice->uuid() };
    h.deviceService->setDevice(1, otherDevice);

    const auto oldUuidQ { QString::fromStdString(oldUuid) };
    h.automationService->addParameterAutomation(0, 0, 0, "device", oldUuidQ, C::xmlKeyFader(), 0, 0, 4, 0.5, 0.8, 0, "matched-fader", 0, 0);
    h.automationService->addParameterAutomation(0, 0, 0, "device", oldUuidQ, C::xmlKeyLpfCutoff(), 0, 0, 4, 0.2, 0.9, 0, "alias-cutoff", 0, 0);
    h.automationService->addParameterAutomation(0, 0, 0, "device", oldUuidQ, C::xmlKeyLpfResonance(), 0, 0, 4, 0.1, 0.6, 0, "alias-res", 0, 0);
    h.automationService->addParameterAutomation(0, 0, 0, "device", oldUuidQ, C::xmlKeyAccent(), 0, 0, 4, 0.0, 1.0, 0, "unmatched-accent", 0, 0);
    h.automationService->addParameterAutomation(0, 1, 0, "device", QString::fromStdString(otherUuid), C::xmlKeyLpfCutoff(), 0, 0, 4, 0.3, 0.7, 0, "other-device", 0, 0);
    h.automationService->addParameterAutomation(0, 0, 0, "effect", QString::fromStdString(effectId), C::xmlKeyGain(), 0, 0, 4, 0.5, 0.7, 0, "insert-effect", 0, 0);

    QSignalSpy spy { h.controller.get(), &DeviceRackController::automationMigrationRequested };
    h.controller->replaceDevice(0, QString::fromStdString(Synth5Device::typeIdString()));

    QCOMPARE(spy.count(), 1);
    const auto args = spy.takeFirst();
    QCOMPARE(args.size(), 8);
    QCOMPARE(args.at(0).toInt(), 0);
    QCOMPARE(args.at(1).toString(), oldUuidQ);
    QCOMPARE(args.at(4).toInt(), 3); // matchedAutomations
    QCOMPARE(args.at(5).toInt(), 1); // unmatchedAutomations
    QCOMPARE(args.at(6).toInt(), 0); // matchedModulators
    QCOMPARE(args.at(7).toInt(), 0); // unmatchedModulators

    const auto newDevice { h.deviceService->device(size_t { 0 }) };
    QVERIFY(newDevice);
    QVERIFY(newDevice->uuid() != oldUuid);

    h.controller->migrateDeviceAutomations(0, oldUuidQ);

    auto list { h.automationService->parameterAutomations() };
    QCOMPARE(findByComment(list, "matched-fader")->target().ownerId, newDevice->uuid());
    QCOMPARE(findByComment(list, "matched-fader")->target().parameter, C::xmlKeyFader().toStdString());
    QCOMPARE(findByComment(list, "alias-cutoff")->target().ownerId, newDevice->uuid());
    QCOMPARE(findByComment(list, "alias-cutoff")->target().parameter, C::xmlKeyLpfCutoff().toStdString());
    QCOMPARE(findByComment(list, "alias-res")->target().ownerId, newDevice->uuid());
    QCOMPARE(findByComment(list, "alias-res")->target().parameter, C::xmlKeyResonance().toStdString());
    QCOMPARE(findByComment(list, "unmatched-accent")->target().ownerId, oldUuid);
    QCOMPARE(findByComment(list, "unmatched-accent")->target().parameter, C::xmlKeyAccent().toStdString());
    QCOMPARE(findByComment(list, "other-device")->target().ownerId, otherUuid);
    QCOMPARE(findByComment(list, "insert-effect")->target().ownerId, effectId);

    h.editorService->undo();
    list = h.automationService->parameterAutomations();
    QCOMPARE(findByComment(list, "matched-fader")->target().ownerId, oldUuid);
    QCOMPARE(findByComment(list, "alias-cutoff")->target().ownerId, oldUuid);
    QCOMPARE(findByComment(list, "alias-cutoff")->target().parameter, C::xmlKeyLpfCutoff().toStdString());
    QCOMPARE(findByComment(list, "alias-res")->target().ownerId, oldUuid);
    QCOMPARE(findByComment(list, "alias-res")->target().parameter, C::xmlKeyLpfResonance().toStdString());

    h.editorService->redo();
    list = h.automationService->parameterAutomations();
    QCOMPARE(findByComment(list, "matched-fader")->target().ownerId, newDevice->uuid());
    QCOMPARE(findByComment(list, "alias-cutoff")->target().ownerId, newDevice->uuid());
    QCOMPARE(findByComment(list, "alias-cutoff")->target().parameter, C::xmlKeyLpfCutoff().toStdString());
    QCOMPARE(findByComment(list, "alias-res")->target().ownerId, newDevice->uuid());
    QCOMPARE(findByComment(list, "alias-res")->target().parameter, C::xmlKeyResonance().toStdString());

    // Swapping back Synth5 -> BassSynthTdV2 exercises the reverse cutoff alias (cutoff -> lpfCutoff)
    const auto synth5UuidQ { QString::fromStdString(newDevice->uuid()) };
    const auto synth5CutId { h.automationService->addParameterAutomation(0, 0, 0, "device", synth5UuidQ, C::xmlKeyCutoff(), 0, 0, 4, 0.2, 0.8, 0, "reverse-cutoff", 0, 0) };
    QVERIFY(synth5CutId > 0);
    h.controller->replaceDevice(0, QString::fromStdString(BassSynthTdV2Device::typeIdString()));
    QCOMPARE(spy.count(), 1);
    const auto reverseArgs = spy.takeFirst();
    QCOMPARE(reverseArgs.size(), 8);
    QCOMPARE(reverseArgs.at(4).toInt(), 4); // matched-fader, lpfCutoff, resonance->lpfResonance, cutoff->lpfCutoff
    h.controller->migrateDeviceAutomations(0, synth5UuidQ);
    const auto swappedBackDevice { h.deviceService->device(size_t { 0 }) };
    QVERIFY(swappedBackDevice);
    list = h.automationService->parameterAutomations();
    QCOMPARE(findByComment(list, "reverse-cutoff")->target().ownerId, swappedBackDevice->uuid());
    QCOMPARE(findByComment(list, "reverse-cutoff")->target().parameter, C::xmlKeyLpfCutoff().toStdString());
    QCOMPARE(findByComment(list, "alias-res")->target().ownerId, swappedBackDevice->uuid());
    QCOMPARE(findByComment(list, "alias-res")->target().parameter, C::xmlKeyLpfResonance().toStdString());
}

void DeviceAutomationMigrationTest::test_replaceDevice_migratesLfoAndXyPadModulationTargets()
{
    namespace C = Constants::NahdXml;

    TestHarness h {};
    const auto oldDevice { std::make_shared<BassSynthTdV2Device>("Port 1") };
    const auto oldUuid { oldDevice->uuid() };
    const auto otherDevice { std::make_shared<SynthDevice>("Port 4") };
    const auto otherUuid { otherDevice->uuid() };

    const auto lfo { std::make_shared<LfoDevice>("Port 2") };
    lfo->setTarget(0, { ParameterAutomation::Target::Owner::Device, oldUuid, C::xmlKeyLpfCutoff().toStdString() });
    lfo->setTarget(1, { ParameterAutomation::Target::Owner::Device, oldUuid, C::xmlKeyAccent().toStdString() });
    lfo->setTarget(2, { ParameterAutomation::Target::Owner::Device, otherUuid, C::xmlKeyLpfCutoff().toStdString() });

    const auto xyPad { std::make_shared<XyPadDevice>("Port 3") };
    xyPad->setTarget(0, XyPadDevice::Axis::X, { ParameterAutomation::Target::Owner::Device, oldUuid, C::xmlKeyLpfResonance().toStdString() });
    xyPad->setTarget(0, XyPadDevice::Axis::Y, { ParameterAutomation::Target::Owner::Device, oldUuid, C::xmlKeySlide().toStdString() });
    xyPad->setTarget(1, XyPadDevice::Axis::X, { ParameterAutomation::Target::Owner::Midi, "Port 9", ParameterAutomation::Target::midiCcKey(0, 74) });

    h.deviceService->setDevice(0, oldDevice);
    h.deviceService->setDevice(1, lfo);
    h.deviceService->setDevice(2, xyPad);
    h.deviceService->setDevice(3, otherDevice);

    QSignalSpy spy { h.controller.get(), &DeviceRackController::automationMigrationRequested };
    h.controller->replaceDevice(0, QString::fromStdString(Synth5Device::typeIdString()));

    QCOMPARE(spy.count(), 1);
    const auto args = spy.takeFirst();
    QCOMPARE(args.size(), 8);
    QCOMPARE(args.at(4).toInt(), 0); // matchedAutomations
    QCOMPARE(args.at(5).toInt(), 0); // unmatchedAutomations
    QCOMPARE(args.at(6).toInt(), 2); // matchedModulators
    QCOMPARE(args.at(7).toInt(), 2); // unmatchedModulators

    const auto newDevice { h.deviceService->device(size_t { 0 }) };
    QVERIFY(newDevice);
    h.controller->migrateDeviceAutomations(0, QString::fromStdString(oldUuid));

    QCOMPARE(lfo->target(0).ownerId, newDevice->uuid());
    QCOMPARE(lfo->target(0).parameter, C::xmlKeyLpfCutoff().toStdString());
    QCOMPARE(lfo->target(1).ownerId, oldUuid);
    QCOMPARE(lfo->target(1).parameter, C::xmlKeyAccent().toStdString());
    QCOMPARE(lfo->target(2).ownerId, otherUuid);

    QCOMPARE(xyPad->target(0, XyPadDevice::Axis::X).ownerId, newDevice->uuid());
    QCOMPARE(xyPad->target(0, XyPadDevice::Axis::X).parameter, C::xmlKeyResonance().toStdString());
    QCOMPARE(xyPad->target(0, XyPadDevice::Axis::Y).ownerId, oldUuid);
    QCOMPARE(xyPad->target(0, XyPadDevice::Axis::Y).parameter, C::xmlKeySlide().toStdString());
    QCOMPARE(xyPad->target(1, XyPadDevice::Axis::X).owner, ParameterAutomation::Target::Owner::Midi);
    QCOMPARE(xyPad->target(1, XyPadDevice::Axis::X).ownerId, std::string { "Port 9" });

    // Also test alias migration from Synth5 cutoff -> BassSynthTdV2 lpfCutoff on LFO
    const auto synth5Uuid { newDevice->uuid() };
    lfo->setTarget(0, { ParameterAutomation::Target::Owner::Device, synth5Uuid, C::xmlKeyCutoff().toStdString() });
    h.controller->replaceDevice(0, QString::fromStdString(BassSynthTdV2Device::typeIdString()));
    QCOMPARE(spy.count(), 1);
    const auto reverseArgs = spy.takeFirst();
    QCOMPARE(reverseArgs.size(), 8);
    h.controller->migrateDeviceAutomations(0, QString::fromStdString(synth5Uuid));
    const auto swappedBackDevice { h.deviceService->device(size_t { 0 }) };
    QVERIFY(swappedBackDevice);
    QCOMPARE(lfo->target(0).ownerId, swappedBackDevice->uuid());
    QCOMPARE(lfo->target(0).parameter, C::xmlKeyLpfCutoff().toStdString());
}

void DeviceAutomationMigrationTest::test_confirmImportSettings_onOccupiedSlot_shouldEmitAndMigrate()
{
    namespace C = Constants::NahdXml;

    TestHarness h {};
    const auto oldDevice { std::make_shared<BassSynthTdV2Device>("Port 1") };
    const auto oldUuid { oldDevice->uuid() };
    h.deviceService->setDevice(0, oldDevice);
    h.deviceService->setDevice(1, std::make_shared<Synth5Device>("Port 2"));

    h.automationService->addParameterAutomation(0, 0, 0, "device", QString::fromStdString(oldUuid), C::xmlKeyLpfCutoff(), 0, 0, 4, 0.2, 0.8, 0, "import-cutoff", 0, 0);

    QTemporaryDir tempDir {};
    QVERIFY(tempDir.isValid());
    const auto exportPath { QDir { tempDir.path() }.filePath("synth5" + Constants::deviceSettingsExtension()) };
    QVERIFY(h.deviceService->exportDeviceSettings(1, exportPath));

    QSignalSpy spy { h.controller.get(), &DeviceRackController::automationMigrationRequested };
    h.controller->confirmImportSettings(0, QUrl::fromLocalFile(exportPath));

    QCOMPARE(spy.count(), 1);
    const auto args = spy.takeFirst();
    QCOMPARE(args.size(), 8);
    QCOMPARE(args.at(0).toInt(), 0);
    QCOMPARE(args.at(1).toString(), QString::fromStdString(oldUuid));
    QCOMPARE(args.at(4).toInt(), 1);

    h.controller->migrateDeviceAutomations(0, QString::fromStdString(oldUuid));

    const auto newDevice { h.deviceService->device(size_t { 0 }) };
    QVERIFY(newDevice);
    QVERIFY(newDevice->uuid() != oldUuid);
    const auto migrated { findByComment(h.automationService->parameterAutomations(), "import-cutoff") };
    QVERIFY(migrated.has_value());
    QCOMPARE(migrated->target().ownerId, newDevice->uuid());
    QCOMPARE(migrated->target().parameter, C::xmlKeyLpfCutoff().toStdString());
}

void DeviceAutomationMigrationTest::test_copyDevice_ontoOccupiedSlot_shouldEmitAndMigrate()
{
    namespace C = Constants::NahdXml;

    TestHarness h {};
    const auto oldDevice { std::make_shared<BassSynthTdV2Device>("Port 1") };
    const auto oldUuid { oldDevice->uuid() };
    h.deviceService->setDevice(0, oldDevice);
    h.deviceService->setDevice(1, std::make_shared<Synth5Device>("Port 2"));

    h.automationService->addParameterAutomation(0, 0, 0, "device", QString::fromStdString(oldUuid), C::xmlKeyLpfCutoff(), 0, 0, 4, 0.2, 0.8, 0, "copy-cutoff", 0, 0);

    QSignalSpy spy { h.controller.get(), &DeviceRackController::automationMigrationRequested };
    h.controller->copyDevice(1, 0);

    QCOMPARE(spy.count(), 1);
    const auto args = spy.takeFirst();
    QCOMPARE(args.size(), 8);
    QCOMPARE(args.at(0).toInt(), 0);
    QCOMPARE(args.at(1).toString(), QString::fromStdString(oldUuid));
    QCOMPARE(args.at(4).toInt(), 1);

    h.controller->migrateDeviceAutomations(0, QString::fromStdString(oldUuid));

    const auto newDevice { h.deviceService->device(size_t { 0 }) };
    QVERIFY(newDevice);
    QVERIFY(newDevice->uuid() != oldUuid);
    const auto migrated { findByComment(h.automationService->parameterAutomations(), "copy-cutoff") };
    QVERIFY(migrated.has_value());
    QCOMPARE(migrated->target().ownerId, newDevice->uuid());
    QCOMPARE(migrated->target().parameter, C::xmlKeyLpfCutoff().toStdString());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(device_automation_migration_test, noteahead::DeviceAutomationMigrationTest)
