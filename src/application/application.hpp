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

#ifndef APPLICATION_HPP
#define APPLICATION_HPP

#include "../infra/midi/export/midi_exporter.hpp"
#include "../infra/midi/import/midi_importer.hpp"
#include "service/command_line_render_service.hpp"
#include "state_machine.hpp"

#include <memory>
#include <optional>

#include <QObject>

class QGuiApplication;
class QQmlApplicationEngine;
class QSocketNotifier;
class QTimer;

namespace juzzlin {
class Argengine;
}

namespace noteahead {

class ApplicationService;
class AudioAnalysisController;
class AudioAnalysisService;
class AudioEngine;
class AudioService;
class AudioSettingsModel;
class AutomationCurveEditor;
class AutomationService;
class ColumnSettingsModel;
class DataService;
class DeviceDialogModel;
class DeviceMetersController;
class DeviceMixerController;
class DeviceRackController;
class MidiMappingController;
class SendController;
class DeviceService;
class GainStagingService;
class PresetService;
class PerformancePanelController;
class PerformancePanelModel;
class AudioOverviewController;
class AudioOverviewService;
class MixingOverviewController;
class ColumnSplitService;
class MixingOverviewService;
class EditorService;
class KeyService;
class VersionHistoryService;
class EffectRackController;
class EventSelectionModel;
class Instrument;
class JackService;
class KeyboardService;
class KnobController;
class NahdXmlKeys;
class LanguageService;
class ManualService;
class MidiCcAutomationsModel;
class MidiExporter;
class MidiImporter;
class MidiRecordingService;
class MidiService;
class MidiSettingsModel;
class MixerService;
class NoteColumnLineContainerHelper;
class NoteColumnModelHandler;
class AudioClipRecordingService;
class AudioClipService;
class NoteRecordingService;
class ParameterAutomationsModel;
class PitchBendAutomationsModel;
class PlayerService;
class SongOverviewController;
class XyPadRecordingService;
class SessionTimerService;
class PropertyService;
class RecordingFilesModel;
class RecordingLatencyService;
class RecentFilesManager;
class RecentFilesModel;
class RenderSettingsModel;
class SongSettingsModel;
class RenderService;
class SelectionService;
class SettingsService;
class SideChainService;
class ThemeService;
class TipService;
class UpdateService;
class TrackSettingsModel;
class UiLogger;
class UtilService;

class Application : public QObject
{
    Q_OBJECT

public:
    Application(int & argc, char ** argv);
    ~Application() override;

    int run();

    //! Prints the version if the arguments ask for it. Call before creating an Application.
    static bool printVersionIfRequested(int argc, char ** argv);

    //! Whether the arguments ask for a render without the UI. Read before creating an Application,
    //! which then needs no display.
    static bool headlessRenderRequested(int argc, char ** argv);

private:
    void applyAllInstruments();
    void applyAllMidiCcSettings();
    void applyAudioRecording(bool isPlaying, quint64 startTick);
    //! Starts recording onto the armed column, if there is one.
    void beginAudioClipTake();
    //! The tracks heard, with their soloed columns, for naming a recording
    QString activeTrackNames() const;
    QString buildAudioFileName(const QString & sourceName) const;
    void applyInstrument(size_t trackIndex, const Instrument & instrument);
    void applyMidiCcSettings(const Instrument & instrument);
    void applyMidiController();
    void applyState(StateMachine::State state);

    void connectServices();
    void connectApplicationService();
    void connectDeviceService();
    void connectAudioService();
    void connectAutomationService();
    void connectEditorService();
    void connectJackService();
    void connectMidiCcAutomationsModel();
    void connectMidiService();
    void connectMidiSettingsModel();
    void connectMixerService();
    void connectRenderService();
    void connectPlayerService();
    void connectStateMachine();
    void connectEventSelectionModel();
    void connectPitchBendAutomationsModel();
    void connectParameterAutomationsModel();
    void connectTrackSettingsModel();
    void connectColumnSettingsModel();
    void connectVersionHistoryService();

    std::shared_ptr<VersionHistoryService> createVersionHistoryService();

    void handleCommandLineArguments(int & argc, char ** argv);

    int initialize();
    void initializeApplicationEngine();
    int initializeTracker();
    int runHeadlessRender();
    void cancelRenderOnInterrupt();

    //! Re-runs everything that renders a translated string after the UI language changed.
    void retranslateUi();

    void registerTypes();
    void setContextProperties();

    void requestInstruments(QStringList midiPorts);
    void stopAllNotes() const;
    void syncMasterSongContext() const;

    void exportToMidi(QString fileName, quint64 startPosition, quint64 endPosition, MidiExportOptions options);
    void importFromMidi(QString fileName, MidiImportMode importMode, int patternLength, bool quantizeNoteOn, bool quantizeNoteOff, bool connectMidiPorts);

    //! Read before Argengine runs, and declared first, because it decides how the audio and MIDI
    //! services below are built: a smoke test leaves them unopened.
    const bool m_smokeTest;

    //! Like a smoke test, a render from the command line opens no audio or MIDI device.
    const bool m_headlessRender;

    std::unique_ptr<UiLogger> m_uiLogger;

    std::unique_ptr<QGuiApplication> m_application;
    std::shared_ptr<ApplicationService> m_applicationService;

    std::shared_ptr<SettingsService> m_settingsService;
    std::shared_ptr<LanguageService> m_languageService;
    std::shared_ptr<ThemeService> m_themeService;
    std::shared_ptr<TipService> m_tipService;
    std::shared_ptr<UpdateService> m_updateService;
    std::shared_ptr<ManualService> m_manualService;

    std::shared_ptr<SelectionService> m_selectionService;

    std::shared_ptr<UtilService> m_utilService;
    std::shared_ptr<PropertyService> m_propertyService;
    std::shared_ptr<AutomationService> m_automationService;
    std::shared_ptr<DataService> m_dataService;

    std::shared_ptr<EditorService> m_editorService;

    std::shared_ptr<AudioEngine> m_audioEngine;
    std::shared_ptr<DeviceService> m_deviceService;
    std::shared_ptr<PresetService> m_presetService;
    //! The controllers of the devices that register themselves, in PluginCatalog::devices() order.
    std::vector<std::shared_ptr<DeviceDialogModel>> m_pluginDeviceDialogModels;
    std::shared_ptr<EffectRackController> m_effectRackController;
    std::shared_ptr<AudioOverviewService> m_audioOverviewService;
    std::shared_ptr<AudioOverviewController> m_audioOverviewController;
    std::shared_ptr<DeviceRackController> m_deviceRackController;
    std::shared_ptr<GainStagingService> m_gainStagingService;
    std::shared_ptr<DeviceMixerController> m_deviceMixerController;
    std::shared_ptr<DeviceMetersController> m_deviceMetersController;
    std::shared_ptr<MidiMappingController> m_midiMappingController;
    std::shared_ptr<SendController> m_sendController;
    std::unique_ptr<PerformancePanelModel> m_performancePanelModel;
    std::unique_ptr<PerformancePanelController> m_performancePanelController;
    std::shared_ptr<KnobController> m_knobController;
    //! The parameter keys, as the NahdXml singleton in QML.
    std::unique_ptr<NahdXmlKeys> m_nahdXmlKeys;

    std::shared_ptr<JackService> m_jackService;

    std::shared_ptr<AudioService> m_audioService;

    std::shared_ptr<AudioAnalysisService> m_audioAnalysisService;
    std::shared_ptr<AudioAnalysisController> m_audioAnalysisController;

    std::shared_ptr<EventSelectionModel> m_eventSelectionModel;

    std::shared_ptr<MidiService> m_midiService;
    std::shared_ptr<MixerService> m_mixerService;
    std::shared_ptr<SideChainService> m_sideChainService;
    std::shared_ptr<ColumnSplitService> m_columnSplitService;
    std::shared_ptr<MixingOverviewService> m_mixingOverviewService;
    std::shared_ptr<MixingOverviewController> m_mixingOverviewController;
    std::shared_ptr<PlayerService> m_playerService;
    std::shared_ptr<KeyService> m_keyService;
    std::shared_ptr<VersionHistoryService> m_versionHistoryService;
    std::shared_ptr<AudioClipService> m_audioClipService;
    std::shared_ptr<SongOverviewController> m_songOverviewController;
    std::unique_ptr<AudioClipRecordingService> m_audioClipRecordingService;
    std::unique_ptr<RecordingLatencyService> m_recordingLatencyService;
    std::shared_ptr<NoteRecordingService> m_noteRecordingService;
    std::shared_ptr<KeyboardService> m_keyboardService;
    std::shared_ptr<XyPadRecordingService> m_xyPadRecordingService;
    std::shared_ptr<MidiRecordingService> m_midiRecordingService;
    std::shared_ptr<SessionTimerService> m_sessionTimerService;

    std::shared_ptr<MidiExporter> m_midiExporter;
    std::shared_ptr<MidiImporter> m_midiImporter;

    std::shared_ptr<StateMachine> m_stateMachine;

    std::shared_ptr<RecentFilesManager> m_recentFilesManager;
    std::unique_ptr<RecentFilesModel> m_recentFilesModel;
    std::unique_ptr<RecordingFilesModel> m_recordingFilesModel;
    std::unique_ptr<RenderSettingsModel> m_renderSettingsModel;
    std::unique_ptr<SongSettingsModel> m_songSettingsModel;

    std::shared_ptr<RenderService> m_renderService;

    std::unique_ptr<MidiCcAutomationsModel> m_midiCcAutomationsModel;
    std::unique_ptr<PitchBendAutomationsModel> m_pitchBendAutomationsModel;
    std::unique_ptr<ParameterAutomationsModel> m_parameterAutomationsModel;
    std::unique_ptr<AutomationCurveEditor> m_automationCurveEditor;
    std::unique_ptr<ColumnSettingsModel> m_columnSettingsModel;
    std::unique_ptr<TrackSettingsModel> m_trackSettingsModel;
    std::unique_ptr<MidiSettingsModel> m_midiSettingsModel;
    std::unique_ptr<AudioSettingsModel> m_audioSettingsModel;

    std::shared_ptr<NoteColumnLineContainerHelper> m_noteColumnLineContainerHelper;
    std::unique_ptr<NoteColumnModelHandler> m_noteColumnModelHandler;

    std::unique_ptr<QQmlApplicationEngine> m_engine;

    std::unique_ptr<QTimer> m_instrumentTimer;

    int m_qmlWarningCount { 0 };

    CommandLineRenderService::Request m_renderRequest;
    std::unique_ptr<CommandLineRenderService> m_commandLineRenderService;
    std::unique_ptr<QSocketNotifier> m_interruptNotifier;
};

} // namespace noteahead

#endif // APPLICATION_HPP
