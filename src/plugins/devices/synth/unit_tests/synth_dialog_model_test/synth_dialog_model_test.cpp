// This file is part of Noteahead.
// Copyright (C) 2026 Jussi Lind <jussi.lind@iki.fi>
//
#include "synth_dialog_model_test.hpp"
#include "../../../../../application/service/preset_service.hpp"
#include "../../../../../common/constants/application_keys.hpp"
#include "../../../../../common/constants/audio_keys.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/ui_keys.hpp"
#include "../../../../../domain/devices/device.hpp"
#include "../../../../../domain/dsp/lfo.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../synth_device.hpp"
#include "../../synth_dialog_model.hpp"
#include "../../synth_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QMetaProperty>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <memory>
#include <vector>

namespace noteahead {

void SynthDialogModelTest::test_requestSettings_shouldNotifyEveryProperty()
{
    // requestSettings() is what a dialog is refreshed by, and it refreshes by emitting each
    // property's notify signal one at a time. A property added without a line here has bindings
    // that never re-evaluate: its knob shows a stale value and looks broken, which is exactly what
    // happened twice while the fourth oscillator and the filter slopes were being added.
    //
    // Stated over the metaobject rather than as a list, or this test would need the same line
    // adding to it and would miss the next one just as easily.
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    const auto * meta = controller.metaObject();
    std::vector<std::unique_ptr<QSignalSpy>> spies;
    std::vector<QString> names;
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); i++) {
        const auto property = meta->property(i);
        // Writable ones only. The read-only lists -- waveform names, target names -- are what fills
        // a combo rather than what it holds, and they are refreshed by retranslate() instead.
        if (!property.hasNotifySignal() || !property.isWritable()) {
            continue;
        }
        spies.push_back(std::make_unique<QSignalSpy>(&controller, property.notifySignal()));
        names.push_back(QString::fromLatin1(property.name()));
    }
    QVERIFY(!spies.empty());

    controller.requestSettings();

    for (size_t i = 0; i < spies.size(); i++) {
        QVERIFY2(spies.at(i)->count() > 0, qPrintable(names.at(i) + " is never notified, so its control cannot refresh"));
    }
}

void SynthDialogModelTest::test_sampleRateChange_shouldUpdateHzValues()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    // Initially sample rate should be default
    QCOMPARE(controller.sampleRate(), static_cast<uint32_t>(Constants::defaultSampleRate()));

    synth->setLpfCutoff(0.5f);
    const auto initialHz = controller.cutoffToHz(controller.lpfCutoff());
    QVERIFY(initialHz > 0.0f);

    QSignalSpy cutoffSpy { &controller, &SynthDialogModel::lpfCutoffChanged };
    QSignalSpy srSpy { &controller, &SynthDialogModel::sampleRateChanged };

    // Change sample rate to something lower so maxFreq is affected (min(20000, sr*0.49))
    synth->setSampleRate(32000);

    QCOMPARE(srSpy.count(), 1);
    QCOMPARE(cutoffSpy.count(), 1);

    const auto newHz = controller.cutoffToHz(controller.lpfCutoff());
    const auto expectedHz = initialHz * ((32000.0f * 0.49f) / 20000.0f);
    QVERIFY2(std::abs(newHz - expectedHz) < 1.0f,
             QString("newHz: %1, initialHz: %2, expectedHz: %3").arg(newHz).arg(initialHz).arg(expectedHz).toUtf8().constData());
}

void SynthDialogModelTest::test_properties_shouldUpdateDeviceAndEmitSignals()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    // Common properties
    {
        QSignalSpy spy { &controller, &SynthDialogModel::volumeChanged };
        controller.setVolume(800);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.volume(), 800);
    }

    // Phase Randomness: percent of the knob's travel, through to the device
    {
        QSignalSpy spy { &controller, &SynthDialogModel::phaseRandomnessChanged };
        controller.setPhaseRandomness(400);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.phaseRandomness(), 400);
        QVERIFY(std::abs(synth->phaseRandomness() - 0.4f) < 1.0e-6f);
    }

    // VCO1
    {
        QSignalSpy spy { &controller, &SynthDialogModel::vco1WaveformChanged };
        controller.setVco1Waveform(1);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.vco1Waveform(), 1);
    }
    {
        QSignalSpy spy { &controller, &SynthDialogModel::vco1OctaveChanged };
        controller.setVco1Octave(1);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.vco1Octave(), 1);
    }
    // A knob's value binding only re-reads when its NOTIFY fires, and dragging a Slider whose value
    // is bound re-applies that binding: a property that changes the device but never announces it
    // leaves the handle springing straight back to where it started.
    {
        QSignalSpy spy { &controller, &SynthDialogModel::vco1RoundnessChanged };
        controller.setVco1Roundness(750);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.vco1Roundness(), 750);
    }
    {
        QSignalSpy spy { &controller, &SynthDialogModel::vco2RoundnessChanged };
        controller.setVco2Roundness(250);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.vco2Roundness(), 250);
    }
    {
        QSignalSpy spy { &controller, &SynthDialogModel::vco3RoundnessChanged };
        controller.setVco3Roundness(1000);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.vco3Roundness(), 1000);
    }

    // Filter
    {
        QSignalSpy spy { &controller, &SynthDialogModel::lpfCutoffChanged };
        controller.setLpfCutoff(600);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.lpfCutoff(), 600);
    }

    // Envelopes
    {
        QSignalSpy spy { &controller, &SynthDialogModel::ampCurveChanged };
        controller.setAmpCurve(700);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.ampCurve(), 700);
    }
    {
        QSignalSpy spy { &controller, &SynthDialogModel::modCurveChanged };
        controller.setModCurve(350);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.modCurve(), 350);
    }

    // LFO
    {
        QSignalSpy spy { &controller, &SynthDialogModel::lfoRateChanged };
        controller.setLfoRate(400);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.lfoRate(), 400);
    }
}

void SynthDialogModelTest::test_reset_shouldRestoreDefaultValues()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    controller.setVolume(100);
    QSignalSpy spy { &controller, &SynthDialogModel::volumeChanged };
    controller.reset();
    QVERIFY(spy.count() >= 1);
    QCOMPARE(controller.volume(), static_cast<int>(std::round(Constants::faderUnityPosition() * Constants::uiInternalScaling())));
}

void SynthDialogModelTest::test_octaveNames()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    const auto octaves = controller.octaveNames();
    QCOMPARE(octaves.size(), 5);
    // The dialogs index this list by octave + 2, so 8' has to stay in the middle.
    QCOMPARE(octaves.at(0), QString("32'"));
    QCOMPARE(octaves.at(1), QString("16'"));
    QCOMPARE(octaves.at(2), QString("8'"));
    QCOMPARE(octaves.at(3), QString("4'"));
    QCOMPARE(octaves.at(4), QString("2'"));

    // And the range the names cover has to be the range the synth actually accepts.
    controller.setVco1Octave(-2);
    QCOMPARE(controller.vco1Octave(), -2);
    controller.setVco1Octave(2);
    QCOMPARE(controller.vco1Octave(), 2);
}

void SynthDialogModelTest::test_squareWaveformIndex_shouldMatchWaveformNames()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    // The dialogs disable Roundness on everything but the pulse by comparing the VCO's waveform
    // against this index, so it has to keep pointing at the pulse in the list they show.
    const auto index = controller.squareWaveformIndex();
    QCOMPARE(controller.vcoWaveformNames().at(index), QString("Square"));
}

void SynthDialogModelTest::test_modTargetNames()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    const auto targets = controller.modTargetNames();
    QCOMPARE(targets.size(), 21);

    // The first four are what the Mod EG has always offered, and a project saved before the rest
    // were added stores one of these ordinals. They must not move.
    QCOMPARE(targets.at(0), QString("Pitch 1"));
    QCOMPARE(targets.at(1), QString("Pitch 2"));
    QCOMPARE(targets.at(2), QString("Pitch 3"));
    QCOMPARE(targets.at(3), QString("Cutoff"));
    // Appended with the fourth oscillator rather than placed beside Pitch 3, the ordinal being
    // written into every project.
    QCOMPARE(targets.at(10), QString("Pitch 4"));

    // Appended with the per-oscillator filter sections, in VCO order, low pass then high pass. The
    // ordinals are persisted, so these eight must stay where they are and in this order.
    QCOMPARE(targets.at(11), QString("VCO 1 LPF"));
    QCOMPARE(targets.at(12), QString("VCO 1 HPF"));
    QCOMPARE(targets.at(13), QString("VCO 2 LPF"));
    QCOMPARE(targets.at(14), QString("VCO 2 HPF"));
    QCOMPARE(targets.at(15), QString("VCO 3 LPF"));
    QCOMPARE(targets.at(16), QString("VCO 3 HPF"));
    QCOMPARE(targets.at(17), QString("VCO 4 LPF"));
    QCOMPARE(targets.at(18), QString("VCO 4 HPF"));
    // The multi engine's filter, appended after the oscillators' for the same reason.
    QCOMPARE(targets.at(19), QString("Multi LPF"));
    QCOMPARE(targets.at(20), QString("Multi HPF"));

    // Appended to bring the Mod EG up to the LFOs' destinations.
    QCOMPARE(targets.at(4), QString("Pitch"));
    QCOMPARE(targets.at(5), QString("Shape"));
    QCOMPARE(targets.at(6), QString("Volume"));
    QCOMPARE(targets.at(7), QString("Resonance"));
    QCOMPARE(targets.at(8), QString("Pan"));
    QCOMPARE(targets.at(9), QString("HPF Cutoff"));

    // And every one of them has to survive the parameter's clamp, which is the other half of
    // widening an enum: the range the value is stored in has to grow with it.
    for (int target = 0; target < targets.size(); target++) {
        controller.setModTarget(target);
        QCOMPARE(controller.modTarget(), target);
    }
}

void SynthDialogModelTest::test_voiceModes()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    const auto modes = controller.voiceModes();
    QCOMPARE(modes.size(), 6);
    // The order is the serialized VoiceMode ordinal, so it is append-only: reordering these would
    // change the voice mode of every project saved before the change.
    QCOMPARE(modes.at(0), QString("Poly"));
    QCOMPARE(modes.at(1), QString("Unison"));
    QCOMPARE(modes.at(2), QString("Dual"));
    QCOMPARE(modes.at(3), QString("Supersaw"));
    QCOMPARE(modes.at(4), QString("Drift"));
    QCOMPARE(modes.at(5), QString("Mono"));
}

void SynthDialogModelTest::test_lfoEngagementProperties_shouldRoundTripThroughTheDevice()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    // Four near-identical accessors across two LFOs, which is exactly where one wrong member goes
    // unnoticed, so each is driven the way QML drives it: write the UI value, read it back.
    const QStringList properties { "lfoDelay", "lfoFade", "lfo2Delay", "lfo2Fade" };
    for (const auto & name : properties) {
        const int written = 321;
        QVERIFY2(controller.setProperty(name.toUtf8().constData(), written), qPrintable(name));
        QVERIFY2(controller.property(name.toUtf8().constData()).toInt() == written, qPrintable(name));
    }
}

void SynthDialogModelTest::test_lfoTargetNames()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    const auto targets = controller.lfoTargetNames();
    QCOMPARE(targets.size(), 23);
    // The order is the serialized LfoTarget ordinal, so it is append-only: reordering these would
    // change the LFO destination of every project saved before the change.
    QCOMPARE(targets.at(0), QString("Pitch"));
    QCOMPARE(targets.at(1), QString("Shape"));
    QCOMPARE(targets.at(2), QString("Cutoff"));
    QCOMPARE(targets.at(3), QString("Volume"));
    QCOMPARE(targets.at(4), QString("Resonance"));
    QCOMPARE(targets.at(10), QString("Pitch 4"));
    QCOMPARE(targets.at(5), QString("Pan"));
    QCOMPARE(targets.at(6), QString("Pitch 1"));
    QCOMPARE(targets.at(7), QString("Pitch 2"));
    QCOMPARE(targets.at(8), QString("Pitch 3"));
    // Appended, not inserted: everything above keeps the ordinal it had.
    QCOMPARE(targets.at(9), QString("HPF Cutoff"));

    // Appended with the per-oscillator filter sections, in VCO order, low pass then high pass. The
    // ordinals are persisted, so these eight must stay where they are and in this order.
    QCOMPARE(targets.at(11), QString("VCO 1 LPF"));
    QCOMPARE(targets.at(12), QString("VCO 1 HPF"));
    QCOMPARE(targets.at(13), QString("VCO 2 LPF"));
    QCOMPARE(targets.at(14), QString("VCO 2 HPF"));
    QCOMPARE(targets.at(15), QString("VCO 3 LPF"));
    QCOMPARE(targets.at(16), QString("VCO 3 HPF"));
    QCOMPARE(targets.at(17), QString("VCO 4 LPF"));
    QCOMPARE(targets.at(18), QString("VCO 4 HPF"));
    // The multi engine's filter, appended after the oscillators' for the same reason.
    QCOMPARE(targets.at(19), QString("Multi LPF"));
    QCOMPARE(targets.at(20), QString("Multi HPF"));
    // The delay's feedback filters, appended after those.
    QCOMPARE(targets.at(21), QString("Delay LPF"));
    QCOMPARE(targets.at(22), QString("Delay HPF"));

    // LFO 2 offers the same destinations.
    QCOMPARE(controller.lfo2TargetNames(), targets);

    // And the whole range the names cover has to survive the parameter clamp.
    for (int target = 0; target < targets.size(); target++) {
        controller.setLfoTarget(target);
        QCOMPARE(controller.lfoTarget(), target);
        controller.setLfo2Target(target);
        QCOMPARE(controller.lfo2Target(), target);
    }
}

void SynthDialogModelTest::test_scopeActive_shouldFollowShownInstance()
{
    const auto synthA = std::make_shared<SynthDevice>("Synth A");
    const auto synthB = std::make_shared<SynthDevice>("Synth B");
    SynthDialogModel controller { synthA };

    // Nothing captures until the scope is shown.
    QVERIFY(!synthA->scope().active());

    // Showing the scope enables capture on the current instance only.
    controller.setScopeActive(true);
    QVERIFY(synthA->scope().active());
    QVERIFY(!synthB->scope().active());

    // Switching instance while the scope is shown must move capture to the new instance and stop
    // it on the old one, so a device that is no longer displayed never keeps capturing.
    controller.setDevice(synthB);
    QVERIFY(!synthA->scope().active());
    QVERIFY(synthB->scope().active());

    // Hiding the scope stops all capture.
    controller.setScopeActive(false);
    QVERIFY(!synthB->scope().active());
}

void SynthDialogModelTest::test_oscillatorPreview_shapeChange_shouldNotifyPreview()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    QSignalSpy spy { &controller, &SynthDialogModel::oscillatorPreviewChanged };
    const auto before = controller.oscillatorPreview(1, 64);

    controller.setVco2Shape(8000);

    QVERIFY(spy.count() >= 1);
    const auto after = controller.oscillatorPreview(1, 64);
    QCOMPARE(after.size(), 64);
    QVERIFY(after != before);
}

void SynthDialogModelTest::test_parameterAutomation_announced_shouldRefreshWhenTheChangeLands()
{
    // The audio thread that applies an automation signals nothing: the playback that schedules it
    // announces it, and the dialog re-reads the device when the change lands
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    QSignalSpy spy { &controller, &SynthDialogModel::hpfCutoffChanged };

    emit synth->parameterAutomationScheduled(80);
    QTest::qWait(30);
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 1000);
}

void SynthDialogModelTest::test_parameterAutomation_savedWhileShown_shouldKeepTheAuthoredValue()
{
    // Saving in the middle of an automation once wrote the knob where the automation had taken it.
    // The dialog now follows the automation, so the refresh must read the live value and write
    // nothing: what is saved is still the value the user set.
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    const auto key = Constants::NahdXml::xmlKeyHpfCutoff().toStdString();
    synth->setHpfCutoff(0.1f);
    QVERIFY(synth->applyParameterAutomation(key, ParameterAutomation::Mode::Absolute, 0.7));

    QSignalSpy spy { &controller, &SynthDialogModel::hpfCutoffChanged };
    emit synth->parameterAutomationScheduled(0);
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 1000);
    // What the knob now shows is the automation
    QCOMPARE(controller.hpfCutoff(), static_cast<int>(std::round(0.7 * Constants::uiInternalScaling())));

    QString xml;
    {
        NahdXmlWriter writer { xml };
        synth->serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    SynthDevice saved { "Saved" };
    saved.deserializeFromXml(reader);
    QVERIFY2(std::abs(saved.hpfCutoff() - 0.1f) < 1.0e-3f, qPrintable(QString::number(saved.hpfCutoff())));
    QVERIFY(synth->parameter(key)->get().isAutomated());
}

void SynthDialogModelTest::test_loadPreset_shouldShowTheLoadedPreset()
{
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };

    // The dialog binds the combo box to this and asks only for a load, so a load that does not move
    // it leaves the box reading its previous entry.
    controller.loadPreset(2);
    QCOMPARE(controller.currentPresetIndex(), 2);
    QCOMPARE(controller.presetNames().size(), static_cast<int>(SynthPresets::presets().size()));
}

void SynthDialogModelTest::test_presetNames_withUserPresets_shouldContinueTheFactoryNumbering()
{
    QTemporaryDir root;
    const auto presetService = std::make_shared<PresetService>(root.path());
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    controller.setPresetService(presetService);

    const auto factoryCount = static_cast<int>(SynthPresets::presets().size());
    QCOMPARE(controller.presetNames().size(), factoryCount);

    QVERIFY(controller.saveUserPreset("My Lead"));

    const auto names = controller.presetNames();
    QCOMPARE(names.size(), factoryCount + 1);
    // The user's own sit at the end of the factory numbering rather than starting one of their own,
    // and are marked so that the two can still be told apart.
    QCOMPARE(names.last(), QString { "%1: My Lead%2" }.arg(factoryCount, 3, 10, QChar { '0' }).arg(Constants::userPresetMarker()));
}

void SynthDialogModelTest::test_loadPreset_userPreset_shouldApplyTheStoredPatch()
{
    QTemporaryDir root;
    const auto presetService = std::make_shared<PresetService>(root.path());
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    controller.setPresetService(presetService);

    synth->setLpfCutoff(0.75f);
    QVERIFY(controller.saveUserPreset("My Lead"));

    const auto factoryCount = static_cast<int>(SynthPresets::presets().size());

    // A factory preset in between, so that what the user preset restores cannot be what was already
    // in the device
    controller.loadPreset(0);
    QVERIFY(std::abs(synth->lpfCutoff() - 0.75f) > 0.001f);

    controller.loadPreset(factoryCount);
    QCOMPARE(controller.currentPresetIndex(), factoryCount);
    QVERIFY(controller.currentPresetIsUserPreset());
    QCOMPARE(controller.currentUserPresetName(), QString { "My Lead" });
    QVERIFY(std::abs(synth->lpfCutoff() - 0.75f) < 0.001f);
}

void SynthDialogModelTest::test_saveUserPreset_shouldSelectWhatWasJustSaved()
{
    QTemporaryDir root;
    const auto presetService = std::make_shared<PresetService>(root.path());
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    controller.setPresetService(presetService);

    QSignalSpy spy { &controller, &SynthDialogModel::presetNamesChanged };

    QVERIFY(controller.saveUserPreset("Zither"));
    QVERIFY(controller.saveUserPreset("Apex"));

    QCOMPARE(spy.count(), 2);
    // Sorted by name, so the one just saved is not the last one -- the selection has to follow the
    // preset rather than the end of the list.
    QCOMPARE(controller.currentPresetIndex(), static_cast<int>(SynthPresets::presets().size()));
    QCOMPARE(controller.currentUserPresetName(), QString { "Apex" });
}

void SynthDialogModelTest::test_deleteCurrentUserPreset_factoryPreset_shouldDeleteNothing()
{
    QTemporaryDir root;
    const auto presetService = std::make_shared<PresetService>(root.path());
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    controller.setPresetService(presetService);

    QVERIFY(controller.saveUserPreset("My Lead"));

    controller.loadPreset(0);
    QVERIFY(!controller.currentPresetIsUserPreset());
    QVERIFY(!controller.deleteCurrentUserPreset());
    QCOMPARE(controller.presetNames().size(), static_cast<int>(SynthPresets::presets().size()) + 1);
}

void SynthDialogModelTest::test_deleteCurrentUserPreset_shouldDropItFromTheList()
{
    QTemporaryDir root;
    const auto presetService = std::make_shared<PresetService>(root.path());
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    SynthDialogModel controller { synth };
    controller.setPresetService(presetService);

    QVERIFY(controller.saveUserPreset("My Lead"));
    QVERIFY(controller.deleteCurrentUserPreset());

    const auto factoryCount = static_cast<int>(SynthPresets::presets().size());
    QCOMPARE(controller.presetNames().size(), factoryCount);
    // The selection was on the deleted preset, which was also the last entry: it must land inside
    // the list that is left rather than one past its end.
    QCOMPARE(controller.currentPresetIndex(), factoryCount - 1);
    QVERIFY(!controller.currentPresetIsUserPreset());
}

void SynthDialogModelTest::test_lfoRateDivider_shouldReachTheDevice()
{
    const auto synth = std::make_shared<SynthDevice>("Divider");
    SynthDialogModel controller { synth };
    QCOMPARE(controller.maxLfoRateDivider(), Lfo::MaxRateDivider);

    QSignalSpy spy { &controller, &SynthDialogModel::lfoRateDividerChanged };
    controller.setLfoRateDivider(8);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(controller.lfoRateDivider(), 8);
    QCOMPARE(synth->lfoRateDivider(), 8);

    QSignalSpy spy2 { &controller, &SynthDialogModel::lfo2RateDividerChanged };
    controller.setLfo2RateDivider(64);
    QCOMPARE(spy2.count(), 1);
    QCOMPARE(synth->lfo2RateDivider(), 64);
}

void SynthDialogModelTest::test_chorus_properties_shouldReachTheDevice()
{
    const auto synth = std::make_shared<SynthDevice>("Chorus");
    SynthDialogModel controller { synth };
    const auto scaling = Constants::uiInternalScaling();

    controller.setChorusRate(static_cast<int>(0.3 * scaling));
    controller.setChorusDepth(static_cast<int>(0.6 * scaling));
    controller.setChorusDelay(static_cast<int>(0.2 * scaling));
    controller.setChorusWidth(static_cast<int>(0.7 * scaling));
    controller.setChorusMix(static_cast<int>(0.4 * scaling));

    QVERIFY(std::abs(synth->chorusRate() - 0.3f) < 0.001f);
    QVERIFY(std::abs(synth->chorusDepth() - 0.6f) < 0.001f);
    QVERIFY(std::abs(synth->chorusDelay() - 0.2f) < 0.001f);
    QVERIFY(std::abs(synth->chorusWidth() - 0.7f) < 0.001f);
    QVERIFY(std::abs(synth->chorusMix() - 0.4f) < 0.001f);
    QCOMPARE(controller.chorusMix(), static_cast<int>(0.4 * scaling));
}

void SynthDialogModelTest::test_vpm_properties_shouldReachTheDevice()
{
    const auto synth = std::make_shared<SynthDevice>("VPM");
    SynthDialogModel controller { synth };
    const auto scaling = Constants::uiInternalScaling();

    QSignalSpy engineSpy { &controller, &SynthDialogModel::multiEngineChanged };
    controller.setMultiEngine(static_cast<int>(MultiEngine::Engine::Vpm));
    // The engine switch changes which controls are shown, so it has to say so at once.
    QVERIFY(engineSpy.count() > 0);
    controller.setMultiOctave(2);
    controller.setVpmType(static_cast<int>(MultiEngine::VpmType::Air2));
    controller.setVpmRatioOffset(5);
    controller.setVpmFeedback(static_cast<int>(0.1 * scaling));
    controller.setVpmNoiseDepth(static_cast<int>(0.2 * scaling));
    controller.setVpmShapeModInt(static_cast<int>(0.3 * scaling));
    controller.setVpmModAttack(static_cast<int>(0.6 * scaling));
    controller.setVpmModDecay(static_cast<int>(0.7 * scaling));
    controller.setVpmModKeyTrack(static_cast<int>(0.8 * scaling));

    QCOMPARE(synth->multiEngine(), MultiEngine::Engine::Vpm);
    QCOMPARE(synth->multiOctave(), 2);
    QCOMPARE(synth->vpmType(), MultiEngine::VpmType::Air2);
    QCOMPARE(synth->vpmRatioOffset(), 5);
    QVERIFY(std::abs(synth->vpmFeedback() - 0.1f) < 0.001f);
    QVERIFY(std::abs(synth->vpmNoiseDepth() - 0.2f) < 0.001f);
    QVERIFY(std::abs(synth->vpmShapeModInt() - 0.3f) < 0.001f);
    QVERIFY(std::abs(synth->vpmModAttack() - 0.6f) < 0.001f);
    QVERIFY(std::abs(synth->vpmModDecay() - 0.7f) < 0.001f);
    QVERIFY(std::abs(synth->vpmModKeyTrack() - 0.8f) < 0.001f);
    QCOMPARE(controller.vpmModKeyTrack(), static_cast<int>(0.8 * scaling));
}

void SynthDialogModelTest::test_vpmNames_shouldMatchTheEngine()
{
    const SynthDialogModel controller { std::make_shared<SynthDevice>("VPM") };
    // A combo's index is what is stored, so each list has to follow its enum exactly.
    QCOMPARE(controller.multiEngineNames().size(), 2);
    QCOMPARE(controller.vpmTypeNames().size(), static_cast<qsizetype>(MultiEngine::VpmTypeCount));
    QCOMPARE(controller.vpmTypeNames().last(), QString { "Throat" });
    QCOMPARE(controller.vpmRatioOffsetNames().size(), static_cast<qsizetype>(MultiEngine::vpmRatioOffsets().size()));
    QCOMPARE(controller.vpmRatioOffsetNames().at(static_cast<qsizetype>(MultiEngine::VpmRatioOffsetUnity)), QString { "1:1" });
    QCOMPARE(controller.multiOctaveNames().at(controller.multiOctave()), QString { "8'" });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(synth_dialog_model_test, noteahead::SynthDialogModelTest)
