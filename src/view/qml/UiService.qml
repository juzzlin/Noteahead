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

pragma Singleton
import QtQuick 2.15

QtObject {
    signal aboutDialogRequested
    signal audioAnalysisDialogRequested
    signal activeOctaveChanged(int activeOctave)
    signal columnAddMidiCcAutomationDialogRequested
    signal addParameterAutomationDialogRequested
    signal columnAddParameterAutomationDialogRequested
    signal columnAddPitchBendAutomationDialogRequested
    signal columnSettingsDialogRequested(int trackIndex, int columnIndex)
    signal columnSplitDialogRequested(int trackIndex, int columnIndex)
    signal columnVelocityInterpolationDialogRequested
    signal columnVelocityScaleDialogRequested(int trackIndex, int columnIndex)
    signal contextMenuRequested(int globalX, int globalY)
    signal audioClipImportDialogRequested(url fileUrl, string text)
    signal audioClipImportRequested
    signal audioClipLevelDialogRequested(int trackIndex, int columnIndex, int audioClipId)
    signal audioClipNudgeDialogRequested(int trackIndex, int columnIndex, int audioClipId)
    signal recordingFilesDialogRequested
    signal recordAudioDialogRequested
    signal recordingLatencyDialogRequested
    signal audioClipMenuRequested(int trackIndex, int columnIndex, int audioClipId, int globalX, int globalY)
    signal automationCurveMenuRequested(int kind, int automationId, int globalX, int globalY)
    signal languageMenuRequested(int globalX, int globalY)
    signal delayCalculatorDialogRequested
    signal deleteUnusedPatternsConfirmed
    signal deleteUnusedPatternsRequested
    signal deviceDialogRequested(string deviceName)
    signal deviceGalleryDialogRequested(int slotIndex)
    signal copyAutomationDialogRequested(string kind, int targetRow)
    signal automationCurveDialogRequested(string kind, int targetRow, var setup)
    signal copyDeviceDialogRequested(int slotIndex)
    signal copyEffectDialogRequested(int slotIndex)
    signal copyEffectRackDialogRequested(string targetName)
    signal copyPadDialogRequested(int padIndex)
    signal deviceInsertEffectsDialogRequested(string deviceName)
    signal deviceSubEffectsDialogRequested(string deviceName, int subIndex, string subLabel)
    signal sendChainEffectsDialogRequested(int busIndex, string busLabel)
    signal deviceRackDialogFromTrackSettingsRequested
    signal assignDeviceRequested(int trackIndex)
    signal deviceRackDialogRequested
    signal exportDeviceSettingsRequested(int slotIndex, string deviceName, string deviceTypeName)
    signal importDeviceSettingsRequested(int slotIndex)
    signal exportEffectSettingsRequested(int slotIndex, string effectType)
    signal importEffectSettingsRequested(int slotIndex)
    signal exportEffectRackRequested(string rackName)
    signal importEffectRackRequested
    signal importEffectSettingsConfirmationRequested(int slotIndex, url fileUrl, string currentType, string importedType, bool typeMismatch)
    signal importDeviceSettingsConfirmationRequested(int slotIndex, url fileUrl, string currentTypeName, string importedTypeName, bool typeMismatch)
    signal automationMigrationRequested(int slotIndex, string oldDeviceUuid, string oldDeviceName, string newDeviceName, int matchedAutomations, int unmatchedAutomations, int matchedModulators, int unmatchedModulators)
    signal editMidiCcAutomationsDialogByColumnRequested
    signal editMidiCcAutomationsDialogByLineRequested
    signal editAutomationDialogByIdRequested(int kind, int automationId)
    signal editMidiCcAutomationsDialogByPatternRequested
    signal editMidiCcAutomationsDialogBySelectionRequested
    signal editMidiCcAutomationsDialogByTrackRequested
    signal editMidiCcAutomationsDialogRequested
    signal editParameterAutomationsDialogByColumnRequested
    signal editParameterAutomationsDialogByLineRequested
    signal editParameterAutomationsDialogByPatternRequested
    signal editParameterAutomationsDialogBySelectionRequested
    signal editParameterAutomationsDialogByTrackRequested
    signal editParameterAutomationsDialogRequested
    signal editPitchBendAutomationsDialogByColumnRequested
    signal editPitchBendAutomationsDialogByLineRequested
    signal editPitchBendAutomationsDialogByPatternRequested
    signal editPitchBendAutomationsDialogBySelectionRequested
    signal editPitchBendAutomationsDialogByTrackRequested
    signal editPitchBendAutomationsDialogRequested
    signal deviceSettingsDialogRequested(string deviceName)
    signal effectSendsDialogRequested(string deviceName)
    signal effectsGalleryDialogRequested(int slotIndex)
    signal eventSelectionDialogRequested
    signal focusOnEditorViewRequested
    signal gainConverterDialogRequested
    signal lineAddMidiCcAutomationDialogRequested
    signal lineAddParameterAutomationDialogRequested
    signal lineAddPitchBendAutomationDialogRequested
    signal lineDelayDialogRequested
    signal manualDialogRequested
    signal mixerDialogRequested
    signal noteFrequencyDialogRequested
    signal presetNameRequested(var controller, string currentName)
    signal presetDeleteConfirmationRequested(var controller, string presetName)
    signal recentFilesDialogRequested
    signal renderProgressDialogRequested
    signal selectionAddMidiCcAutomationDialogRequested
    signal selectionAddParameterAutomationDialogRequested
    signal trackAddParameterAutomationDialogRequested
    signal selectionAddPitchBendAutomationDialogRequested
    signal selectionVelocityInterpolationDialogRequested
    signal settingsDialogRequested
    signal songMetadataDialogRequested
    signal songNotesDialogRequested
    signal audioOverviewDialogRequested
    signal mixingOverviewDialogRequested
    signal songOverviewDialogRequested
    signal commitVersionDialogRequested
    signal versionHistoryDialogRequested
    signal songSettingsDialogRequested
    signal shortcutsDialogRequested
    signal whatsNewDialogRequested
    signal trackSettingsDialogRequested(int trackIndex)
    signal trackVelocityInterpolationDialogRequested
    signal trackVelocityScaleDialogRequested(int trackIndex)
    signal columnPanInterpolationDialogRequested
    signal selectionPanInterpolationDialogRequested
    signal trackPanInterpolationDialogRequested
    property int _activeOctave: keyboardService.activeOctave
    on_ActiveOctaveChanged: activeOctaveChanged(_activeOctave)
    readonly property string _tag: "UiService"
    function activeOctave(): int {
        return _activeOctave;
    }
    function setActiveOctave(octave: int): void {
        keyboardService.activeOctave = octave;
    }
    signal activeStepChanged(int activeStep)
    property int _activeStep: settingsService.step()
    function activeStep(): int {
        return _activeStep;
    }
    function setActiveStep(step): void {
        if (_activeStep !== step) {
            _activeStep = step;
            settingsService.setStep(step);
            activeStepChanged(_activeStep);
        }
    }
    signal activeVelocityChanged(int activeVelocity)
    property int _activeVelocity: settingsService.velocity()

    Component.onCompleted: {
        applicationService.deviceRackDialogRequested.connect(deviceRackDialogRequested);
    }

    function activeVelocity(): int {
        return _activeVelocity;
    }
    function setActiveVelocity(velocity): void {
        if (_activeVelocity !== velocity) {
            _activeVelocity = velocity;
            settingsService.setVelocity(velocity);
            activeVelocityChanged(_activeVelocity);
        }
    }
    function isPlaying(): bool {
        return playerService.isPlaying;
    }
    function togglePlay(): void {
        if (!isPlaying()) {
            requestPlay();
        } else {
            requestStop();
        }
    }
    function requestPlay(): bool {
        uiLogger.debug(_tag, "Requesting play");
        return playerService.playWithCountIn();
    }
    function requestStop(): void {
        uiLogger.debug(_tag, "Requesting stop");
        playerService.stop();
    }
    function setIsLooping(isLooping): void {
        uiLogger.debug(_tag, `Setting pattern looping: ${isLooping}`);
        playerService.setIsLooping(isLooping);
    }
    function jumpToSongPosition(index: int): void {
        if (isPlaying()) {
            requestStop();
            editorService.setSongPosition(index);
            playerService.play(); // The song is under way, so no count-in
        } else {
            editorService.setSongPosition(index);
        }
    }
    function requestAboutDialog(): void {
        aboutDialogRequested();
    }
    function requestAudioAnalysisDialog(): void {
        audioAnalysisDialogRequested();
    }
    function requestManualDialog(): void {
        manualDialogRequested();
    }
    function requestMixerDialog(): void {
        mixerDialogRequested();
    }
    function requestShortcutsDialog(): void {
        shortcutsDialogRequested();
    }
    function requestWhatsNewDialog(): void {
        whatsNewDialogRequested();
    }
    function requestDelayCalculatorDialog(): void {
        delayCalculatorDialogRequested();
    }
    function requestEventSelectionDialog(): void {
        eventSelectionDialogRequested();
    }
    function requestEffectsGalleryDialog(slotIndex: int): void {
        effectsGalleryDialogRequested(slotIndex);
    }
    function requestDeviceGalleryDialog(slotIndex: int): void {
        deviceGalleryDialogRequested(slotIndex);
    }
    function requestCopyDeviceDialog(slotIndex: int): void {
        copyDeviceDialogRequested(slotIndex);
    }
    function requestCopyEffectDialog(slotIndex: int): void {
        copyEffectDialogRequested(slotIndex);
    }
    function requestCopyEffectRackDialog(targetName: string): void {
        copyEffectRackDialogRequested(targetName);
    }
    function requestCopyPadDialog(padIndex: int): void {
        copyPadDialogRequested(padIndex);
    }
    function requestGainConverterDialog(): void {
        gainConverterDialogRequested();
    }
    function requestNoteFrequencyDialog(): void {
        noteFrequencyDialogRequested();
    }
    function requestRecentFilesDialog(): void {
        recentFilesDialogRequested();
    }
    function requestRenderProgressDialog(): void {
        renderProgressDialogRequested();
    }
    function requestDeviceRackDialog(): void {
        deviceRackDialogRequested();
    }
    function requestDeviceRackDialogFromTrackSettings(): void {
        deviceRackDialogFromTrackSettingsRequested();
    }
    //! The Track Settings flow for a track whose settings are not open: the rack, and a device added
    //! there offered as the track's port straight away.
    function requestAssignDevice(trackIndex: int): void {
        assignDeviceRequested(trackIndex);
    }
    //! Asks for the name a preset is to be saved under. The controller travels with the request so
    //! that one dialog serves every device without knowing anything about which one it is serving.
    function requestPresetName(controller, currentName: string): void {
        presetNameRequested(controller, currentName);
    }
    function requestPresetDeleteConfirmation(controller, presetName: string): void {
        presetDeleteConfirmationRequested(controller, presetName);
    }
    function requestExportDeviceSettings(slotIndex: int, deviceName: string, deviceTypeName: string): void {
        exportDeviceSettingsRequested(slotIndex, deviceName, deviceTypeName);
    }
    function requestImportDeviceSettings(slotIndex: int): void {
        importDeviceSettingsRequested(slotIndex);
    }
    function requestExportEffectSettings(slotIndex: int, effectType: string): void {
        exportEffectSettingsRequested(slotIndex, effectType);
    }
    function requestImportEffectSettings(slotIndex: int): void {
        importEffectSettingsRequested(slotIndex);
    }
    function requestExportEffectRack(rackName: string): void {
        exportEffectRackRequested(rackName);
    }
    function requestImportEffectRack(): void {
        importEffectRackRequested();
    }
    function requestImportEffectSettingsConfirmation(slotIndex: int, fileUrl: url, currentType: string, importedType: string, typeMismatch: bool): void {
        importEffectSettingsConfirmationRequested(slotIndex, fileUrl, currentType, importedType, typeMismatch);
    }
    function requestImportDeviceSettingsConfirmation(slotIndex: int, fileUrl: url, currentTypeName: string, importedTypeName: string, typeMismatch: bool): void {
        importDeviceSettingsConfirmationRequested(slotIndex, fileUrl, currentTypeName, importedTypeName, typeMismatch);
    }
    function requestAutomationMigration(slotIndex: int, oldDeviceUuid: string, oldDeviceName: string, newDeviceName: string, matchedAutomations: int, unmatchedAutomations: int, matchedModulators: int, unmatchedModulators: int): void {
        automationMigrationRequested(slotIndex, oldDeviceUuid, oldDeviceName, newDeviceName, matchedAutomations, unmatchedAutomations, matchedModulators, unmatchedModulators);
    }
    function requestEffectSendsDialog(deviceName: string): void {
        effectSendsDialogRequested(deviceName);
    }
    function requestDeviceSettingsDialog(deviceName: string): void {
        deviceSettingsDialogRequested(deviceName);
    }
    function requestDeviceInsertEffectsDialog(deviceName: string): void {
        deviceInsertEffectsDialogRequested(deviceName);
    }
    function requestDeviceSubEffectsDialog(deviceName: string, subIndex: int, subLabel: string): void {
        deviceSubEffectsDialogRequested(deviceName, subIndex, subLabel);
    }
    function requestSendChainEffectsDialog(busIndex: int, busLabel: string): void {
        sendChainEffectsDialogRequested(busIndex, busLabel);
    }
    function requestDeviceDialog(deviceName: string): void {
        deviceDialogRequested(deviceName);
    }
    function requestSettingsDialog(): void {
        settingsDialogRequested();
    }
    function requestSongSettingsDialog(): void {
        songSettingsDialogRequested();
    }
    function requestSongMetadataDialog(): void {
        songMetadataDialogRequested();
    }
    function requestSongNotesDialog(): void {
        songNotesDialogRequested();
    }
    function requestAudioOverviewDialog(): void {
        audioOverviewDialogRequested();
    }
    function requestMixingOverviewDialog(): void {
        mixingOverviewDialogRequested();
    }
    function requestSongOverviewDialog(): void {
        songOverviewDialogRequested();
    }
    function requestCommitVersionDialog(): void {
        commitVersionDialogRequested();
    }
    function requestVersionHistoryDialog(): void {
        versionHistoryDialogRequested();
    }
    function requestColumnSettingsDialog(trackIndex, columnIndex): void {
        columnSettingsDialogRequested(trackIndex, columnIndex);
    }
    function requestColumnSplitDialog(trackIndex, columnIndex): void {
        columnSplitDialogRequested(trackIndex, columnIndex);
    }
    function requestTrackSettingsDialog(trackIndex): void {
        trackSettingsDialogRequested(trackIndex);
    }
    function requestColumnVelocityScaleDialog(trackIndex, columnIndex): void {
        if (!isPlaying()) {
            columnVelocityScaleDialogRequested(trackIndex, columnIndex);
        }
    }
    function requestTrackVelocityScaleDialog(trackIndex): void {
        if (!isPlaying()) {
            trackVelocityScaleDialogRequested(trackIndex);
        }
    }
    function requestColumnVelocityInterpolationDialog(): void {
        if (!isPlaying()) {
            columnVelocityInterpolationDialogRequested();
        }
    }
    function requestTrackVelocityInterpolationDialog(): void {
        if (!isPlaying()) {
            trackVelocityInterpolationDialogRequested();
        }
    }
    function requestColumnPanInterpolationDialog(): void {
        if (!isPlaying()) {
            columnPanInterpolationDialogRequested();
        }
    }
    function requestSelectionPanInterpolationDialog(): void {
        if (!isPlaying()) {
            selectionPanInterpolationDialogRequested();
        }
    }
    function requestTrackPanInterpolationDialog(): void {
        if (!isPlaying()) {
            trackPanInterpolationDialogRequested();
        }
    }
    function requestSelectionVelocityInterpolationDialog(): void {
        if (!isPlaying()) {
            selectionVelocityInterpolationDialogRequested();
        }
    }
    function requestLineDelayDialog(): void {
        lineDelayDialogRequested();
    }
    function requestLineAddMidiCcAutomationDialog(): void {
        if (!isPlaying()) {
            lineAddMidiCcAutomationDialogRequested();
        }
    }
    function requestColumnAddMidiCcAutomationDialog(): void {
        if (!isPlaying()) {
            columnAddMidiCcAutomationDialogRequested();
        }
    }
    function requestSelectionAddMidiCcAutomationDialog(): void {
        if (!isPlaying()) {
            selectionAddMidiCcAutomationDialogRequested();
        }
    }
    // No isPlaying() guard: this opens on top of an automation dialog that is already open, and
    // refusing it there would leave that dialog waiting for a picker that never comes.
    //
    // targetRow is the row of the edit dialog being filled, or -1 for the add form, which has no row
    // of its own until it is accepted.
    //! @p kind is "midiCc", "pitchBend" or "parameter": which automations to list.
    function requestCopyAutomationDialog(kind: string, targetRow: int): void {
        copyAutomationDialogRequested(kind, targetRow);
    }
    // Opens on top of an edit dialog, like the copy dialog above, and for the same reason unguarded.
    //! Draws the curve of row @p targetRow of the @p kind edit dialog. @p setup holds the row's
    //! drawnCurve, line0, line1, value0 and value1, the minValue, maxValue and valueStep its values
    //! keep to, the formatValue function that reads one out, and the title.
    function requestAutomationCurveDialog(kind: string, targetRow: int, setup: var): void {
        automationCurveDialogRequested(kind, targetRow, setup);
    }
    function requestEditMidiCcAutomationsDialog(): void {
        if (!isPlaying()) {
            editMidiCcAutomationsDialogRequested();
        }
    }
    //! The edit dialog of one automation, @p kind being Constants' automationKind*: what clicking
    //! its curve in the editor opens.
    function requestEditAutomationDialogById(kind: int, automationId: int): void {
        if (!isPlaying()) {
            editAutomationDialogByIdRequested(kind, automationId);
        }
    }
    function requestEditMidiCcAutomationsDialogByLine(): void {
        if (!isPlaying()) {
            editMidiCcAutomationsDialogByLineRequested();
        }
    }
    function requestEditMidiCcAutomationsDialogByColumn(): void {
        if (!isPlaying()) {
            editMidiCcAutomationsDialogByColumnRequested();
        }
    }
    function requestEditMidiCcAutomationsDialogByTrack(): void {
        if (!isPlaying()) {
            editMidiCcAutomationsDialogByTrackRequested();
        }
    }
    function requestEditMidiCcAutomationsDialogByPattern(): void {
        if (!isPlaying()) {
            editMidiCcAutomationsDialogByPatternRequested();
        }
    }
    function requestEditMidiCcAutomationsDialogBySelection(): void {
        if (!isPlaying()) {
            editMidiCcAutomationsDialogBySelectionRequested();
        }
    }
    function requestLineAddPitchBendAutomationDialog(): void {
        if (!isPlaying()) {
            lineAddPitchBendAutomationDialogRequested();
        }
    }
    function requestColumnAddPitchBendAutomationDialog(): void {
        if (!isPlaying()) {
            columnAddPitchBendAutomationDialogRequested();
        }
    }
    function requestSelectionAddPitchBendAutomationDialog(): void {
        if (!isPlaying()) {
            selectionAddPitchBendAutomationDialogRequested();
        }
    }
    function requestEditPitchBendAutomationsDialog(): void {
        if (!isPlaying()) {
            editPitchBendAutomationsDialogRequested();
        }
    }
    function requestEditPitchBendAutomationsDialogByLine(): void {
        if (!isPlaying()) {
            editPitchBendAutomationsDialogByLineRequested();
        }
    }
    function requestEditPitchBendAutomationsDialogByColumn(): void {
        if (!isPlaying()) {
            editPitchBendAutomationsDialogByColumnRequested();
        }
    }
    function requestEditPitchBendAutomationsDialogByTrack(): void {
        if (!isPlaying()) {
            editPitchBendAutomationsDialogByTrackRequested();
        }
    }
    function requestEditPitchBendAutomationsDialogByPattern(): void {
        if (!isPlaying()) {
            editPitchBendAutomationsDialogByPatternRequested();
        }
    }
    function requestEditPitchBendAutomationsDialogBySelection(): void {
        if (!isPlaying()) {
            editPitchBendAutomationsDialogBySelectionRequested();
        }
    }
    function requestLineAddParameterAutomationDialog(): void {
        if (!isPlaying()) {
            lineAddParameterAutomationDialogRequested();
        }
    }
    function requestColumnAddParameterAutomationDialog(): void {
        if (!isPlaying()) {
            columnAddParameterAutomationDialogRequested();
        }
    }
    function requestSelectionAddParameterAutomationDialog(): void {
        if (!isPlaying()) {
            selectionAddParameterAutomationDialogRequested();
        }
    }
    function requestEditParameterAutomationsDialog(): void {
        if (!isPlaying()) {
            editParameterAutomationsDialogRequested();
        }
    }
    function requestEditParameterAutomationsDialogByLine(): void {
        if (!isPlaying()) {
            editParameterAutomationsDialogByLineRequested();
        }
    }
    function requestEditParameterAutomationsDialogByColumn(): void {
        if (!isPlaying()) {
            editParameterAutomationsDialogByColumnRequested();
        }
    }
    function requestEditParameterAutomationsDialogByTrack(): void {
        if (!isPlaying()) {
            editParameterAutomationsDialogByTrackRequested();
        }
    }
    function requestEditParameterAutomationsDialogByPattern(): void {
        if (!isPlaying()) {
            editParameterAutomationsDialogByPatternRequested();
        }
    }
    //! Adds over every target in the project rather than the track's own device. See Main.qml.
    function requestAddParameterAutomationDialog(): void {
        if (!isPlaying()) {
            addParameterAutomationDialogRequested();
        }
    }
    function requestTrackAddParameterAutomationDialog(): void {
        if (!isPlaying()) {
            trackAddParameterAutomationDialogRequested();
        }
    }
    function requestEditParameterAutomationsDialogBySelection(): void {
        if (!isPlaying()) {
            editParameterAutomationsDialogBySelectionRequested();
        }
    }
    function requestFocusOnEditorView(): void {
        focusOnEditorViewRequested();
    }
    function requestContextMenu(globalX: int, globalY: int): void {
        contextMenuRequested(globalX, globalY);
    }
    //! What can be done to one automation, @p kind being Constants' automationKind*: what a right
    //! click on its curve in the editor opens.
    function requestAutomationCurveMenu(kind: int, automationId: int, globalX: int, globalY: int): void {
        if (!isPlaying()) {
            automationCurveMenuRequested(kind, automationId, globalX, globalY);
        }
    }
    //! Asks for an audio file to put on the current column, from the cursor on.
    function requestAudioClipImport(): void {
        audioClipImportRequested();
    }
    //! Asks what to do with an audio file that is longer than the rest of the pattern.
    function requestAudioClipImportDialog(fileUrl: url, text: string): void {
        audioClipImportDialogRequested(fileUrl, text);
    }
    //! What can be done to one audio clip: what a right click on it in the editor opens.
    function requestAudioClipMenu(trackIndex: int, columnIndex: int, audioClipId: int, globalX: int, globalY: int): void {
        audioClipMenuRequested(trackIndex, columnIndex, audioClipId, globalX, globalY);
    }
    function requestAudioClipLevelDialog(trackIndex: int, columnIndex: int, audioClipId: int): void {
        audioClipLevelDialogRequested(trackIndex, columnIndex, audioClipId);
    }
    function requestAudioClipNudgeDialog(trackIndex: int, columnIndex: int, audioClipId: int): void {
        audioClipNudgeDialogRequested(trackIndex, columnIndex, audioClipId);
    }
    function requestRecordingFilesDialog(): void {
        if (!isPlaying()) {
            recordingFilesDialogRequested();
        }
    }
    function requestRecordAudioDialog(): void {
        if (!isPlaying()) {
            recordAudioDialogRequested();
        }
    }
    function requestRecordingLatencyDialog(): void {
        recordingLatencyDialogRequested();
    }
    function requestLanguageMenu(globalX: int, globalY: int): void {
        languageMenuRequested(globalX, globalY);
    }
    function rewindSong(): void {
        editorService.resetSongPosition();
        applicationService.applyAllTrackSettings();
    }
    function requestDeleteUnusedPatterns(): void {
        if (!isPlaying()) {
            deleteUnusedPatternsRequested();
        }
    }
    function confirmDeleteUnusedPatterns(): void {
        uiLogger.info("UiService", "Confirming unused pattern deletion");
        deleteUnusedPatternsConfirmed();
    }
    // The height the performance panel takes from the editor. The editor shows fewer lines while it
    // is open rather than squeezing the same lines into less room, which would shrink the text.
    property real performancePanelHeight: 0
    // The lines a row area of the given height shows: Visible Lines over the area the editor has
    // with the panel closed, so a row keeps its height whether or not the panel is open. Never fewer
    // than the cursor line needs to stay in view.
    function visibleLines(rowAreaHeight: real): int {
        const lines = settingsService.visibleLines;
        if (performancePanelHeight <= 0 || rowAreaHeight <= 0) {
            return lines;
        }
        const fewest = Math.min(lines, editorService.positionBarLine() + 2);
        return Math.max(fewest, Math.round(lines * rowAreaHeight / (rowAreaHeight + performancePanelHeight)));
    }
    property int interpolationStartLine: 0
    property int interpolationEndLine: 0
    property int interpolationStartValue: 0
    property int interpolationEndValue: 100
    property bool interpolationUsePercentages: false

    signal quitRequested
    function requestQuit(): void {
        quitRequested();
    }

    // The dialog stack, in opening order. Only the topmost dialog is allowed to stay modal; see
    // AnimatedDialog.qml for why. The array is replaced rather than mutated so that topDialog,
    // which every dialog watches, actually re-evaluates.
    property var _openDialogs: []
    readonly property var topDialog: _openDialogs.length ? _openDialogs[_openDialogs.length - 1] : null
    function pushDialog(dialog: var): void {
        _openDialogs = _openDialogs.concat([dialog]);
    }
    function popDialog(dialog: var): void {
        _openDialogs = _openDialogs.filter(openDialog => openDialog !== dialog);
    }
}
