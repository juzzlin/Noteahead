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

#include "magic_master_dialog_model_test.hpp"

#include "../../../../../application/service/device_service.hpp"
#include "../../../../../application/service/editor_service.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/effects/effect_factory.hpp"
#include "../../../../../infra/audio/audio_engine.hpp"
#include "../../../../../infra/audio/backend/sndfile_reader.hpp"
#include "../../../../../infra/data_service.hpp"
#include "../../../../../view/controllers/effect_rack_controller.hpp"
#include "../../magic_master.hpp"
#include "../../magic_master_dialog_model.hpp"
#include "../../magic_master_keys.hpp"
#include "../../magic_master_profile_learner.hpp"
#include "../../magic_master_profile_library.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

namespace noteahead {

void MagicMasterDialogModelTest::test_telemetryAndCalibrationClear_shouldReflectEffectState()
{
    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(MagicMaster::typeIdString()));

    MagicMasterDialogModel model;
    model.setRack(&controller);
    model.setEffectIndex(0);

    const auto mm { std::dynamic_pointer_cast<MagicMaster>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(mm);

    SongContext ctx {};
    ctx.hasSongData = true;
    ctx.bpm = 136.0;
    ctx.lowestBassHz = 38.0;
    ctx.hasSubOr808 = true;
    ctx.summaryText = "136 BPM Test Summary";
    mm->setSongContext(ctx);

    MasterCalibration cal {};
    cal.valid = true;
    cal.autoEqBandDb = { 1.0, 1.5, -2.0, 0.0, 0.5, -1.0, 0.5 };
    cal.measuredInputLufs = -14.0;
    mm->setCalibration(cal);

    mm->setSampleRate(48000.0);
    const size_t frames { 1024 };
    std::vector<double> buf(frames * 2, 0.0);
    for (size_t i = 0; i < frames; i++) {
        const double s { 0.5 * std::sin(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / 48000.0) };
        buf[i * 2] = s;
        buf[i * 2 + 1] = s;
    }
    AudioContext audioCtx { .buffer = buf, .frameCount = static_cast<uint32_t>(frames), .sampleRate = 48000 };
    mm->process(audioCtx);

    QVERIFY(model.isCalibrated());
    QCOMPARE(model.songContextSummary(), QString { "136 BPM Test Summary" });
    QVERIFY(model.truePeakHoldDb() > -10.0f);
    QVERIFY(std::abs(model.limiterBoostDb() - 4.8f) < 0.05f);
    QVERIFY(std::abs(model.autoEqBandDb(2) - (-2.0f)) < 0.05f);
    QVERIFY(std::abs(model.autoEqMaxMoveDb()) >= 1.95f);

    QCOMPARE(model.autoEqBandLabel(0), QString { "40 Hz" });
    QCOMPARE(model.autoEqBandLabel(1), QString { "85 Hz" });
    QCOMPARE(model.autoEqBandLabel(2), QString { "200 Hz" });
    QCOMPARE(model.autoEqBandLabel(3), QString { "500 Hz" });
    QCOMPARE(model.autoEqBandLabel(4), QString { "1.4 kHz" });
    QCOMPARE(model.autoEqBandLabel(5), QString { "4.8 kHz" });
    QCOMPARE(model.autoEqBandLabel(6), QString { "13 kHz" });
    QCOMPARE(model.autoEqBandLabel(-1), QString {});
    QCOMPARE(model.autoEqBandLabel(7), QString {});

    if (const auto eqParam { mm->parameter(Constants::NahdXml::xmlKeyEqEnabled().toStdString()) }; eqParam) {
        eqParam->get().setValue(0.0f);
    }
    mm->sync();
    mm->process(audioCtx);
    QCOMPARE(model.autoEqBandDb(2), 0.0f);
    QCOMPARE(model.autoEqMaxMoveDb(), 0.0f);

    model.clearCalibration();
    QVERIFY(!model.isCalibrated());

    model.resetMeters();
    QVERIFY(model.truePeakHoldDb() <= -69.5f);
}

void MagicMasterDialogModelTest::test_resetToneEq_shouldResetOnlyToneBandsToZero()
{
    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(MagicMaster::typeIdString()));

    MagicMasterDialogModel model;
    model.setRack(&controller);
    model.setEffectIndex(0);

    const auto mm { std::dynamic_pointer_cast<MagicMaster>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(mm);

    namespace C = Constants::NahdXml;
    controller.setParameterValue(0, C::xmlKeyLowGain(), MagicMaster::toneGainPosition(3.0));
    controller.setParameterValue(0, C::xmlKeyMidGain(), MagicMaster::toneGainPosition(-2.0));
    controller.setParameterValue(0, C::xmlKeyHighGain(), MagicMaster::toneGainPosition(1.5));
    controller.setParameterValue(0, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-11.0));
    controller.setParameterValue(0, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::PopVocal));

    QVERIFY(std::abs(mm->lowGainDb() - 3.0) < 0.05);
    QVERIFY(std::abs(mm->midGainDb() - (-2.0)) < 0.05);
    QVERIFY(std::abs(mm->highGainDb() - 1.5) < 0.05);

    model.resetToneEq();

    QVERIFY(std::abs(mm->lowGainDb()) < 0.01);
    QVERIFY(std::abs(mm->midGainDb()) < 0.01);
    QVERIFY(std::abs(mm->highGainDb()) < 0.01);
    QVERIFY(std::abs(mm->thresholdDb() - (-11.0)) < 0.05);
    QCOMPARE(mm->eqProfile(), MagicMaster::EqProfile::PopVocal);

    const int revBefore { controller.revision() };
    model.notifyRackParametersChanged();
    QVERIFY(controller.revision() > revBefore);
}

void MagicMasterDialogModelTest::test_learnedProfileLibrary_andModelActions_shouldPersistAndApply()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // Write a short synthetic 16-bit stereo WAV file to verify SndFileReader folder scan & offline learning
    const QString wavPath { tempDir.filePath("ref_trance.wav") };
    {
        SndFileReader writer;
        AudioFileReader::Info info {};
        info.samplerate = 48000;
        info.channels = 2;
        info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;
        QVERIFY(writer.open(wavPath.toStdString(), AudioFileReader::Mode::Write, info));
        const size_t frames { 48000 };
        std::vector<float> audio(frames * 2, 0.0f);
        for (size_t i = 0; i < frames; i++) {
            const double t { static_cast<double>(i) / 48000.0 };
            const float l { static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 60.0 * t) + 0.15 * std::sin(2.0 * std::numbers::pi * 2000.0 * t)) };
            const float r { static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 60.0 * t) + 0.12 * std::cos(2.0 * std::numbers::pi * 2000.0 * t)) };
            audio[i * 2] = l;
            audio[i * 2 + 1] = r;
        }
        QCOMPARE(writer.writeFloat(audio), static_cast<int64_t>(frames));
        writer.close();
    }

    const auto scanned { MagicMasterProfileLibrary::scanFolderForAudioFiles(tempDir.path()) };
    QCOMPARE(scanned.size(), 1);
    QCOMPARE(scanned.first(), wavPath);

    const auto learned { MagicMasterProfileLibrary::learnFromFiles("DarudeRef", scanned) };
    QVERIFY(learned.valid);
    QCOMPARE(learned.name, std::string { "DarudeRef" });
    QCOMPARE(learned.sourceTrackCount, size_t { 1 });

    const QString libDir { tempDir.filePath("profiles") };
    MagicMasterProfileLibrary library { libDir };
    QVERIFY(library.saveProfile(learned));
    QCOMPARE(library.listProfileNames(), QStringList { QStringLiteral("DarudeRef") });
    const auto reloaded { library.loadProfile("DarudeRef") };
    QVERIFY(reloaded.has_value());
    QCOMPARE(reloaded->name, learned.name);
    QVERIFY(std::abs(reloaded->targetLufs - learned.targetLufs) < 1.0e-4);

    // Wire up MagicMasterDialogModel and verify applyLearnedProfile / matchLearnedProfileLoudness / deleteLearnedProfile
    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(MagicMaster::typeIdString()));

    MagicMasterDialogModel model;
    model.setProfileLibraryRoot(libDir);
    model.setRack(&controller);
    model.setEffectIndex(0);

    QCOMPARE(model.learnedProfileNames(), QStringList { QStringLiteral("DarudeRef") });
    const auto details { model.learnedProfileDetails("DarudeRef") };
    QVERIFY(details.value("valid").toBool());
    QCOMPARE(details.value("trackCount").toInt(), 1);

    model.applyLearnedProfile("DarudeRef");
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(mm);
    QCOMPARE(mm->eqProfile(), MagicMaster::EqProfile::Custom);
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("DarudeRef"));
    QCOMPARE(model.activeCustomProfileTrackCount(), 1);

    const double prevThreshold { mm->thresholdDb() };
    MasterProfile loudProfile { learned };
    loudProfile.targetLufs = -8.0;
    QVERIFY(library.saveProfile(loudProfile));
    model.applyLearnedProfile("DarudeRef");
    model.matchLearnedProfileLoudness();
    QVERIFY2(mm->thresholdDb() < prevThreshold, qPrintable(QString { "newThresh=%1 prev=%2" }.arg(mm->thresholdDb()).arg(prevThreshold)));

    // Verify rename rejects invalid/conflicting names and preserves active & stored data on valid rename
    QVERIFY(!model.renameLearnedProfile("DarudeRef", "   "));
    QVERIFY(!model.renameLearnedProfile("DarudeRef", "DarudeRef"));
    MasterProfile secondProfile { learned };
    secondProfile.name = "ExistingProfile";
    QVERIFY(library.saveProfile(secondProfile));
    QVERIFY(!model.renameLearnedProfile("DarudeRef", "ExistingProfile"));

    QVERIFY(model.renameLearnedProfile("DarudeRef", "TranceRef"));
    QCOMPARE(model.learnedProfileNames(), QStringList({ QStringLiteral("ExistingProfile"), QStringLiteral("TranceRef") }));
    QVERIFY(!library.loadProfile("DarudeRef").has_value());
    QVERIFY(!QFileInfo::exists(library.profileFilePath("DarudeRef")));
    const auto renamed { library.loadProfile("TranceRef") };
    QVERIFY(renamed.has_value());
    QCOMPARE(renamed->name, std::string { "TranceRef" });
    QCOMPARE(renamed->sourceTrackCount, size_t { 1 });
    QVERIFY(std::abs(renamed->targetLufs - (-8.0)) < 1.0e-4);
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("TranceRef"));
    QCOMPARE(mm->customProfile().name, std::string { "TranceRef" });

    model.deleteLearnedProfile("ExistingProfile");
    model.deleteLearnedProfile("TranceRef");
    QVERIFY(model.learnedProfileNames().isEmpty());
    // Embedded active profile on the track stays valid until switched away
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("TranceRef"));
}

void MagicMasterDialogModelTest::test_matchLufsToggle_shouldRestoreThresholdAndDisengageOnEdits()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString libDir { tempDir.filePath("profiles") };
    MagicMasterProfileLibrary library { libDir };

    MasterProfile profileA {};
    profileA.name = "ProfileA";
    profileA.sourceTrackCount = 3;
    profileA.targetLufs = -8.0;
    profileA.valid = true;
    QVERIFY(library.saveProfile(profileA));

    MasterProfile profileB {};
    profileB.name = "ProfileB";
    profileB.sourceTrackCount = 2;
    profileB.targetLufs = -11.0;
    profileB.valid = true;
    QVERIFY(library.saveProfile(profileB));

    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(MagicMaster::typeIdString()));

    MagicMasterDialogModel model;
    model.setProfileLibraryRoot(libDir);
    model.setRack(&controller);
    model.setEffectIndex(0);

    const auto mm { std::dynamic_pointer_cast<MagicMaster>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(mm);

    namespace C = Constants::NahdXml;
    controller.setParameterValue(0, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-7.5));
    QVERIFY(std::abs(mm->thresholdDb() - (-7.5)) < 0.02);

    QSignalSpy lufsMatchSpy { &model, &MagicMasterDialogModel::lufsMatchChanged };

    // 1. Toggle Match LUFS on ProfileA -> applies ProfileA and stores -7.5 dB as pre-match threshold
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    const double expectedThreshA { MagicMasterProfileLearner::computeThresholdForTargetLufs(profileA.targetLufs, mm->ceilingDb()) };
    QCOMPARE(mm->eqProfile(), MagicMaster::EqProfile::Custom);
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("ProfileA"));
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    QVERIFY(std::abs(model.preMatchThresholdDb() - (-7.5)) < 0.02);
    QVERIFY(std::abs(mm->thresholdDb() - expectedThreshA) < 0.02);
    QVERIFY(lufsMatchSpy.count() >= 1);

    // 2. Toggle Match LUFS on ProfileA again -> restores -7.5 dB while keeping ProfileA active
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QVERIFY(model.lufsMatchedProfileName().isEmpty());
    QVERIFY(std::abs(mm->thresholdDb() - (-7.5)) < 0.02);
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("ProfileA"));

    // 3. Switch directly from ProfileA to ProfileB, then toggle ProfileB off -> restores original -7.5 dB
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    model.toggleMatchLearnedProfileLoudness("ProfileB");
    const double expectedThreshB { MagicMasterProfileLearner::computeThresholdForTargetLufs(profileB.targetLufs, mm->ceilingDb()) };
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileB"));
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("ProfileB"));
    QVERIFY(std::abs(mm->thresholdDb() - expectedThreshB) < 0.02);
    QVERIFY(std::abs(model.preMatchThresholdDb() - (-7.5)) < 0.02);
    model.toggleMatchLearnedProfileLoudness("ProfileB");
    QVERIFY(model.lufsMatchedProfileName().isEmpty());
    QVERIFY(std::abs(mm->thresholdDb() - (-7.5)) < 0.02);

    // 4. Manual Threshold edit disengages lufsMatchedProfileName
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    controller.setParameterValue(0, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-5.0));
    QVERIFY(model.lufsMatchedProfileName().isEmpty());
    QVERIFY(std::abs(mm->thresholdDb() - (-5.0)) < 0.02);

    // 5. Manual Ceiling edit (shifting expected threshold) disengages lufsMatchedProfileName
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    controller.setParameterValue(0, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-0.2));
    QVERIFY(model.lufsMatchedProfileName().isEmpty());

    // Restore default ceiling before subsequent checks
    controller.setParameterValue(0, C::xmlKeyCeiling(), MagicMaster::ceilingPosition(-1.2));

    // 6. Switching to a built-in profile disengages both lufsMatchedProfileName and activeCustomProfileName without changing Threshold
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    const double matchedThreshA { mm->thresholdDb() };
    controller.setParameterValue(0, C::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::Edm));
    QVERIFY(model.lufsMatchedProfileName().isEmpty());
    QVERIFY(model.activeCustomProfileName().isEmpty());
    QVERIFY(std::abs(mm->thresholdDb() - matchedThreshA) < 0.02);

    // 7. Switching via applyLearnedProfile disengages lufsMatchedProfileName without changing Threshold
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    model.applyLearnedProfile("ProfileB");
    QCOMPARE(model.activeCustomProfileName(), QStringLiteral("ProfileB"));
    QVERIFY(model.lufsMatchedProfileName().isEmpty());
    QVERIFY(std::abs(mm->thresholdDb() - matchedThreshA) < 0.02);

    // 8. Renaming the matched profile preserves matched state and restoring threshold works under the new name
    controller.setParameterValue(0, C::xmlKeyThreshold(), MagicMaster::thresholdPosition(-6.5));
    model.toggleMatchLearnedProfileLoudness("ProfileA");
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileA"));
    QVERIFY(model.renameLearnedProfile("ProfileA", "ProfileARenamed"));
    QCOMPARE(model.lufsMatchedProfileName(), QStringLiteral("ProfileARenamed"));
    model.toggleMatchLearnedProfileLoudness("ProfileARenamed");
    QVERIFY(model.lufsMatchedProfileName().isEmpty());
    QVERIFY(std::abs(mm->thresholdDb() - (-6.5)) < 0.02);
}

void MagicMasterDialogModelTest::test_limitWarnings_shouldFormatBandTooltipsSummaryAndDetails()
{
    EffectFactory::init();
    const auto engine { std::make_shared<AudioEngine>() };
    const auto deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) };
    const auto editorService { std::make_shared<EditorService>() };
    EffectRackController controller { deviceService, editorService };
    controller.setIsInsertRack(true);
    controller.setEffect(0, QString::fromStdString(MagicMaster::typeIdString()));

    MagicMasterDialogModel model;
    QCOMPARE(model.autoEqScaleDb(), 6.0f);
    model.setRack(&controller);
    model.setEffectIndex(0);
    QCOMPARE(model.autoEqScaleDb(), 6.0f);

    const auto mm { std::dynamic_pointer_cast<MagicMaster>(deviceService->insertEffectRack().effect(0)) };
    QVERIFY(mm);

    // Scale stays 6.0 in Gentle and widens to 9.0 in Wide
    controller.setParameterValue(0, Constants::NahdXml::xmlKeyEqGentle(), 1.0f);
    QCOMPARE(model.autoEqScaleDb(), 6.0f);
    controller.setParameterValue(0, Constants::NahdXml::xmlKeyEqGentle(), 2.0f);
    QCOMPARE(model.autoEqScaleDb(), 9.0f);
    controller.setParameterValue(0, Constants::NahdXml::xmlKeyEqGentle(), 0.0f);
    QCOMPARE(model.autoEqScaleDb(), 6.0f);

    SongContext ctx {};
    ctx.hasSongData = true;
    ctx.arrangementDensity = 0.8;
    mm->setSongContext(ctx);

    // 1. Clean calibration -> no limit warnings and plain tooltip format
    MasterCalibration cleanCal {};
    cleanCal.valid = true;
    cleanCal.hasMeasuredSpectrum = true;
    cleanCal.measuredBandRelDb = MagicMaster::eqProfileContour(MagicMaster::EqProfile::Edm, ctx);
    cleanCal.measuredBandRelDb[5] -= 1.43; // ~+1.0 dB applied
    cleanCal.measuredInputLufs = -16.0;
    cleanCal.measuredInputPeakDb = -6.0;
    cleanCal.recommendedInputTrimDb = 0.0;
    mm->setCalibration(cleanCal);
    mm->sync();

    QVERIFY(!model.hasLimitWarnings());
    QVERIFY(!model.hasAutoEqLimitWarning());
    QVERIFY(model.limitWarningSummary().isEmpty());
    QVERIFY(model.limitWarningDetails().isEmpty());
    QVERIFY(!model.autoEqBandLimited(5));
    const QString plainTip { model.autoEqBandTooltip(5) };
    QVERIFY2(plainTip.contains("4.8 kHz") && plainTip.contains("+1.0 dB") && !plainTip.contains("limit"), qPrintable(plainTip));

    // 2. Dark + muddy calibration -> capped bands highlighted with detailed tooltip & summary
    MasterCalibration darkCal {};
    darkCal.valid = true;
    darkCal.hasMeasuredSpectrum = true;
    darkCal.measuredBandRelDb = { -0.4, 10.2, 7.8, 3.9, 0.4, -10.5, -18.2 };
    darkCal.measuredInputLufs = -38.0; // hits +18 dB Input Trim range limit
    darkCal.measuredInputPeakDb = -25.0;
    darkCal.recommendedInputTrimDb = MagicMaster::MaxInputGainDb;
    controller.setParameterValue(0, Constants::NahdXml::xmlKeyInputGain(), MagicMaster::inputGainPosition(MagicMaster::MaxInputGainDb));
    mm->setCalibration(darkCal);
    mm->sync();

    QVERIFY(model.hasLimitWarnings());
    QVERIFY(model.hasAutoEqLimitWarning());
    QVERIFY(model.autoEqBandLimited(6));
    QVERIFY(model.autoEqBandLimited(0));

    const QString airTip { model.autoEqBandTooltip(6) };
    QVERIFY2(airTip.contains("13 kHz") && airTip.contains("+2.5 dB") && airTip.contains("wanted"), qPrintable(airTip));

    const QString subTip { model.autoEqBandTooltip(0) };
    QVERIFY2(subTip.contains("40 Hz") && subTip.contains("bass excess"), qPrintable(subTip));

    const QString summary { model.limitWarningSummary() };
    QVERIFY2(summary.contains("Input Trim") && summary.contains("13 kHz") && summary.contains("4.8 kHz") && summary.contains("Wide"), qPrintable(summary));

    const QString details { model.limitWarningDetails() };
    QVERIFY2(details.contains('\n') && details.contains("Input Trim") && details.contains("13 kHz") && details.contains("Wide"), qPrintable(details));

    // 3. Switching to Wide clears bands within Wide caps and drops the "try Wide" hint for remaining capped bands
    controller.setParameterValue(0, Constants::NahdXml::xmlKeyEqGentle(), 2.0f);
    mm->sync();
    QVERIFY(!model.autoEqBandLimited(5));
    QVERIFY(!model.autoEqBandLimited(2));
    QVERIFY(model.autoEqBandLimited(6));
    const QString wideSummary { model.limitWarningSummary() };
    QVERIFY2(wideSummary.contains("13 kHz") && !wideSummary.contains("4.8 kHz") && !wideSummary.contains("Wide"), qPrintable(wideSummary));
    const QString wideDetails { model.limitWarningDetails() };
    QVERIFY2(wideDetails.contains("13 kHz") && !wideDetails.contains("Wide"), qPrintable(wideDetails));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(magic_master_dialog_model_test, noteahead::MagicMasterDialogModelTest)
