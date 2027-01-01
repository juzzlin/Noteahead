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

#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include "../common/audio_backend.hpp"
#include "../common/theme_preset.hpp"

#include <cstddef>
#include <optional>
#include <vector>

#include <QColor>
#include <QDateTime>
#include <QSize>

namespace noteahead::Settings {

AudioBackend audioBackend();
void setAudioBackend(AudioBackend audioBackend);

int autoNoteOffOffset(int defaultAutoNoteOffOffset);
void setAutoNoteOffOffset(int autoNoteOffOffset);

QString controllerPort(QString defaultControllerPort);
void setControllerPort(QString controllerPort);

QSize windowSize(QSize defaultSize);
void setWindowSize(QSize size);

bool performancePanelEnabled();
void setPerformancePanelEnabled(bool enabled);
int performancePanelHeight(int defaultHeight);
void setPerformancePanelHeight(int height);

QStringList recentFiles();
void setRecentFiles(const QStringList & fileList);

//! Audio files the analysis tool has measured, newest first. Kept apart from the project list: one
//! is the songs you work on, the other the renders and reference tracks you hold them against.
QStringList recentAnalysisFiles();
void setRecentAnalysisFiles(const QStringList & fileList);

QString lastImportDirectory();
void setLastImportDirectory(const QString & directory);

QString lastEffectImportDirectory();
void setLastEffectImportDirectory(const QString & directory);

QString lastEffectExportDirectory();
void setLastEffectExportDirectory(const QString & directory);

int step(int defaultStep);
void setStep(int step);

int velocity(int defaultVelocity);
void setVelocity(int velocity);

int visibleLines(int defaultVisibleLines);
void setVisibleLines(int visibleLines);

bool autoTrackCount();
void setAutoTrackCount(bool autoTrackCount);

int trackHeaderFontSize(int defaultTrackHeaderFontSize);
void setTrackHeaderFontSize(int trackHeaderFontSize);

bool uiUpdatesDisabledDuringPlayback();
void setUiUpdatesDisabledDuringPlayback(bool disabled);

bool recordingEnabled();
void setRecordingEnabled(bool enabled);

//! Beats counted before a recorded song starts. Zero for none.
int countInBeats();
void setCountInBeats(int beats);

//! How much later than the driver reports a recording comes in, in milliseconds.
int recordingLatencyCompensation();
void setRecordingLatencyCompensation(int milliseconds);

//! AudioInputChannels as an integer: what audio clips were last recorded from.
int recordingInputChannels();
void setRecordingInputChannels(int channels);

bool multiThreadedPlaybackEnabled();
void setMultiThreadedPlaybackEnabled(bool enabled);

bool jackSyncEnabled();
void setJackSyncEnabled(bool enabled);

bool jackBpmSyncEnabled();
void setJackBpmSyncEnabled(bool enabled);

bool midiSyncEnabled();
void setMidiSyncEnabled(bool enabled);

bool stepRecordingPlayedVelocity();
void setStepRecordingPlayedVelocity(bool enabled);

bool liveRecordingPlayedVelocity();
void setLiveRecordingPlayedVelocity(bool enabled);

bool autoAddColumnsOnStepRecording();
void setAutoAddColumnsOnStepRecording(bool enabled);

bool autoAddColumnsOnLiveRecording();
void setAutoAddColumnsOnLiveRecording(bool enabled);

int maxAutoAddColumns(int defaultCount);
void setMaxAutoAddColumns(int count);

//! Messages per second per controller or pitch bend a modulator may send to external gear.
int modulatorMidiRate(int defaultRate);
void setModulatorMidiRate(int rate);

bool waveViewEnabled();
void setMetronomeEnabled(bool enabled);
bool metronomeEnabled();
void setMetronomeClickDuringTake(bool enabled);
bool metronomeClickDuringTake();
void setMetronomePreCountBars(int bars);
int metronomePreCountBars();
void setWaveViewEnabled(bool enabled);

bool patternPeekEnabled();
void setPatternPeekEnabled(bool enabled);
bool spellNotesByKey();
void setSpellNotesByKey(bool enabled);

bool songOverviewAutomationsVisible();
void setSongOverviewAutomationsVisible(bool visible);

bool tipsEnabled();
void setTipsEnabled(bool enabled);

bool midiExportForceDrumChannel10();
void setMidiExportForceDrumChannel10(bool enabled);

bool midiExportAutoAssignChannels();
void setMidiExportAutoAssignChannels(bool enabled);

int audioBufferSize();
void setAudioBufferSize(int audioBufferSize);

int audioInputDeviceId();
void setAudioInputDeviceId(int deviceId);

int audioOutputDeviceId();
void setAudioOutputDeviceId(int deviceId);

int playbackOversampleFactor();

int automationDisplayMode(int defaultAutomationDisplayMode);
void setAutomationDisplayMode(int mode);

int automationCurveThicknessTenths(int defaultAutomationCurveThicknessTenths);
void setAutomationCurveThicknessTenths(int tenths);
void setPlaybackOversampleFactor(int factor);

int gainStagingTargetDb(int defaultGainStagingTargetDb);
void setGainStagingTargetDb(int gainStagingTargetDb);
int gainStagingSpeedPercent(int defaultGainStagingSpeedPercent);
void setGainStagingSpeedPercent(int gainStagingSpeedPercent);

int newDeviceFaderPosition(int defaultFaderPosition);
void setNewDeviceFaderPosition(int position);
int newDeviceSendTap(int defaultSendTap);
void setNewDeviceSendTap(int tap);

int idleTimeoutMinutes(int defaultIdleTimeoutMinutes);
void setIdleTimeoutMinutes(int idleTimeoutMinutes);

QString mixerOutputMeterView(QString defaultMixerOutputMeterView);
void setMixerOutputMeterView(QString view);

QColor accentColor(QColor defaultAccentColor);
void setAccentColor(QColor accentColor);

QColor cursorColor(QColor defaultCursorColor);
void setCursorColor(QColor cursorColor);

QColor audioClipColor(QColor defaultAudioClipColor);
void setAudioClipColor(QColor audioClipColor);

//! The user's own themes, in the order they were saved in.
std::vector<ThemePreset> userThemePresets();
void setUserThemePresets(const std::vector<ThemePreset> & presets);

//! The name of the theme last picked or saved, or nothing for Init.
QString themePresetName();
void setThemePresetName(const QString & name);

//! The equalizer spectrum colors, or nothing when they follow the accent color.
std::optional<QColor> spectrumPostColor();
void setSpectrumPostColor(std::optional<QColor> color);
std::optional<QColor> spectrumPreColor();
void setSpectrumPreColor(std::optional<QColor> color);

int paletteAccentBlend(int defaultPaletteAccentBlend);
void setPaletteAccentBlend(int paletteAccentBlend);

int volumeMeterStyle(int defaultVolumeMeterStyle);
void setVolumeMeterStyle(int style);

int noteAnimationStyle(int defaultNoteAnimationStyle);
void setNoteAnimationStyle(int style);

bool columnFlashEnabled();
void setColumnFlashEnabled(bool enabled);

//! Empty until the user has picked a language, in which case the system's UI languages apply.
QString userLanguage(QString defaultUserLanguage);
void setUserLanguage(QString userLanguage);

//! Whether Noteahead asks GitHub for its latest release. On unless the user turns it off; off, no
//! request is ever made.
bool checkForNewVersions();
void setCheckForNewVersions(bool checkForNewVersions);

bool commitOnSave();
void setCommitOnSave(bool commitOnSave);

//! When the latest release was last asked for, and what it was then, so that a restart within the
//! check interval needs no request to show what is available.
QDateTime lastVersionCheck();
void setLastVersionCheck(QDateTime lastVersionCheck);
QString latestKnownVersion();
void setLatestKnownVersion(QString latestKnownVersion);

//! The version the user dismissed the notice of. A newer one is shown again.
QString skippedVersion();
void setSkippedVersion(QString skippedVersion);

} // namespace noteahead::Settings

#endif // SETTINGS_HPP
