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

#include "ju_synth_08_dialog_model_test.hpp"
#include "../../ju_synth_08_device.hpp"
#include "../../ju_synth_08_dialog_model.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QMetaProperty>
#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <vector>

using namespace noteahead;

void JuSynth08DialogModelTest::test_deviceBindingAndSettings()
{
    auto device = std::make_shared<JuSynth08Device>("JU Synth 08");
    JuSynth08DialogModel controller { device };

    QCOMPARE(controller.device(), device);
    QCOMPARE(controller.property("displayName").toString(), QString("JU Synth 08"));
    QVERIFY(!controller.factoryPresetNames().isEmpty());
}

void JuSynth08DialogModelTest::test_presetLoading()
{
    auto device = std::make_shared<JuSynth08Device>("JU Synth 08");
    JuSynth08DialogModel controller { device };

    QSignalSpy spy { &controller, &JuSynth08DialogModel::crossModChanged };

    const auto presetNames = controller.factoryPresetNames();
    QVERIFY(presetNames.size() > 1);

    controller.loadPreset(0);
    controller.loadPreset(1);

    QVERIFY(spy.count() >= 1);
}

void JuSynth08DialogModelTest::test_propertiesRoundtrip()
{
    auto device = std::make_shared<JuSynth08Device>("JU Synth 08");
    JuSynth08DialogModel controller { device };

    controller.setVcfSlope(0);
    QCOMPARE(controller.vcfSlope(), 0);

    controller.setCrossMod(750);
    QCOMPARE(controller.crossMod(), 750);

    controller.setUnisonDetune(350);
    QCOMPARE(controller.unisonDetune(), 350);

    controller.setSync(true);
    QVERIFY(controller.sync());
}

void JuSynth08DialogModelTest::test_requestSettings_shouldNotifyEveryProperty()
{
    JuSynth08DialogModel controller { std::make_shared<JuSynth08Device>("JU Synth 08") };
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
    QVERIFY(spies.size() > 40);

    controller.requestSettings();

    for (size_t i = 0; i < spies.size(); i++) {
        QVERIFY2(spies.at(i)->count() > 0, qPrintable(names.at(i) + " is never notified"));
    }
}

NOTEAHEAD_GUILESS_TEST_MAIN(ju_synth_08_dialog_model_test, JuSynth08DialogModelTest)
