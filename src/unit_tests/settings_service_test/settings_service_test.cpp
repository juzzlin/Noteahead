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

#include "settings_service_test.hpp"

#include "../../application/service/settings_service.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../domain/devices/device.hpp"
#include "../../infra/settings.hpp"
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

} // namespace

void SettingsServiceTest::initTestCase()
{
    QCoreApplication::setOrganizationName("NoteaheadTest");
    QCoreApplication::setApplicationName("SettingsServiceTest");

    QVERIFY(settingsDirectory().isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory().path());
}

void SettingsServiceTest::cleanupTestCase()
{
    QSettings settings {};
    settings.clear();
}

void SettingsServiceTest::test_patternPeekEnabled_setter_shouldUpdateGetterAndEmitSignal()
{
    SettingsService settingsService;
    settingsService.setPatternPeekEnabled(true);

    QSignalSpy spy { &settingsService, &SettingsService::patternPeekEnabledChanged };
    settingsService.setPatternPeekEnabled(false);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(settingsService.patternPeekEnabled(), false);
}

void SettingsServiceTest::test_patternPeekEnabled_sameValue_shouldNotEmitSignal()
{
    SettingsService settingsService;
    settingsService.setPatternPeekEnabled(true);

    QSignalSpy spy { &settingsService, &SettingsService::patternPeekEnabledChanged };
    settingsService.setPatternPeekEnabled(true);

    QCOMPARE(spy.count(), 0);
    QCOMPARE(settingsService.patternPeekEnabled(), true);
}

void SettingsServiceTest::test_patternPeekEnabled_externalChange_shouldNotAffectCachedValue()
{
    SettingsService settingsService;
    settingsService.setPatternPeekEnabled(true);

    // Bypass the service: a proxying service must not re-read the backing store on every get
    Settings::setPatternPeekEnabled(false);

    QCOMPARE(settingsService.patternPeekEnabled(), true);
}

void SettingsServiceTest::test_tipsEnabled_unset_shouldDefaultToEnabled()
{
    // The bottom bar tips are what a new user learns the keyboard from, so they are on until
    // deliberately turned off.
    QSettings {}.clear();

    QCOMPARE(SettingsService {}.tipsEnabled(), true);
}

void SettingsServiceTest::test_tipsEnabled_setter_shouldUpdateGetterAndEmitSignal()
{
    SettingsService settingsService;
    settingsService.setTipsEnabled(true);

    QSignalSpy spy { &settingsService, &SettingsService::tipsEnabledChanged };
    settingsService.setTipsEnabled(false);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(settingsService.tipsEnabled(), false);

    settingsService.setTipsEnabled(false);
    QCOMPARE(spy.count(), 1);
}

void SettingsServiceTest::test_tipsEnabled_shouldPersistAcrossInstances()
{
    SettingsService {}.setTipsEnabled(false);

    QCOMPARE(SettingsService {}.tipsEnabled(), false);
}

void SettingsServiceTest::test_getters_shouldBeServedFromMembers()
{
    SettingsService settingsService;
    settingsService.setRecordingEnabled(true);
    settingsService.setCountInBeats(8);
    settingsService.setMidiSyncEnabled(true);
    settingsService.setVisibleLines(24);

    Settings::setRecordingEnabled(false);
    Settings::setCountInBeats(0);
    Settings::setMidiSyncEnabled(false);
    Settings::setVisibleLines(64);

    QCOMPARE(settingsService.recordingEnabled(), true);
    QCOMPARE(settingsService.countInBeats(), 8);
    QCOMPARE(settingsService.midiSyncEnabled(), true);
    QCOMPARE(settingsService.visibleLines(), 24);
}

void SettingsServiceTest::test_zoomEditor_inAndOut_shouldStepVisibleLinesWithinRange()
{
    SettingsService settingsService;
    settingsService.setVisibleLines(32);
    QSignalSpy spy { &settingsService, &SettingsService::visibleLinesChanged };

    settingsService.zoomEditor(1);
    QCOMPARE(settingsService.visibleLines(), 28);
    settingsService.zoomEditor(-2);
    QCOMPARE(settingsService.visibleLines(), 36);
    QCOMPARE(spy.count(), 2);

    settingsService.zoomEditor(100);
    QCOMPARE(settingsService.visibleLines(), settingsService.minVisibleLines());
    settingsService.zoomEditor(-100);
    QCOMPARE(settingsService.visibleLines(), settingsService.maxVisibleLines());
    QCOMPARE(settingsService.maxVisibleLines(), 64);
}

void SettingsServiceTest::test_resetEditorZoom_shouldRestoreDefault()
{
    SettingsService settingsService;
    settingsService.setVisibleLines(48);

    settingsService.resetEditorZoom();

    QCOMPARE(settingsService.visibleLines(), 32);
}

void SettingsServiceTest::test_recordingVelocity_playedVelocity_shouldPickVelocity_data()
{
    QTest::addColumn<bool>("playedStep");
    QTest::addColumn<bool>("playedLive");
    QTest::addColumn<bool>("live");
    QTest::addColumn<int>("expected");
    // VEL is 90 and the note was played at 40
    QTest::newRow("step, VEL") << false << true << false << 90;
    QTest::newRow("step, as played") << true << false << false << 40;
    QTest::newRow("live, VEL") << true << false << true << 90;
    QTest::newRow("live, as played") << false << true << true << 40;
}

void SettingsServiceTest::test_recordingVelocity_playedVelocity_shouldPickVelocity()
{
    QFETCH(bool, playedStep);
    QFETCH(bool, playedLive);
    QFETCH(bool, live);
    QFETCH(int, expected);

    SettingsService settingsService;
    settingsService.setVelocity(90);
    settingsService.setStepRecordingPlayedVelocity(playedStep);
    settingsService.setLiveRecordingPlayedVelocity(playedLive);

    QCOMPARE(static_cast<int>(settingsService.recordingVelocity(live, 40)), expected);
}

void SettingsServiceTest::test_step_unset_shouldReturnDefault()
{
    SettingsService settingsService;

    QCOMPARE(settingsService.step(), 1);
}

void SettingsServiceTest::test_velocity_unset_shouldReturnDefault()
{
    SettingsService settingsService;

    QCOMPARE(settingsService.velocity(), 100);
}

void SettingsServiceTest::test_windowSize_unset_shouldReturnGivenDefault()
{
    SettingsService settingsService;

    const QSize defaultSize { 640, 480 };
    QCOMPARE(settingsService.windowSize(defaultSize), defaultSize);
}

void SettingsServiceTest::test_windowSize_stored_shouldOverrideGivenDefault()
{
    const QSize storedSize { 1280, 720 };
    SettingsService settingsService;
    settingsService.setWindowSize(storedSize);

    QCOMPARE(settingsService.windowSize(QSize { 640, 480 }), storedSize);

    SettingsService reloadedSettingsService;
    QCOMPARE(reloadedSettingsService.windowSize(QSize { 640, 480 }), storedSize);
}

void SettingsServiceTest::test_mixerOutputMeterView_unset_shouldDefaultToLevel()
{
    // The mixer opens on the unweighted level, which is the reading that answers headroom and
    // energy; the K-weighted one is a click away.
    SettingsService settingsService;

    QCOMPARE(settingsService.mixerOutputMeterView(), Constants::defaultMixerOutputMeterView());
}

void SettingsServiceTest::test_newDeviceChannelStrip_unset_shouldDefaultToPostInsertsAndPostFader()
{
    // The console order: Gain, inserts, fader, and the sends after the fader
    SettingsService settingsService;

    QCOMPARE(settingsService.newDeviceFaderPosition(), static_cast<int>(Device::FaderPosition::PostInserts));
    QCOMPARE(settingsService.newDeviceSendTap(), static_cast<int>(Device::SendTap::PostFader));
}

void SettingsServiceTest::test_newDeviceEffectiveFaderPosition_preFader_shouldBePostInserts()
{
    SettingsService settingsService;
    QSignalSpy spy { &settingsService, &SettingsService::newDeviceEffectiveFaderPositionChanged };

    settingsService.setNewDeviceFaderPosition(static_cast<int>(Device::FaderPosition::PreInserts));
    QVERIFY(!settingsService.newDeviceFaderPositionForced());
    QCOMPARE(settingsService.newDeviceEffectiveFaderPosition(), static_cast<int>(Device::FaderPosition::PreInserts));

    settingsService.setNewDeviceSendTap(static_cast<int>(Device::SendTap::PreFader));
    QVERIFY(settingsService.newDeviceFaderPositionForced());
    QCOMPARE(settingsService.newDeviceEffectiveFaderPosition(), static_cast<int>(Device::FaderPosition::PostInserts));
    QCOMPARE(settingsService.newDeviceFaderPosition(), static_cast<int>(Device::FaderPosition::PreInserts));
    QCOMPARE(spy.count(), 2);
}

void SettingsServiceTest::test_autoAddColumns_unset_shouldHaveExpectedDefaults()
{
    SettingsService settingsService;
    QCOMPARE(settingsService.autoAddColumnsOnStepRecording(), false);
    QCOMPARE(settingsService.autoAddColumnsOnLiveRecording(), true);
    QCOMPARE(settingsService.maxAutoAddColumns(), 4);
    QCOMPARE(settingsService.minMaxAutoAddColumns(), 2);
    QCOMPARE(settingsService.maxMaxAutoAddColumns(), 16);
}

void SettingsServiceTest::test_autoAddColumns_setters_shouldClampEmitAndPersist()
{
    {
        SettingsService settingsService;
        QSignalSpy stepSpy { &settingsService, &SettingsService::autoAddColumnsOnStepRecordingChanged };
        QSignalSpy liveSpy { &settingsService, &SettingsService::autoAddColumnsOnLiveRecordingChanged };
        QSignalSpy maxSpy { &settingsService, &SettingsService::maxAutoAddColumnsChanged };

        settingsService.setAutoAddColumnsOnStepRecording(true);
        settingsService.setAutoAddColumnsOnLiveRecording(false);
        settingsService.setMaxAutoAddColumns(1);
        QCOMPARE(settingsService.maxAutoAddColumns(), 2);
        settingsService.setMaxAutoAddColumns(99);
        QCOMPARE(settingsService.maxAutoAddColumns(), 16);
        settingsService.setMaxAutoAddColumns(6);

        QCOMPARE(stepSpy.count(), 1);
        QCOMPARE(liveSpy.count(), 1);
        QCOMPARE(maxSpy.count(), 3);
    }

    SettingsService reloaded {};
    QCOMPARE(reloaded.autoAddColumnsOnStepRecording(), true);
    QCOMPARE(reloaded.autoAddColumnsOnLiveRecording(), false);
    QCOMPARE(reloaded.maxAutoAddColumns(), 6);
}

void SettingsServiceTest::test_setters_shouldPersistAcrossInstances()
{
    {
        SettingsService settingsService;
        settingsService.setStep(4);
        settingsService.setVelocity(77);
        settingsService.setTrackHeaderFontSize(18);
        settingsService.setAutoNoteOffOffset(125);
        settingsService.setGainStagingTargetDb(-20);
        settingsService.setNewDeviceFaderPosition(1);
        settingsService.setNewDeviceSendTap(1);
        settingsService.setAutomationDisplayMode(static_cast<int>(Constants::AutomationDisplayMode::Tint));
        settingsService.setAutomationCurveThicknessTenths(25);
        settingsService.setMixerOutputMeterView("loudness");
    }

    SettingsService reloadedSettingsService;

    QCOMPARE(reloadedSettingsService.step(), 4);
    QCOMPARE(reloadedSettingsService.velocity(), 77);
    QCOMPARE(reloadedSettingsService.trackHeaderFontSize(), 18);
    QCOMPARE(reloadedSettingsService.autoNoteOffOffset(), 125);
    QCOMPARE(reloadedSettingsService.gainStagingTargetDb(), -20);
    QCOMPARE(reloadedSettingsService.newDeviceFaderPosition(), 1);
    QCOMPARE(reloadedSettingsService.newDeviceSendTap(), 1);
    QCOMPARE(reloadedSettingsService.automationDisplayMode(), static_cast<int>(Constants::AutomationDisplayMode::Tint));
    QCOMPARE(reloadedSettingsService.automationCurveThicknessTenths(), 25);
    QCOMPARE(reloadedSettingsService.mixerOutputMeterView(), QString { "loudness" });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(settings_service_test, noteahead::SettingsServiceTest)
