# Without their own tests: they read the same BUILD_TESTS, and with testing enabled before src/ is
# read, their suites would join ours without ever being built.
set(NOTEAHEAD_BUILD_TESTS ${BUILD_TESTS})
set(BUILD_TESTS OFF)
add_subdirectory(contrib/SimpleLogger EXCLUDE_FROM_ALL)
add_subdirectory(contrib/Argengine EXCLUDE_FROM_ALL)
set(BUILD_TESTS ${NOTEAHEAD_BUILD_TESTS})

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(NOTEAHEAD_SRC_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

# Translation files in src/translations (without .ts). Must stay in sync with
# Constants::Language::supportedLanguages(): a language listed there without a catalogue here
# leaves the selector offering a language that silently does nothing. language_service_test
# asserts the two agree.
set(TS noteahead_de noteahead_es noteahead_fi noteahead_fr noteahead_it noteahead_nl noteahead_pl noteahead_pt_BR noteahead_zh_CN)
set(TS_FILES)
foreach(TS_FILE ${TS})
    list(APPEND TS_FILES ${NOTEAHEAD_SRC_ROOT}/translations/${TS_FILE}.ts)
endforeach()

# lupdate scans whole directories rather than a source list: the QML files, where nearly all of the
# strings are, appear in no C++ source variable, and the C++ sources themselves are declared in the
# per-directory CMakeLists rather than in one list this file could reuse. Naming the six source
# directories also keeps contrib/ and unit_tests/ out of the catalogues. A plugin's own unit_tests/
# is scanned with it, which is harmless as long as tests hold no translated strings.
set(LUPDATE_SOURCES
    ${NOTEAHEAD_SRC_ROOT}/application
    ${NOTEAHEAD_SRC_ROOT}/common
    ${NOTEAHEAD_SRC_ROOT}/domain
    ${NOTEAHEAD_SRC_ROOT}/infra
    ${NOTEAHEAD_SRC_ROOT}/plugins
    ${NOTEAHEAD_SRC_ROOT}/view
)

# These are needed only for the IDE
set(HEADER_FILES
  application/application.hpp
)

set(SOURCE_FILES
  application/application.cpp
  main.cpp
)

qt_add_executable(${BINARY_NAME} ${HEADER_FILES} ${SOURCE_FILES})

set(URI ${BINARY_NAME})
set(QML_BASE_DIR view/qml)
if(QT_VERSION_MAJOR EQUAL 6 AND QT_VERSION_MINOR GREATER_EQUAL 5)
  set(QML_ROOT_DIR "qrc:/qt/qml/${URI}/${QML_BASE_DIR}")
else()
  set(QML_ROOT_DIR "qrc:/${URI}/${QML_BASE_DIR}")
endif()
set(MAIN Main.qml)
set(QML_SOURCE_FILES
    ${QML_BASE_DIR}/${MAIN}
    ${QML_BASE_DIR}/BottomBar.qml
    ${QML_BASE_DIR}/Components/AppButton.qml
    ${QML_BASE_DIR}/Components/AppTabBar.qml
    ${QML_BASE_DIR}/Components/AppTabButton.qml
    ${QML_BASE_DIR}/Components/AudioInputDeviceSelector.qml
    ${QML_BASE_DIR}/Components/AutoGainSwitch.qml
    ${QML_BASE_DIR}/Components/AutomationCurveView.qml
    ${QML_BASE_DIR}/Components/AutomationRowHeading.qml
    ${QML_BASE_DIR}/Components/ClipLed.qml
    ${QML_BASE_DIR}/Components/ColumnsPopup.qml
    ${QML_BASE_DIR}/Components/ComboBoxColumn.qml
    ${QML_BASE_DIR}/Components/DateField.qml
    ${QML_BASE_DIR}/Components/DeviceMenuButton.qml
    ${QML_BASE_DIR}/Components/DrumPad.qml
    ${QML_BASE_DIR}/Components/EffectDialogLauncher.qml
    ${QML_BASE_DIR}/Components/EffectEnabledCheckBox.qml
    ${QML_BASE_DIR}/Components/EffectParameterKnob.qml
    ${QML_BASE_DIR}/Components/EffectPresetRow.qml
    ${QML_BASE_DIR}/Components/EffectRackListView.qml
    ${QML_BASE_DIR}/Components/EffectSendsView.qml
    ${QML_BASE_DIR}/Components/EqCurveView.qml
    ${QML_BASE_DIR}/Components/FilterKnob.qml
    ${QML_BASE_DIR}/Components/Knob.qml
    ${QML_BASE_DIR}/Components/LayoutSeparator.qml
    ${QML_BASE_DIR}/Components/LfoLed.qml
    ${QML_BASE_DIR}/Components/LevelMeterBar.qml
    ${QML_BASE_DIR}/Components/LoudnessReadout.qml
    ${QML_BASE_DIR}/Components/MakeupMatch.qml
    ${QML_BASE_DIR}/Components/FittedMenu.qml
    ${QML_BASE_DIR}/Components/MenuItemDelegate.qml
    ${QML_BASE_DIR}/Components/MidiCcComboBox.qml
    ${QML_BASE_DIR}/Components/NoteTuneSelector.qml
    ${QML_BASE_DIR}/Components/OctaveKnob.qml
    ${QML_BASE_DIR}/Components/Oscilloscope.qml
    ${QML_BASE_DIR}/Components/OutputMeter.qml
    ${QML_BASE_DIR}/Components/OutputMeter_Level.qml
    ${QML_BASE_DIR}/Components/PluginDialogHost.qml
    ${QML_BASE_DIR}/Components/PrecisionSlider.qml
    ${QML_BASE_DIR}/Components/PresetRow.qml
    ${QML_BASE_DIR}/Components/ScreenshotTour.qml
    ${QML_BASE_DIR}/Components/SectionBox.qml
    ${QML_BASE_DIR}/Components/SectionHeading.qml
    ${QML_BASE_DIR}/Components/ShortcutHintAction.qml
    ${QML_BASE_DIR}/Components/SpectrumModeComboBox.qml
    ${QML_BASE_DIR}/Components/StereoBalanceBar.qml
    ${QML_BASE_DIR}/Components/SyncSlider.qml
    ${QML_BASE_DIR}/Components/VerticalLevelMeterBar.qml
    ${QML_BASE_DIR}/Components/VirtualKeyboard.qml
    ${QML_BASE_DIR}/Components/WaveShapeHeading.qml
    ${QML_BASE_DIR}/Components/WaveformMarker.qml
    ${QML_BASE_DIR}/Components/DrumHitPreviewPanel.qml
    ${QML_BASE_DIR}/Components/DrumHitWaveformView.qml
    ${QML_BASE_DIR}/Components/WaveformView.qml
    ${QML_BASE_DIR}/Constants.qml
    ${QML_BASE_DIR}/Dialogs/AboutDialog.qml
    ${QML_BASE_DIR}/Dialogs/AddMidiCcAutomationDialog.qml
    ${QML_BASE_DIR}/Dialogs/AddMidiCcSettingDialog.qml
    ${QML_BASE_DIR}/Dialogs/AddParameterAutomationDialog.qml
    ${QML_BASE_DIR}/Dialogs/AddPitchBendAutomationDialog.qml
    ${QML_BASE_DIR}/Dialogs/AnimatedDialog.qml
    ${QML_BASE_DIR}/Dialogs/AudioOverviewDialog.qml
    ${QML_BASE_DIR}/Dialogs/AutomationCurveDialog.qml
    ${QML_BASE_DIR}/Dialogs/AutomationTargetDelegate.qml
    ${QML_BASE_DIR}/Dialogs/DbtpMeterDialog.qml
    ${QML_BASE_DIR}/Dialogs/LufsMeterDialog.qml
    ${QML_BASE_DIR}/Dialogs/LoudnessReportDialog.qml
    ${QML_BASE_DIR}/Dialogs/AudioAnalysisDialog.qml
    ${QML_BASE_DIR}/Dialogs/AudioAnalysisDialog_Side.qml
    ${QML_BASE_DIR}/Dialogs/AudioClipImportDialog.qml
    ${QML_BASE_DIR}/Dialogs/AudioClipLevelDialog.qml
    ${QML_BASE_DIR}/Dialogs/AudioClipNudgeDialog.qml
    ${QML_BASE_DIR}/Dialogs/AudioRenderDialog.qml
    ${QML_BASE_DIR}/Dialogs/ColumnSettingsDialog.qml
    ${QML_BASE_DIR}/Dialogs/ColumnSettingsDialog_InstrumentSettings.qml
    ${QML_BASE_DIR}/Dialogs/ColumnSettingsDialog_MidiEffects.qml
    ${QML_BASE_DIR}/Dialogs/ColumnSettingsDialog_TimingSettings.qml
    ${QML_BASE_DIR}/Dialogs/ColumnSplitDialog.qml
    ${QML_BASE_DIR}/Dialogs/CommitVersionDialog.qml
    ${QML_BASE_DIR}/Dialogs/ConfirmationDialog.qml
    ${QML_BASE_DIR}/Dialogs/CopyAutomationDialog.qml
    ${QML_BASE_DIR}/Dialogs/CopyDeviceDialog.qml
    ${QML_BASE_DIR}/Dialogs/CopyEffectDialog.qml
    ${QML_BASE_DIR}/Dialogs/CopyEffectRackDialog.qml
    ${QML_BASE_DIR}/Dialogs/CopyPadDialog.qml
    ${QML_BASE_DIR}/Dialogs/DelayCalculatorDialog.qml
    ${QML_BASE_DIR}/Dialogs/DeleteUnusedPatternsDialog.qml
    ${QML_BASE_DIR}/Dialogs/DeviceGalleryDialog.qml
    ${QML_BASE_DIR}/Dialogs/DeviceInsertEffectsDialog.qml
    ${QML_BASE_DIR}/Dialogs/DeviceRackDialog.qml
    ${QML_BASE_DIR}/Dialogs/DeviceSettingsDialog.qml
    ${QML_BASE_DIR}/Dialogs/DrumPadDialog_AmpEg.qml
    ${QML_BASE_DIR}/Dialogs/DrumPadDialog_WaveformView.qml
    ${QML_BASE_DIR}/Dialogs/EditMidiCcAutomationsDelegate.qml
    ${QML_BASE_DIR}/Dialogs/EditMidiCcAutomationsDialog.qml
    ${QML_BASE_DIR}/Dialogs/EditParameterAutomationsDelegate.qml
    ${QML_BASE_DIR}/Dialogs/EditParameterAutomationsDialog.qml
    ${QML_BASE_DIR}/Dialogs/EditPitchBendAutomationsDelegate.qml
    ${QML_BASE_DIR}/Dialogs/EditPitchBendAutomationsDialog.qml
    ${QML_BASE_DIR}/Dialogs/EffectDialog.qml
    ${QML_BASE_DIR}/Dialogs/EffectsGalleryDialog.qml
    ${QML_BASE_DIR}/Dialogs/ErrorDialog.qml
    ${QML_BASE_DIR}/Dialogs/EventSelectionDialog.qml
    ${QML_BASE_DIR}/Dialogs/GainConverterDialog.qml
    ${QML_BASE_DIR}/Dialogs/IntegerInputDialog.qml
    ${QML_BASE_DIR}/Dialogs/InterpolationCurveComboBox.qml
    ${QML_BASE_DIR}/Dialogs/InterpolationDialog.qml
    ${QML_BASE_DIR}/Dialogs/ManualDialog.qml
    ${QML_BASE_DIR}/Dialogs/MasterEffectsDialog.qml
    ${QML_BASE_DIR}/Dialogs/MidiCcAutomationModel.qml
    ${QML_BASE_DIR}/Dialogs/MidiCcSelector.qml
    ${QML_BASE_DIR}/Dialogs/MidiExportDialog.qml
    ${QML_BASE_DIR}/Dialogs/MidiImportDialog.qml
    ${QML_BASE_DIR}/Dialogs/MixerDialog.qml
    ${QML_BASE_DIR}/Dialogs/MixingOverviewDialog.qml
    ${QML_BASE_DIR}/Dialogs/ModulationGroupBox.qml
    ${QML_BASE_DIR}/Dialogs/ModulationTargetPicker.qml
    ${QML_BASE_DIR}/Dialogs/NoteFrequencyDialog.qml
    ${QML_BASE_DIR}/Dialogs/PresetNameDialog.qml
    ${QML_BASE_DIR}/Dialogs/StereoFieldMeterDialog.qml
    ${QML_BASE_DIR}/Dialogs/ParameterAutomationModel.qml
    ${QML_BASE_DIR}/Dialogs/ParameterAutomationTargets.js
    ${QML_BASE_DIR}/Dialogs/PitchBendAutomationModel.qml
    ${QML_BASE_DIR}/Dialogs/RecordingFilesDialog.qml
    ${QML_BASE_DIR}/Dialogs/RecordAudioDialog.qml
    ${QML_BASE_DIR}/Dialogs/RecordingLatencyDialog.qml
    ${QML_BASE_DIR}/Dialogs/RecentFilesDialog.qml
    ${QML_BASE_DIR}/Dialogs/RenderProgressDialog.qml
    ${QML_BASE_DIR}/Dialogs/RtaDialog.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog_AudioSettings.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog_EditorSettings.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog_GeneralSettings.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog_MidiSettings.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog_MixingSettings.qml
    ${QML_BASE_DIR}/Dialogs/SettingsDialog_ThemeSettings.qml
    ${QML_BASE_DIR}/Dialogs/ShortcutsDialog.qml
    ${QML_BASE_DIR}/Dialogs/SideChainTargetDelegate.qml
    ${QML_BASE_DIR}/Dialogs/SongMetadataDialog.qml
    ${QML_BASE_DIR}/Dialogs/SongNotesDialog.qml
    ${QML_BASE_DIR}/Dialogs/SongOverviewDialog.qml
    ${QML_BASE_DIR}/Dialogs/VersionHistoryDialog.qml
    ${QML_BASE_DIR}/Dialogs/SongSettingsDialog.qml
    ${QML_BASE_DIR}/Dialogs/StringInputDialog.qml
    ${QML_BASE_DIR}/Dialogs/TrackSettingsDialog.qml
    ${QML_BASE_DIR}/Dialogs/TrackSettingsDialog_InstrumentSettings.qml
    ${QML_BASE_DIR}/Dialogs/TrackSettingsDialog_MidiCcSettings.qml
    ${QML_BASE_DIR}/Dialogs/TrackSettingsDialog_MidiEffects.qml
    ${QML_BASE_DIR}/Dialogs/TrackSettingsDialog_TimingSettings.qml
    ${QML_BASE_DIR}/Dialogs/UnsavedChangesDialog.qml
    ${QML_BASE_DIR}/Dialogs/WhatsNewDialog.qml
    ${QML_BASE_DIR}/Editor/AudioClipMenu.qml
    ${QML_BASE_DIR}/Editor/AudioWaveView.qml
    ${QML_BASE_DIR}/Editor/InputLevelView.qml
    ${QML_BASE_DIR}/Editor/AutomationCurveMenu.qml
    ${QML_BASE_DIR}/Editor/CountInOverlay.qml
    ${QML_BASE_DIR}/Editor/DeviceContextMenu.qml
    ${QML_BASE_DIR}/Editor/EditorView.qml
    ${QML_BASE_DIR}/Editor/KeyboardHandler.qml
    ${QML_BASE_DIR}/Editor/LineNumberColumn.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu_Column.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu_Line.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu_Pattern.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu_Selection.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu_Song.qml
    ${QML_BASE_DIR}/Editor/MainContextMenu_Track.qml
    ${QML_BASE_DIR}/Editor/MouseHandler.qml
    ${QML_BASE_DIR}/Editor/MuteSoloButtons.qml
    ${QML_BASE_DIR}/Editor/NoteColumn.qml
    ${QML_BASE_DIR}/Editor/NoteColumnHeader.qml
    ${QML_BASE_DIR}/Editor/NoteColumn_LineContainer.qml
    ${QML_BASE_DIR}/Editor/Pattern.qml
    ${QML_BASE_DIR}/Editor/PositionBar.qml
    ${QML_BASE_DIR}/Editor/SongView.qml
    ${QML_BASE_DIR}/Editor/ThemedProgressBar.qml
    ${QML_BASE_DIR}/Editor/Track.qml
    ${QML_BASE_DIR}/Editor/TrackHeader.qml
    ${QML_BASE_DIR}/Editor/TrackHeader_ColumnButtons.qml
    ${QML_BASE_DIR}/Editor/VelocityScale.qml
    ${QML_BASE_DIR}/Editor/VolumeMeter.qml
    ${QML_BASE_DIR}/Editor/VolumeMeter_GradientBar.qml
    ${QML_BASE_DIR}/Editor/VolumeMeter_StackedLines.qml
    ${QML_BASE_DIR}/MainMenu/LanguageMenu.qml
    ${QML_BASE_DIR}/MainMenu/LanguageSelector.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu_Edit.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu_File.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu_Help.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu_Song.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu_Tools.qml
    ${QML_BASE_DIR}/MainMenu/MainMenu_View.qml
    ${QML_BASE_DIR}/MainMenu/SessionTimerLabel.qml
    ${QML_BASE_DIR}/MainMenu/UpdateNotice.qml
    ${QML_BASE_DIR}/NoteVisualizer.qml
    ${QML_BASE_DIR}/Panel/LevelMeterPanelElement.qml
    ${QML_BASE_DIR}/Panel/MasterStereoMeterPanelElement.qml
    ${QML_BASE_DIR}/Panel/PanelElement.qml
    ${QML_BASE_DIR}/Panel/PerformancePanel.qml
    ${QML_BASE_DIR}/Panel/RtaPanelElement.qml
    ${QML_BASE_DIR}/Panel/StereoFieldPanelElement.qml
    ${QML_BASE_DIR}/Panel/XyPadPanelElement.qml
    ${QML_BASE_DIR}/Theme.qml
    ${QML_BASE_DIR}/ToolBar/EditorControls.qml
    ${QML_BASE_DIR}/ToolBar/MainToolBar.qml
    ${QML_BASE_DIR}/ToolBar/PlayerButtons/LoopButton.qml
    ${QML_BASE_DIR}/ToolBar/PlayerButtons/PlayButton.qml
    ${QML_BASE_DIR}/ToolBar/PlayerButtons/RecordButton.qml
    ${QML_BASE_DIR}/ToolBar/PlayerButtons/PrevButton.qml
    ${QML_BASE_DIR}/ToolBar/PlayerButtons/StopButton.qml
    ${QML_BASE_DIR}/ToolBar/PlayerControls.qml
    ${QML_BASE_DIR}/ToolBar/Separator.qml
    ${QML_BASE_DIR}/ToolBar/ToolBarButtonBase.qml
    ${QML_BASE_DIR}/UiService.qml
)

# pragma Singleton in the QML file is not enough on its own: without this property the type is
# registered as an ordinary component, and every call on it fails at runtime with "is not a
# function". UiService and Constants predate this and are declared the same way for consistency.
set_source_files_properties(
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

set(HTML_SOURCE_FILES ${QML_BASE_DIR}/Manual.html)

# The CHANGELOG lives at the repo root, so it needs an explicit alias: Qt would otherwise derive the
# resource path from where the file sits relative to the QML module.
set(CHANGELOG_FILE ${CMAKE_SOURCE_DIR}/CHANGELOG)
set_source_files_properties(${CHANGELOG_FILE} PROPERTIES QT_RESOURCE_ALIAS CHANGELOG)

# The example song, embedded so that it is always available from the File menu. Aliased for the
# same reason as the CHANGELOG: it is opened from C++ by absolute resource path.
set(EXAMPLE_SONG_FILE ${CMAKE_SOURCE_DIR}/examples/songs/Example.nahd)
set_source_files_properties(${EXAMPLE_SONG_FILE} PROPERTIES QT_RESOURCE_ALIAS examples/Example.nahd)

# The song templates, embedded and opened the same way as the example song
set(TEMPLATE_EDM_FILE ${CMAKE_SOURCE_DIR}/templates/Template-EDM.nahd)
set_source_files_properties(${TEMPLATE_EDM_FILE} PROPERTIES QT_RESOURCE_ALIAS templates/Template-EDM.nahd)

set(PNG_SOURCE_FILES
    ${QML_BASE_DIR}/Graphics/add_box.png
    ${QML_BASE_DIR}/Graphics/alert.png
    ${QML_BASE_DIR}/Graphics/del_box.png
    ${QML_BASE_DIR}/Graphics/delete.png
    ${QML_BASE_DIR}/Graphics/icon.png
    ${QML_BASE_DIR}/Graphics/mute.png
    ${QML_BASE_DIR}/Graphics/piano.png
    ${QML_BASE_DIR}/Graphics/play.png
    ${QML_BASE_DIR}/Graphics/prev.png
    ${QML_BASE_DIR}/Graphics/record.png
    ${QML_BASE_DIR}/Graphics/replay.png
    ${QML_BASE_DIR}/Graphics/settings.png
    ${QML_BASE_DIR}/Graphics/solo.png
    ${QML_BASE_DIR}/Graphics/stop.png
)

# A plain script rather than a library, so that it sees the context properties of the documents
# importing it. Left out of the qmldir, or every document in the module would evaluate it too.
set_source_files_properties(${QML_BASE_DIR}/Dialogs/ParameterAutomationTargets.js PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE)

# NO_IMPORT_SCAN: Qt runs qmlimportscanner at finalization to statically link the QML plugins an
# application imports. That is only meaningful against a static Qt. Against the shared Qt every
# distribution ships, the plugins are dlopened at runtime out of the qml/ directory and nothing is
# ever linked -- and since Qt 6.8 defaults QT_SKIP_AUTO_PLUGIN_INCLUSION to ON, the Qt6::<name>plugin
# targets the scan looks for are not even created, so it warns once per QML module we import. Skipping
# the scan drops the warnings and the scanner run with it.
qt_add_qml_module(${BINARY_NAME}
    VERSION 1.0
    URI ${URI}
    NO_IMPORT_SCAN
    QML_FILES ${QML_SOURCE_FILES}
    RESOURCES ${PNG_SOURCE_FILES} ${HTML_SOURCE_FILES}
)

set(ApplicationLibName "ApplicationLib")
set(CommonLibName "CommonLib")
set(DomainLibName "DomainLib")
set(InfraLibName "InfraLib")
set(ViewLibName "ViewLib")

add_subdirectory(application)
add_subdirectory(common)
add_subdirectory(domain)
add_subdirectory(infra)
add_subdirectory(view)
# Last, as each plugin adds itself to the libraries and the QML module above
add_subdirectory(plugins)

# The plugins' dialogs join the QML module here, in the directory that defines it, rather than in
# their own folders. qmlcachegen's custom commands are made in the directory that adds the files,
# and Ninja only gets a rule for a generated source from a target in that same directory: Qt 6.4
# (Ubuntu 24.04) makes one command per file, so added from a plugin folder the cached .cpp files
# were never generated and the build failed on them. The resource alias is set here too, as source
# file properties belong to the directory they are set in.
get_property(PLUGIN_QML_FILES GLOBAL PROPERTY NOTEAHEAD_PLUGIN_QML_FILES)
foreach(QML_FILE ${PLUGIN_QML_FILES})
    get_filename_component(QML_FILE_NAME ${QML_FILE} NAME)
    set_source_files_properties(${QML_FILE} PROPERTIES QT_RESOURCE_ALIAS view/qml/Dialogs/${QML_FILE_NAME})
endforeach()
qt_target_qml_sources(${BINARY_NAME} QML_FILES ${PLUGIN_QML_FILES})

# Not a QML module resource, deliberately. The QML module's resource prefix is Qt's to choose and it
# has changed under us: everything in it sat at :/${URI}/... up to Qt 6.4 and at :/qt/qml/${URI}/...
# from 6.5 on. The QML files and the graphics do not care, because QML addresses them relatively,
# but the CHANGELOG is opened from C++ by absolute path and so broke on whichever Qt the path was
# not written for. Giving it its own resource with a prefix we choose puts it at :/CHANGELOG on
# every version.
#
# It lives in a dedicated AppResources OBJECT target linked only by ${BINARY_NAME} and tests that
# read embedded resources, so editing CHANGELOG or translations never relinks unrelated tests.
add_library(AppResources OBJECT)
target_link_libraries(AppResources PRIVATE Qt6::Core)

qt_add_resources(AppResources "changelog"
    PREFIX "/"
    FILES ${CHANGELOG_FILE}
)

# Same reasoning as the CHANGELOG above: a prefix we choose, hanging off AppResources.
qt_add_resources(AppResources "examples"
    PREFIX "/"
    FILES ${EXAMPLE_SONG_FILE}
)

qt_add_resources(AppResources "templates"
    PREFIX "/"
    FILES ${TEMPLATE_EDM_FILE}
)

# Compile the catalogues and embed them, so that a language is never missing at runtime because of
# how the application was installed. LanguageService loads them from :/translations/.
#
# Only lrelease runs here. lupdate is deliberately not part of any build: regenerating the .ts files
# is a decision, not a side effect of compiling, and the 'update_translations' target below is how
# it is made.
qt_add_translation(QM_FILES ${TS_FILES})
foreach(QM_FILE ${QM_FILES})
    get_filename_component(QM_FILE_NAME ${QM_FILE} NAME)
    set_source_files_properties(${QM_FILE} PROPERTIES QT_RESOURCE_ALIAS translations/${QM_FILE_NAME})
endforeach()
qt_add_resources(AppResources "translations"
    PREFIX "/"
    FILES ${QM_FILES}
)

# Specify the path to lupdate executable.
#
# The hint matters: a bare find_program picks whatever 'lupdate' is on PATH, and on a system with
# qtchooser that is Qt 5's, whose QML parser silently drops hundreds of strings from files it cannot
# parse. The Qt 6 tools are also not on PATH at all in the build images. Taking the directory from
# the imported target pins both cases to the Qt 6 binary this project is built against.
set(LUPDATE_COMMAND "lupdate")
get_target_property(LUPDATE_QT_LOCATION Qt6::lupdate IMPORTED_LOCATION)
get_filename_component(LUPDATE_QT_DIR "${LUPDATE_QT_LOCATION}" DIRECTORY)
find_program(LUPDATE_EXECUTABLE ${LUPDATE_COMMAND} HINTS ${LUPDATE_QT_DIR})
if(NOT LUPDATE_EXECUTABLE)
    message(WARNING "${LUPDATE_COMMAND} not found. The 'update_translations' target will not be available.")
else()
    add_custom_target(update_translations)
    foreach(TS_FILE ${TS_FILES})
        get_filename_component(TS_FILE_NAME ${TS_FILE} NAME)
        add_custom_command(
            TARGET update_translations POST_BUILD
            COMMAND ${LUPDATE_EXECUTABLE} -locations none -no-ui-lines -no-obsolete
            ARGS ${LUPDATE_SOURCES} -ts ${TS_FILE}
            COMMENT "Updating translation source ${TS_FILE_NAME}"
        )
    endforeach()
endif()

target_include_directories(${BINARY_NAME} PRIVATE contrib/SimpleLogger/src)
target_include_directories(${BINARY_NAME} PRIVATE contrib/Argengine/src)

target_compile_definitions(${BINARY_NAME} PRIVATE
    QML_ROOT_DIR="${QML_ROOT_DIR}"
    QML_ENTRY_POINT="${MAIN}"
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:QT_QML_DEBUG>
)

if(ENABLE_MIDI_DEBUG)
  target_compile_definitions(${BINARY_NAME} PRIVATE ENABLE_MIDI_DEBUG)
endif()

target_link_libraries(${BINARY_NAME} PRIVATE
    Qt6::Core
    Qt6::Quick
    AppResources
    ${ViewLibName}
    $<LINK_GROUP:RESCAN,${ApplicationLibName},${InfraLibName},${DomainLibName}>
    ${CommonLibName}
    SimpleLogger_static
    Argengine_static
)


include(${CMAKE_SOURCE_DIR}/cmake/DebianPackagingDefaultQt.cmake)

include(CPack)

include(Style.cmake)
