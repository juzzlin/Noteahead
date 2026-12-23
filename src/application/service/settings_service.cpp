// This file is part of Noteahead.
// Copyright (C) 2020 Jussi Lind <jussi.lind@iki.fi>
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

#include "settings_service.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../infra/midi/midi_output_queue.hpp"
#include "../../infra/settings.hpp"
#include "device_service.hpp"

#include <QGuiApplication>
#include <QScreen>

#include <algorithm>

namespace noteahead {

static const auto TAG = "SettingsService";

namespace {

constexpr int MinVisibleLines { 16 };
constexpr int MaxVisibleLines { 64 };
constexpr int DefaultVisibleLines { 32 };
//! The lines one step of the editor's zoom adds or takes away.
constexpr int VisibleLinesZoomStep { 4 };
constexpr int MinMaxAutoAddColumns { 2 };
constexpr int MaxMaxAutoAddColumns { 16 };
constexpr int DefaultMaxAutoAddColumns { 4 };

} // namespace

SettingsService::SettingsService()
  : m_autoNoteOffOffset { Settings::autoNoteOffOffset(static_cast<int>(Constants::defaultAutoNoteOffOffset().count())) }
  , m_controllerPort { Settings::controllerPort("") }
  , m_uiUpdatesDisabledDuringPlayback { Settings::uiUpdatesDisabledDuringPlayback() }
  , m_step { Settings::step(1) }
  , m_velocity { Settings::velocity(100) }
  , m_visibleLines { Settings::visibleLines(DefaultVisibleLines) }
  , m_trackHeaderFontSize { Settings::trackHeaderFontSize(20) }
  , m_autoTrackCount { Settings::autoTrackCount() }
  , m_recordingEnabled { Settings::recordingEnabled() }
  , m_countInBeats { Settings::countInBeats() }
  , m_recordingLatencyCompensation { Settings::recordingLatencyCompensation() }
  , m_recordingInputChannels { static_cast<AudioInputChannels>(std::clamp(Settings::recordingInputChannels(), 0, static_cast<int>(AudioInputChannels::Input2))) }
  , m_audioBackend { static_cast<int>(Settings::audioBackend()) }
  , m_audioBufferSize { Settings::audioBufferSize() }
  , m_audioInputDeviceId { Settings::audioInputDeviceId() }
  , m_audioOutputDeviceId { Settings::audioOutputDeviceId() }
  , m_multiThreadedPlaybackEnabled { Settings::multiThreadedPlaybackEnabled() }
  , m_jackSyncEnabled { Settings::jackSyncEnabled() }
  , m_jackBpmSyncEnabled { Settings::jackBpmSyncEnabled() }
  , m_midiSyncEnabled { Settings::midiSyncEnabled() }
  , m_stepRecordingPlayedVelocity { Settings::stepRecordingPlayedVelocity() }
  , m_liveRecordingPlayedVelocity { Settings::liveRecordingPlayedVelocity() }
  , m_autoAddColumnsOnStepRecording { Settings::autoAddColumnsOnStepRecording() }
  , m_autoAddColumnsOnLiveRecording { Settings::autoAddColumnsOnLiveRecording() }
  , m_maxAutoAddColumns { std::clamp(Settings::maxAutoAddColumns(DefaultMaxAutoAddColumns), MinMaxAutoAddColumns, MaxMaxAutoAddColumns) }
  , m_modulatorMidiRate { std::clamp(Settings::modulatorMidiRate(MidiOutputQueue::DefaultMaxRate), MinModulatorMidiRate, MaxModulatorMidiRate) }
  , m_waveViewEnabled { Settings::waveViewEnabled() }
  , m_performancePanelEnabled { Settings::performancePanelEnabled() }
  , m_performancePanelHeight { Settings::performancePanelHeight(Constants::defaultPerformancePanelHeight()) }
  , m_patternPeekEnabled { Settings::patternPeekEnabled() }
  , m_spellNotesByKey { Settings::spellNotesByKey() }
  , m_songOverviewAutomationsVisible { Settings::songOverviewAutomationsVisible() }
  , m_tipsEnabled { Settings::tipsEnabled() }
  , m_checkForNewVersions { Settings::checkForNewVersions() }
  , m_commitOnSave { Settings::commitOnSave() }
  , m_midiExportForceDrumChannel10 { Settings::midiExportForceDrumChannel10() }
  , m_midiExportAutoAssignChannels { Settings::midiExportAutoAssignChannels() }
  , m_playbackOversampleFactor { Settings::playbackOversampleFactor() }
  , m_gainStagingTargetDb { Settings::gainStagingTargetDb(Constants::defaultGainStagingTargetDb()) }
  , m_gainStagingSpeedPercent { Settings::gainStagingSpeedPercent(Constants::defaultGainStagingSpeedPercent()) }
  , m_newDeviceFaderPosition { std::clamp(Settings::newDeviceFaderPosition(static_cast<int>(DeviceService::NewDeviceDefaults {}.faderPosition)), 0, 1) }
  , m_newDeviceSendTap { std::clamp(Settings::newDeviceSendTap(static_cast<int>(DeviceService::NewDeviceDefaults {}.sendTap)), 0, 1) }
  , m_idleTimeoutMinutes { std::clamp(Settings::idleTimeoutMinutes(Constants::defaultIdleTimeoutMinutes()), Constants::minIdleTimeoutMinutes(), Constants::maxIdleTimeoutMinutes()) }
  , m_mixerOutputMeterView { Settings::mixerOutputMeterView(Constants::defaultMixerOutputMeterView()) }
  , m_automationDisplayMode { Settings::automationDisplayMode(Constants::defaultAutomationDisplayMode()) }
  , m_automationCurveThicknessTenths { Settings::automationCurveThicknessTenths(Constants::defaultAutomationCurveThicknessTenths()) }
  , m_userLanguage { Settings::userLanguage({}) }
{
    // An invalid size means nothing has been stored yet, in which case the caller's default wins
    if (const auto storedWindowSize = Settings::windowSize(QSize {}); storedWindowSize.isValid()) {
        m_windowSize = storedWindowSize;
    }
}

int SettingsService::autoNoteOffOffset() const
{
    return m_autoNoteOffOffset;
}

void SettingsService::setAutoNoteOffOffset(int autoNoteOffOffset)
{
    if (m_autoNoteOffOffset != autoNoteOffOffset) {
        m_autoNoteOffOffset = autoNoteOffOffset;
        Settings::setAutoNoteOffOffset(autoNoteOffOffset);
    }
}

QString SettingsService::controllerPort() const
{
    return m_controllerPort;
}

void SettingsService::setControllerPort(QString controllerPort)
{
    if (m_controllerPort != controllerPort) {
        juzzlin::L(TAG).info() << "Setting controller port: " << controllerPort.toStdString();
        m_controllerPort = controllerPort;
        Settings::setControllerPort(controllerPort);
        emit controllerPortChanged();
    }
}

bool SettingsService::uiUpdatesDisabledDuringPlayback() const
{
    return m_uiUpdatesDisabledDuringPlayback;
}

void SettingsService::setUiUpdatesDisabledDuringPlayback(bool disabled)
{
    if (m_uiUpdatesDisabledDuringPlayback != disabled) {
        m_uiUpdatesDisabledDuringPlayback = disabled;
        Settings::setUiUpdatesDisabledDuringPlayback(disabled);
        emit uiUpdatesDisabledDuringPlaybackChanged();
    }
}

QSize SettingsService::windowSize(QSize defaultSize) const
{
    return m_windowSize.value_or(defaultSize);
}

void SettingsService::setWindowSize(QSize size)
{
    if (m_windowSize != size) {
        m_windowSize = size;
        Settings::setWindowSize(size);
    }
}

int SettingsService::step() const
{
    return m_step;
}

void SettingsService::setStep(int step)
{
    if (m_step != step) {
        m_step = step;
        Settings::setStep(step);
    }
}

int SettingsService::velocity() const
{
    return m_velocity;
}

void SettingsService::setVelocity(int velocity)
{
    if (m_velocity != velocity) {
        m_velocity = velocity;
        Settings::setVelocity(velocity);
    }
}

int SettingsService::visibleLines() const
{
    return m_visibleLines;
}

void SettingsService::setVisibleLines(int visibleLines)
{
    if (m_visibleLines != visibleLines) {
        m_visibleLines = visibleLines;
        Settings::setVisibleLines(visibleLines);
        emit visibleLinesChanged();
    }
}

int SettingsService::minVisibleLines() const
{
    return MinVisibleLines;
}

int SettingsService::maxVisibleLines() const
{
    return MaxVisibleLines;
}

void SettingsService::zoomEditor(int steps)
{
    setVisibleLines(std::clamp(m_visibleLines - steps * VisibleLinesZoomStep, MinVisibleLines, MaxVisibleLines));
}

void SettingsService::resetEditorZoom()
{
    setVisibleLines(DefaultVisibleLines);
}

int SettingsService::trackHeaderFontSize() const
{
    return m_trackHeaderFontSize;
}

void SettingsService::setTrackHeaderFontSize(int trackHeaderFontSize)
{
    if (m_trackHeaderFontSize != trackHeaderFontSize) {
        m_trackHeaderFontSize = trackHeaderFontSize;
        Settings::setTrackHeaderFontSize(trackHeaderFontSize);
        emit trackHeaderFontSizeChanged();
    }
}

bool SettingsService::autoTrackCount() const
{
    return m_autoTrackCount;
}

void SettingsService::setAutoTrackCount(bool enabled)
{
    if (m_autoTrackCount != enabled) {
        m_autoTrackCount = enabled;
        Settings::setAutoTrackCount(enabled);
        emit autoTrackCountChanged();
    }
}

bool SettingsService::recordingEnabled() const
{
    return m_recordingEnabled;
}

void SettingsService::setRecordingEnabled(bool enabled)
{
    if (m_recordingEnabled != enabled) {
        m_recordingEnabled = enabled;
        Settings::setRecordingEnabled(enabled);
        emit recordingEnabledChanged();
    }
}

int SettingsService::countInBeats() const
{
    return m_countInBeats;
}

void SettingsService::setCountInBeats(int beats)
{
    if (m_countInBeats != beats) {
        m_countInBeats = beats;
        Settings::setCountInBeats(beats);
        emit countInBeatsChanged();
    }
}

int SettingsService::recordingLatencyCompensation() const
{
    return m_recordingLatencyCompensation;
}

void SettingsService::setRecordingLatencyCompensation(int milliseconds)
{
    if (m_recordingLatencyCompensation != milliseconds) {
        m_recordingLatencyCompensation = milliseconds;
        Settings::setRecordingLatencyCompensation(milliseconds);
        emit recordingLatencyCompensationChanged();
    }
}

AudioInputChannels SettingsService::recordingInputChannels() const
{
    return m_recordingInputChannels;
}

void SettingsService::setRecordingInputChannels(AudioInputChannels channels)
{
    if (m_recordingInputChannels != channels) {
        m_recordingInputChannels = channels;
        Settings::setRecordingInputChannels(static_cast<int>(channels));
    }
}

int SettingsService::audioBackend() const
{
    return m_audioBackend;
}

void SettingsService::setAudioBackend(int audioBackend)
{
    if (m_audioBackend != audioBackend) {
        m_audioBackend = audioBackend;
        Settings::setAudioBackend(static_cast<AudioBackend>(audioBackend));
        emit audioBackendChanged();
    }
}

bool SettingsService::multiThreadedPlaybackEnabled() const
{
    return m_multiThreadedPlaybackEnabled;
}

void SettingsService::setMultiThreadedPlaybackEnabled(bool enabled)
{
    if (m_multiThreadedPlaybackEnabled != enabled) {
        m_multiThreadedPlaybackEnabled = enabled;
        Settings::setMultiThreadedPlaybackEnabled(enabled);
        emit multiThreadedPlaybackEnabledChanged();
    }
}

bool SettingsService::jackSyncEnabled() const
{
    return m_jackSyncEnabled;
}

void SettingsService::setJackSyncEnabled(bool enabled)
{
    if (m_jackSyncEnabled != enabled) {
        m_jackSyncEnabled = enabled;
        Settings::setJackSyncEnabled(enabled);
        emit jackSyncEnabledChanged();
    }
}

bool SettingsService::jackBpmSyncEnabled() const
{
    return m_jackBpmSyncEnabled;
}

void SettingsService::setJackBpmSyncEnabled(bool enabled)
{
    if (m_jackBpmSyncEnabled != enabled) {
        m_jackBpmSyncEnabled = enabled;
        Settings::setJackBpmSyncEnabled(enabled);
        emit jackBpmSyncEnabledChanged();
    }
}

bool SettingsService::midiSyncEnabled() const
{
    return m_midiSyncEnabled;
}

void SettingsService::setMidiSyncEnabled(bool enabled)
{
    if (m_midiSyncEnabled != enabled) {
        m_midiSyncEnabled = enabled;
        Settings::setMidiSyncEnabled(enabled);
        emit midiSyncEnabledChanged();
    }
}

bool SettingsService::stepRecordingPlayedVelocity() const
{
    return m_stepRecordingPlayedVelocity;
}

void SettingsService::setStepRecordingPlayedVelocity(bool enabled)
{
    if (m_stepRecordingPlayedVelocity != enabled) {
        m_stepRecordingPlayedVelocity = enabled;
        Settings::setStepRecordingPlayedVelocity(enabled);
        emit stepRecordingPlayedVelocityChanged();
    }
}

int SettingsService::modulatorMidiRate() const
{
    return m_modulatorMidiRate;
}

void SettingsService::setModulatorMidiRate(int rate)
{
    rate = std::clamp(rate, MinModulatorMidiRate, MaxModulatorMidiRate);
    if (m_modulatorMidiRate != rate) {
        m_modulatorMidiRate = rate;
        Settings::setModulatorMidiRate(rate);
        emit modulatorMidiRateChanged();
    }
}

bool SettingsService::liveRecordingPlayedVelocity() const
{
    return m_liveRecordingPlayedVelocity;
}

void SettingsService::setLiveRecordingPlayedVelocity(bool enabled)
{
    if (m_liveRecordingPlayedVelocity != enabled) {
        m_liveRecordingPlayedVelocity = enabled;
        Settings::setLiveRecordingPlayedVelocity(enabled);
        emit liveRecordingPlayedVelocityChanged();
    }
}

bool SettingsService::autoAddColumnsOnStepRecording() const
{
    return m_autoAddColumnsOnStepRecording;
}

void SettingsService::setAutoAddColumnsOnStepRecording(bool enabled)
{
    if (m_autoAddColumnsOnStepRecording != enabled) {
        m_autoAddColumnsOnStepRecording = enabled;
        Settings::setAutoAddColumnsOnStepRecording(enabled);
        emit autoAddColumnsOnStepRecordingChanged();
    }
}

bool SettingsService::autoAddColumnsOnLiveRecording() const
{
    return m_autoAddColumnsOnLiveRecording;
}

void SettingsService::setAutoAddColumnsOnLiveRecording(bool enabled)
{
    if (m_autoAddColumnsOnLiveRecording != enabled) {
        m_autoAddColumnsOnLiveRecording = enabled;
        Settings::setAutoAddColumnsOnLiveRecording(enabled);
        emit autoAddColumnsOnLiveRecordingChanged();
    }
}

int SettingsService::maxAutoAddColumns() const
{
    return m_maxAutoAddColumns;
}

void SettingsService::setMaxAutoAddColumns(int count)
{
    count = std::clamp(count, MinMaxAutoAddColumns, MaxMaxAutoAddColumns);
    if (m_maxAutoAddColumns != count) {
        m_maxAutoAddColumns = count;
        Settings::setMaxAutoAddColumns(count);
        emit maxAutoAddColumnsChanged();
    }
}

int SettingsService::minMaxAutoAddColumns() const
{
    return MinMaxAutoAddColumns;
}

int SettingsService::maxMaxAutoAddColumns() const
{
    return MaxMaxAutoAddColumns;
}

quint8 SettingsService::recordingVelocity(bool live, quint8 playedVelocity) const
{
    const bool played = live ? m_liveRecordingPlayedVelocity : m_stepRecordingPlayedVelocity;
    return played ? playedVelocity : static_cast<quint8>(velocity());
}

bool SettingsService::waveViewEnabled() const
{
    return m_waveViewEnabled;
}

void SettingsService::setWaveViewEnabled(bool enabled)
{
    if (m_waveViewEnabled != enabled) {
        m_waveViewEnabled = enabled;
        Settings::setWaveViewEnabled(enabled);
        emit waveViewEnabledChanged();
    }
}

bool SettingsService::performancePanelEnabled() const
{
    return m_performancePanelEnabled;
}

void SettingsService::setPerformancePanelEnabled(bool enabled)
{
    if (m_performancePanelEnabled != enabled) {
        m_performancePanelEnabled = enabled;
        Settings::setPerformancePanelEnabled(enabled);
        emit performancePanelEnabledChanged();
    }
}

int SettingsService::performancePanelHeight() const
{
    return m_performancePanelHeight;
}

void SettingsService::setPerformancePanelHeight(int height)
{
    if (m_performancePanelHeight != height) {
        m_performancePanelHeight = height;
        Settings::setPerformancePanelHeight(height);
        emit performancePanelHeightChanged();
    }
}

bool SettingsService::patternPeekEnabled() const
{
    return m_patternPeekEnabled;
}

void SettingsService::setPatternPeekEnabled(bool enabled)
{
    if (m_patternPeekEnabled != enabled) {
        m_patternPeekEnabled = enabled;
        Settings::setPatternPeekEnabled(enabled);
        emit patternPeekEnabledChanged();
    }
}

bool SettingsService::spellNotesByKey() const
{
    return m_spellNotesByKey;
}

void SettingsService::setSpellNotesByKey(bool enabled)
{
    if (m_spellNotesByKey != enabled) {
        m_spellNotesByKey = enabled;
        Settings::setSpellNotesByKey(enabled);
        emit spellNotesByKeyChanged();
    }
}

bool SettingsService::songOverviewAutomationsVisible() const
{
    return m_songOverviewAutomationsVisible;
}

void SettingsService::setSongOverviewAutomationsVisible(bool visible)
{
    if (m_songOverviewAutomationsVisible != visible) {
        m_songOverviewAutomationsVisible = visible;
        Settings::setSongOverviewAutomationsVisible(visible);
        emit songOverviewAutomationsVisibleChanged();
    }
}

bool SettingsService::tipsEnabled() const
{
    return m_tipsEnabled;
}

void SettingsService::setTipsEnabled(bool enabled)
{
    if (m_tipsEnabled != enabled) {
        m_tipsEnabled = enabled;
        Settings::setTipsEnabled(enabled);
        emit tipsEnabledChanged();
    }
}

bool SettingsService::checkForNewVersions() const
{
    return m_checkForNewVersions;
}

void SettingsService::setCheckForNewVersions(bool enabled)
{
    if (m_checkForNewVersions != enabled) {
        m_checkForNewVersions = enabled;
        Settings::setCheckForNewVersions(enabled);
        emit checkForNewVersionsChanged();
    }
}

bool SettingsService::commitOnSave() const
{
    return m_commitOnSave;
}

void SettingsService::setCommitOnSave(bool enabled)
{
    if (m_commitOnSave != enabled) {
        m_commitOnSave = enabled;
        Settings::setCommitOnSave(enabled);
        emit commitOnSaveChanged();
    }
}

QDateTime SettingsService::lastVersionCheck() const
{
    return Settings::lastVersionCheck();
}

void SettingsService::setLastVersionCheck(QDateTime time)
{
    Settings::setLastVersionCheck(time);
}

QString SettingsService::latestKnownVersion() const
{
    return Settings::latestKnownVersion();
}

void SettingsService::setLatestKnownVersion(QString version)
{
    Settings::setLatestKnownVersion(version);
}

QString SettingsService::skippedVersion() const
{
    return Settings::skippedVersion();
}

void SettingsService::setSkippedVersion(QString version)
{
    Settings::setSkippedVersion(version);
}

bool SettingsService::midiExportForceDrumChannel10() const
{
    return m_midiExportForceDrumChannel10;
}

void SettingsService::setMidiExportForceDrumChannel10(bool enabled)
{
    if (m_midiExportForceDrumChannel10 != enabled) {
        m_midiExportForceDrumChannel10 = enabled;
        Settings::setMidiExportForceDrumChannel10(enabled);
        emit midiExportForceDrumChannel10Changed();
    }
}

bool SettingsService::midiExportAutoAssignChannels() const
{
    return m_midiExportAutoAssignChannels;
}

void SettingsService::setMidiExportAutoAssignChannels(bool enabled)
{
    if (m_midiExportAutoAssignChannels != enabled) {
        m_midiExportAutoAssignChannels = enabled;
        Settings::setMidiExportAutoAssignChannels(enabled);
        emit midiExportAutoAssignChannelsChanged();
    }
}

int SettingsService::audioBufferSize() const
{
    return m_audioBufferSize;
}

void SettingsService::setAudioBufferSize(int samples)
{
    if (m_audioBufferSize != samples) {
        m_audioBufferSize = samples;
        Settings::setAudioBufferSize(samples);
    }
}

int SettingsService::audioInputDeviceId() const
{
    return m_audioInputDeviceId;
}

void SettingsService::setAudioInputDeviceId(int deviceId)
{
    if (m_audioInputDeviceId != deviceId) {
        m_audioInputDeviceId = deviceId;
        Settings::setAudioInputDeviceId(deviceId);
    }
}

int SettingsService::audioOutputDeviceId() const
{
    return m_audioOutputDeviceId;
}

void SettingsService::setAudioOutputDeviceId(int deviceId)
{
    if (m_audioOutputDeviceId != deviceId) {
        m_audioOutputDeviceId = deviceId;
        Settings::setAudioOutputDeviceId(deviceId);
    }
}

int SettingsService::playbackOversampleFactor() const
{
    return m_playbackOversampleFactor;
}

void SettingsService::setPlaybackOversampleFactor(int factor)
{
    if (m_playbackOversampleFactor != factor) {
        m_playbackOversampleFactor = factor;
        Settings::setPlaybackOversampleFactor(factor);
        emit playbackOversampleFactorChanged();
    }
}

int SettingsService::gainStagingTargetDb() const
{
    return m_gainStagingTargetDb;
}

void SettingsService::setGainStagingTargetDb(int targetDb)
{
    if (m_gainStagingTargetDb != targetDb) {
        m_gainStagingTargetDb = targetDb;
        Settings::setGainStagingTargetDb(targetDb);
        emit gainStagingTargetDbChanged();
    }
}

int SettingsService::gainStagingSpeedPercent() const
{
    return m_gainStagingSpeedPercent;
}

void SettingsService::setGainStagingSpeedPercent(int speedPercent)
{
    if (m_gainStagingSpeedPercent != speedPercent) {
        m_gainStagingSpeedPercent = speedPercent;
        Settings::setGainStagingSpeedPercent(speedPercent);
        emit gainStagingSpeedPercentChanged();
    }
}

int SettingsService::newDeviceFaderPosition() const
{
    return m_newDeviceFaderPosition;
}

void SettingsService::setNewDeviceFaderPosition(int position)
{
    if (m_newDeviceFaderPosition != position) {
        m_newDeviceFaderPosition = position;
        Settings::setNewDeviceFaderPosition(position);
        emit newDeviceFaderPositionChanged();
        emit newDeviceEffectiveFaderPositionChanged();
    }
}

int SettingsService::newDeviceSendTap() const
{
    return m_newDeviceSendTap;
}

void SettingsService::setNewDeviceSendTap(int tap)
{
    if (m_newDeviceSendTap != tap) {
        m_newDeviceSendTap = tap;
        Settings::setNewDeviceSendTap(tap);
        emit newDeviceSendTapChanged();
        emit newDeviceEffectiveFaderPositionChanged();
    }
}

int SettingsService::newDeviceEffectiveFaderPosition() const
{
    return static_cast<int>(Device::effectiveFaderPosition(static_cast<Device::FaderPosition>(m_newDeviceFaderPosition), static_cast<Device::SendTap>(m_newDeviceSendTap)));
}

bool SettingsService::newDeviceFaderPositionForced() const
{
    const auto tap = static_cast<Device::SendTap>(m_newDeviceSendTap);
    return Device::effectiveFaderPosition(Device::FaderPosition::PreInserts, tap) == Device::effectiveFaderPosition(Device::FaderPosition::PostInserts, tap);
}

int SettingsService::idleTimeoutMinutes() const
{
    return m_idleTimeoutMinutes;
}

void SettingsService::setIdleTimeoutMinutes(int minutes)
{
    minutes = std::clamp(minutes, Constants::minIdleTimeoutMinutes(), Constants::maxIdleTimeoutMinutes());
    if (m_idleTimeoutMinutes != minutes) {
        m_idleTimeoutMinutes = minutes;
        Settings::setIdleTimeoutMinutes(minutes);
        emit idleTimeoutMinutesChanged();
    }
}

QString SettingsService::mixerOutputMeterView() const
{
    return m_mixerOutputMeterView;
}

void SettingsService::setMixerOutputMeterView(QString view)
{
    if (m_mixerOutputMeterView != view) {
        m_mixerOutputMeterView = view;
        Settings::setMixerOutputMeterView(view);
        emit mixerOutputMeterViewChanged();
    }
}

int SettingsService::automationDisplayMode() const
{
    return m_automationDisplayMode;
}

void SettingsService::setAutomationDisplayMode(int mode)
{
    if (m_automationDisplayMode != mode) {
        m_automationDisplayMode = mode;
        Settings::setAutomationDisplayMode(mode);
        emit automationDisplayModeChanged();
    }
}

int SettingsService::automationCurveThicknessTenths() const
{
    return m_automationCurveThicknessTenths;
}

void SettingsService::setAutomationCurveThicknessTenths(int tenths)
{
    if (m_automationCurveThicknessTenths != tenths) {
        m_automationCurveThicknessTenths = tenths;
        Settings::setAutomationCurveThicknessTenths(tenths);
        emit automationCurveThicknessTenthsChanged();
    }
}

QString SettingsService::userLanguage() const
{
    return m_userLanguage;
}

void SettingsService::setUserLanguage(QString userLanguage)
{
    if (m_userLanguage != userLanguage) {
        m_userLanguage = userLanguage;
        Settings::setUserLanguage(userLanguage);
        emit userLanguageChanged();
    }
}

SettingsService::~SettingsService() = default;

} // namespace noteahead
