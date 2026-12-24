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

#include "kick_synth_fm_dialog_model_test.hpp"

#include "../../../../../application/service/preset_service.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/parameter_mapper.hpp"
#include "../../../../../view/controllers/drum_hit_waveform_model.hpp"
#include "../../kick_synth_fm_device.hpp"
#include "../../kick_synth_fm_dialog_model.hpp"
#include "../../kick_synth_fm_keys.hpp"
#include "../../kick_synth_fm_operator_controller.hpp"
#include "../../kick_synth_fm_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

KickSynthFmOperatorController & operatorAt(const KickSynthFmDialogModel & model, int index)
{
    return *qobject_cast<KickSynthFmOperatorController *>(model.operators().at(index).value<QObject *>());
}

} // namespace

void KickSynthFmDialogModelTest::test_operatorProperties_shouldReachDeviceAndNotify()
{
    const auto device = std::make_shared<KickSynthFmDevice>("Kick FM");
    KickSynthFmDialogModel model { device };

    auto & op2 { operatorAt(model, 1) };
    QSignalSpy spy { &op2, &KickSynthFmOperatorController::changed };

    op2.setEnabled(false);
    op2.setWaveform(3);
    op2.setRatio(650);
    op2.setLevel(800);
    op2.setAttack(120);
    op2.setDecay(420);
    op2.setCurve(710);

    QVERIFY(!op2.enabled());
    QCOMPARE(device->knob(Xml::xmlKeyOperatorEnabled(1)), 0.0f);
    QCOMPARE(device->discrete(Xml::xmlKeyOperatorWaveform(1)), 3);
    QCOMPARE(device->knob(Xml::xmlKeyOperatorRatio(1)), 0.65f);
    QCOMPARE(device->knob(Xml::xmlKeyOperatorLevel(1)), 0.8f);
    QCOMPARE(device->knob(Xml::xmlKeyOperatorAttack(1)), 0.12f);
    QCOMPARE(device->knob(Xml::xmlKeyOperatorDecay(1)), 0.42f);
    QCOMPARE(device->knob(Xml::xmlKeyOperatorCurve(1)), 0.71f);
    QVERIFY(spy.count() >= 7);
}

void KickSynthFmDialogModelTest::test_algorithmChange_shouldUpdateRoutingRoles()
{
    const auto device = std::make_shared<KickSynthFmDevice>("Kick FM");
    KickSynthFmDialogModel model { device };

    model.setAlgorithm(0); // Serial: 4>3>2>1
    QVERIFY(operatorAt(model, 0).carrier());
    QVERIFY(!operatorAt(model, 1).carrier());
    QCOMPARE(operatorAt(model, 0).modulatedBy(), QVariantList { 2 });

    model.setAlgorithm(7); // Additive: all carriers
    for (int i { 0 }; i < 4; i++) {
        QVERIFY(operatorAt(model, i).carrier());
        QVERIFY(operatorAt(model, i).modulatedBy().isEmpty());
    }
    QVERIFY(operatorAt(model, 3).feedbackOperator());
    QVERIFY(!operatorAt(model, 0).feedbackOperator());
}

void KickSynthFmDialogModelTest::test_tuneNoteSelector_shouldSetHzAndMatchNearestNote()
{
    const auto device = std::make_shared<KickSynthFmDevice>("Kick FM");
    KickSynthFmDialogModel model { device };

    const auto choices = model.tuneNoteChoices();
    QVERIFY(!choices.isEmpty());
    // Default Init is 48.0 Hz (between F#1 = 46.2 Hz and G-1 = 49.0 Hz)
    QCOMPARE(model.tuneNoteIndex(), -1);

    model.setTuneNote(36); // C-3 = 65.41 Hz
    const int idx { model.tuneNoteIndex() };
    QVERIFY(idx >= 0);
    QCOMPARE(choices.at(idx).toMap().value("midiNote").toInt(), 36);
    QCOMPARE(choices.at(idx).toMap().value("note").toString(), QString { "C-3" });

    const double hz { ParameterMapper::mapExponential(static_cast<double>(device->knob(Xml::xmlKeyFrequency())), KickSynthFmDevice::MinFrequency, KickSynthFmDevice::MaxFrequency) };
    QVERIFY2(std::abs(hz - 65.406) < 0.05, qPrintable(QString::number(hz)));
}

void KickSynthFmDialogModelTest::test_globalAndNoiseProperties_shouldReachDeviceAndNotify()
{
    const auto device = std::make_shared<KickSynthFmDevice>("Kick FM");
    KickSynthFmDialogModel model { device };

    QSignalSpy driveSpy { &model, &KickSynthFmDialogModel::driveChanged };
    QSignalSpy driveModeSpy { &model, &KickSynthFmDialogModel::driveModeChanged };
    QSignalSpy noiseEnabledSpy { &model, &KickSynthFmDialogModel::noiseEnabledChanged };
    QSignalSpy chromaticSpy { &model, &KickSynthFmDialogModel::chromaticChanged };

    model.setDrive(450);
    model.setDriveMode(static_cast<int>(KickSynthFmDevice::DriveMode::Fold));
    model.setNoiseEnabled(false);
    model.setNoiseLevel(600);
    model.setNoiseModulation(350);
    model.setNoiseTarget(2);
    model.setChromatic(true);

    QCOMPARE(model.drive(), 450);
    QCOMPARE(model.driveMode(), static_cast<int>(KickSynthFmDevice::DriveMode::Fold));
    QVERIFY(!model.noiseEnabled());
    QCOMPARE(model.noiseLevel(), 600);
    QCOMPARE(model.noiseModulation(), 350);
    QCOMPARE(model.noiseTarget(), 2);
    QVERIFY(model.chromatic());

    QVERIFY(driveSpy.count() >= 1);
    QVERIFY(driveModeSpy.count() >= 1);
    QVERIFY(noiseEnabledSpy.count() >= 1);
    QVERIFY(chromaticSpy.count() >= 1);
}

void KickSynthFmDialogModelTest::test_presets_factoryAndUser_shouldRoundTrip()
{
    QTemporaryDir root {};
    const auto presetService = std::make_shared<PresetService>(root.path());
    const auto device = std::make_shared<KickSynthFmDevice>("Kick FM");
    KickSynthFmDialogModel model { device };
    model.setPresetService(presetService);

    const auto names = model.presetNames();
    QCOMPARE(names.size(), static_cast<int>(KickSynthFmPresets::presets().size()));
    QCOMPARE(names.size(), 21);

    model.loadPreset(4);
    QCOMPARE(model.currentPresetIndex(), 4);
    QVERIFY(!model.currentPresetIsUserPreset());

    model.setFeedback(777);
    QVERIFY(model.saveUserPreset("My FM Kick"));
    QCOMPARE(model.presetNames().size(), 22);

    model.loadPreset(0);
    QVERIFY(model.feedback() != 777);

    model.loadPreset(21);
    QVERIFY(model.currentPresetIsUserPreset());
    QCOMPARE(model.currentUserPresetName(), QString { "My FM Kick" });
    QVERIFY(std::abs(model.feedback() - 777) <= 1);
}

void KickSynthFmDialogModelTest::test_waveformPreview_shouldScheduleAndRender()
{
    const auto device = std::make_shared<KickSynthFmDevice>("Kick FM");
    KickSynthFmDialogModel model { device };

    auto * waveform { qobject_cast<DrumHitWaveformModel *>(model.waveform()) };
    QVERIFY(waveform != nullptr);
    waveform->setRequest(64, true);

    QTRY_VERIFY_WITH_TIMEOUT(!waveform->waveformData().isEmpty(), 2000);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(kick_synth_fm_dialog_model_test, noteahead::KickSynthFmDialogModelTest)
