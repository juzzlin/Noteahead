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

#ifndef SETTINGS_SERVICE_H
#define SETTINGS_SERVICE_H

#include <optional>

#include "../../common/audio_backend.hpp"
#include <QDateTime>

#include <QObject>
#include <QSize>

namespace noteahead {

class SettingsService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString controllerPort READ controllerPort WRITE setControllerPort NOTIFY controllerPortChanged)
    Q_PROPERTY(bool uiUpdatesDisabledDuringPlayback READ uiUpdatesDisabledDuringPlayback WRITE setUiUpdatesDisabledDuringPlayback NOTIFY uiUpdatesDisabledDuringPlaybackChanged)
    Q_PROPERTY(int visibleLines READ visibleLines WRITE setVisibleLines NOTIFY visibleLinesChanged)
    //! The range the editor's zoom, and the setting, keep the visible lines in.
    Q_PROPERTY(int minVisibleLines READ minVisibleLines CONSTANT)
    Q_PROPERTY(int maxVisibleLines READ maxVisibleLines CONSTANT)
    Q_PROPERTY(int trackHeaderFontSize READ trackHeaderFontSize WRITE setTrackHeaderFontSize NOTIFY trackHeaderFontSizeChanged)
    Q_PROPERTY(bool autoTrackCount READ autoTrackCount WRITE setAutoTrackCount NOTIFY autoTrackCountChanged)
    Q_PROPERTY(bool recordingEnabled READ recordingEnabled WRITE setRecordingEnabled NOTIFY recordingEnabledChanged)
    Q_PROPERTY(int countInBeats READ countInBeats WRITE setCountInBeats NOTIFY countInBeatsChanged)
    Q_PROPERTY(int recordingLatencyCompensation READ recordingLatencyCompensation WRITE setRecordingLatencyCompensation NOTIFY recordingLatencyCompensationChanged)
    Q_PROPERTY(int audioBackend READ audioBackend WRITE setAudioBackend NOTIFY audioBackendChanged)
    Q_PROPERTY(bool multiThreadedPlaybackEnabled READ multiThreadedPlaybackEnabled WRITE setMultiThreadedPlaybackEnabled NOTIFY multiThreadedPlaybackEnabledChanged)
    Q_PROPERTY(bool jackSyncEnabled READ jackSyncEnabled WRITE setJackSyncEnabled NOTIFY jackSyncEnabledChanged)
    Q_PROPERTY(bool jackBpmSyncEnabled READ jackBpmSyncEnabled WRITE setJackBpmSyncEnabled NOTIFY jackBpmSyncEnabledChanged)
    Q_PROPERTY(bool midiSyncEnabled READ midiSyncEnabled WRITE setMidiSyncEnabled NOTIFY midiSyncEnabledChanged)
    Q_PROPERTY(bool stepRecordingPlayedVelocity READ stepRecordingPlayedVelocity WRITE setStepRecordingPlayedVelocity NOTIFY stepRecordingPlayedVelocityChanged)
    Q_PROPERTY(bool liveRecordingPlayedVelocity READ liveRecordingPlayedVelocity WRITE setLiveRecordingPlayedVelocity NOTIFY liveRecordingPlayedVelocityChanged)
    //! Automatically add columns when simultaneous notes arrive during step/live recording.
    Q_PROPERTY(bool autoAddColumnsOnStepRecording READ autoAddColumnsOnStepRecording WRITE setAutoAddColumnsOnStepRecording NOTIFY autoAddColumnsOnStepRecordingChanged)
    Q_PROPERTY(bool autoAddColumnsOnLiveRecording READ autoAddColumnsOnLiveRecording WRITE setAutoAddColumnsOnLiveRecording NOTIFY autoAddColumnsOnLiveRecordingChanged)
    Q_PROPERTY(int maxAutoAddColumns READ maxAutoAddColumns WRITE setMaxAutoAddColumns NOTIFY maxAutoAddColumnsChanged)
    Q_PROPERTY(int minMaxAutoAddColumns READ minMaxAutoAddColumns CONSTANT)
    Q_PROPERTY(int maxMaxAutoAddColumns READ maxMaxAutoAddColumns CONSTANT)
    //! Messages per second per controller the XY Pad and the LFO may send to external gear.
    Q_PROPERTY(int modulatorMidiRate READ modulatorMidiRate WRITE setModulatorMidiRate NOTIFY modulatorMidiRateChanged)
    Q_PROPERTY(bool waveViewEnabled READ waveViewEnabled WRITE setWaveViewEnabled NOTIFY waveViewEnabledChanged)
    Q_PROPERTY(bool performancePanelEnabled READ performancePanelEnabled WRITE setPerformancePanelEnabled NOTIFY performancePanelEnabledChanged)
    Q_PROPERTY(int performancePanelHeight READ performancePanelHeight WRITE setPerformancePanelHeight NOTIFY performancePanelHeightChanged)
    Q_PROPERTY(bool patternPeekEnabled READ patternPeekEnabled WRITE setPatternPeekEnabled NOTIFY patternPeekEnabledChanged)
    //! Whether the editor writes a black key as a sharp or a flat by the key the song is in, e.g. Db3
    //! in Ab major. Off writes sharps, as the editor always has.
    Q_PROPERTY(bool spellNotesByKey READ spellNotesByKey WRITE setSpellNotesByKey NOTIFY spellNotesByKeyChanged)

    //! Whether the Song Overview draws the automations over the notes. On by default.
    Q_PROPERTY(bool songOverviewAutomationsVisible READ songOverviewAutomationsVisible WRITE setSongOverviewAutomationsVisible NOTIFY songOverviewAutomationsVisibleChanged)
    Q_PROPERTY(bool tipsEnabled READ tipsEnabled WRITE setTipsEnabled NOTIFY tipsEnabledChanged)
    Q_PROPERTY(bool checkForNewVersions READ checkForNewVersions WRITE setCheckForNewVersions NOTIFY checkForNewVersionsChanged)
    //! Whether saving a song that is in a Git repository also commits it.
    Q_PROPERTY(bool commitOnSave READ commitOnSave WRITE setCommitOnSave NOTIFY commitOnSaveChanged)
    Q_PROPERTY(bool midiExportForceDrumChannel10 READ midiExportForceDrumChannel10 WRITE setMidiExportForceDrumChannel10 NOTIFY midiExportForceDrumChannel10Changed)
    Q_PROPERTY(bool midiExportAutoAssignChannels READ midiExportAutoAssignChannels WRITE setMidiExportAutoAssignChannels NOTIFY midiExportAutoAssignChannelsChanged)
    Q_PROPERTY(int playbackOversampleFactor READ playbackOversampleFactor WRITE setPlaybackOversampleFactor NOTIFY playbackOversampleFactorChanged)
    //! Level the Device Rack's meter marker sits at, in dBFS.
    Q_PROPERTY(int gainStagingTargetDb READ gainStagingTargetDb WRITE setGainStagingTargetDb NOTIFY gainStagingTargetDbChanged)
    Q_PROPERTY(int gainStagingSpeedPercent READ gainStagingSpeedPercent WRITE setGainStagingSpeedPercent NOTIFY gainStagingSpeedPercentChanged)
    Q_PROPERTY(int newDeviceFaderPosition READ newDeviceFaderPosition WRITE setNewDeviceFaderPosition NOTIFY newDeviceFaderPositionChanged)
    Q_PROPERTY(int newDeviceSendTap READ newDeviceSendTap WRITE setNewDeviceSendTap NOTIFY newDeviceSendTapChanged)
    //! Where the fader of a new device actually sits: after the inserts when its sends tap pre-fader
    Q_PROPERTY(int newDeviceEffectiveFaderPosition READ newDeviceEffectiveFaderPosition NOTIFY newDeviceEffectiveFaderPositionChanged)
    //! Whether the send tap puts the fader where it is, so that it cannot be chosen
    Q_PROPERTY(bool newDeviceFaderPositionForced READ newDeviceFaderPositionForced NOTIFY newDeviceSendTapChanged)
    Q_PROPERTY(int idleTimeoutMinutes READ idleTimeoutMinutes WRITE setIdleTimeoutMinutes NOTIFY idleTimeoutMinutesChanged)
    //! Which reading the Mixer's OUT region shows, as a view id from OutputMeter.qml. Mixer-wide
    //! rather than per strip: a column of strips is only comparable when all of them show the same
    //! thing.
    Q_PROPERTY(QString mixerOutputMeterView READ mixerOutputMeterView WRITE setMixerOutputMeterView NOTIFY mixerOutputMeterViewChanged)
    //! How automations are drawn over the tracker lines. See Constants::AutomationDisplayMode.
    Q_PROPERTY(int automationDisplayMode READ automationDisplayMode WRITE setAutomationDisplayMode NOTIFY automationDisplayModeChanged)
    //! Width of a drawn automation curve, in tenths of a pixel.
    Q_PROPERTY(int automationCurveThicknessTenths READ automationCurveThicknessTenths WRITE setAutomationCurveThicknessTenths NOTIFY automationCurveThicknessTenthsChanged)
    //! Language the user picked, as a Qt locale name. Empty means the system's UI languages decide.
    Q_PROPERTY(QString userLanguage READ userLanguage WRITE setUserLanguage NOTIFY userLanguageChanged)

public:
    SettingsService();
    ~SettingsService() override;

    virtual Q_INVOKABLE int autoNoteOffOffset() const;
    virtual Q_INVOKABLE void setAutoNoteOffOffset(int autoNoteOffOffset);

    virtual Q_INVOKABLE QString controllerPort() const;
    virtual Q_INVOKABLE void setControllerPort(QString controllerPort);

    virtual Q_INVOKABLE bool uiUpdatesDisabledDuringPlayback() const;
    virtual Q_INVOKABLE void setUiUpdatesDisabledDuringPlayback(bool disabled);

    virtual Q_INVOKABLE QSize windowSize(QSize defaultSize) const;
    virtual Q_INVOKABLE void setWindowSize(QSize size);

    virtual Q_INVOKABLE int step() const;
    virtual Q_INVOKABLE void setStep(int step);

    virtual Q_INVOKABLE int velocity() const;
    virtual Q_INVOKABLE void setVelocity(int velocity);

    virtual Q_INVOKABLE int visibleLines() const;
    virtual Q_INVOKABLE void setVisibleLines(int visibleLines);
    int minVisibleLines() const;
    int maxVisibleLines() const;
    //! Zooms the editor in by @p steps, showing fewer and taller lines, or out for a negative
    //! @p steps, within the visible lines' range.
    Q_INVOKABLE void zoomEditor(int steps);
    //! Back to the default number of visible lines.
    Q_INVOKABLE void resetEditorZoom();

    virtual Q_INVOKABLE int trackHeaderFontSize() const;
    virtual Q_INVOKABLE void setTrackHeaderFontSize(int trackHeaderFontSize);

    virtual Q_INVOKABLE bool autoTrackCount() const;
    virtual Q_INVOKABLE void setAutoTrackCount(bool autoTrackCount);

    //! Beats counted before a recorded song starts. Zero for none.
    int countInBeats() const;
    void setCountInBeats(int beats);

    //! How much later than the driver reports a recording comes in, in milliseconds.
    int recordingLatencyCompensation() const;
    void setRecordingLatencyCompensation(int milliseconds);

    //! What audio clips were last recorded from
    AudioInputChannels recordingInputChannels() const;
    void setRecordingInputChannels(AudioInputChannels channels);

    virtual Q_INVOKABLE bool recordingEnabled() const;
    virtual Q_INVOKABLE void setRecordingEnabled(bool enabled);

    virtual Q_INVOKABLE int audioBackend() const;
    virtual Q_INVOKABLE void setAudioBackend(int audioBackend);

    virtual Q_INVOKABLE bool multiThreadedPlaybackEnabled() const;
    virtual Q_INVOKABLE void setMultiThreadedPlaybackEnabled(bool enabled);

    virtual Q_INVOKABLE bool jackSyncEnabled() const;
    virtual Q_INVOKABLE void setJackSyncEnabled(bool enabled);

    virtual Q_INVOKABLE bool jackBpmSyncEnabled() const;
    virtual Q_INVOKABLE void setJackBpmSyncEnabled(bool enabled);

    virtual Q_INVOKABLE bool midiSyncEnabled() const;
    virtual Q_INVOKABLE void setMidiSyncEnabled(bool enabled);

    //! Whether a note recorded from a MIDI controller keeps the velocity it was played with rather
    //! than taking VEL: step recording is with the song stopped, live recording while it plays.
    bool stepRecordingPlayedVelocity() const;
    void setStepRecordingPlayedVelocity(bool enabled);
    bool liveRecordingPlayedVelocity() const;
    void setLiveRecordingPlayedVelocity(bool enabled);
    virtual bool autoAddColumnsOnStepRecording() const;
    void setAutoAddColumnsOnStepRecording(bool enabled);
    virtual bool autoAddColumnsOnLiveRecording() const;
    void setAutoAddColumnsOnLiveRecording(bool enabled);
    virtual int maxAutoAddColumns() const;
    void setMaxAutoAddColumns(int count);
    int minMaxAutoAddColumns() const;
    int maxMaxAutoAddColumns() const;
    int modulatorMidiRate() const;
    void setModulatorMidiRate(int rate);
    static constexpr int MinModulatorMidiRate { 10 };
    static constexpr int MaxModulatorMidiRate { 1000 };
    //! The velocity to record a note played at @p playedVelocity with, live or step by step.
    quint8 recordingVelocity(bool live, quint8 playedVelocity) const;

    virtual Q_INVOKABLE bool waveViewEnabled() const;
    virtual Q_INVOKABLE void setWaveViewEnabled(bool enabled);

    virtual Q_INVOKABLE bool performancePanelEnabled() const;
    virtual Q_INVOKABLE void setPerformancePanelEnabled(bool enabled);
    virtual Q_INVOKABLE int performancePanelHeight() const;
    virtual Q_INVOKABLE void setPerformancePanelHeight(int height);

    virtual Q_INVOKABLE bool patternPeekEnabled() const;
    virtual Q_INVOKABLE void setPatternPeekEnabled(bool enabled);
    virtual Q_INVOKABLE bool spellNotesByKey() const;
    virtual Q_INVOKABLE void setSpellNotesByKey(bool enabled);

    bool songOverviewAutomationsVisible() const;
    void setSongOverviewAutomationsVisible(bool visible);

    virtual Q_INVOKABLE bool tipsEnabled() const;
    virtual Q_INVOKABLE void setTipsEnabled(bool enabled);

    virtual Q_INVOKABLE bool checkForNewVersions() const;
    virtual Q_INVOKABLE void setCheckForNewVersions(bool enabled);

    virtual Q_INVOKABLE bool commitOnSave() const;
    virtual Q_INVOKABLE void setCommitOnSave(bool enabled);

    //! What the version check keeps between sessions. Read and written straight through, not cached:
    //! only UpdateService uses them, and it reads each once.
    virtual QDateTime lastVersionCheck() const;
    virtual void setLastVersionCheck(QDateTime time);
    virtual QString latestKnownVersion() const;
    virtual void setLatestKnownVersion(QString version);
    virtual QString skippedVersion() const;
    virtual void setSkippedVersion(QString version);

    virtual Q_INVOKABLE bool midiExportForceDrumChannel10() const;
    virtual Q_INVOKABLE void setMidiExportForceDrumChannel10(bool enabled);

    virtual Q_INVOKABLE bool midiExportAutoAssignChannels() const;
    virtual Q_INVOKABLE void setMidiExportAutoAssignChannels(bool enabled);

    virtual Q_INVOKABLE int audioBufferSize() const;
    virtual Q_INVOKABLE void setAudioBufferSize(int bufferSize);

    virtual Q_INVOKABLE int audioInputDeviceId() const;
    virtual Q_INVOKABLE void setAudioInputDeviceId(int deviceId);

    virtual Q_INVOKABLE int audioOutputDeviceId() const;
    virtual Q_INVOKABLE void setAudioOutputDeviceId(int deviceId);

    virtual Q_INVOKABLE int playbackOversampleFactor() const;
    virtual Q_INVOKABLE void setPlaybackOversampleFactor(int factor);

    virtual Q_INVOKABLE int gainStagingTargetDb() const;
    virtual Q_INVOKABLE void setGainStagingTargetDb(int targetDb);
    virtual Q_INVOKABLE int gainStagingSpeedPercent() const;
    virtual Q_INVOKABLE void setGainStagingSpeedPercent(int speedPercent);

    //! Fader position a device added to an empty slot starts with, as a Device::FaderPosition
    //! ordinal. Loaded projects keep what they saved, so this only ever affects new devices.
    virtual Q_INVOKABLE int newDeviceFaderPosition() const;
    virtual Q_INVOKABLE void setNewDeviceFaderPosition(int position);
    //! Send tap a device added to an empty slot starts with, as a Device::SendTap ordinal.
    virtual Q_INVOKABLE int newDeviceSendTap() const;
    virtual Q_INVOKABLE void setNewDeviceSendTap(int tap);
    int newDeviceEffectiveFaderPosition() const;
    bool newDeviceFaderPositionForced() const;

    //! Minutes without input or playback after which the session timer stops counting.
    virtual Q_INVOKABLE int idleTimeoutMinutes() const;
    virtual Q_INVOKABLE void setIdleTimeoutMinutes(int minutes);

    virtual Q_INVOKABLE QString mixerOutputMeterView() const;
    virtual Q_INVOKABLE void setMixerOutputMeterView(QString view);

    virtual Q_INVOKABLE int automationDisplayMode() const;
    virtual Q_INVOKABLE void setAutomationDisplayMode(int mode);

    virtual Q_INVOKABLE int automationCurveThicknessTenths() const;
    virtual Q_INVOKABLE void setAutomationCurveThicknessTenths(int tenths);

    virtual Q_INVOKABLE QString userLanguage() const;
    virtual Q_INVOKABLE void setUserLanguage(QString userLanguage);

signals:
    void controllerPortChanged();
    void uiUpdatesDisabledDuringPlaybackChanged();

    void visibleLinesChanged();
    void trackHeaderFontSizeChanged();
    void autoTrackCountChanged();
    void recordingEnabledChanged();
    void countInBeatsChanged();
    void recordingLatencyCompensationChanged();
    void audioBackendChanged();
    void multiThreadedPlaybackEnabledChanged();
    void jackSyncEnabledChanged();
    void jackBpmSyncEnabledChanged();
    void midiSyncEnabledChanged();
    void stepRecordingPlayedVelocityChanged();
    void liveRecordingPlayedVelocityChanged();
    void autoAddColumnsOnStepRecordingChanged();
    void autoAddColumnsOnLiveRecordingChanged();
    void maxAutoAddColumnsChanged();
    void modulatorMidiRateChanged();
    void waveViewEnabledChanged();
    void performancePanelEnabledChanged();
    void performancePanelHeightChanged();
    void patternPeekEnabledChanged();
    void spellNotesByKeyChanged();
    void songOverviewAutomationsVisibleChanged();
    void tipsEnabledChanged();
    void checkForNewVersionsChanged();
    void commitOnSaveChanged();
    void midiExportForceDrumChannel10Changed();
    void midiExportAutoAssignChannelsChanged();
    void playbackOversampleFactorChanged();
    void gainStagingTargetDbChanged();
    void gainStagingSpeedPercentChanged();
    void newDeviceFaderPositionChanged();
    void newDeviceSendTapChanged();
    void newDeviceEffectiveFaderPositionChanged();
    void idleTimeoutMinutesChanged();
    void mixerOutputMeterViewChanged();
    void automationDisplayModeChanged();
    void automationCurveThicknessTenthsChanged();
    void userLanguageChanged();

private:
    int m_autoNoteOffOffset;
    QString m_controllerPort;
    bool m_uiUpdatesDisabledDuringPlayback;

    // Unset until the user has resized the window; the caller-provided default applies until then
    std::optional<QSize> m_windowSize;

    int m_step;
    int m_velocity;
    int m_visibleLines;
    int m_trackHeaderFontSize;
    bool m_autoTrackCount;

    bool m_recordingEnabled;
    int m_countInBeats;
    int m_recordingLatencyCompensation;
    AudioInputChannels m_recordingInputChannels;
    int m_audioBackend;
    int m_audioBufferSize;
    int m_audioInputDeviceId;
    int m_audioOutputDeviceId;

    bool m_multiThreadedPlaybackEnabled;
    bool m_jackSyncEnabled;
    bool m_jackBpmSyncEnabled;
    bool m_midiSyncEnabled;
    bool m_stepRecordingPlayedVelocity;
    bool m_liveRecordingPlayedVelocity;
    bool m_autoAddColumnsOnStepRecording;
    bool m_autoAddColumnsOnLiveRecording;
    int m_maxAutoAddColumns;
    int m_modulatorMidiRate;
    bool m_waveViewEnabled;
    bool m_performancePanelEnabled;
    int m_performancePanelHeight;
    bool m_patternPeekEnabled;
    bool m_spellNotesByKey;
    bool m_songOverviewAutomationsVisible;
    bool m_tipsEnabled;
    bool m_checkForNewVersions;
    bool m_commitOnSave;

    bool m_midiExportForceDrumChannel10;
    bool m_midiExportAutoAssignChannels;

    int m_playbackOversampleFactor;
    int m_gainStagingTargetDb;
    int m_gainStagingSpeedPercent;
    int m_newDeviceFaderPosition;
    int m_newDeviceSendTap;
    int m_idleTimeoutMinutes;
    QString m_mixerOutputMeterView;
    int m_automationDisplayMode;
    int m_automationCurveThicknessTenths;

    QString m_userLanguage;
};

} // namespace noteahead

#endif // SETTINGS_SERVICE_H
