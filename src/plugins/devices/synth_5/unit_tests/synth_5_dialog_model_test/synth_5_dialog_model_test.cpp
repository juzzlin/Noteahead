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

#include "synth_5_dialog_model_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/ui_keys.hpp"
#include "../../../bass_synth/bass_synth_device.hpp"
#include "../../synth_5_device.hpp"
#include "../../synth_5_dialog_model.hpp"
#include "../../synth_5_keys.hpp"
#include "../../synth_5_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QMetaProperty>
#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <memory>
#include <vector>

namespace noteahead {

namespace Xml = Constants::NahdXml;

void Synth5DialogModelTest::test_requestSettings_shouldNotifyEveryProperty()
{
    Synth5DialogModel controller { std::make_shared<Synth5Device>("Synth 5") };
    const auto * meta = controller.metaObject();
    std::vector<std::unique_ptr<QSignalSpy>> spies;
    std::vector<QString> names;
    for (int i { meta->propertyOffset() }; i < meta->propertyCount(); i++) {
        const auto property = meta->property(i);
        if (!property.hasNotifySignal() || !property.isWritable()) {
            continue;
        }
        spies.push_back(std::make_unique<QSignalSpy>(&controller, property.notifySignal()));
        names.push_back(QString::fromLatin1(property.name()));
    }
    QVERIFY(spies.size() > 40);

    controller.requestSettings();

    for (size_t i { 0 }; i < spies.size(); i++) {
        QVERIFY2(spies.at(i)->count() > 0, qPrintable(names.at(i) + " is never notified"));
    }
}

void Synth5DialogModelTest::test_properties_shouldRoundTripThroughDevice()
{
    const auto device = std::make_shared<Synth5Device>("Synth 5");
    Synth5DialogModel controller { device };
    const auto scaling = Constants::uiInternalScaling();

    controller.setOscACoarse(-12);
    controller.setOscBCoarse(7);
    controller.setOscBFine(static_cast<int>(0.73f * Synth5DialogModel::FineKnobScaling));
    controller.setOscASync(true);
    controller.setUnison(true);
    controller.setFilterRevision(1);
    controller.setNotePriority(static_cast<int>(Synth5Device::NotePriority::Last));
    controller.setCutoff(static_cast<int>(0.42f * scaling));
    controller.setPolyModFilterEnv(static_cast<int>(0.82f * scaling));
    controller.setPolyModOscB(static_cast<int>(0.24f * scaling));
    controller.setVintage(static_cast<int>(0.68f * scaling));

    QCOMPARE(device->choice(Xml::xmlKeyVco1Pitch()), -12);
    QCOMPARE(device->choice(Xml::xmlKeyVco2CoarseTune()), 7);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyVco2FineTune()) - 0.73f) < 0.001f);
    QCOMPARE(device->choice(Xml::xmlKeyVco1Sync()), 1);
    QCOMPARE(device->choice(Xml::xmlKeyUnison()), 1);
    QCOMPARE(device->choice(Xml::xmlKeyFilterType()), 1);
    QCOMPARE(device->choice(Xml::xmlKeyNotePriority()), 2);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyCutoff()) - 0.42f) < 0.002f);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyPolyModFilterEnv()) - 0.82f) < 0.002f);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyPolyModOscB()) - 0.24f) < 0.002f);
    QVERIFY(std::abs(device->knob(Xml::xmlKeyVintage()) - 0.68f) < 0.002f);

    QCOMPARE(controller.oscACoarse(), -12);
    QCOMPARE(controller.oscBCoarse(), 7);
    QCOMPARE(controller.oscASync(), true);
    QCOMPARE(controller.unison(), true);
    QCOMPARE(controller.filterRevision(), 1);
    QCOMPARE(controller.notePriority(), 2);
}

void Synth5DialogModelTest::test_factoryPresets_shouldListAndLoad()
{
    const auto device = std::make_shared<Synth5Device>("Synth 5");
    Synth5DialogModel controller { device };

    const auto names = controller.factoryPresetNames();
    QCOMPARE(names.size(), static_cast<qsizetype>(Synth5Presets::presets().size()));
    QCOMPARE(names.size(), qsizetype { 22 });
    QCOMPARE(names.front(), QString { "Init" });
    QVERIFY(names.contains(QString { "Brass" }));
    QVERIFY(names.contains(QString { "Tight Bass" }));
    QVERIFY(names.contains(QString { "Sync Sweep Lead" }));
    for (const auto & name : names) {
        QVERIFY(!name.contains(QString { "prophet" }, Qt::CaseInsensitive));
    }

    QSignalSpy controlsSpy(&controller, &Synth5DialogModel::controlsChanged);
    controller.loadFactoryPreset(2); // Warm Rev 2 Brass
    QVERIFY(controlsSpy.count() > 0);
    QCOMPARE(controller.filterRevision(), 1);
    QVERIFY(controller.vintage() > 0);
}

void Synth5DialogModelTest::test_setDevice_shouldUpdateAndRejectOtherType()
{
    const auto first = std::make_shared<Synth5Device>("First");
    const auto second = std::make_shared<Synth5Device>("Second");
    second->setChoice(Xml::xmlKeyUnison(), 1);

    Synth5DialogModel controller { first };
    QSignalSpy deviceSpy(&controller, &Synth5DialogModel::deviceChanged);
    QVERIFY(controller.setDevice(std::static_pointer_cast<Device>(second)));
    QCOMPARE(deviceSpy.count(), 1);
    QCOMPARE(controller.device(), std::static_pointer_cast<Device>(second));
    QCOMPARE(controller.unison(), true);

    QVERIFY(!controller.setDevice(std::static_pointer_cast<Device>(std::make_shared<BassSynthDevice>("Bass"))));
    QCOMPARE(deviceSpy.count(), 1);
}

void Synth5DialogModelTest::test_oscillatorPreview_controlChange_shouldNotifyAndUpdate()
{
    const auto device = std::make_shared<Synth5Device>("Synth 5");
    Synth5DialogModel controller { device };
    QSignalSpy spy { &controller, &Synth5DialogModel::oscillatorPreviewChanged };

    controller.setOscASaw(false);
    controller.setOscAPulse(true);
    const int revAfterWave { controller.oscillatorPreviewRevision() };
    const auto oscABefore = controller.oscillatorPreview(0, 64);
    const int spyBefore { static_cast<int>(spy.count()) };

    controller.setOscAPulseWidth(static_cast<int>(0.15f * Constants::uiInternalScaling()));
    QVERIFY(spy.count() > spyBefore);
    QVERIFY(controller.oscillatorPreviewRevision() > revAfterWave);
    const auto oscAAfter = controller.oscillatorPreview(0, 64);
    QCOMPARE(oscAAfter.size(), 64);
    QVERIFY(oscAAfter != oscABefore);

    const auto oscBBefore = controller.oscillatorPreview(1, 64);
    const int revBeforeB { controller.oscillatorPreviewRevision() };
    controller.setOscBTriangle(true);
    QVERIFY(controller.oscillatorPreviewRevision() > revBeforeB);
    const auto oscBAfter = controller.oscillatorPreview(1, 64);
    QCOMPARE(oscBAfter.size(), 64);
    QVERIFY(oscBAfter != oscBBefore);

    controller.setOscASaw(true);
    controller.setOscACoarse(7);
    const auto oscABeforeSync = controller.oscillatorPreview(0, 64);
    const int revBeforeSync { controller.oscillatorPreviewRevision() };
    controller.setOscASync(true);
    QVERIFY(controller.oscillatorPreviewRevision() > revBeforeSync);
    QVERIFY(controller.oscillatorPreview(0, 64) != oscABeforeSync);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(synth_5_dialog_model_test, noteahead::Synth5DialogModelTest)
