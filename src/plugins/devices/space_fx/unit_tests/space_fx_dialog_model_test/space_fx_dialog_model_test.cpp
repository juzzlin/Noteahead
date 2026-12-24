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

#include "space_fx_dialog_model_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/ui_keys.hpp"
#include "../../../bass_synth/bass_synth_device.hpp"
#include "../../space_fx_device.hpp"
#include "../../space_fx_dialog_model.hpp"
#include "../../space_fx_presets.hpp"
#include "../../space_fx_sweep_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QMetaProperty>
#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <memory>
#include <vector>

namespace noteahead {

namespace NahdXml = Constants::NahdXml;

namespace {

SpaceFxSweepController * sweepPanel(const SpaceFxDialogModel & controller, int index)
{
    return qobject_cast<SpaceFxSweepController *>(controller.sweeps().at(index).value<QObject *>());
}

} // namespace

void SpaceFxDialogModelTest::test_requestSettings_shouldNotifyEveryProperty()
{
    SpaceFxDialogModel controller { std::make_shared<SpaceFxDevice>("Space FX") };
    const auto * meta = controller.metaObject();
    std::vector<std::unique_ptr<QSignalSpy>> spies;
    std::vector<QString> names;
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); i++) {
        const auto property = meta->property(i);
        if (!property.hasNotifySignal() || !property.isWritable()) {
            continue;
        }
        spies.push_back(std::make_unique<QSignalSpy>(&controller, property.notifySignal()));
        names.push_back(QString::fromLatin1(property.name()));
    }
    QVERIFY(spies.size() > 30);
    std::vector<std::unique_ptr<QSignalSpy>> sweepSpies;
    for (int sweep = 0; sweep < static_cast<int>(SpaceFxDevice::SweepCount); sweep++) {
        sweepSpies.push_back(std::make_unique<QSignalSpy>(sweepPanel(controller, sweep), &SpaceFxSweepController::changed));
    }

    controller.requestSettings();

    for (size_t i = 0; i < spies.size(); i++) {
        QVERIFY2(spies.at(i)->count() > 0, qPrintable(names.at(i) + " is never notified"));
    }
    for (auto && spy : sweepSpies) {
        QVERIFY(spy->count() > 0);
    }
}

void SpaceFxDialogModelTest::test_properties_shouldReachTheDevice()
{
    const auto device = std::make_shared<SpaceFxDevice>("Space FX");
    SpaceFxDialogModel controller { device };
    const auto scaling = Constants::uiInternalScaling();

    controller.setEngine(static_cast<int>(SpaceFxDevice::Engine::MetalCrash));
    controller.setFilterType(static_cast<int>(SpaceFxDevice::FilterType::Formant));
    controller.setCutoff(static_cast<int>(0.42 * scaling));
    controller.setStereoOffset(static_cast<int>(0.75 * scaling));
    controller.setKeyTrack(false);
    controller.setPlayToEnd(false);
    controller.setModFxMode(static_cast<int>(SpaceModulator::Mode::FreqShift));
    controller.setReverbShimmer(static_cast<int>(0.85 * scaling));
    controller.setDelayDivision(5);
    controller.setLfoTarget1(static_cast<int>(SpaceFxDevice::Destination::Shimmer));

    QCOMPARE(device->engine(), SpaceFxDevice::Engine::MetalCrash);
    QCOMPARE(device->filterType(), SpaceFxDevice::FilterType::Formant);
    controller.setFilterType(static_cast<int>(SpaceFxDevice::FilterType::LowPass24));
    QCOMPARE(device->filterType(), SpaceFxDevice::FilterType::LowPass24);
    controller.setFilterType(static_cast<int>(SpaceFxDevice::FilterType::BandPass24));
    QCOMPARE(device->filterType(), SpaceFxDevice::FilterType::BandPass24);
    QVERIFY(std::abs(device->cutoff() - 0.42f) < 0.002f);
    QVERIFY(std::abs(device->stereoOffset() - 0.75f) < 0.002f);
    QVERIFY(!device->keyTrack());
    QVERIFY(!device->playToEnd());
    QCOMPARE(device->modFxMode(), SpaceModulator::Mode::FreqShift);
    QVERIFY(std::abs(device->reverbShimmer() - 0.85f) < 0.002f);
    QCOMPARE(device->delayDivision(), 5);
    QCOMPARE(device->lfoTarget(0), SpaceFxDevice::Destination::Shimmer);
}

void SpaceFxDialogModelTest::test_sweeps_shouldReachTheirOwnSweep()
{
    const auto device = std::make_shared<SpaceFxDevice>("Space FX");
    SpaceFxDialogModel controller { device };
    const auto scaling = Constants::uiInternalScaling();
    QCOMPARE(controller.sweeps().size(), static_cast<qsizetype>(SpaceFxDevice::SweepCount));

    auto * sweepB = sweepPanel(controller, 1);
    QVERIFY(sweepB);
    QCOMPARE(sweepB->index(), 1);
    sweepB->setStart(static_cast<int>(0.3 * scaling));
    sweepB->setMode(static_cast<int>(SweepEnvelope::Mode::PingPong));
    sweepB->setSync(false);
    sweepB->setTarget2(static_cast<int>(SpaceFxDevice::Destination::ModFxDepth));
    sweepB->setDepth2(static_cast<int>(0.2 * scaling));

    QVERIFY(std::abs(device->sweepParameterValue(1, NahdXml::xmlKeyStart()) - 0.3f) < 0.002f);
    QCOMPARE(device->sweepParameterValue(1, NahdXml::xmlKeyMode()), static_cast<float>(SweepEnvelope::Mode::PingPong));
    QCOMPARE(device->sweepParameterValue(1, NahdXml::xmlKeySync()), 0.0f);
    QCOMPARE(device->sweepTarget(1, 1), SpaceFxDevice::Destination::ModFxDepth);
    QVERIFY(std::abs(device->sweepDepth(1, 1) - 0.2f) < 0.002f);
    QVERIFY(!sweepB->sync());
    QCOMPARE(device->sweepParameterValue(0, NahdXml::xmlKeyStart()), 0.0f);
}

void SpaceFxDialogModelTest::test_divisionNames_shouldReadAsNoteValues()
{
    SpaceFxDialogModel controller { std::make_shared<SpaceFxDevice>("Space FX") };
    QCOMPARE(controller.syncLengthNames().front(), QString { "1/16" });
    QCOMPARE(controller.syncLengthNames().back(), QString { "32/1" });
    QCOMPARE(controller.lfoSyncNames().front(), QString { "4/1" });
    QCOMPARE(controller.lfoSyncNames().back(), QString { "1/32" });
    QCOMPARE(controller.delayDivisionNames().at(3), QString { "1/8D" });
}

void SpaceFxDialogModelTest::test_factoryPresetNames_shouldListThePresets()
{
    SpaceFxDialogModel controller { std::make_shared<SpaceFxDevice>("Space FX") };
    const auto names = controller.factoryPresetNames();
    QCOMPARE(names.size(), static_cast<qsizetype>(SpaceFxPresets::presets().size()));
    QCOMPARE(names.front(), QString { "Init" });
    QVERIFY(names.contains(QString { "Reverse Crash 8 Bars" }));
    QVERIFY(names.contains(QString { "Vocal Formant Riser" }));
    QVERIFY(names.contains(QString { "Trance Chorus Sweep 4B" }));
    QVERIFY(names.contains(QString { "Pumping Reso Wash" }));
    QVERIFY(names.contains(QString { "Classic White Reso Up 4B" }));
}

void SpaceFxDialogModelTest::test_setDevice_otherType_shouldRefuse()
{
    SpaceFxDialogModel controller { std::make_shared<SpaceFxDevice>("Space FX") };
    QVERIFY(!controller.setDevice(std::static_pointer_cast<Device>(std::make_shared<BassSynthDevice>("Bass"))));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(space_fx_dialog_model_test, noteahead::SpaceFxDialogModelTest)
