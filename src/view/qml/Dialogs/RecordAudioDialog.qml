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

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import QtQuick.Layouts
import Noteahead 1.0
import ".."
import "../Components"

//! Picks the track and the input for an audio recording, and starts it.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Record Audio") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.defaultDialogScale : 760

    property bool playsExternalDevice: false
    readonly property bool projectSaved: editorService.currentFileName !== ""

    onAboutToShow: {
        const track = editorService.position.track;
        const column = editorService.position.column;
        playsExternalDevice = audioClipRecordingService.playsExternalDevice(track);
        trackComboBox.model = [audioClipRecordingService.columnText(track, column) || qsTr("Current column"), qsTr("New column on this track"), qsTr("New audio track")];
        trackComboBox.currentIndex = 0;
        inputComboBox.currentIndex = inputComboBox.indexOfValue(audioClipRecordingService.inputChannelsIndex);
    }

    function arm(): bool {
        const track = editorService.position.track;
        switch (trackComboBox.currentIndex) {
        case 1:
            return audioClipRecordingService.armNewColumn(track, inputComboBox.currentValue);
        case 2:
            return audioClipRecordingService.armNewTrack(inputComboBox.currentValue);
        }
        return audioClipRecordingService.armColumn(track, editorService.position.column, inputComboBox.currentValue);
    }

    contentItem: ColumnLayout {
        spacing: 12
        GridLayout {
            columns: 2
            columnSpacing: 15
            rowSpacing: 10
            Layout.fillWidth: true
            Label {
                text: qsTr("Target:")
            }
            ComboBox {
                id: trackComboBox
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("Device:")
            }
            AudioInputDeviceSelector {
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("Input:")
            }
            ComboBox {
                id: inputComboBox
                textRole: "text"
                valueRole: "value"
                // The values are the ordinals of AudioInputChannels
                model: [
                    { text: qsTr("Input 1"), value: 1 },
                    { text: qsTr("Input 2"), value: 2 },
                    { text: qsTr("Stereo, inputs 1+2"), value: 0 }
                ]
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("Count-in:")
            }
            ComboBox {
                readonly property var beatCounts: [0, 4, 8]
                // JACK's transport does not wait for a count-in
                enabled: !settingsService.jackSyncEnabled
                model: [qsTr("Off"), qsTr("%1 beats").arg(4), qsTr("%1 beats").arg(8)]
                currentIndex: beatCounts.indexOf(settingsService.countInBeats)
                onActivated: index => settingsService.countInBeats = beatCounts[index]
                Layout.fillWidth: true
            }
        }
        Label {
            visible: root.playsExternalDevice && trackComboBox.currentIndex !== 2
            text: qsTr("The track keeps playing its notes on the MIDI device, also along with the recording. On a column of its own, the audio can be muted apart from the notes.")
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: qsTr("The song plays from the current position and records until you stop it. Arm only opens the input, so that you can check its level first; playing the song then records.")
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        RowLayout {
            visible: !root.projectSaved
            spacing: 10
            Layout.fillWidth: true
            Label {
                text: qsTr("Save the project first: recordings are stored next to it.")
                color: Theme.danger
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            AppButton {
                text: qsTr("Save as...")
                onClicked: applicationService.requestSaveProjectAs()
            }
        }
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Disarm")
            visible: audioClipRecordingService.hasArmedColumn
            DialogButtonBox.buttonRole: DialogButtonBox.ResetRole
            onClicked: {
                audioClipRecordingService.disarm();
                root.close();
            }
        }
        AppButton {
            text: qsTr("Record")
            enabled: root.projectSaved
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            onClicked: {
                root.close();
                if (root.arm()) {
                    UiService.requestPlay();
                }
            }
        }
        AppButton {
            text: qsTr("Arm only")
            enabled: root.projectSaved
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: {
                root.close();
                root.arm();
            }
        }
        AppButton {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            onClicked: root.close()
        }
    }

    onClosed: UiService.requestFocusOnEditorView()
}
