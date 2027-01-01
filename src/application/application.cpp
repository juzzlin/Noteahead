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

#include "application.hpp"

#include "../common/audio_backend.hpp"
#include "../common/constants/application_keys.hpp"
#include "../common/semantic_version.hpp"
#include "../common/utils.hpp"
#include "../common/xml/project_writer.hpp"
#include "../contrib/Argengine/src/argengine.hpp"
#include "../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../domain/devices/device_factory.hpp"
#include "../domain/effects/effect_factory.hpp"
#include "../domain/effects/song_context_consumer.hpp"
#include "../domain/midi/midi_note_data.hpp"
#include "../domain/tracker/column_settings.hpp"
#include "../infra/audio/audio_engine.hpp"
#include "../infra/audio/backend/audio_file_reader.hpp"
#include "../infra/audio/backend/sndfile_reader.hpp"
#include "../infra/data_service.hpp"
#include "../infra/midi/export/midi_exporter.hpp"
#include "../infra/network/release_checker.hpp"
#include "../infra/vcs/git_repository.hpp"
#include "../plugins/devices/sampler/sampler_pad_model.hpp"
#include "../plugins/devices/xy_pad/xy_pad_recording_service.hpp"
#include "../plugins/devices/xy_pad/xy_pad_renderer.hpp"
#include "../plugins/effects/phase_scope/phase_scope_renderer.hpp"
#include "../view/controllers/audio_analysis_controller.hpp"
#include "../view/controllers/audio_overview_controller.hpp"
#include "../view/controllers/device_meters_controller.hpp"
#include "../view/controllers/device_mixer_controller.hpp"
#include "../view/controllers/device_rack_controller.hpp"
#include "../view/controllers/effect_rack_controller.hpp"
#include "../view/controllers/knob_controller.hpp"
#include "../view/controllers/midi_mapping_controller.hpp"
#include "../view/controllers/mixing_overview_controller.hpp"
#include "../view/controllers/nahd_xml_keys.hpp"
#include "../view/controllers/performance_panel_controller.hpp"
#include "../view/controllers/send_controller.hpp"
#include "../view/controllers/song_overview_controller.hpp"
#include "../view/plugins/plugin_catalog.hpp"
#include "../view/qml/Components/level_meter_renderer.hpp"
#include "../view/qml/Components/oscilloscope_renderer.hpp"
#include "../view/qml/Components/wave_shape_renderer.hpp"
#include "../view/qml/Components/waveform_renderer.hpp"
#include "../view/qml/Dialogs/audio_overview_renderer.hpp"
#include "../view/qml/Dialogs/automation_curve_renderer.hpp"
#include "../view/qml/Dialogs/eq_curve_renderer.hpp"
#include "../view/qml/Dialogs/rta_renderer.hpp"
#include "../view/qml/Dialogs/song_overview_renderer.hpp"
#include "../view/qml/Dialogs/spectrum_compare_renderer.hpp"
#include "../view/qml/Dialogs/stereo_field_renderer.hpp"
#include "../view/qml/Editor/line_number_renderer.hpp"
#include "../view/qml/Editor/note_column_renderer.hpp"
#include "models/audio_settings_model.hpp"
#include "models/automation_curve_editor.hpp"
#include "models/column_settings_model.hpp"
#include "models/event_selection_model.hpp"
#include "models/midi_cc_automations_model.hpp"
#include "models/midi_settings_model.hpp"
#include "models/note_column_line_container_helper.hpp"
#include "models/note_column_model_handler.hpp"
#include "models/parameter_automations_model.hpp"
#include "models/performance_panel_model.hpp"
#include "models/pitch_bend_automations_model.hpp"
#include "models/recent_files_model.hpp"
#include "models/recording_files_model.hpp"
#include "models/render_settings_model.hpp"
#include "models/song_settings_model.hpp"
#include "models/track_settings_model.hpp"
#include "note_converter.hpp"
#include "service/application_service.hpp"
#include "service/audio_analysis_service.hpp"
#include "service/audio_clip_recording_service.hpp"
#include "service/audio_clip_service.hpp"
#include "service/audio_overview_service.hpp"
#include "service/audio_service.hpp"
#include "service/automation_service.hpp"
#include "service/column_split_service.hpp"
#include "service/device_service.hpp"
#include "service/dummy_audio_service.hpp"
#include "service/dummy_midi_service.hpp"
#include "service/editor_service.hpp"
#include "service/gain_staging_service.hpp"
#include "service/jack_service.hpp"
#include "service/key_service.hpp"
#include "service/keyboard_service.hpp"
#include "service/language_service.hpp"
#include "service/manual_service.hpp"
#include "service/midi_recording_service.hpp"
#include "service/midi_service.hpp"
#include "service/mixer_service.hpp"
#include "service/mixing_overview_service.hpp"
#include "service/note_recording_service.hpp"
#include "service/player_service.hpp"
#include "service/preset_service.hpp"
#include "service/property_service.hpp"
#include "service/recent_files_manager.hpp"
#include "service/recording_latency_service.hpp"
#include "service/render_service.hpp"
#include "service/render_worker.hpp"
#include "service/selection_service.hpp"
#include "service/session_timer_service.hpp"
#include "service/settings_service.hpp"
#include "service/side_chain_service.hpp"
#include "service/song_context_analyzer.hpp"
#include "service/theme_service.hpp"
#include "service/tip_service.hpp"
#include "service/update_service.hpp"
#include "service/util_service.hpp"
#include "service/version_history_service.hpp"
#include "state_machine.hpp"
#include "ui_logger.hpp"

#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QSocketNotifier>
#include <QTimer>

#include <algorithm>
#include <csignal>
#include <iomanip>
#include <iostream>
#include <regex>
#include <string_view>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

Q_DECLARE_METATYPE(noteahead::InstrumentRequest)
Q_DECLARE_METATYPE(noteahead::Position)

namespace noteahead {

namespace {

//! One controller per device type that registers itself, made from its PluginCatalog entry
std::vector<std::shared_ptr<DeviceDialogModel>> createPluginDeviceDialogModels(const std::shared_ptr<DeviceService> & deviceService)
{
    std::vector<std::shared_ptr<DeviceDialogModel>> controllers;
    for (auto && device : PluginCatalog::devices()) {
        controllers.push_back(device.createDialogModel(deviceService));
    }
    return controllers;
}

DeviceRackController::DialogModelList withPluginDialogModels(DeviceRackController::DialogModelList controllers, const std::vector<std::shared_ptr<DeviceDialogModel>> & pluginControllers)
{
    controllers.insert(controllers.end(), pluginControllers.begin(), pluginControllers.end());
    return controllers;
}

//! A smoke test checks that the package and its UI load. It leaves the audio and MIDI devices alone,
//! because a container or CI machine has none and their absence is no fault of the package.
bool smokeTestRequested(int argc, char ** argv)
{
    return std::any_of(argv, argv + argc, [](const char * argument) {
        return std::string_view { argument } == Constants::smokeTestOption();
    });
}

//! The version is printed before anything else is created: the audio and MIDI services fail without
//! devices, and a CI machine or a packager's build host asks for the version without having any.
bool versionRequested(int argc, char ** argv)
{
    return std::any_of(argv + 1, argv + argc, [](const char * argument) {
        const std::string_view option { argument };
        return option == "-v" || option == "--version";
    });
}

//! Whether an argument is the given option, also when its value is joined to it with '='.
bool isOption(std::string_view argument, std::string_view option)
{
    return argument == option || (argument.starts_with(option) && argument.size() > option.size() && argument.at(option.size()) == '=');
}

#ifdef Q_OS_UNIX
//! Ctrl+C during a command-line render: the handler may only write to a pipe, which the event loop
//! then reads, so that the render is canceled from the thread that started it.
int interruptPipe[2] { -1, -1 };

void handleInterrupt(int)
{
    const char byte = 1;
    [[maybe_unused]] const auto written = ::write(interruptPipe[1], &byte, sizeof(byte));
}
#endif

} // namespace

static const auto TAG = "Application";

bool Application::printVersionIfRequested(int argc, char ** argv)
{
    if (!versionRequested(argc, argv)) {
        return false;
    }
    std::cout << "Noteahead version " << Constants::applicationVersionWithCommit().toStdString() << std::endl;
    return true;
}

bool Application::headlessRenderRequested(int argc, char ** argv)
{
    return std::any_of(argv + 1, argv + argc, [](const char * argument) {
        return isOption(argument, Constants::renderOption());
    });
}

Application::Application(int & argc, char ** argv)
  : m_smokeTest { smokeTestRequested(argc, argv) }
  , m_headlessRender { headlessRenderRequested(argc, argv) }
  , m_uiLogger { std::make_unique<UiLogger>() }
  , m_application { std::make_unique<QGuiApplication>(argc, argv) }
  , m_applicationService { std::make_shared<ApplicationService>() }
  , m_settingsService { std::make_shared<SettingsService>() }
  , m_languageService { std::make_shared<LanguageService>(m_settingsService) }
  , m_themeService { std::make_shared<ThemeService>() }
  , m_tipService { std::make_shared<TipService>() }
  , m_updateService { std::make_shared<UpdateService>(m_settingsService, std::make_shared<ReleaseChecker>()) }
  , m_manualService { std::make_shared<ManualService>(m_themeService) }
  , m_selectionService { std::make_shared<SelectionService>() }
  , m_utilService { std::make_shared<UtilService>() }
  , m_propertyService { std::make_shared<PropertyService>() }
  , m_automationService { std::make_shared<AutomationService>(m_propertyService) }
  , m_dataService { std::make_shared<DataService>() }
  , m_editorService { std::make_shared<EditorService>(m_selectionService, m_settingsService, m_automationService, m_dataService) }
  , m_audioEngine { std::make_shared<AudioEngine>() }
  , m_deviceService { std::make_shared<DeviceService>(m_audioEngine, m_dataService) }
  , m_presetService { std::make_shared<PresetService>() }
  , m_pluginDeviceDialogModels { createPluginDeviceDialogModels(m_deviceService) }
  , m_effectRackController { std::make_shared<EffectRackController>(m_deviceService, m_editorService) }
  , m_audioOverviewService { std::make_shared<AudioOverviewService>(m_deviceService, m_editorService) }
  , m_audioOverviewController { std::make_shared<AudioOverviewController>(m_audioOverviewService, m_effectRackController) }
  , m_deviceRackController { std::make_shared<DeviceRackController>(m_deviceService, withPluginDialogModels(std::vector<DeviceDialogModel::DeviceDialogModelS> {}, m_pluginDeviceDialogModels), m_editorService, m_automationService) }
  , m_gainStagingService { std::make_shared<GainStagingService>(m_deviceService, m_settingsService) }
  , m_deviceMixerController { std::make_shared<DeviceMixerController>(m_deviceService, m_editorService, m_gainStagingService) }
  , m_deviceMetersController { std::make_shared<DeviceMetersController>(m_deviceService, m_editorService) }
  , m_midiMappingController { std::make_shared<MidiMappingController>(m_deviceService, m_editorService) }
  , m_sendController { std::make_shared<SendController>(m_deviceService) }
  , m_performancePanelModel { std::make_unique<PerformancePanelModel>() }
  , m_performancePanelController { std::make_unique<PerformancePanelController>(m_deviceService, *m_performancePanelModel) }
  , m_knobController { std::make_shared<KnobController>() }
  , m_jackService { std::make_shared<JackService>(m_settingsService, m_audioEngine) }
  , m_audioService { m_smokeTest || m_headlessRender ? std::make_shared<DummyAudioService>(m_settingsService, m_jackService, m_audioEngine) : std::make_shared<AudioService>(m_settingsService, m_jackService, m_audioEngine) }
  , m_audioAnalysisService { std::make_shared<AudioAnalysisService>() }
  , m_audioAnalysisController { std::make_shared<AudioAnalysisController>(m_audioAnalysisService) }
  , m_eventSelectionModel { std::make_shared<EventSelectionModel>() }
  , m_midiService { m_smokeTest || m_headlessRender ? std::make_shared<DummyMidiService>(m_deviceService) : std::make_shared<MidiService>(m_deviceService) }
  , m_mixerService { std::make_shared<MixerService>() }
  , m_sideChainService { std::make_shared<SideChainService>() }
  , m_columnSplitService { std::make_shared<ColumnSplitService>(m_editorService, m_deviceService) }
  , m_mixingOverviewService { std::make_shared<MixingOverviewService>(m_deviceService, m_editorService, m_mixerService, m_sideChainService, m_automationService) }
  , m_mixingOverviewController { std::make_shared<MixingOverviewController>(m_mixingOverviewService) }
  , m_playerService { std::make_shared<PlayerService>(m_midiService, m_mixerService, m_automationService, m_settingsService, m_sideChainService, m_jackService) }
  , m_keyService { std::make_shared<KeyService>(m_editorService, m_deviceService, m_settingsService) }
  , m_versionHistoryService { createVersionHistoryService() }
  , m_audioClipService { std::make_shared<AudioClipService>(m_editorService) }
  , m_songOverviewController { std::make_shared<SongOverviewController>(m_editorService, m_playerService, m_mixerService, m_automationService, m_keyService, m_audioClipService) }
  , m_audioClipRecordingService { std::make_unique<AudioClipRecordingService>(m_editorService, m_deviceService, m_settingsService, m_audioClipService) }
  , m_recordingLatencyService { std::make_unique<RecordingLatencyService>(m_settingsService) }
  , m_noteRecordingService { std::make_shared<NoteRecordingService>(m_editorService, m_settingsService) }
  , m_keyboardService { std::make_shared<KeyboardService>(m_applicationService, m_editorService, m_playerService, m_selectionService, m_settingsService, m_noteRecordingService) }
  , m_xyPadRecordingService { std::make_shared<XyPadRecordingService>(m_deviceService, m_editorService, m_automationService) }
  , m_midiRecordingService { std::make_shared<MidiRecordingService>(m_editorService, m_automationService) }
  , m_sessionTimerService { std::make_shared<SessionTimerService>(m_editorService, m_settingsService) }
  , m_midiExporter { std::make_shared<MidiExporter>(m_automationService, m_mixerService, m_sideChainService) }
  , m_midiImporter { std::make_shared<MidiImporter>() }
  , m_stateMachine { std::make_shared<StateMachine>(m_applicationService, m_editorService) }
  , m_recentFilesManager { std::make_shared<RecentFilesManager>() }
  , m_recentFilesModel { std::make_unique<RecentFilesModel>() }
  , m_recordingFilesModel { std::make_unique<RecordingFilesModel>(m_editorService, m_deviceService, m_audioService) }
  , m_renderSettingsModel { std::make_unique<RenderSettingsModel>(m_editorService) }
  , m_songSettingsModel { std::make_unique<SongSettingsModel>(m_editorService) }
  , m_renderService { std::make_shared<RenderService>(m_audioEngine, m_deviceService, m_mixerService, m_editorService, m_automationService, m_sideChainService) }
  , m_midiCcAutomationsModel { std::make_unique<MidiCcAutomationsModel>() }
  , m_pitchBendAutomationsModel { std::make_unique<PitchBendAutomationsModel>() }
  , m_parameterAutomationsModel { std::make_unique<ParameterAutomationsModel>() }
  , m_automationCurveEditor { std::make_unique<AutomationCurveEditor>() }
  , m_columnSettingsModel { std::make_unique<ColumnSettingsModel>() }
  , m_trackSettingsModel { std::make_unique<TrackSettingsModel>() }
  , m_midiSettingsModel { std::make_unique<MidiSettingsModel>(m_settingsService) }
  , m_audioSettingsModel { std::make_unique<AudioSettingsModel>(m_audioService, m_settingsService) }
  , m_noteColumnLineContainerHelper { std::make_shared<NoteColumnLineContainerHelper>(
      m_automationService, m_editorService, m_selectionService, m_settingsService, m_utilService) }
  , m_noteColumnModelHandler { std::make_unique<NoteColumnModelHandler>(m_editorService, m_selectionService, m_automationService, m_settingsService, m_keyService, m_audioClipService) }
  , m_engine { std::make_unique<QQmlApplicationEngine>() }
{
    EffectFactory::init();
    DeviceFactory::init();
    m_propertyService->setDeviceService(m_deviceService);
    // The ports and channels the song plays, which is what a modulator can send MIDI CC to
    m_propertyService->setMidiDestinationResolver([editorService = std::weak_ptr<EditorService> { m_editorService }] {
        PropertyService::MidiDestinationList destinations;
        const auto locked = editorService.lock();
        const auto song = locked ? locked->song() : nullptr;
        if (!song) {
            return destinations;
        }
        for (auto && track : song->trackIndices()) {
            const auto instrument = song->instrument(track);
            if (!instrument || instrument->midiAddress().portName().isEmpty()) {
                continue;
            }
            const auto port = instrument->midiAddress().portName().toStdString();
            const auto channel = instrument->midiAddress().channel();
            auto destination = std::ranges::find_if(destinations, [&](auto && existing) { return existing.port == port && existing.channel == channel; });
            if (destination == destinations.end()) {
                destinations.push_back({ port, channel, {} });
                destination = std::prev(destinations.end());
            }
            destination->trackNames.push_back(song->trackName(track));
        }
        return destinations;
    });
    // Initial empty rack, devices will be added via DeviceRackDialog/Gallery
    m_editorService->setMixerService(m_mixerService);

    registerTypes();

    handleCommandLineArguments(argc, argv); // Handle command-line arguments at initialization

    m_applicationService->setRecentFilesManager(m_recentFilesManager);
    m_recentFilesModel->setRecentFiles(m_recentFilesManager->recentFiles());
    connect(m_recentFilesManager.get(), &RecentFilesManager::recentFilesChanged, m_recentFilesModel.get(), &RecentFilesModel::setRecentFiles);

    m_applicationService->setStateMachine(m_stateMachine);
    m_applicationService->setEditorService(m_editorService);
    m_applicationService->setPlayerService(m_playerService);

    connect(m_playerService.get(), &PlayerService::beatsPerMinuteChanged, this, [this]() {
        m_audioEngine->setBpm(static_cast<float>(m_playerService->beatsPerMinute()));
    });

    m_playerService->setSong(m_editorService->song());
    m_audioEngine->setBpm(static_cast<float>(m_playerService->beatsPerMinute()));
    m_mixingOverviewController->setRenderService(m_renderService);
    connect(m_editorService.get(), &EditorService::aboutToChangeSong, m_mixingOverviewController.get(), &MixingOverviewController::clearAudioScan);
}

void Application::registerTypes()
{
    const int majorVersion = 1;
    const int minorVersion = 0;
    m_nahdXmlKeys = std::make_unique<NahdXmlKeys>();
    qmlRegisterSingletonInstance("Noteahead", majorVersion, minorVersion, "NahdXml", m_nahdXmlKeys.get());

    qRegisterMetaType<noteahead::Position>("Position");
    qRegisterMetaType<noteahead::InstrumentRequest>("InstrumentRequest");
    qRegisterMetaType<noteahead::MidiAddress>("MidiAddress");
    qRegisterMetaType<const noteahead::MidiAddress &>("MidiAddressCR");
    qRegisterMetaType<noteahead::MidiNoteData>("MidiNoteData");
    qRegisterMetaType<const noteahead::MidiNoteData &>("MidiNoteDataCR");
    qRegisterMetaType<noteahead::RenderWorker::Timing>("RenderWorker::Timing");
    qRegisterMetaType<noteahead::RenderWorker::EventList>("RenderWorker::EventList");
    qRegisterMetaType<noteahead::MixAudioScanResult>("noteahead::MixAudioScanResult");

    qmlRegisterType<ApplicationService>("Noteahead", majorVersion, minorVersion, "ApplicationService");
    qmlRegisterType<AudioSettingsModel>("Noteahead", majorVersion, minorVersion, "AudioSettingsModel");
    qmlRegisterType<AutomationService>("Noteahead", majorVersion, minorVersion, "AutomationService");
    qmlRegisterType<ColumnSettingsModel>("Noteahead", majorVersion, minorVersion, "ColumnSettingsModel");
    qmlRegisterType<DeviceRackController>("Noteahead", majorVersion, minorVersion, "DeviceRackController");
    qmlRegisterType<EditorService>("Noteahead", majorVersion, minorVersion, "EditorService");
    qmlRegisterType<EventSelectionModel>("Noteahead", majorVersion, minorVersion, "EventSelectionModel");
    qmlRegisterType<KeyboardService>("Noteahead", majorVersion, minorVersion, "KeyboardService");
    qmlRegisterType<LanguageService>("Noteahead", majorVersion, minorVersion, "LanguageService");
    qmlRegisterType<EffectRackController>("Noteahead", majorVersion, minorVersion, "EffectRackController");
    qmlRegisterType<LineNumberRenderer>("Noteahead", majorVersion, minorVersion, "LineNumberRenderer");
    qmlRegisterType<MidiCcAutomationsModel>("Noteahead", majorVersion, minorVersion, "MidiCcAutomationsModel");
    qmlRegisterType<MidiCcSelectionModel>("Noteahead", majorVersion, minorVersion, "MidiCcSelectionModel");
    qmlRegisterType<MidiService>("Noteahead", majorVersion, minorVersion, "MidiService");
    qmlRegisterType<MidiSettingsModel>("Noteahead", majorVersion, minorVersion, "MidiSettingsModel");
    qmlRegisterType<MixerService>("Noteahead", majorVersion, minorVersion, "MixerService");
    qmlRegisterType<NoteColumnLineContainerHelper>("Noteahead", majorVersion, minorVersion, "NoteColumnLineContainerHelper");
    qmlRegisterType<NoteColumnRenderer>("Noteahead", majorVersion, minorVersion, "NoteColumnRenderer");
    qmlRegisterType<AutomationCurveRenderer>("Noteahead", majorVersion, minorVersion, "AutomationCurveRenderer");
    qmlRegisterType<EqCurveRenderer>("Noteahead", majorVersion, minorVersion, "EqCurveRenderer");
    qmlRegisterType<RtaRenderer>("Noteahead", majorVersion, minorVersion, "RtaRenderer");
    qmlRegisterType<StereoFieldRenderer>("Noteahead", majorVersion, minorVersion, "StereoFieldRenderer");
    qmlRegisterType<AudioOverviewRenderer>("Noteahead", majorVersion, minorVersion, "AudioOverviewRenderer");
    qmlRegisterType<SongOverviewRenderer>("Noteahead", majorVersion, minorVersion, "SongOverviewRenderer");
    qmlRegisterType<OscilloscopeRenderer>("Noteahead", majorVersion, minorVersion, "OscilloscopeRenderer");
    qmlRegisterType<PhaseScopeRenderer>("Noteahead", majorVersion, minorVersion, "PhaseScopeRenderer");
    qmlRegisterType<WaveShapeRenderer>("Noteahead", majorVersion, minorVersion, "WaveShapeRenderer");
    qmlRegisterType<WaveformRenderer>("Noteahead", majorVersion, minorVersion, "WaveformRenderer");
    qmlRegisterType<XyPadRenderer>("Noteahead", majorVersion, minorVersion, "XyPadRenderer");
    qmlRegisterType<LevelMeterRenderer>("Noteahead", majorVersion, minorVersion, "LevelMeterRenderer");
    qmlRegisterType<PitchBendAutomationsModel>("Noteahead", majorVersion, minorVersion, "PitchBendAutomationsModel");
    qmlRegisterType<ParameterAutomationsModel>("Noteahead", majorVersion, minorVersion, "ParameterAutomationsModel");
    qmlRegisterType<PropertyService>("Noteahead", majorVersion, minorVersion, "PropertyService");
    qmlRegisterType<RecentFilesModel>("Noteahead", majorVersion, minorVersion, "RecentFilesModel");
    qmlRegisterType<RenderSettingsModel>("Noteahead", majorVersion, minorVersion, "RenderSettingsModel");
    qmlRegisterType<SongSettingsModel>("Noteahead", majorVersion, minorVersion, "SongSettingsModel");
    qmlRegisterType<SamplerPadModel>("Noteahead", majorVersion, minorVersion, "SamplerPadModel");
    qmlRegisterType<SpectrumCompareRenderer>("Noteahead", majorVersion, minorVersion, "SpectrumCompareRenderer");
    qmlRegisterType<SelectionService>("Noteahead", majorVersion, minorVersion, "SelectionService");
    qmlRegisterType<SettingsService>("Noteahead", majorVersion, minorVersion, "SettingsService");
    qmlRegisterType<SideChainService>("Noteahead", majorVersion, minorVersion, "SideChainService");
    qmlRegisterType<TrackSettingsModel>("Noteahead", majorVersion, minorVersion, "TrackSettingsModel");
    qmlRegisterType<UiLogger>("Noteahead", majorVersion, minorVersion, "UiLogger");
    qmlRegisterType<UtilService>("Noteahead", majorVersion, minorVersion, "UtilService");

    qmlRegisterSingletonType(QUrl(QML_ROOT_DIR + QString { "/Constants.qml" }), "Noteahead", majorVersion, minorVersion, "Constants");
    qmlRegisterSingletonType(QUrl(QML_ROOT_DIR + QString { "/Theme.qml" }), "Noteahead", majorVersion, minorVersion, "Theme");
    qmlRegisterSingletonType(QUrl(QML_ROOT_DIR + QString { "/UiService.qml" }), "Noteahead", majorVersion, minorVersion, "UiService");
}

void Application::setContextProperties()
{
    m_engine->rootContext()->setContextProperty("applicationService", m_applicationService.get());
    m_engine->rootContext()->setContextProperty("audioClipService", m_audioClipService.get());
    m_engine->rootContext()->setContextProperty("audioClipRecordingService", m_audioClipRecordingService.get());
    m_engine->rootContext()->setContextProperty("recordingLatencyService", m_recordingLatencyService.get());
    m_engine->rootContext()->setContextProperty("audioService", m_audioService.get());
    m_engine->rootContext()->setContextProperty("audioSettingsModel", m_audioSettingsModel.get());
    m_engine->rootContext()->setContextProperty("automationService", m_automationService.get());
    m_engine->rootContext()->setContextProperty("columnSettingsModel", m_columnSettingsModel.get());
    m_engine->rootContext()->setContextProperty("columnSplitService", m_columnSplitService.get());
    m_engine->rootContext()->setContextProperty("deviceRackController", m_deviceRackController.get());
    m_engine->rootContext()->setContextProperty("deviceMixerController", m_deviceMixerController.get());
    m_engine->rootContext()->setContextProperty("deviceMetersController", m_deviceMetersController.get());
    m_engine->rootContext()->setContextProperty("midiMappingController", m_midiMappingController.get());
    m_engine->rootContext()->setContextProperty("sendController", m_sendController.get());
    m_engine->rootContext()->setContextProperty("deviceService", m_deviceService.get());
    m_engine->rootContext()->setContextProperty("editorService", m_editorService.get());
    m_engine->rootContext()->setContextProperty("audioAnalysisController", m_audioAnalysisController.get());
    m_engine->rootContext()->setContextProperty("performancePanelModel", m_performancePanelModel.get());
    m_engine->rootContext()->setContextProperty("performancePanelController", m_performancePanelController.get());
    m_engine->rootContext()->setContextProperty("xyPadRecordingService", m_xyPadRecordingService.get());
    m_engine->rootContext()->setContextProperty("sessionTimerService", m_sessionTimerService.get());
    // The effects that register themselves: their own QML types
    for (auto && effect : PluginCatalog::effects()) {
        if (effect.registerQmlTypes) {
            effect.registerQmlTypes();
        }
    }
    // The devices that register themselves: their controllers, by the names their dialogs use
    const auto & pluginDevices = PluginCatalog::devices();
    for (size_t i = 0; i < pluginDevices.size(); i++) {
        if (pluginDevices.at(i).registerQmlTypes) {
            pluginDevices.at(i).registerQmlTypes();
        }
        m_engine->rootContext()->setContextProperty(pluginDevices.at(i).controllerProperty, m_pluginDeviceDialogModels.at(i).get());
    }
    m_engine->rootContext()->setContextProperty("effectRackController", m_effectRackController.get());
    m_engine->rootContext()->setContextProperty("audioOverviewController", m_audioOverviewController.get());
    m_engine->rootContext()->setContextProperty("mixingOverviewController", m_mixingOverviewController.get());
    m_engine->rootContext()->setContextProperty("songOverviewController", m_songOverviewController.get());
    m_engine->rootContext()->setContextProperty("selectionService", m_selectionService.get());
    m_engine->rootContext()->setContextProperty("eventSelectionModel", m_eventSelectionModel.get());
    m_engine->rootContext()->setContextProperty("midiCcAutomationsModel", m_midiCcAutomationsModel.get());
    m_engine->rootContext()->setContextProperty("keyboardService", m_keyboardService.get());
    m_engine->rootContext()->setContextProperty("languageService", m_languageService.get());
    m_engine->rootContext()->setContextProperty("knobController", m_knobController.get());
    m_engine->rootContext()->setContextProperty("midiService", m_midiService.get());
    m_engine->rootContext()->setContextProperty("midiSettingsModel", m_midiSettingsModel.get());
    m_engine->rootContext()->setContextProperty("mixerService", m_mixerService.get());
    m_engine->rootContext()->setContextProperty("noteColumnLineContainerHelper", m_noteColumnLineContainerHelper.get());
    m_engine->rootContext()->setContextProperty("noteColumnModelHandler", m_noteColumnModelHandler.get());
    m_engine->rootContext()->setContextProperty("pitchBendAutomationsModel", m_pitchBendAutomationsModel.get());
    m_engine->rootContext()->setContextProperty("parameterAutomationsModel", m_parameterAutomationsModel.get());
    m_engine->rootContext()->setContextProperty("automationCurveEditor", m_automationCurveEditor.get());
    m_engine->rootContext()->setContextProperty("playerService", m_playerService.get());
    m_engine->rootContext()->setContextProperty("propertyService", m_propertyService.get());
    m_engine->rootContext()->setContextProperty("recentFilesModel", m_recentFilesModel.get());
    m_engine->rootContext()->setContextProperty("recordingFilesModel", m_recordingFilesModel.get());
    m_engine->rootContext()->setContextProperty("renderSettingsModel", m_renderSettingsModel.get());
    m_engine->rootContext()->setContextProperty("songSettingsModel", m_songSettingsModel.get());
    m_engine->rootContext()->setContextProperty("renderService", m_renderService.get());
    m_engine->rootContext()->setContextProperty("selectionService", m_selectionService.get());
    m_engine->rootContext()->setContextProperty("settingsService", m_settingsService.get());
    m_engine->rootContext()->setContextProperty("themeService", m_themeService.get());
    m_engine->rootContext()->setContextProperty("tipService", m_tipService.get());
    m_engine->rootContext()->setContextProperty("updateService", m_updateService.get());
    m_engine->rootContext()->setContextProperty("versionHistoryService", m_versionHistoryService.get());
    m_engine->rootContext()->setContextProperty("manualService", m_manualService.get());
    m_engine->rootContext()->setContextProperty("sideChainService", m_sideChainService.get());
    m_engine->rootContext()->setContextProperty("trackSettingsModel", m_trackSettingsModel.get());
    m_engine->rootContext()->setContextProperty("uiLogger", m_uiLogger.get());
    m_engine->rootContext()->setContextProperty("utilService", m_utilService.get());
}

void Application::handleCommandLineArguments(int & argc, char ** argv)
{
    juzzlin::Argengine ae { argc, argv };

    ae.addOption({ "--debug" }, [] {
        juzzlin::SimpleLogger::setLoggingLevel(juzzlin::SimpleLogger::Level::Debug);
        juzzlin::SimpleLogger::setBatchInterval(0ms);
    });

    ae.addOption({ "--trace" }, [] {
        juzzlin::SimpleLogger::setLoggingLevel(juzzlin::SimpleLogger::Level::Trace);
        juzzlin::SimpleLogger::setBatchInterval(0ms);
    });

    // Handled by printVersionIfRequested() before the application is created; listed here for --help
    ae.addOption({ "-v", "--version" }, [] { }, false, "Print the version and exit.");

    ae.addOption({ "--window-size" }, [this](const std::string & value) {
        // The size is written straight to the settings the next run reads, so anything that is not a
        // pair of positive numbers has to be refused here rather than stored. std::stoi would throw its
        // own "stoi" at the user, and zero or negative parsed cleanly and stuck.
        const auto parts = QString::fromStdString(value).split("x", Qt::SkipEmptyParts);
        bool widthOk {};
        bool heightOk {};
        const int width = parts.size() == 2 ? parts.at(0).toInt(&widthOk) : 0;
        const int height = parts.size() == 2 ? parts.at(1).toInt(&heightOk) : 0;
        if (!widthOk || !heightOk || width <= 0 || height <= 0) {
            throw std::runtime_error { "Invalid window size: '" + value + "'. Expected two positive numbers, e.g. '1920x1080'." };
        }
        m_settingsService->setWindowSize({ width, height }); }, false, "Force the window size, e.g. '1920x1080'. Anything smaller than 1024x768 opens at 1024x768.");

    ae.addOption({ "--audio" }, [this](const std::string & value) {
        if (value == "alsa") {
            m_settingsService->setAudioBackend(static_cast<int>(AudioBackend::Alsa));
        } else if (value == "pulse") {
            m_settingsService->setAudioBackend(static_cast<int>(AudioBackend::PulseAudio));
        } else if (value == "jack") {
            m_settingsService->setAudioBackend(static_cast<int>(AudioBackend::Jack));
        } else {
            throw std::runtime_error { std::string { "Invalid audio backend: " } + value };
        } }, false, "Force the audio backend: [alsa, pulse, jack]");

    ae.addOption({ "--lang" }, [this](const std::string & value) { m_languageService->setCommandLineLanguage(QString::fromStdString(value)); }, false, "Force the UI language, e.g. 'fi'. Overrides the language chosen in the UI.");

    ae.addOption({ "--pretend-version" }, [this](const std::string & value) {
        if (!SemanticVersion::parse(value)) {
            throw std::runtime_error { "Invalid version: '" + value + "'. Expected major.minor.patch, e.g. '1.0.0'." };
        }
        m_updateService->pretendToBe(QString::fromStdString(value)); }, false, "Pretend to be this version, so that the check for a new version finds the latest release newer. For testing the notice.");

    ae.addOption({ "--export-manual" }, [](const std::string & value) {
        if (const auto error = ManualService::exportWebPage(QML_ROOT_DIR + QString { "/Manual.html" }, QString::fromStdString(value), VERSION); error) {
            throw std::runtime_error { error->toStdString() };
        }
        std::cout << "Manual written to " << value << std::endl;
        std::exit(EXIT_SUCCESS); }, false, "Write the user manual as a web page to the given file and exit.");

    // Already read by the constructor; registered so that Argengine accepts it and lists it in --help
    ae.addOption({ Constants::smokeTestOption() }, [] { }, false, "Start the UI without audio or MIDI, quit after a few seconds and exit with an error if QML reported any warnings. For checking that a package starts.");

    ae.addOption({ "--screenshots" }, [this](const std::string & value) { m_applicationService->setScreenshotDirectory(QString::fromStdString(value)); }, false, "Open the example, save the main view and every dialog as PNGs into the given directory, and quit. For reviewing UI changes.");

    ae.addOption({ Constants::renderOption() }, [this](const std::string & value) { m_renderRequest.projectPath = QString::fromStdString(value); }, false, "Render the given project without the UI, with the render settings saved in it, and exit. The master goes next to the project with the name the Render dialog suggests.");

    ae.addOption({ "--output" }, [this](const std::string & value) { m_renderRequest.outputFile = QString::fromStdString(value); }, false, "With --render: the file to render the master to.");

    ae.addOption({ "--stems" }, [this](const std::string & value) { m_renderRequest.stemsDirectory = QString::fromStdString(value); }, false, "With --render: render every track to its own file in the given directory instead of the master.");

    ae.setPositionalArgumentCallback([this](const std::vector<std::string> & args) {
        if (!args.empty()) {
            if (m_headlessRender) {
                throw std::runtime_error { "--render takes the project to render; give no other file." };
            }
            const QString path = QString::fromStdString(args.front());
            m_applicationService->setInitialFilePath(QFileInfo { path }.absoluteFilePath());
        }
    });

    ae.parse();

    if (!m_headlessRender && (m_renderRequest.outputFile || m_renderRequest.stemsDirectory)) {
        throw std::runtime_error { "--output and --stems only go with --render." };
    }
    if (m_renderRequest.outputFile && m_renderRequest.stemsDirectory) {
        throw std::runtime_error { "--output renders the master and --stems the tracks; give one of them." };
    }
}

void Application::connectServices()
{
    connect(m_languageService.get(), &LanguageService::activeLanguageChanged, this, [this]() {
        retranslateUi();
    });

    connectApplicationService();
    connectDeviceService();

    connectAudioService();
    connectAutomationService();
    connectEditorService();
    connectJackService();
    connectMidiService();
    connectMixerService();
    connectRenderService();
    connectPlayerService();

    connectStateMachine();

    connectEventSelectionModel();
    connectMidiCcAutomationsModel();
    connectPitchBendAutomationsModel();
    connectParameterAutomationsModel();
    connectTrackSettingsModel();
    connectMidiSettingsModel();
    connectColumnSettingsModel();
    connectVersionHistoryService();
}

std::shared_ptr<VersionHistoryService> Application::createVersionHistoryService()
{
    VersionHistoryService::Song song;
    song.fileName = [this]() { return m_editorService->currentFileName(); };
    song.isModified = [this]() { return m_editorService->isModified(); };
    song.toXml = [this]() { return m_editorService->toXml(); };
    song.save = [this]() {
        try {
            m_editorService->save();
        } catch (std::exception & e) {
            juzzlin::L(TAG).error() << "Failed to save before committing: " << e.what();
        }
    };
    song.loadVersion = [this](QString xml) { m_editorService->loadVersion(xml); };
    song.loadUnnamed = [this](QString xml, QString message) { m_editorService->loadUnnamedXml(xml, message); };

    // The names the gallery shows, which the file does not have
    SongDiff::NameResolver nameResolver;
    nameResolver.deviceName = [](const QString & typeId) {
        const auto device = PluginCatalog::deviceByTypeId(typeId.toStdString());
        return device ? device->name : QString {};
    };
    nameResolver.effectName = [](const QString & type) {
        const auto effect = PluginCatalog::effectByType(type);
        return effect ? effect->name : QString {};
    };
    return std::make_shared<VersionHistoryService>(song, m_settingsService, std::make_shared<GitRepository>(), SongDiff { nameResolver });
}

void Application::connectVersionHistoryService()
{
    connect(m_editorService.get(), &EditorService::projectSaved, m_versionHistoryService.get(), &VersionHistoryService::onProjectSaved);
    connect(m_editorService.get(), &EditorService::currentFileNameChanged, m_versionHistoryService.get(), &VersionHistoryService::refresh);
}

void Application::connectDeviceService()
{
    connect(m_editorService.get(), &EditorService::devicesSerializationRequested, m_deviceService.get(), &DeviceService::serializeToXml);
    connect(m_editorService.get(), &EditorService::devicesDeserializationRequested, m_deviceService.get(), &DeviceService::deserializeFromXml);
    connect(m_editorService.get(), &EditorService::dataSerializationRequested, this, [this](ProjectWriter & writer) {
        const auto files = m_deviceService->getFilesToEmbed();
        m_dataService->serializeDataToXml(writer, files);
    });
    connect(m_editorService.get(), &EditorService::projectPathChanged, m_deviceService.get(), &DeviceService::setProjectPath);

    const PluginCatalog::Services services { m_deviceService, m_audioService };
    for (size_t i = 0; i < PluginCatalog::devices().size(); i++) {
        if (const auto & connectServices = PluginCatalog::devices().at(i).connectServices; connectServices) {
            connectServices(*m_pluginDeviceDialogModels.at(i), services);
        }
    }

    m_deviceRackController->setPresetService(m_presetService);
    m_effectRackController->setPresetService(m_presetService);

    connect(m_deviceService.get(), &DeviceService::dataChanged, this, [this]() {
        m_editorService->setIsModified(true);
    });

    connect(m_deviceService.get(), &DeviceService::unknownDevicesFound, this, [this](QStringList descriptions) {
        m_applicationService->requestAlertDialog(tr("This version does not know these devices, so their slots are shown as empty:") + "\n\n" + descriptions.join("\n") + "\n\n" + tr("Their settings are kept and saved back, so nothing is lost by working on the project here."));
    });

    connect(m_deviceService.get(), &DeviceService::samplesMissing, this, [this](QStringList paths) {
        m_applicationService->requestAlertDialog(tr("The project loaded, but these samples could not be read:") + "\n\n" + paths.join("\n"));
    });
}

void Application::connectAudioService()
{
    connect(m_audioClipService.get(), &AudioClipService::errorTextRequested, m_applicationService.get(), &ApplicationService::requestAlertDialog);
    connect(m_recordingFilesModel.get(), &RecordingFilesModel::errorTextRequested, m_applicationService.get(), &ApplicationService::requestAlertDialog);
    m_audioClipService->setTrackPreparer([this](quint64 trackIndex) { return m_audioClipRecordingService->ensureAudioDevice(trackIndex); });
    connect(m_audioClipRecordingService.get(), &AudioClipRecordingService::errorTextRequested, m_applicationService.get(), &ApplicationService::requestAlertDialog);
    connect(m_audioService.get(), &AudioService::errorOccurred, m_applicationService.get(), &ApplicationService::requestAlertDialog);
    connect(m_audioService.get(), &AudioService::latestRecordingFileNameChanged, this, [this]() {
        m_editorService->setIsModified(true);
    });
}

void Application::connectJackService()
{
    connect(m_settingsService.get(), &SettingsService::audioBackendChanged, m_jackService.get(), &JackService::onAudioBackendChanged, Qt::QueuedConnection);
    connect(m_settingsService.get(), &SettingsService::audioBackendChanged, m_audioService.get(), &AudioService::reinitialize, Qt::QueuedConnection);
    connect(m_settingsService.get(), &SettingsService::jackSyncEnabledChanged, m_jackService.get(), &JackService::onAudioBackendChanged, Qt::QueuedConnection);
    connect(m_settingsService.get(), &SettingsService::multiThreadedPlaybackEnabledChanged, this, [this] {
        m_audioEngine->setPlaybackThreadingEnabled(m_settingsService->multiThreadedPlaybackEnabled());
    });
    m_audioEngine->setPlaybackThreadingEnabled(m_settingsService->multiThreadedPlaybackEnabled());

    connect(m_jackService.get(), &JackService::errorOccurred, m_applicationService.get(), &ApplicationService::requestAlertDialog);
    connect(m_jackService.get(), &JackService::rewindRequested, this, [this]() {
        if (m_playerService->isPlaying()) {
            m_playerService->stop();
            m_editorService->requestPositionByTick(0);
            m_playerService->play();
        } else {
            m_editorService->requestPositionByTick(0);
        }
    });
    m_jackService->onAudioBackendChanged();
    m_audioService->reinitialize();
}

void Application::connectApplicationService()
{
    connect(m_applicationService.get(), &ApplicationService::editModeChanged, m_tipService.get(), &TipService::setEditMode);
    m_tipService->setEditMode(m_applicationService->editMode());

    connect(m_applicationService.get(), &ApplicationService::applyAllTrackSettingsRequested, this, &Application::applyAllInstruments);
    connect(m_applicationService.get(), &ApplicationService::liveNoteOnRequested, m_midiService.get(), &MidiService::playNote);
    connect(m_applicationService.get(), &ApplicationService::liveNoteOffRequested, m_midiService.get(), &MidiService::stopNote);
    connect(m_applicationService.get(), &ApplicationService::allNotesOffRequested, this, &Application::stopAllNotes);

    connect(m_applicationService.get(), &ApplicationService::midiExportRequested, this, &Application::exportToMidi);
    connect(m_applicationService.get(), &ApplicationService::midiImportRequested, this, &Application::importFromMidi);
}

void Application::exportToMidi(QString fileName, quint64 startPosition, quint64 endPosition, MidiExportOptions options)
{
    try {
        m_midiExporter->exportTo(fileName.toStdString(), m_editorService->song(), startPosition, endPosition, options);
        const auto message = QString { "Exported the project to '%1' " }.arg(fileName);
        m_applicationService->requestStatusText(message);
    } catch (std::exception & e) {
        const auto message = QString { "Failed to export as MIDI: %1 " }.arg(e.what());
        juzzlin::L(TAG).error() << message.toStdString();
        m_applicationService->requestStatusText(message);
    }
}

void Application::importFromMidi(QString fileName, MidiImportMode importMode, int patternLength, bool quantizeNoteOn, bool quantizeNoteOff, bool connectMidiPorts)
{
    try {
        const auto midiData = m_midiImporter->parseMidiFile(fileName.toStdString());
        if (importMode == MidiImportMode::Overwrite) {
            m_mixerService->clear();
            m_automationService->clear();
        }
        m_midiImporter->importTo(midiData, m_editorService->song(), importMode, patternLength, quantizeNoteOn, quantizeNoteOff, connectMidiPorts ? m_midiService : nullptr);
        const auto message = QString { "Imported MIDI file '%1' " }.arg(fileName);
        m_applicationService->requestStatusText(message);
        m_editorService->setSong(m_editorService->song());
        emit m_editorService->beatsPerMinuteChanged();
        m_editorService->setIsModified(true);
        m_recentFilesManager->addRecentFile(fileName);
    } catch (std::exception & e) {
        const auto message = QString { "Failed to import MIDI: %1 " }.arg(e.what());
        juzzlin::L(TAG).error() << message.toStdString();
        m_applicationService->requestStatusText(message);
    }
}

void Application::connectAutomationService()
{
    connect(m_automationService.get(), &AutomationService::lineDataChanged, this, [this]() {
        m_editorService->setIsModified(true);
    });

    // Weak on purpose: the editor service owns the automation service, so capturing it by value
    // here would keep the pair alive forever.
    m_automationService->setPortNameResolver([editorService = std::weak_ptr<EditorService> { m_editorService }](size_t track) {
        if (const auto locked = editorService.lock()) {
            return locked->instrumentPortName(static_cast<quint64>(track));
        }
        return QString {};
    });

    m_automationService->setTargetResolver([deviceService = std::weak_ptr<DeviceService> { m_deviceService }](const ParameterAutomation::Target & target) -> std::shared_ptr<ParameterAutomationTarget> {
        if (const auto locked = deviceService.lock()) {
            if (target.owner == ParameterAutomation::Target::Owner::Device) {
                return locked->findDevice(target.ownerId);
            }
            return locked->findEffect(target.ownerId);
        }
        return {};
    });
}

void Application::connectMidiCcAutomationsModel()
{
    connect(m_midiCcAutomationsModel.get(), &MidiCcAutomationsModel::midiCcAutomationsRequested, this, [this]() {
        m_midiCcAutomationsModel->setMidiCcAutomations(m_automationService->midiCcAutomations());
    });
    connect(m_midiCcAutomationsModel.get(), &MidiCcAutomationsModel::midiCcAutomationChanged, this, [this](auto && item) {
        m_automationService->updateMidiCcAutomation(item);
        m_editorService->setIsModified(true);
    });
    connect(m_midiCcAutomationsModel.get(), &MidiCcAutomationsModel::midiCcAutomationDeleted, this, [this](auto && item) {
        m_automationService->deleteMidiCcAutomation(item);
        m_editorService->setIsModified(true);
    });
}

void Application::connectPitchBendAutomationsModel()
{
    connect(m_pitchBendAutomationsModel.get(), &PitchBendAutomationsModel::pitchBendAutomationsRequested, this, [this]() {
        m_pitchBendAutomationsModel->setPitchBendAutomations(m_automationService->pitchBendAutomations());
    });
    connect(m_pitchBendAutomationsModel.get(), &PitchBendAutomationsModel::pitchBendAutomationChanged, this, [this](auto && item) {
        m_automationService->updatePitchBendAutomation(item);
        m_editorService->setIsModified(true);
    });
    connect(m_pitchBendAutomationsModel.get(), &PitchBendAutomationsModel::pitchBendAutomationDeleted, this, [this](auto && item) {
        m_automationService->deletePitchBendAutomation(item);
        m_editorService->setIsModified(true);
    });
}

void Application::connectParameterAutomationsModel()
{
    connect(m_parameterAutomationsModel.get(), &ParameterAutomationsModel::parameterAutomationsRequested, this, [this]() {
        m_parameterAutomationsModel->setParameterAutomations(m_automationService->parameterAutomations());
    });
    connect(m_parameterAutomationsModel.get(), &ParameterAutomationsModel::parameterAutomationChanged, this, [this](auto && item) {
        m_automationService->updateParameterAutomation(item);
        m_editorService->setIsModified(true);
    });
    connect(m_parameterAutomationsModel.get(), &ParameterAutomationsModel::parameterAutomationDeleted, this, [this](auto && item) {
        m_automationService->deleteParameterAutomation(item);
        m_editorService->setIsModified(true);
    });
}

void Application::connectColumnSettingsModel()
{
    connect(m_columnSettingsModel.get(), &ColumnSettingsModel::saveRequested, this, [this](quint64 trackIndex, quint64 columnIndex, const ColumnSettings & settings) {
        auto sharedSettings = std::make_shared<ColumnSettings>(settings);
        m_editorService->setColumnSettings(trackIndex, columnIndex, sharedSettings);
    });

    connect(m_columnSettingsModel.get(), &ColumnSettingsModel::dataRequested, this, [this]() {
        if (const auto settings = m_editorService->columnSettings(m_columnSettingsModel->trackIndex(), m_columnSettingsModel->columnIndex()); settings) {
            m_columnSettingsModel->setColumnSettings(*settings);
        } else {
            m_columnSettingsModel->reset();
        }
    });
}

void Application::connectEditorService()
{
    connect(m_editorService.get(), &EditorService::aboutToChangeSong, m_mixerService.get(), &MixerService::clear);
    connect(m_editorService.get(), &EditorService::aboutToChangeSong, m_deviceService.get(), &DeviceService::reset);
    connect(m_editorService.get(), &EditorService::aboutToInitialize, m_mixerService.get(), &MixerService::clear);
    connect(m_editorService.get(), &EditorService::aboutToInitialize, m_deviceService.get(), &DeviceService::reset);
    connect(m_editorService.get(), &EditorService::instrumentRequested, m_midiService.get(), &MidiService::handleInstrumentRequest);

    connect(m_editorService.get(), &EditorService::automationDeserializationRequested, m_automationService.get(), &AutomationService::deserializeFromXml);
    connect(m_editorService.get(), &EditorService::automationSerializationRequested, m_automationService.get(), &AutomationService::serializeToXml);
    connect(m_editorService.get(), &EditorService::mixerDeserializationRequested, m_mixerService.get(), &MixerService::deserializeFromXml);
    connect(m_editorService.get(), &EditorService::mixerSerializationRequested, m_mixerService.get(), &MixerService::serializeToXml);
    connect(m_editorService.get(), &EditorService::sideChainDeserializationRequested, m_sideChainService.get(), &SideChainService::deserializeFromXml);
    connect(m_editorService.get(), &EditorService::sideChainSerializationRequested, m_sideChainService.get(), &SideChainService::serializeToXml);
    connect(m_editorService.get(), &EditorService::audioRecorderDeserializationRequested, m_audioService.get(), &AudioService::deserializeFromXml);
    connect(m_editorService.get(), &EditorService::audioRecorderSerializationRequested, m_audioService.get(), &AudioService::serializeToXml);
    connect(m_editorService.get(), &EditorService::performancePanelDeserializationRequested, m_performancePanelModel.get(), &PerformancePanelModel::deserializeFromXml);
    connect(m_editorService.get(), &EditorService::performancePanelSerializationRequested, m_performancePanelModel.get(), &PerformancePanelModel::serializeToXml);
    connect(m_editorService.get(), &EditorService::aboutToChangeSong, m_performancePanelModel.get(), &PerformancePanelModel::clear);
    // Effects come and go through the effect rack, which the device service does not announce
    connect(m_effectRackController.get(), &EffectRackController::revisionChanged, m_performancePanelController.get(), &PerformancePanelController::refresh);
    connect(m_performancePanelController.get(), &PerformancePanelController::parameterEdited, m_editorService.get(), [this]() {
        m_editorService->setIsModified(true);
    });
    connect(m_effectRackController.get(), &EffectRackController::revisionChanged, this, [this]() {
        syncMasterSongContext();
    });
    connect(m_editorService.get(), &EditorService::aboutToInitialize, m_performancePanelModel.get(), &PerformancePanelModel::clear);
    connect(m_performancePanelModel.get(), &PerformancePanelModel::modified, this, [this]() {
        m_editorService->setIsModified(true);
    });
    connect(m_editorService.get(), &EditorService::patternsDeleted, m_automationService.get(), &AutomationService::deletePatterns);
    connect(m_editorService.get(), &EditorService::patternsDeleted, m_noteColumnModelHandler.get(), &NoteColumnModelHandler::deletePatterns);
    connect(m_editorService.get(), &EditorService::trackDeleted, m_sideChainService.get(), &SideChainService::removeSettings);

    connect(m_editorService.get(), &EditorService::songPositionChanged, m_playerService.get(), &PlayerService::setSongPosition);

    connect(m_editorService.get(), &EditorService::beatsPerMinuteChanged, this, [this]() {
        m_audioEngine->setBpm(static_cast<float>(m_playerService->beatsPerMinute()));
        syncMasterSongContext();
    });
    connect(m_editorService.get(), &EditorService::songChanged, this, [this]() {
        m_playerService->setSong(m_editorService->song());
        m_audioEngine->setBpm(static_cast<float>(m_playerService->beatsPerMinute()));
        syncMasterSongContext();
    });

    connect(m_editorService.get(), &EditorService::positionChanged, this, [this](const auto & newPosition, const auto &) {
        if (const auto settings = m_editorService->columnSettings(newPosition.track, newPosition.column); settings) {
            m_columnSettingsModel->setColumnSettings(*settings);
        } else {
            // Reset or clear the model if no settings are found
        }
    });
}

void Application::connectMidiService()
{
    connect(m_midiService.get(), &MidiService::inputPortsChanged, m_midiSettingsModel.get(), &MidiSettingsModel::setMidiInPorts);
    connect(m_midiService.get(), &MidiService::inputPortsChanged, this, &Application::applyMidiController);
    connect(m_midiService.get(), &MidiService::outputPortsChanged, m_trackSettingsModel.get(), &TrackSettingsModel::setAvailableMidiPorts);
    connect(m_midiService.get(), &MidiService::outputPortsAppeared, this, &Application::requestInstruments);
    connect(m_midiService.get(), &MidiService::statusTextRequested, m_applicationService.get(), &ApplicationService::statusTextRequested);

    connect(m_settingsService.get(), &SettingsService::midiSyncEnabledChanged, this, [this]() {
        m_midiService->setMidiSyncEnabled(m_settingsService->midiSyncEnabled());
    });

    // Play a note via a MIDI controller
    connect(m_midiService.get(), &MidiService::noteOnReceived, this, [this](const auto &, const auto & data) {
        m_applicationService->requestLiveMidiNoteOn(data.note(), data.velocity());
    });

    // Note insertion via a MIDI controller
    connect(m_midiService.get(), &MidiService::noteOnReceived, this, [this](const auto &, const auto & data) {
        if (m_applicationService->editMode() && m_editorService->isAtNoteColumn() && !m_playerService->isCountingIn()) {
            const auto [key, octave] = NoteConverter::midiToKeyAndOctave(data.note());
            const auto isLive = m_playerService->isPlaying();
            const auto velocity = m_settingsService->recordingVelocity(isLive, data.velocity());
            m_noteRecordingService->recordNoteOn(key, octave, velocity, isLive);
        }
    });

    // Stop a note via a MIDI controller
    connect(m_midiService.get(), &MidiService::noteOffReceived, this, [this](const auto &, const auto & data) {
        m_applicationService->requestLiveMidiNoteOff(data.note());
        m_noteRecordingService->recordNoteOff(data.note(), m_playerService->isPlaying());
    });

    // Apply pitch bend via a MIDI controller
    connect(m_midiService.get(), &MidiService::pitchBendReceived, this, [this](const auto &, const auto & value) {
        const auto track = m_editorService->position().track;
        const auto column = m_editorService->position().column;
        if (const auto instrument = m_applicationService->liveInstrument(); instrument) {
            juzzlin::L(TAG).debug() << "Pitch Bend " << value << " requested on instrument " << instrument->toString().toStdString();
            m_midiService->sendPitchBendData(instrument, { track, column, value });
        } else {
            juzzlin::L(TAG).info() << "No instrument set on track!";
        }
    });

    // MIDI Learn in the Device Settings dialog
    connect(m_midiService.get(), &MidiService::controlChangeReceived, this, [this](const auto &, const auto & controller, const auto &) {
        m_midiMappingController->notifyControllerCcReceived(static_cast<int>(controller));
    });

    // Apply MIDI CC via a MIDI controller
    connect(m_midiService.get(), &MidiService::controlChangeReceived, this, [this](const auto &, const auto & controller, const auto & value) {
        const auto track = m_editorService->position().track;
        const auto column = m_editorService->position().column;
        if (const auto instrument = m_applicationService->liveInstrument(); instrument) {
            juzzlin::L(TAG).debug() << "MIDI CC value " << std::hex << std::setfill('0') << value << " on controller " << std::hex << std::setfill('0') << controller << " requested on instrument " << instrument->toString().toStdString();
            m_midiService->sendCcData(instrument, { track, column, controller, value });
        } else {
            juzzlin::L(TAG).info() << "No instrument set on track!";
        }
    });

    connect(m_midiService.get(), &MidiService::continueReceived, m_playerService.get(), &PlayerService::play);
    connect(m_midiService.get(), &MidiService::startReceived, m_playerService.get(), &PlayerService::play);
    connect(m_midiService.get(), &MidiService::stopReceived, m_playerService.get(), &PlayerService::stop);

    connect(m_midiService.get(), &MidiService::dataReceived, m_midiSettingsModel.get(), &MidiSettingsModel::setDebugData);
}

void Application::connectMidiSettingsModel()
{
    connect(m_midiSettingsModel.get(), &MidiSettingsModel::controllerPortChanged, m_midiService.get(), &MidiService::setControllerPort);
}

void Application::connectMixerService()
{
    connect(m_mixerService.get(), &MixerService::configurationChanged, this, [this]() {
        m_editorService->setIsModified(true);
    });
    connect(m_mixerService.get(), &MixerService::columnIndicesOfTrackRequested, this, [this](size_t trackIndex) {
        const auto columnIndices = m_editorService->columnIndices(trackIndex);
        m_mixerService->setColumnIndices(trackIndex, { columnIndices.begin(), columnIndices.end() });
    });
    connect(m_mixerService.get(), &MixerService::trackIndicesRequested, this, [this] {
        m_mixerService->setTrackIndices(m_editorService->trackIndices());
    });
}

void Application::connectRenderService()
{
    connect(m_renderService.get(), &RenderService::isRenderingChanged, this, [this]() {
        if (m_renderService->isRendering()) {
            m_playerService->stop();
        }
    });
}

void Application::connectStateMachine()
{
    connect(m_stateMachine.get(), &StateMachine::stateChanged, this, &Application::applyState);
}

void Application::connectPlayerService()
{
    // Modulators aimed at external gear: what they send, and how often
    m_audioEngine->midiOutput().setSender([midiService = std::weak_ptr<MidiService> { m_midiService }](const std::string & port, uint8_t channel, std::optional<uint8_t> controller, double value) {
        if (const auto service = midiService.lock(); service) {
            service->sendPortMidiData(port, channel, controller, value);
        }
    });
    m_audioEngine->midiOutput().setMaxRate(m_settingsService->modulatorMidiRate());
    connect(m_settingsService.get(), &SettingsService::modulatorMidiRateChanged, this, [this] {
        m_audioEngine->midiOutput().setMaxRate(m_settingsService->modulatorMidiRate());
    });

    const auto applyNewDeviceDefaults = [this] {
        m_deviceService->setNewDeviceDefaults({ static_cast<Device::FaderPosition>(m_settingsService->newDeviceFaderPosition()),
                                                static_cast<Device::SendTap>(m_settingsService->newDeviceSendTap()) });
    };
    applyNewDeviceDefaults();
    connect(m_settingsService.get(), &SettingsService::newDeviceFaderPositionChanged, this, applyNewDeviceDefaults);
    connect(m_settingsService.get(), &SettingsService::newDeviceSendTapChanged, this, applyNewDeviceDefaults);

    connect(m_playerService.get(), &PlayerService::songRequested, this, [this] {
        m_playerService->setSong(m_editorService->song());
    });
    connect(m_playerService.get(), &PlayerService::tickUpdated, m_editorService.get(), &EditorService::requestPositionByTick);

    // The XY pads and the controller keyboard's CCs and pitch bend record while the song plays in
    // edit mode, as notes do
    connect(m_playerService.get(), &PlayerService::tickUpdated, this, [this](quint64 tick) {
        const auto lookahead = m_deviceService->scheduleLookahead().value_or(std::chrono::steady_clock::duration::zero());
        m_xyPadRecordingService->setTick(tick, lookahead);
        m_midiRecordingService->setTick(tick, lookahead);
    });
    connect(m_playerService.get(), &PlayerService::isPlayingChanged, m_noteRecordingService.get(), &NoteRecordingService::reset);
    connect(m_applicationService.get(), &ApplicationService::editModeChanged, m_noteRecordingService.get(), &NoteRecordingService::reset);
    connect(m_editorService.get(), &EditorService::songChanged, m_noteRecordingService.get(), &NoteRecordingService::reset);
    connect(m_editorService.get(), &EditorService::columnDeleted, m_noteRecordingService.get(), &NoteRecordingService::reset);
    connect(m_midiSettingsModel.get(), &MidiSettingsModel::controllerPortChanged, m_noteRecordingService.get(), &NoteRecordingService::reset);
    connect(m_editorService.get(), &EditorService::positionChanged, this, [this](const Position & newPos, const Position & oldPos) {
        m_noteRecordingService->onPositionChanged(newPos, oldPos, m_playerService->isPlaying());
    });

    const auto armRecording = [this] {
        const bool armed = m_playerService->isPlaying() && !m_playerService->isCountingIn() && m_applicationService->editMode();
        m_xyPadRecordingService->setArmed(armed);
        m_midiRecordingService->setArmed(armed);
    };
    connect(m_playerService.get(), &PlayerService::isPlayingChanged, this, armRecording);
    connect(m_playerService.get(), &PlayerService::isCountingInChanged, this, armRecording);
    connect(m_applicationService.get(), &ApplicationService::editModeChanged, this, armRecording);
    connect(m_deviceService.get(), &DeviceService::xyPadPressed, m_xyPadRecordingService.get(), &XyPadRecordingService::startTake);
    connect(m_midiService.get(), &MidiService::controlChangeReceived, this, [this](const auto &, quint8 controller, quint8 value) {
        m_midiRecordingService->recordCc(controller, value);
    });
    connect(m_midiService.get(), &MidiService::pitchBendReceived, this, [this](const auto &, quint16 value) {
        m_midiRecordingService->recordPitchBend(value);
    });

    // The session timer counts while there is input, and while the song plays
    m_application->installEventFilter(m_sessionTimerService.get());
    connect(m_playerService.get(), &PlayerService::isPlayingChanged, this, [this] {
        m_sessionTimerService->setPlaying(m_playerService->isPlaying());
    });

    // A stop asked for: nothing playback wrote may outlive it, so the devices go back to the values
    // the user set. At once, so that a jump in the play order -- a stop and a play back to back --
    // starts the next pattern from the set values rather than from wherever the last one's
    // automation had taken them. A save stores the set values either way.
    connect(m_playerService.get(), &PlayerService::playbackStopped, this, [this]() {
        m_deviceService->stopCountInClick();
        m_deviceService->clearAutomation();
    });

    // A song that ran to its end keeps its automation, so that a filter it opened stays open over
    // the tails. The next run starts from the set values, as a render does.
    connect(m_playerService.get(), &PlayerService::playbackStarting, this, [this]() {
        m_deviceService->clearAutomation();
        syncMasterSongContext();
        m_recordingLatencyService->cancel();
        m_audioClipRecordingService->beginRun(m_playerService->songPosition(), m_playerService->isLooping());
        // Before the count-in, so that the input is open and running when the song starts
        if (m_settingsService->recordingEnabled()) {
            beginAudioClipTake();
        }
        m_playerService->setRecordedColumn(m_audioClipRecordingService->takeColumn());
    });

    connect(m_playerService.get(), &PlayerService::isPlayingChanged, this, [this]() {
        const auto isPlaying = m_playerService->isPlaying();
        m_midiService->setIsPlaying(isPlaying);
        if (isPlaying) {
            // Only on the rising edge: an integrated reading is meant to describe one take, so it
            // starts over with the song rather than carrying whatever was auditioned beforehand.
            m_deviceService->resetLoudnessMeters();
        }
        if (m_audioClipRecordingService->armedColumn() || m_audioClipRecordingService->takeColumn()) {
            if (!isPlaying) {
                m_audioClipRecordingService->endTake(std::chrono::steady_clock::now(), m_playerService->isLooping());
            }
        } else if (m_settingsService->recordingEnabled() && !m_playerService->isCountingIn()) {
            applyAudioRecording(isPlaying, m_playerService->tick());
        }
    });

    // The take starts with the song, not with the count-in
    connect(m_playerService.get(), &PlayerService::isCountingInChanged, this, [this]() {
        if (!m_playerService->isCountingIn() && m_playerService->isPlaying() && m_settingsService->recordingEnabled() && !m_audioClipRecordingService->armedColumn()) {
            applyAudioRecording(true, m_playerService->tick());
        }
    });

    connect(m_playerService.get(), &PlayerService::timelineStarted, m_audioClipRecordingService.get(), &AudioClipRecordingService::setRunTimeline);
    connect(m_audioClipRecordingService.get(), &AudioClipRecordingService::startRecordingRequested, this, [this](QString filePath, AudioInputChannels channels) {
        m_audioService->startSampleRecording(filePath, static_cast<uint32_t>(m_settingsService->audioBufferSize()), channels);
    });
    // The input is open for as long as a column is armed, so that its level can be set before a take
    connect(m_audioClipRecordingService.get(), &AudioClipRecordingService::armedColumnChanged, this, [this]() {
        m_audioService->setInputMonitoring(m_audioClipRecordingService->armedColumn() ? std::optional { m_audioClipRecordingService->inputChannels() } : std::nullopt);
    });
    // Arming turns recording on in the settings, where it would stay for the next start
    connect(m_application.get(), &QCoreApplication::aboutToQuit, m_audioClipRecordingService.get(), &AudioClipRecordingService::disarm);
    connect(m_audioClipRecordingService.get(), &AudioClipRecordingService::stopRecordingRequested, this, [this]() {
        m_audioService->stopRecording(m_playerService->tick());
    });
    connect(m_audioService.get(), &AudioService::recordingProgressed, m_audioClipRecordingService.get(), &AudioClipRecordingService::updateTake);
    connect(m_audioService.get(), &AudioService::errorOccurred, m_audioClipRecordingService.get(), &AudioClipRecordingService::failTake);
    connect(m_audioService.get(), &AudioService::recordingTimed, m_audioClipRecordingService.get(), &AudioClipRecordingService::finishTake);

    connect(m_recordingLatencyService.get(), &RecordingLatencyService::startRecordingRequested, this, [this](QString filePath) {
        if (m_playerService->isPlaying() || m_audioService->isRecording()) {
            m_recordingLatencyService->refuse(tr("Stop the song before measuring."));
        } else {
            m_audioService->startSampleRecording(filePath, 0);
        }
    });
    connect(m_recordingLatencyService.get(), &RecordingLatencyService::stopRecordingRequested, this, [this]() {
        m_audioService->stopRecording(m_playerService->tick());
    });
    connect(m_recordingLatencyService.get(), &RecordingLatencyService::clickRequested, m_deviceService.get(), [this](std::chrono::steady_clock::time_point time) {
        m_deviceService->startCountInClick(time, 1);
    });
    connect(m_audioService.get(), &AudioService::recordingStarted, m_recordingLatencyService.get(), &RecordingLatencyService::beginClicks);
    connect(m_audioService.get(), &AudioService::recordingTimed, m_recordingLatencyService.get(), &RecordingLatencyService::finish);
    connect(m_audioService.get(), &AudioService::errorOccurred, m_recordingLatencyService.get(), &RecordingLatencyService::fail);

    // On the player's own thread: the first click is only a lookahead away
    connect(m_playerService.get(), &PlayerService::countInStarted, m_deviceService.get(), &DeviceService::startCountInClick, Qt::DirectConnection);

    connect(m_settingsService.get(), &SettingsService::recordingEnabledChanged, this, [this]() {
        if (m_audioClipRecordingService->armedColumn() || m_audioClipRecordingService->takeColumn()) {
            return;
        }
        if (m_playerService->isPlaying() && !m_playerService->isCountingIn()) {
            applyAudioRecording(m_settingsService->recordingEnabled(), m_playerService->tick());
        }
    });

    connect(m_jackService.get(), &JackService::playRequested, m_playerService.get(), &PlayerService::play, Qt::QueuedConnection);
    connect(m_jackService.get(), &JackService::stopRequested, m_playerService.get(), &PlayerService::stop, Qt::QueuedConnection);
}

static QString sanitizeFileName(const QString & name)
{
    // Illegal filename characters (Windows safe set + space)
    static const std::regex re(R"([\\\/:*?"<>|. ])");
    return std::regex_replace(name.toStdString(), re, "_").c_str();
}

QString Application::activeTrackNames() const
{
    QStringList activeTrackAndSoloedColumnNames;
    for (auto trackIndex : m_editorService->trackIndices()) {
        if (m_mixerService->shouldTrackPlay(trackIndex)) {
            QStringList soloedColumnNames;
            if (m_mixerService->hasSoloedColumns(trackIndex)) {
                for (auto && columnIndex : m_editorService->columnIndices(trackIndex)) {
                    if (m_mixerService->isColumnSoloed(trackIndex, columnIndex)) {
                        if (const auto & columnName = m_editorService->columnName(trackIndex, columnIndex); !columnName.isEmpty()) {
                            soloedColumnNames << columnName;
                        }
                    }
                }
            }

            auto trackName = m_editorService->trackName(trackIndex);
            if (!soloedColumnNames.isEmpty()) {
                trackName += "_" + soloedColumnNames.join("_");
            }
            activeTrackAndSoloedColumnNames << trackName;
        }
    }
    return activeTrackAndSoloedColumnNames.join("_");
}

QString Application::buildAudioFileName(const QString & sourceName) const
{
    if (const auto projectFileName = m_editorService->currentFileName(); !projectFileName.isEmpty()) {
        const auto date = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
        // The build that made the recording, so that it can be reproduced with the same code
        const auto baseName = QString { "%1_%2_%3_%4" }.arg(projectFileName, sanitizeFileName(sourceName), date, Constants::applicationVersionWithCommit());
        // Two takes can start within a second, and a clip may be playing the first
        auto fileName = baseName + ".wav";
        for (int i = 2; QFile::exists(fileName); i++) {
            fileName = baseName + "_" + QString::number(i) + ".wav";
        }
        return fileName;
    }

    return {};
}

void Application::beginAudioClipTake()
{
    if (const auto column = m_audioClipRecordingService->armedColumn(); column) {
        const auto columnName = m_editorService->columnName(column->first, column->second);
        const auto trackName = m_editorService->trackName(column->first);
        if (const auto audioFileName = buildAudioFileName(columnName.isEmpty() ? trackName : trackName + "_" + columnName); !audioFileName.isEmpty()) {
            m_audioClipRecordingService->beginTake(audioFileName);
        } else {
            m_applicationService->requestAlertDialog(tr("The project needs to be saved before audio can be recorded."));
        }
    }
}

void Application::applyAudioRecording(bool isPlaying, quint64 startTick)
{
    if (isPlaying) {
        if (const auto audioFileName = buildAudioFileName(activeTrackNames()); !audioFileName.isEmpty()) {
            juzzlin::L(TAG).info() << "Recording audio to " << std::quoted(audioFileName.toStdString());
            m_audioService->startRecording(audioFileName, static_cast<uint32_t>(m_settingsService->audioBufferSize()), startTick);
        } else {
            juzzlin::L(TAG).error() << "Output audio filename is empty!";
            m_applicationService->requestAlertDialog(tr("The project needs to be saved before audio can be recorded."));
        }
    } else {
        m_audioService->stopRecording(startTick);
    }
}

void Application::connectEventSelectionModel()
{
    connect(m_eventSelectionModel.get(), &EventSelectionModel::dataRequested, this, [this]() {
        if (const auto instrumentSettings = m_editorService->instrumentSettingsAtCurrentPosition(); instrumentSettings) {
            m_eventSelectionModel->fromInstrumentSettings(*instrumentSettings);
        } else {
            m_eventSelectionModel->reset();
        }
    });

    connect(m_eventSelectionModel.get(), &EventSelectionModel::saveRequested, this, [this]() {
        m_editorService->setInstrumentSettingsAtCurrentPosition(m_eventSelectionModel->toInstrumentSettings());
    });
}

void Application::connectTrackSettingsModel()
{
    // A MIDI keyboard plays what the open dialog has, as the dialog's own keyboard does
    m_applicationService->setEditedInstrumentProvider([this]() -> std::optional<ApplicationService::EditedInstrument> {
        if (!m_trackSettingsModel->isEditing()) {
            return {};
        }
        return ApplicationService::EditedInstrument { m_trackSettingsModel->trackIndex(), m_trackSettingsModel->toInstrument() };
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::instrumentDataRequested, this, [this]() {
        if (const auto instrument = m_editorService->instrument(m_trackSettingsModel->trackIndex()); instrument) {
            m_trackSettingsModel->setInstrumentData(*instrument);
        } else {
            m_trackSettingsModel->reset();
        }
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::applyAllRequested, this, [this]() {
        const InstrumentRequest instrumentRequest { InstrumentRequest::Type::ApplyAll, *m_trackSettingsModel->toInstrument() };
        juzzlin::L(TAG).info() << "Applying ALL: " << instrumentRequest.instrument().toString().toStdString();
        m_midiService->handleInstrumentRequest(instrumentRequest);
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::applyMidiCcRequested, this, [this]() {
        const InstrumentRequest instrumentRequest { InstrumentRequest::Type::ApplyMidiCc, *m_trackSettingsModel->toInstrument() };
        juzzlin::L(TAG).info() << "Applying MIDI CC: " << instrumentRequest.instrument().toString().toStdString();
        m_midiService->handleInstrumentRequest(instrumentRequest);
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::applyPatchRequested, this, [this]() {
        const InstrumentRequest instrumentRequest { InstrumentRequest::Type::ApplyPatch, *m_trackSettingsModel->toInstrument() };
        juzzlin::L(TAG).info() << "Applying PATCH: " << instrumentRequest.instrument().toString().toStdString();
        m_midiService->handleInstrumentRequest(instrumentRequest);
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::saveRequested, this, [this]() {
        m_editorService->setInstrument(m_trackSettingsModel->trackIndex(), m_trackSettingsModel->toInstrument());
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::testSoundRequested, this, [this](uint8_t velocity) {
        const auto scaledVelocity = Utils::Midi::scaleVelocityByKey(velocity, 60, m_trackSettingsModel->velocityKeyTrack(), m_trackSettingsModel->velocityKeyTrackOffset());
        m_midiService->playAndStopMiddleC(m_trackSettingsModel->portName(), m_trackSettingsModel->channel(), scaledVelocity);
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::noteOnRequested, this, [this](uint8_t note, uint8_t velocity) {
        if (auto instrument = std::shared_ptr<Instrument> { m_trackSettingsModel->toInstrument() }; instrument) {
            const auto scaledVelocity = Utils::Midi::scaleVelocityByKey(velocity, note, instrument->settings().midiEffects.velocityKeyTrack, instrument->settings().midiEffects.velocityKeyTrackOffset);
            m_midiService->playNote(instrument, { note, scaledVelocity });
        }
    });

    connect(m_trackSettingsModel.get(), &TrackSettingsModel::noteOffRequested, this, [this](uint8_t note) {
        if (auto instrument = std::shared_ptr<Instrument> { m_trackSettingsModel->toInstrument() }; instrument) {
            m_midiService->stopNote(instrument, { note, 0 });
        }
    });
}

int Application::initializeTracker()
{
    juzzlin::L(TAG).info() << "Initializing tracker";

    initializeApplicationEngine();
    connectServices();
    m_stateMachine->calculateState(StateMachine::Action::ApplicationInitialized);

    if (m_smokeTest) {
        QTimer::singleShot(Constants::smokeTestDuration(), this, [this] {
            std::cout << "Smoke test: " << m_qmlWarningCount << " QML warning(s)" << std::endl;
            m_application->exit(m_qmlWarningCount ? EXIT_FAILURE : EXIT_SUCCESS);
        });
    }

    // Never from a screenshot run or a smoke test, which are no sessions of the user's
    if (m_applicationService->screenshotDirectory().isEmpty() && !m_smokeTest) {
        QTimer::singleShot(Constants::versionCheckStartupDelay(), m_updateService.get(), &UpdateService::checkAtStartup);

        if (!m_midiService->isMidiAvailable()) {
            QTimer::singleShot(0, this, [this] {
                m_applicationService->requestAlertDialog(tr("MIDI is not available on this system, so external MIDI devices cannot be used. Internal devices work as usual."));
            });
        }
    }

    return m_application->exec();
}

int Application::initialize()
{
    return m_headlessRender ? runHeadlessRender() : initializeTracker();
}

int Application::runHeadlessRender()
{
    juzzlin::L(TAG).info() << "Rendering without the UI";

    // The services as the UI has them, so that the project loads and renders as it does there. No
    // QML engine and no state machine: nothing is shown, and nothing asks the user anything.
    connectServices();

    m_commandLineRenderService = std::make_unique<CommandLineRenderService>(m_editorService, m_deviceService, m_renderService);
    connect(m_commandLineRenderService.get(), &CommandLineRenderService::messageRequested, this, [](const QString & message) {
        std::cout << message.toStdString() << std::endl;
    });
    connect(m_commandLineRenderService.get(), &CommandLineRenderService::finished, this, [this](bool success, const QString & message) {
        (success ? std::cout : std::cerr) << message.toStdString() << std::endl;
        m_application->exit(success ? EXIT_SUCCESS : EXIT_FAILURE);
    });
    cancelRenderOnInterrupt();

    QTimer::singleShot(0, this, [this] {
        m_commandLineRenderService->start(m_renderRequest);
    });

    return m_application->exec();
}

void Application::cancelRenderOnInterrupt()
{
#ifdef Q_OS_UNIX
    if (::pipe(interruptPipe)) {
        return;
    }
    m_interruptNotifier = std::make_unique<QSocketNotifier>(interruptPipe[0], QSocketNotifier::Read);
    connect(m_interruptNotifier.get(), &QSocketNotifier::activated, this, [this] {
        char byte {};
        [[maybe_unused]] const auto bytesRead = ::read(interruptPipe[0], &byte, sizeof(byte));
        // Before the render has started there is nothing to clean up
        if (m_commandLineRenderService->cancel()) {
            std::cerr << "Canceling the render" << std::endl;
        } else {
            m_application->exit(EXIT_FAILURE);
        }
    });
    std::signal(SIGINT, handleInterrupt);
    std::signal(SIGTERM, handleInterrupt);
#endif
}

void Application::retranslateUi()
{
    // Re-evaluates every QML binding that goes through qsTr, which is nearly all of the UI.
    m_engine->retranslate();

    // What retranslate() cannot reach: strings built in C++ and handed to QML through properties
    // that it has no reason to re-read on its own.
    for (auto && controller : m_pluginDeviceDialogModels) {
        controller->retranslate();
    }
    m_effectRackController->retranslate();
    m_tipService->retranslate();
    emit m_audioClipRecordingService->armedColumnChanged();
}

void Application::initializeApplicationEngine()
{
    // Before the engine loads, so that the first strings QML evaluates are already translated and
    // no retranslate pass is needed to get the initial UI right.
    m_languageService->initializeTranslations(*m_application);

    setContextProperties();

    const auto entryPoint = QML_ROOT_DIR + QString { "/" } + QML_ENTRY_POINT;
    juzzlin::L(TAG).info() << "Loading entry point " << entryPoint.toStdString();
    connect(m_engine.get(), &QQmlEngine::warnings, this, [this](const QList<QQmlError> & warnings) {
        m_qmlWarningCount += static_cast<int>(warnings.size());
    });
    m_engine->load(entryPoint);
    if (m_engine->rootObjects().isEmpty()) {
        throw std::runtime_error("Failed to initialize QML application engine!");
    }
}

void Application::requestInstruments(QStringList midiPorts)
{
    for (auto && midiPort : midiPorts) {
        for (auto && [trackIndex, instrument] : m_editorService->instruments()) {
            if (Utils::Midi::portNameMatchScore(instrument->midiAddress().portName().toStdString(), midiPort.toStdString()) > 0.75) {
                applyInstrument(trackIndex, *instrument);
            }
        }
    }
}

void Application::stopAllNotes() const
{
    juzzlin::L(TAG).info() << "Stopping all notes";

    for (auto && [trackIndex, instrument] : m_editorService->instruments()) {
        m_midiService->stopAllNotes(instrument);
    }
}

void Application::syncMasterSongContext() const
{
    const auto song { m_editorService ? m_editorService->song() : nullptr };
    if (!song || !m_deviceService) {
        return;
    }

    const auto context { SongContextAnalyzer::analyze(*song, *m_deviceService, m_sideChainService.get()) };
    for (const auto & location : m_deviceService->effectLocations()) {
        if (const auto consumer { std::dynamic_pointer_cast<SongContextConsumer>(location.effect) }; consumer) {
            consumer->setSongContext(context);
        }
    }
}

int Application::run()
{
    return initialize();
}

void Application::applyInstrument(size_t trackIndex, const Instrument & instrument)
{
    const InstrumentRequest instrumentRequest { InstrumentRequest::Type::ApplyAll, instrument };
    juzzlin::L(TAG).info() << "Applying instrument on track " << trackIndex << ": " << instrumentRequest.instrument().toString().toStdString();
    m_midiService->handleInstrumentRequest(instrumentRequest);
}

void Application::applyMidiCcSettings(const Instrument & instrument)
{
    const InstrumentRequest instrumentRequest { InstrumentRequest::Type::ApplyMidiCc, instrument };
    juzzlin::L(TAG).info() << "Applying MIDI CC settings: " << instrumentRequest.instrument().toString().toStdString();
    m_midiService->handleInstrumentRequest(instrumentRequest);
}

void Application::applyMidiController()
{
    m_midiService->setMidiSyncEnabled(m_settingsService->midiSyncEnabled());

    if (!m_settingsService->controllerPort().isEmpty()) {
        juzzlin::L(TAG).info() << "Applying MIDI controller: " << m_settingsService->controllerPort().toStdString();
        m_midiService->setControllerPort(m_settingsService->controllerPort());
    }
}

void Application::applyAllInstruments()
{
    juzzlin::L(TAG).info() << "Applying all instruments";

    for (auto && [trackIndex, instrument] : m_editorService->instruments()) {
        applyInstrument(trackIndex, *instrument);
    }

    m_instrumentTimer = std::make_unique<QTimer>();
    m_instrumentTimer->setSingleShot(true);
    m_instrumentTimer->setInterval(1000);
    connect(m_instrumentTimer.get(), &QTimer::timeout, this, &Application::applyAllMidiCcSettings);
    m_instrumentTimer->start();
}

void Application::applyAllMidiCcSettings()
{
    for (auto && [trackIndex, instrument] : m_editorService->instruments()) {
        applyMidiCcSettings(*instrument);
    }
}

void Application::applyState(StateMachine::State state)
{
    juzzlin::L(TAG).info() << "Applying state: " << StateMachine::stateToString(state).toStdString();

    switch (state) {
    case StateMachine::State::Exit:
        if (m_playerService->isPlaying()) {
            m_playerService->stop();
        }
        m_application->exit(EXIT_SUCCESS);
        break;
    case StateMachine::State::InitializeNewProject:
        m_automationService->clear();
        m_trackSettingsModel->reset();
        m_editorService->initialize();
        m_stateMachine->calculateState(StateMachine::Action::NewProjectInitialized);
        break;
    case StateMachine::State::OpenExample:
        try {
            m_automationService->clear();
            m_trackSettingsModel->reset();
            m_editorService->loadExample();
            m_stateMachine->calculateState(StateMachine::Action::ProjectOpened);
        } catch (...) {
            m_stateMachine->calculateState(StateMachine::Action::OpeningProjectFailed);
        }
        break;
    case StateMachine::State::OpenTemplate:
        try {
            m_automationService->clear();
            m_trackSettingsModel->reset();
            m_editorService->loadTemplate(m_applicationService->requestedTemplatePath());
            m_stateMachine->calculateState(StateMachine::Action::ProjectOpened);
        } catch (...) {
            m_stateMachine->calculateState(StateMachine::Action::OpeningProjectFailed);
        }
        break;
    case StateMachine::State::OpenRecent:
        try {
            const auto filePath = m_recentFilesManager->selectedFile();
            if (m_applicationService->isMidiFile(filePath)) {
                m_stateMachine->calculateState(StateMachine::Action::MidiImportRequested);
            } else {
                m_editorService->load(filePath);
                m_recentFilesManager->addRecentFile(filePath); // Moves the loaded file to top
                m_stateMachine->calculateState(StateMachine::Action::ProjectOpened);
            }
        } catch (...) {
            m_stateMachine->calculateState(StateMachine::Action::OpeningProjectFailed);
        }
        break;
    case StateMachine::State::Save:
        m_editorService->save();
        m_stateMachine->calculateState(StateMachine::Action::ProjectSaved);
        break;
    case StateMachine::State::ShowRecentFilesDialog:
        m_applicationService->requestRecentFilesDialog();
        break;
    case StateMachine::State::ShowMidiImportDialog:
        m_applicationService->requestMidiImportDialog();
        break;
    case StateMachine::State::ShowUnsavedChangesDialog:
        m_applicationService->requestUnsavedChangesDialog();
        break;
    case StateMachine::State::ShowOpenDialog:
        m_applicationService->requestOpenDialog();
        break;
    case StateMachine::State::ShowSaveAsDialog:
        m_applicationService->requestSaveAsDialog();
        break;
    case StateMachine::State::ShowSaveAsTemplateDialog:
        m_applicationService->requestSaveAsTemplateDialog();
        break;
    default:
        break;
    }
}

Application::~Application()
{
    if (m_audioService) {
        m_audioService->stopPlayback();
        m_audioService->stopRecording(0);
    }
    if (m_jackService) {
        m_jackService->deinitialize();
    }
    juzzlin::SimpleLogger::flush();
}

} // namespace noteahead
