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

import QtCore
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import QtQuick.Dialogs
import QtQuick.Layouts 1.15
import Noteahead 1.0
import "../Components"

AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Learn Mastering Profile") + "</strong>"
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    width: parent ? parent.width * Constants.defaultDialogScale : 880
    height: parent ? parent.height * Constants.defaultDialogScale : 640

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    property var model: null
    property var selectedFiles: []

    signal profileApplied()

    function addFilePaths(paths) {
        const merged = root.selectedFiles.slice();
        const existing = {};
        for (let i = 0; i < merged.length; i++) {
            existing[merged[i]] = true;
        }
        for (let i = 0; i < paths.length; i++) {
            const p = paths[i];
            if (p !== "" && !existing[p]) {
                merged.push(p);
                existing[p] = true;
            }
        }
        root.selectedFiles = merged;
    }

    function fileBaseName(path) {
        const parts = path.split("/");
        const name = parts.length > 0 ? parts[parts.length - 1] : path;
        const dot = name.lastIndexOf(".");
        return dot > 0 ? name.substring(0, dot) : name;
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Close")
            implicitWidth: Constants.defaultButtonWidth
            enabled: !root.model || !root.model.isLearning
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    contentItem: ColumnLayout {
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: qsTr("Analyze 1 or more finished reference tracks (5–15 tracks works best to average out individual keys) to learn their tonal balance, punch/crest factor, and stereo width.")
            color: themeService.accentColor
            wrapMode: Text.WordWrap
        }

        // Section 1: Learn new profile
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: learnColumn.implicitHeight + 16
            color: Theme.surfacePanel
            border.color: Theme.borderSubtle
            radius: 3

            ColumnLayout {
                id: learnColumn
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("Name:")
                        color: Theme.textSecondary
                    }

                    TextField {
                        id: nameField
                        Layout.fillWidth: true
                        placeholderText: qsTr("e.g. 2000s Trance (Darude / ATB)")
                        enabled: !root.model || !root.model.isLearning
                    }

                    AppButton {
                        text: qsTr("Add Files...")
                        implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                        enabled: !root.model || !root.model.isLearning
                        onClicked: addFilesDialog.open()
                    }

                    AppButton {
                        text: qsTr("Add Folder...")
                        implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                        enabled: !root.model || !root.model.isLearning
                        onClicked: addFolderDialog.open()
                    }

                    AppButton {
                        text: qsTr("Clear")
                        implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                        enabled: root.selectedFiles.length > 0 && (!root.model || !root.model.isLearning)
                        onClicked: root.selectedFiles = []
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 140
                    color: Theme.surfaceSunken
                    border.color: Theme.borderSubtle
                    radius: 2

                    Label {
                        anchors.centerIn: parent
                        visible: root.selectedFiles.length === 0
                        text: qsTr("No reference audio files added yet (WAV, FLAC, MP3, OGG, AIFF).")
                        color: Theme.textSecondary
                    }

                    ListView {
                        anchors.fill: parent
                        anchors.margins: 4
                        clip: true
                        model: root.selectedFiles
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        delegate: Label {
                            required property string modelData
                            width: ListView.view ? ListView.view.width - 8 : 200
                            text: modelData
                            elide: Text.ElideMiddle
                            font: nameField.font
                            color: Theme.textBright
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ProgressBar {
                        Layout.fillWidth: true
                        from: 0.0
                        to: 1.0
                        value: root.model ? root.model.learnProgress : 0.0
                        visible: root.model ? (root.model.isLearning || root.model.learnStatus !== "") : false
                    }

                    Label {
                        Layout.fillWidth: !(root.model && (root.model.isLearning || root.model.learnStatus !== ""))
                        text: root.model && root.model.learnStatus !== "" ? root.model.learnStatus : qsTr("%1 file(s) queued").arg(root.selectedFiles.length)
                        color: Theme.textSecondary
                        elide: Text.ElideRight
                    }

                    AppButton {
                        text: root.model && root.model.isLearning ? qsTr("Learning...") : qsTr("Learn")
                        highlighted: true
                        implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                        enabled: root.model && !root.model.isLearning && nameField.text.trim() !== "" && root.selectedFiles.length > 0
                        onClicked: root.model.startLearning(nameField.text.trim(), root.selectedFiles)
                    }
                }
            }
        }

        // Section 2: Saved profiles
        Label {
            text: qsTr("Saved Learned Profiles")
            font.pixelSize: Theme.headingPixelSize
            font.bold: true
            color: Theme.textBright
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.surfaceSunken
            border.color: Theme.borderSubtle
            radius: 3

            Label {
                anchors.centerIn: parent
                visible: !root.model || root.model.learnedProfileNames.length === 0
                text: qsTr("No learned profiles saved yet.")
                color: Theme.textSecondary
            }

            ListView {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 6
                clip: true
                model: root.model ? root.model.learnedProfileNames : []
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Rectangle {
                    required property string modelData
                    readonly property var details: root.model ? root.model.learnedProfileDetails(modelData) : ({})
                    readonly property bool isActive: root.model && root.model.activeCustomProfileName === modelData
                    readonly property bool isLufsMatched: root.model && root.model.lufsMatchedProfileName === modelData
                    width: ListView.view ? ListView.view.width - 10 : 500
                    height: Math.max(58, delegateRow.implicitHeight + 12)
                    color: Theme.surfacePanel
                    border.color: isActive ? themeService.accentColor : Theme.borderSubtle
                    radius: 3

                    RowLayout {
                        id: delegateRow
                        anchors.fill: parent
                        anchors.margins: 6
                        spacing: 8

                        // Mini 7-band contour bar preview
                        Rectangle {
                            Layout.preferredWidth: 74
                            Layout.fillHeight: true
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2

                            Row {
                                anchors.fill: parent
                                anchors.margins: 3
                                spacing: 2
                                Repeater {
                                    model: details.contour ? details.contour.length : 0
                                    delegate: Item {
                                        required property int index
                                        readonly property real val: details.contour[index]
                                        readonly property real h: Math.min((parent.height / 2) - 1, (Math.abs(val) / 10.0) * ((parent.height / 2) - 1))
                                        width: Math.max(3, (parent.width - 12) / 7)
                                        height: parent.height

                                        Rectangle {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            width: parent.width
                                            height: Math.max(h > 0.05 ? 2 : 0, h)
                                            y: val >= 0 ? (parent.height / 2 - height) : (parent.height / 2)
                                            radius: 1
                                            color: val >= 0 ? themeService.accentColor : Theme.textBright
                                            opacity: 0.9
                                        }
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                text: modelData
                                font.bold: true
                                color: isActive ? themeService.accentColor : Theme.textBright
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Label {
                                text: details.valid
                                      ? qsTr("%1 track(s) · Target %2 LUFS · LRA %3 LU")
                                          .arg(details.trackCount)
                                          .arg(Number(details.targetLufs).toFixed(1))
                                          .arg(Number(details.targetLra).toFixed(1))
                                      : ""
                                color: Theme.textSecondary
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        AppButton {
                            text: isActive ? qsTr("Active") : qsTr("Apply")
                            highlighted: isActive
                            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                            onClicked: {
                                if (root.model) {
                                    root.model.applyLearnedProfile(modelData);
                                    root.profileApplied();
                                }
                            }
                        }

                        AppButton {
                            text: qsTr("Match LUFS")
                            highlighted: isLufsMatched
                            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                            enabled: root.model
                            ToolTip.visible: hovered
                            ToolTip.delay: Constants.toolTipDelay
                            ToolTip.text: isLufsMatched
                                          ? qsTr("Limiter Threshold is matched to this profile's reference LUFS. Click to restore the previous Threshold (%1 dB).").arg(Number(root.model.preMatchThresholdDb).toFixed(1))
                                          : qsTr("Set Limiter Threshold so output loudness approximates this profile's reference LUFS (assumes Analyze Song calibration).")
                            onClicked: {
                                if (root.model) {
                                    root.model.toggleMatchLearnedProfileLoudness(modelData);
                                    root.profileApplied();
                                }
                            }
                        }

                        AppButton {
                            text: qsTr("Rename")
                            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                            enabled: root.model && !root.model.isLearning
                            onClicked: {
                                renameDialog.originalName = modelData;
                                renameField.text = modelData;
                                renameDialog.open();
                            }
                        }

                        AppButton {
                            text: qsTr("Delete")
                            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                            enabled: root.model && !root.model.isLearning
                            onClicked: root.model.deleteLearnedProfile(modelData)
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: addFilesDialog
        title: qsTr("Select reference audio files")
        currentFolder: StandardPaths.standardLocations(StandardPaths.MusicLocation)[0]
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            qsTr("Audio files") + " (*.wav *.flac *.mp3 *.ogg *.aiff *.aif)",
            qsTr("WAV / FLAC") + " (*.wav *.flac)",
            qsTr("MP3 / OGG") + " (*.mp3 *.ogg)",
            qsTr("All files") + " (*)"
        ]
        onAccepted: {
            if (!root.model) {
                return;
            }
            const paths = [];
            for (let i = 0; i < selectedFiles.length; i++) {
                paths.push(root.model.localPathFromUrl(selectedFiles[i]));
            }
            root.addFilePaths(paths);
            if (nameField.text.trim() === "" && paths.length > 0) {
                nameField.text = root.fileBaseName(paths[0]);
            }
        }
    }

    FolderDialog {
        id: addFolderDialog
        title: qsTr("Select folder containing reference tracks")
        currentFolder: StandardPaths.standardLocations(StandardPaths.MusicLocation)[0]
        onAccepted: {
            if (!root.model) {
                return;
            }
            const paths = root.model.scanAudioFolder(selectedFolder);
            root.addFilePaths(paths);
            if (nameField.text.trim() === "") {
                const folderPath = root.model.localPathFromUrl(selectedFolder);
                const parts = folderPath.split("/");
                const folderName = parts.length > 0 ? parts[parts.length - 1] : "";
                if (folderName !== "") {
                    nameField.text = folderName;
                }
            }
        }
    }

    AnimatedDialog {
        id: renameDialog
        title: "<strong>" + qsTr("Rename Profile") + "</strong>"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        focus: true
        width: 440

        Universal.theme: Universal.Dark
        Universal.accent: themeService.accentColor

        background: Rectangle {
            color: Theme.surfaceDialog
            border.color: Theme.borderSubtle
            radius: 2
        }

        property string originalName: ""
        readonly property string trimmedName: renameField.text.trim()
        readonly property bool nameExists: {
            if (!root.model || trimmedName === "" || trimmedName === originalName) {
                return false;
            }
            const names = root.model.learnedProfileNames;
            for (let i = 0; i < names.length; i++) {
                if (names[i] === trimmedName) {
                    return true;
                }
            }
            return false;
        }
        readonly property bool canRename: trimmedName !== "" && trimmedName !== originalName && !nameExists

        function confirmRename() {
            if (!canRename || !root.model) {
                return;
            }
            if (root.model.renameLearnedProfile(renameDialog.originalName, renameDialog.trimmedName)) {
                root.profileApplied();
                renameDialog.accept();
            }
        }

        contentItem: ColumnLayout {
            spacing: 8

            Label {
                text: qsTr("New profile name:")
                color: Theme.textSecondary
            }

            TextField {
                id: renameField
                Layout.fillWidth: true
                onAccepted: renameDialog.confirmRename()
            }

            Label {
                visible: renameDialog.nameExists
                text: qsTr("A profile with this name already exists.")
                color: Theme.danger
            }
        }

        footer: DialogButtonBox {
            AppButton {
                text: qsTr("Rename")
                highlighted: true
                enabled: renameDialog.canRename
                implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                onClicked: renameDialog.confirmRename()
            }
            AppButton {
                text: qsTr("Cancel")
                implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 24)
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }

        onOpened: {
            renameField.forceActiveFocus();
            renameField.selectAll();
        }
    }

    Connections {
        target: root.model
        function onLearningFinished(success, name, message) {
            if (success) {
                root.profileApplied();
            }
        }
    }

    onOpened: {
        if (root.model) {
            root.model.refreshLearnedProfiles();
        }
    }

    Component.onCompleted: visible = false
}
