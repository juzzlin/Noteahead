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

#include "settings.hpp"

#include <QSettings>

namespace noteahead::Settings {

const auto autoNoteOffOffsetKey = "autoNoteOffOffset";
const auto controllerPortKey = "controllerPort";

const auto recentFilesArrayKey = "recentFilesArray";
const auto recentAnalysisFilesArrayKey = "recentAnalysisFilesArray";
const auto recentFilesFilePathKey = "filePath";
const auto lastImportDirectoryKey = "lastImportDirectory";
const auto lastEffectImportDirectoryKey = "lastEffectImportDirectory";
const auto lastEffectExportDirectoryKey = "lastEffectExportDirectory";

const auto audioBackendKey = "audioBackend";
const auto audioBufferSizeKey = "audioBufferSize";
const auto audioInputDeviceIdKey = "audioInputDeviceId";
const auto audioOutputDeviceIdKey = "audioOutputDeviceId";
const auto playbackOversampleFactorKey = "playbackOversampleFactor";
const auto automationDisplayModeKey = "automationDisplayMode";
const auto mixerOutputMeterViewKey = "mixerOutputMeterView";
const auto automationCurveThicknessTenthsKey = "automationCurveThicknessTenths";
const auto gainStagingTargetDbKey = "gainStagingTargetDb";
const auto gainStagingSpeedPercentKey = "gainStagingSpeedPercent";
const auto newDeviceFaderPositionKey = "newDeviceFaderPosition";
const auto newDeviceSendTapKey = "newDeviceSendTap";
const auto idleTimeoutMinutesKey = "idleTimeoutMinutes";
const auto recordingEnabledKey = "recordingEnabled";
const auto countInBeatsKey = "countInBeats";
const auto recordingLatencyCompensationKey = "recordingLatencyCompensation";
const auto recordingInputChannelsKey = "recordingInputChannels";
const auto jackSyncEnabledKey = "jackSyncEnabled";
const auto multiThreadedPlaybackEnabledKey = "multiThreadedPlaybackEnabled";
const auto jackBpmSyncEnabledKey = "jackBpmSyncEnabled";
const auto midiSyncEnabledKey = "midiSyncEnabled";
const auto stepRecordingPlayedVelocityKey = "stepRecordingPlayedVelocity";
const auto modulatorMidiRateKey = "modulatorMidiRate";
const auto liveRecordingPlayedVelocityKey = "liveRecordingPlayedVelocity";
const auto autoAddColumnsOnStepRecordingKey = "autoAddColumnsOnStepRecording";
const auto autoAddColumnsOnLiveRecordingKey = "autoAddColumnsOnLiveRecording";
const auto maxAutoAddColumnsKey = "maxAutoAddColumns";
const auto waveViewEnabledKey = "waveViewEnabled";
const auto performancePanelEnabledKey = "performancePanelEnabled";
const auto performancePanelHeightKey = "performancePanelHeight";
const auto metronomeEnabledKey = "metronomeEnabled";
const auto metronomeClickDuringTakeKey = "metronomeClickDuringTake";
const auto metronomePreCountBarsKey = "metronomePreCountBars";
const auto patternPeekEnabledKey = "patternPeekEnabled";
const auto spellNotesByKeyKey = "spellNotesByKey";
const auto songOverviewAutomationsVisibleKey = "songOverviewAutomationsVisible";
const auto tipsEnabledKey = "tipsEnabled";

const auto midiExportForceDrumChannel10Key = "midiExportForceDrumChannel10";
const auto midiExportAutoAssignChannelsKey = "midiExportAutoAssignChannels";

const auto settingsGroupAudio = "Audio";
const auto settingsGroupEditor = "Editor";
const auto settingsGroupMainWindow = "MainWindow";
const auto settingsGroupMidi = "Midi";
const auto settingsGroupTheme = "Theme";
const auto settingsGroupUpdates = "Updates";
const auto settingsGroupVersionHistory = "VersionHistory";

const auto checkForNewVersionsKey = "checkForNewVersions";
const auto commitOnSaveKey = "commitOnSave";
const auto lastVersionCheckKey = "lastVersionCheck";
const auto latestKnownVersionKey = "latestKnownVersion";
const auto skippedVersionKey = "skippedVersion";
const auto settingsGroupLanguage = "Language";

const auto stepKey = "step";
const auto velocityKey = "velocity";

const auto trackHeaderFontSizeKey = "trackHeaderFontSize";
const auto uiUpdatesDisabledDuringPlaybackKey = "uiUpdatesDisabledDuringPlayback";
const auto autoTrackCountKey = "autoTrackCount";
const auto visibleLinesKey = "visibleLines";
const auto windowSizeKey = "size";

const auto accentColorKey = "accentColor";
const auto cursorColorKey = "cursorColor";
const auto audioClipColorKey = "audioClipColor";
const auto spectrumPostColorKey = "spectrumPostColor";
const auto spectrumPreColorKey = "spectrumPreColor";
const auto themePresetsArrayKey = "themePresets";
const auto themePresetNameKey = "themePreset";
const auto nameKey = "name";
const auto paletteAccentBlendKey = "paletteAccentBlend";
const auto volumeMeterStyleKey = "volumeMeterStyle";
const auto noteAnimationStyleKey = "noteAnimationStyle";
const auto columnFlashEnabledKey = "columnFlashEnabled";

const auto userLanguageKey = "userLanguage";

AudioBackend audioBackend()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto audioBackend = static_cast<AudioBackend>(settings.value(audioBackendKey, static_cast<int>(AudioBackend::Auto)).toInt());
    settings.endGroup();
    return audioBackend;
}

void setAudioBackend(AudioBackend audioBackend)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(audioBackendKey, static_cast<int>(audioBackend));
    settings.endGroup();
}

int autoNoteOffOffset(int defaultAutoNoteOffOffset)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto size = settings.value(autoNoteOffOffsetKey, defaultAutoNoteOffOffset).toInt();
    settings.endGroup();
    return size;
}

void setAutoNoteOffOffset(int autoNoteOffOffset)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(autoNoteOffOffsetKey, autoNoteOffOffset);
    settings.endGroup();
}

QString controllerPort(QString defaultControllerPort)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto port = settings.value(controllerPortKey, defaultControllerPort).toString();
    settings.endGroup();
    return port;
}

void setControllerPort(QString controllerPort)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(controllerPortKey, controllerPort);
    settings.endGroup();
}

QSize windowSize(QSize defaultSize)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMainWindow);
    const auto size = settings.value(windowSizeKey, defaultSize).toSize();
    settings.endGroup();
    return size;
}

void setWindowSize(QSize size)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMainWindow);
    settings.setValue(windowSizeKey, size);
    settings.endGroup();
}

bool performancePanelEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupMainWindow);
    const auto enabled = settings.value(performancePanelEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setPerformancePanelEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMainWindow);
    settings.setValue(performancePanelEnabledKey, enabled);
    settings.endGroup();
}

int performancePanelHeight(int defaultHeight)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMainWindow);
    const auto height = settings.value(performancePanelHeightKey, defaultHeight).toInt();
    settings.endGroup();
    return height;
}

void setPerformancePanelHeight(int height)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMainWindow);
    settings.setValue(performancePanelHeightKey, height);
    settings.endGroup();
}

QStringList recentFiles()
{
    QStringList fileList;
    QSettings settings;
    const int size = settings.beginReadArray(recentFilesArrayKey);
    for (int i = 0; i < size; i++) {
        settings.setArrayIndex(i);
        fileList.push_back(settings.value(recentFilesFilePathKey).toString());
    }
    settings.endArray();
    return fileList;
}

void setRecentFiles(const QStringList & fileList)
{
    QSettings settings;
    settings.beginWriteArray(recentFilesArrayKey);
    for (int i = 0; i < fileList.size(); i++) {
        settings.setArrayIndex(i);
        settings.setValue(recentFilesFilePathKey, fileList.at(i));
    }
    settings.endArray();
}

QStringList recentAnalysisFiles()
{
    QStringList fileList;
    QSettings settings;
    const int size = settings.beginReadArray(recentAnalysisFilesArrayKey);
    for (int i = 0; i < size; i++) {
        settings.setArrayIndex(i);
        fileList.push_back(settings.value(recentFilesFilePathKey).toString());
    }
    settings.endArray();
    return fileList;
}

void setRecentAnalysisFiles(const QStringList & fileList)
{
    QSettings settings;
    settings.beginWriteArray(recentAnalysisFilesArrayKey);
    for (int i = 0; i < fileList.size(); i++) {
        settings.setArrayIndex(i);
        settings.setValue(recentFilesFilePathKey, fileList.at(i));
    }
    settings.endArray();
}

QString lastImportDirectory()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto directory = settings.value(lastImportDirectoryKey, QString {}).toString();
    settings.endGroup();
    return directory;
}

void setLastImportDirectory(const QString & directory)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(lastImportDirectoryKey, directory);
    settings.endGroup();
}

QString lastEffectImportDirectory()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto directory = settings.value(lastEffectImportDirectoryKey, QString {}).toString();
    settings.endGroup();
    return directory;
}

void setLastEffectImportDirectory(const QString & directory)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(lastEffectImportDirectoryKey, directory);
    settings.endGroup();
}

QString lastEffectExportDirectory()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto directory = settings.value(lastEffectExportDirectoryKey, QString {}).toString();
    settings.endGroup();
    return directory;
}

void setLastEffectExportDirectory(const QString & directory)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(lastEffectExportDirectoryKey, directory);
    settings.endGroup();
}

int step(int defaultStep)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto step = settings.value(stepKey, defaultStep).toInt();
    settings.endGroup();
    return step;
}

void setStep(int step)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(stepKey, step);
    settings.endGroup();
}

int velocity(int defaultVelocity)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto velocity = settings.value(velocityKey, defaultVelocity).toInt();
    settings.endGroup();
    return velocity;
}

void setVelocity(int velocity)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(velocityKey, velocity);
    settings.endGroup();
}

int visibleLines(int defaultVisibleLines)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto visibleLines = settings.value(visibleLinesKey, defaultVisibleLines).toInt();
    settings.endGroup();
    return visibleLines;
}

void setVisibleLines(int visibleLines)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(visibleLinesKey, visibleLines);
    settings.endGroup();
}

bool autoTrackCount()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto enabled = settings.value(autoTrackCountKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setAutoTrackCount(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(autoTrackCountKey, enabled);
    settings.endGroup();
}

int trackHeaderFontSize(int defaultTrackHeaderFontSize)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto trackHeaderFontSize = settings.value(trackHeaderFontSizeKey, defaultTrackHeaderFontSize).toInt();
    settings.endGroup();
    return trackHeaderFontSize;
}

void setTrackHeaderFontSize(int trackHeaderFontSize)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(trackHeaderFontSizeKey, trackHeaderFontSize);
    settings.endGroup();
}

bool uiUpdatesDisabledDuringPlayback()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto disabled = settings.value(uiUpdatesDisabledDuringPlaybackKey, false).toBool();
    settings.endGroup();
    return disabled;
}

void setUiUpdatesDisabledDuringPlayback(bool disabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(uiUpdatesDisabledDuringPlaybackKey, disabled);
    settings.endGroup();
}

bool recordingEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto enabled = settings.value(recordingEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setRecordingEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(recordingEnabledKey, enabled);
    settings.endGroup();
}

int countInBeats()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto beats = settings.value(countInBeatsKey, 4).toInt();
    settings.endGroup();
    return beats;
}

void setCountInBeats(int beats)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(countInBeatsKey, beats);
    settings.endGroup();
}

int recordingLatencyCompensation()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto milliseconds = settings.value(recordingLatencyCompensationKey, 0).toInt();
    settings.endGroup();
    return milliseconds;
}

void setRecordingLatencyCompensation(int milliseconds)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(recordingLatencyCompensationKey, milliseconds);
    settings.endGroup();
}

int recordingInputChannels()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto channels = settings.value(recordingInputChannelsKey, 0).toInt();
    settings.endGroup();
    return channels;
}

void setRecordingInputChannels(int channels)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(recordingInputChannelsKey, channels);
    settings.endGroup();
}

bool multiThreadedPlaybackEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    // Off by default: threading playback was reverted once for stutter, so nobody gets it without
    // asking, and it additionally requires real-time scheduling at runtime.
    const auto enabled = settings.value(multiThreadedPlaybackEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setMultiThreadedPlaybackEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(multiThreadedPlaybackEnabledKey, enabled);
    settings.endGroup();
}

bool jackSyncEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto enabled = settings.value(jackSyncEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setJackSyncEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(jackSyncEnabledKey, enabled);
    settings.endGroup();
}

bool jackBpmSyncEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto enabled = settings.value(jackBpmSyncEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setJackBpmSyncEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(jackBpmSyncEnabledKey, enabled);
    settings.endGroup();
}

bool midiSyncEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto enabled = settings.value(midiSyncEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setMidiSyncEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(midiSyncEnabledKey, enabled);
    settings.endGroup();
}

int modulatorMidiRate(int defaultRate)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto rate = settings.value(modulatorMidiRateKey, defaultRate).toInt();
    settings.endGroup();
    return rate;
}

void setModulatorMidiRate(int rate)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(modulatorMidiRateKey, rate);
    settings.endGroup();
}

bool stepRecordingPlayedVelocity()
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto enabled = settings.value(stepRecordingPlayedVelocityKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setStepRecordingPlayedVelocity(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(stepRecordingPlayedVelocityKey, enabled);
    settings.endGroup();
}

bool liveRecordingPlayedVelocity()
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto enabled = settings.value(liveRecordingPlayedVelocityKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setLiveRecordingPlayedVelocity(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(liveRecordingPlayedVelocityKey, enabled);
    settings.endGroup();
}

bool autoAddColumnsOnStepRecording()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto enabled = settings.value(autoAddColumnsOnStepRecordingKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setAutoAddColumnsOnStepRecording(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(autoAddColumnsOnStepRecordingKey, enabled);
    settings.endGroup();
}

bool autoAddColumnsOnLiveRecording()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto enabled = settings.value(autoAddColumnsOnLiveRecordingKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setAutoAddColumnsOnLiveRecording(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(autoAddColumnsOnLiveRecordingKey, enabled);
    settings.endGroup();
}

int maxAutoAddColumns(int defaultCount)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto count = settings.value(maxAutoAddColumnsKey, defaultCount).toInt();
    settings.endGroup();
    return count;
}

void setMaxAutoAddColumns(int count)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(maxAutoAddColumnsKey, count);
    settings.endGroup();
}

bool waveViewEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto enabled = settings.value(waveViewEnabledKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setWaveViewEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(waveViewEnabledKey, enabled);
    settings.endGroup();
}

bool metronomeEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    // Off unless asked for: a click nobody switched on would be a surprise the first time a pad is
    // recorded.
    const auto enabled = settings.value(metronomeEnabledKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setMetronomeEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(metronomeEnabledKey, enabled);
    settings.endGroup();
}

bool metronomeClickDuringTake()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto enabled = settings.value(metronomeClickDuringTakeKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setMetronomeClickDuringTake(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(metronomeClickDuringTakeKey, enabled);
    settings.endGroup();
}

int metronomePreCountBars()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto bars = settings.value(metronomePreCountBarsKey, 1).toInt();
    settings.endGroup();
    return bars;
}

void setMetronomePreCountBars(int bars)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(metronomePreCountBarsKey, bars);
    settings.endGroup();
}

bool patternPeekEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto enabled = settings.value(patternPeekEnabledKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setPatternPeekEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(patternPeekEnabledKey, enabled);
    settings.endGroup();
}

bool spellNotesByKey()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto enabled = settings.value(spellNotesByKeyKey, false).toBool();
    settings.endGroup();
    return enabled;
}

void setSpellNotesByKey(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(spellNotesByKeyKey, enabled);
    settings.endGroup();
}

bool songOverviewAutomationsVisible()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto visible = settings.value(songOverviewAutomationsVisibleKey, true).toBool();
    settings.endGroup();
    return visible;
}

void setSongOverviewAutomationsVisible(bool visible)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(songOverviewAutomationsVisibleKey, visible);
    settings.endGroup();
}

bool tipsEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto enabled = settings.value(tipsEnabledKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setTipsEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(tipsEnabledKey, enabled);
    settings.endGroup();
}

bool midiExportForceDrumChannel10()
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto enabled = settings.value(midiExportForceDrumChannel10Key, true).toBool();
    settings.endGroup();
    return enabled;
}

void setMidiExportForceDrumChannel10(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(midiExportForceDrumChannel10Key, enabled);
    settings.endGroup();
}

bool midiExportAutoAssignChannels()
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    const auto enabled = settings.value(midiExportAutoAssignChannelsKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setMidiExportAutoAssignChannels(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupMidi);
    settings.setValue(midiExportAutoAssignChannelsKey, enabled);
    settings.endGroup();
}

int audioBufferSize()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto audioBufferSize = settings.value(audioBufferSizeKey, 1024).toInt();
    settings.endGroup();
    return audioBufferSize;
}

void setAudioBufferSize(int bufferSize)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(audioBufferSizeKey, bufferSize);
    settings.endGroup();
}

int audioInputDeviceId()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto deviceId = settings.value(audioInputDeviceIdKey, 0).toInt();
    settings.endGroup();
    return deviceId;
}

void setAudioInputDeviceId(int deviceId)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(audioInputDeviceIdKey, deviceId);
    settings.endGroup();
}

int audioOutputDeviceId()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto deviceId = settings.value(audioOutputDeviceIdKey, 0).toInt();
    settings.endGroup();
    return deviceId;
}

void setAudioOutputDeviceId(int deviceId)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(audioOutputDeviceIdKey, deviceId);
    settings.endGroup();
}

int playbackOversampleFactor()
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto factor = settings.value(playbackOversampleFactorKey, 2).toInt();
    settings.endGroup();
    return factor;
}

void setPlaybackOversampleFactor(int factor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(playbackOversampleFactorKey, factor);
    settings.endGroup();
}

int automationCurveThicknessTenths(int defaultAutomationCurveThicknessTenths)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto tenths = settings.value(automationCurveThicknessTenthsKey, defaultAutomationCurveThicknessTenths).toInt();
    settings.endGroup();
    return tenths;
}

void setAutomationCurveThicknessTenths(int tenths)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(automationCurveThicknessTenthsKey, tenths);
    settings.endGroup();
}

int automationDisplayMode(int defaultAutomationDisplayMode)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto mode = settings.value(automationDisplayModeKey, defaultAutomationDisplayMode).toInt();
    settings.endGroup();
    return mode;
}

void setAutomationDisplayMode(int mode)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(automationDisplayModeKey, mode);
    settings.endGroup();
}

QString mixerOutputMeterView(QString defaultMixerOutputMeterView)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto view = settings.value(mixerOutputMeterViewKey, defaultMixerOutputMeterView).toString();
    settings.endGroup();
    return view;
}

void setMixerOutputMeterView(QString view)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(mixerOutputMeterViewKey, view);
    settings.endGroup();
}

int gainStagingTargetDb(int defaultGainStagingTargetDb)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto targetDb = settings.value(gainStagingTargetDbKey, defaultGainStagingTargetDb).toInt();
    settings.endGroup();
    return targetDb;
}

void setGainStagingTargetDb(int gainStagingTargetDb)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(gainStagingTargetDbKey, gainStagingTargetDb);
    settings.endGroup();
}

int gainStagingSpeedPercent(int defaultGainStagingSpeedPercent)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto speedPercent = settings.value(gainStagingSpeedPercentKey, defaultGainStagingSpeedPercent).toInt();
    settings.endGroup();
    return speedPercent;
}

void setGainStagingSpeedPercent(int gainStagingSpeedPercent)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(gainStagingSpeedPercentKey, gainStagingSpeedPercent);
    settings.endGroup();
}

int newDeviceFaderPosition(int defaultFaderPosition)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto position = settings.value(newDeviceFaderPositionKey, defaultFaderPosition).toInt();
    settings.endGroup();
    return position;
}

void setNewDeviceFaderPosition(int position)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(newDeviceFaderPositionKey, position);
    settings.endGroup();
}

int newDeviceSendTap(int defaultSendTap)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    const auto tap = settings.value(newDeviceSendTapKey, defaultSendTap).toInt();
    settings.endGroup();
    return tap;
}

void setNewDeviceSendTap(int tap)
{
    QSettings settings;
    settings.beginGroup(settingsGroupAudio);
    settings.setValue(newDeviceSendTapKey, tap);
    settings.endGroup();
}

int idleTimeoutMinutes(int defaultIdleTimeoutMinutes)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    const auto minutes = settings.value(idleTimeoutMinutesKey, defaultIdleTimeoutMinutes).toInt();
    settings.endGroup();
    return minutes;
}

void setIdleTimeoutMinutes(int idleTimeoutMinutes)
{
    QSettings settings;
    settings.beginGroup(settingsGroupEditor);
    settings.setValue(idleTimeoutMinutesKey, idleTimeoutMinutes);
    settings.endGroup();
}

QColor accentColor(QColor defaultAccentColor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto color = settings.value(accentColorKey, defaultAccentColor).value<QColor>();
    settings.endGroup();
    return color;
}

void setAccentColor(QColor accentColor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(accentColorKey, accentColor);
    settings.endGroup();
}

QColor cursorColor(QColor defaultCursorColor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto color = settings.value(cursorColorKey, defaultCursorColor).value<QColor>();
    settings.endGroup();
    return color;
}

void setCursorColor(QColor cursorColor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(cursorColorKey, cursorColor);
    settings.endGroup();
}

QColor audioClipColor(QColor defaultAudioClipColor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto color = settings.value(audioClipColorKey, defaultAudioClipColor).value<QColor>();
    settings.endGroup();
    return color;
}

void setAudioClipColor(QColor audioClipColor)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(audioClipColorKey, audioClipColor);
    settings.endGroup();
}

namespace {

std::optional<QColor> optionalThemeColor(const char * key)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto value = settings.value(key);
    settings.endGroup();
    if (const auto color = value.value<QColor>(); value.isValid() && color.isValid()) {
        return color;
    }
    return std::nullopt;
}

void setOptionalThemeColor(const char * key, std::optional<QColor> color)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    if (color) {
        settings.setValue(key, *color);
    } else {
        settings.remove(key);
    }
    settings.endGroup();
}

} // namespace

std::vector<ThemePreset> userThemePresets()
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    std::vector<ThemePreset> presets;
    const int size = settings.beginReadArray(themePresetsArrayKey);
    const auto color = [&settings](const char * key) -> std::optional<QColor> {
        if (const auto value = settings.value(key); value.isValid() && value.value<QColor>().isValid()) {
            return value.value<QColor>();
        }
        return std::nullopt;
    };
    const auto integer = [&settings](const char * key) -> std::optional<int> {
        bool ok = false;
        if (const int value = settings.value(key).toInt(&ok); ok) {
            return value;
        }
        return std::nullopt;
    };
    for (int i = 0; i < size; i++) {
        settings.setArrayIndex(i);
        presets.push_back({ .name = settings.value(nameKey).toString(),
                            .accentColor = color(accentColorKey),
                            .cursorColor = color(cursorColorKey),
                            .audioClipColor = color(audioClipColorKey),
                            .paletteAccentBlend = integer(paletteAccentBlendKey),
                            .volumeMeterStyle = integer(volumeMeterStyleKey),
                            .noteAnimationStyle = integer(noteAnimationStyleKey),
                            .spectrumPostColor = color(spectrumPostColorKey),
                            .spectrumPreColor = color(spectrumPreColorKey) });
    }
    settings.endArray();
    settings.endGroup();
    return presets;
}

void setUserThemePresets(const std::vector<ThemePreset> & presets)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    // Rewritten whole, so that a deleted theme leaves no entries behind past the new end
    settings.remove(themePresetsArrayKey);
    settings.beginWriteArray(themePresetsArrayKey, static_cast<int>(presets.size()));
    for (size_t i = 0; i < presets.size(); i++) {
        settings.setArrayIndex(static_cast<int>(i));
        const auto & preset = presets.at(i);
        settings.setValue(nameKey, preset.name);
        const auto write = [&settings](const char * key, const auto & value) {
            if (value) {
                settings.setValue(key, *value);
            }
        };
        write(accentColorKey, preset.accentColor);
        write(cursorColorKey, preset.cursorColor);
        write(audioClipColorKey, preset.audioClipColor);
        write(paletteAccentBlendKey, preset.paletteAccentBlend);
        write(volumeMeterStyleKey, preset.volumeMeterStyle);
        write(noteAnimationStyleKey, preset.noteAnimationStyle);
        write(spectrumPostColorKey, preset.spectrumPostColor);
        write(spectrumPreColorKey, preset.spectrumPreColor);
    }
    settings.endArray();
    settings.endGroup();
}

QString themePresetName()
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto name = settings.value(themePresetNameKey).toString();
    settings.endGroup();
    return name;
}

void setThemePresetName(const QString & name)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(themePresetNameKey, name);
    settings.endGroup();
}

std::optional<QColor> spectrumPostColor()
{
    return optionalThemeColor(spectrumPostColorKey);
}

void setSpectrumPostColor(std::optional<QColor> color)
{
    setOptionalThemeColor(spectrumPostColorKey, color);
}

std::optional<QColor> spectrumPreColor()
{
    return optionalThemeColor(spectrumPreColorKey);
}

void setSpectrumPreColor(std::optional<QColor> color)
{
    setOptionalThemeColor(spectrumPreColorKey, color);
}

int paletteAccentBlend(int defaultPaletteAccentBlend)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto blend = settings.value(paletteAccentBlendKey, defaultPaletteAccentBlend).toInt();
    settings.endGroup();
    return blend;
}

void setPaletteAccentBlend(int paletteAccentBlend)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(paletteAccentBlendKey, paletteAccentBlend);
    settings.endGroup();
}

int volumeMeterStyle(int defaultVolumeMeterStyle)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto style = settings.value(volumeMeterStyleKey, defaultVolumeMeterStyle).toInt();
    settings.endGroup();
    return style;
}

void setVolumeMeterStyle(int style)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(volumeMeterStyleKey, style);
    settings.endGroup();
}

int noteAnimationStyle(int defaultNoteAnimationStyle)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto style = settings.value(noteAnimationStyleKey, defaultNoteAnimationStyle).toInt();
    settings.endGroup();
    return style;
}

void setNoteAnimationStyle(int style)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(noteAnimationStyleKey, style);
    settings.endGroup();
}

bool columnFlashEnabled()
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    const auto enabled = settings.value(columnFlashEnabledKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setColumnFlashEnabled(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupTheme);
    settings.setValue(columnFlashEnabledKey, enabled);
    settings.endGroup();
}

QString userLanguage(QString defaultUserLanguage)
{
    QSettings settings;
    settings.beginGroup(settingsGroupLanguage);
    const auto language = settings.value(userLanguageKey, defaultUserLanguage).toString();
    settings.endGroup();
    return language;
}

void setUserLanguage(QString userLanguage)
{
    QSettings settings;
    settings.beginGroup(settingsGroupLanguage);
    settings.setValue(userLanguageKey, userLanguage);
    settings.endGroup();
}

bool checkForNewVersions()
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    const auto enabled = settings.value(checkForNewVersionsKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setCheckForNewVersions(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    settings.setValue(checkForNewVersionsKey, enabled);
    settings.endGroup();
}

bool commitOnSave()
{
    QSettings settings;
    settings.beginGroup(settingsGroupVersionHistory);
    const auto enabled = settings.value(commitOnSaveKey, true).toBool();
    settings.endGroup();
    return enabled;
}

void setCommitOnSave(bool enabled)
{
    QSettings settings;
    settings.beginGroup(settingsGroupVersionHistory);
    settings.setValue(commitOnSaveKey, enabled);
    settings.endGroup();
}

QDateTime lastVersionCheck()
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    const auto time = settings.value(lastVersionCheckKey).toDateTime();
    settings.endGroup();
    return time;
}

void setLastVersionCheck(QDateTime time)
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    settings.setValue(lastVersionCheckKey, time);
    settings.endGroup();
}

QString latestKnownVersion()
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    const auto version = settings.value(latestKnownVersionKey).toString();
    settings.endGroup();
    return version;
}

void setLatestKnownVersion(QString version)
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    settings.setValue(latestKnownVersionKey, version);
    settings.endGroup();
}

QString skippedVersion()
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    const auto version = settings.value(skippedVersionKey).toString();
    settings.endGroup();
    return version;
}

void setSkippedVersion(QString version)
{
    QSettings settings;
    settings.beginGroup(settingsGroupUpdates);
    settings.setValue(skippedVersionKey, version);
    settings.endGroup();
}

} // namespace noteahead::Settings
