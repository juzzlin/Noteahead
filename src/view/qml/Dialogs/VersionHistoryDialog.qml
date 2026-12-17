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

AnimatedDialog {
    id: rootItem
    title: "<strong>" + qsTr("Version History") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.largeDialogScale : 900
    height: parent ? parent.height * Constants.largeDialogScale : 650
    readonly property string _tag: "VersionHistoryDialog"
    //! The changes not committed yet first, then the versions, the latest first
    property var entries: []
    property var selected: entries.length > 0 && versionListView.currentIndex >= 0 ? entries[versionListView.currentIndex] : null
    property var selectedChanges: []

    function reload(): void {
        versionHistoryService.refresh();
        const list = [];
        if (versionHistoryService.hasFile) {
            const pending = versionHistoryService.pendingChanges();
            if (pending.length > 0) {
                list.push({
                    "pending": true,
                    "hash": "",
                    "subject": qsTr("Changes not committed yet"),
                    "date": "",
                    "author": "",
                    "shortHash": "",
                    "body": "",
                    "changes": pending
                });
            }
        }
        entries = list.concat(versionHistoryService.history());
        versionListView.currentIndex = entries.length > 0 ? 0 : -1;
        updateChanges();
    }

    function updateChanges(): void {
        if (!selected) {
            selectedChanges = [];
        } else if (selected.pending) {
            selectedChanges = selected.changes;
        } else {
            selectedChanges = versionHistoryService.changesIn(selected.hash);
        }
    }

    function notice(): string {
        if (!versionHistoryService.available) {
            return qsTr("Version history needs Git, which was not found. Install it and restart Noteahead.");
        }
        if (!versionHistoryService.hasFile) {
            return qsTr("Save the song to keep its versions.");
        }
        if (!versionHistoryService.inRepository) {
            return qsTr("The song's folder has no version history yet. Commit this version to start one with Git.");
        }
        return entries.length === 0 ? qsTr("No versions yet.") : "";
    }

    onAboutToShow: reload()

    Connections {
        target: versionHistoryService
        function onHistoryChanged() {
            if (rootItem.visible) {
                rootItem.reload();
            }
        }
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Close")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            onClicked: rootItem.accept()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                color: Theme.textSecondary
                text: versionHistoryService.fileName !== "" ? versionHistoryService.fileName : qsTr("Unsaved song")
            }
            AppButton {
                text: qsTr("Commit This Version...")
                enabled: versionHistoryService.available && versionHistoryService.hasFile
                onClicked: UiService.requestCommitVersionDialog()
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Save the song and commit it with a message that says what changed")
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            visible: text !== ""
            color: themeService.accentColor
            text: rootItem.notice()
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10
            ListView {
                id: versionListView
                // From the dialog rather than the layout, which would size itself by this
                Layout.preferredWidth: rootItem.availableWidth * 0.4
                Layout.fillHeight: true
                clip: true
                model: rootItem.entries
                currentIndex: -1
                onCurrentIndexChanged: rootItem.updateChanges()
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }
                delegate: ItemDelegate {
                    id: versionDelegate
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    onClicked: versionListView.currentIndex = index
                    contentItem: ColumnLayout {
                        spacing: 2
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.bold: versionDelegate.modelData.pending === true
                            color: versionDelegate.modelData.pending === true ? themeService.accentColor : Theme.textBright
                            text: versionDelegate.modelData.subject
                        }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            visible: versionDelegate.modelData.pending !== true
                            color: Theme.textSecondary
                            text: versionDelegate.modelData.date + "  " + versionDelegate.modelData.shortHash
                        }
                    }
                }
            }
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                color: Theme.separator
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8
                visible: rootItem.selected !== null
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.bold: true
                    font.pixelSize: Theme.titlePixelSize
                    text: rootItem.selected ? rootItem.selected.subject : ""
                }
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    visible: rootItem.selected !== null && rootItem.selected.pending !== true
                    color: Theme.textSecondary
                    text: rootItem.selected ? rootItem.selected.date + "  ·  " + rootItem.selected.author + "  ·  " + rootItem.selected.shortHash : ""
                }
                ScrollView {
                    id: detailsScrollView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 100
                    clip: true
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ColumnLayout {
                        width: detailsScrollView.availableWidth
                        spacing: 8
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            visible: text !== ""
                            text: rootItem.selected && rootItem.selected.body ? rootItem.selected.body : ""
                        }
                        Label {
                            Layout.fillWidth: true
                            font.bold: true
                            color: Theme.headingText
                            text: qsTr("Changes to the song")
                        }
                        Repeater {
                            model: rootItem.selectedChanges
                            Label {
                                required property string modelData
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: "•  " + modelData
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: rootItem.selected !== null && rootItem.selected.pending !== true
                    Item {
                        Layout.fillWidth: true
                    }
                    AppButton {
                        text: qsTr("Open as Copy")
                        enabled: !playerService.isPlaying
                        onClicked: {
                            versionHistoryService.openAsCopy(rootItem.selected.hash);
                            rootItem.close();
                        }
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Open this version as an unnamed song, leaving the song's file as it is")
                    }
                    AppButton {
                        text: qsTr("Restore This Version...")
                        enabled: !playerService.isPlaying
                        onClicked: restoreConfirmationDialog.open()
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Load this version in place of the song. Saving it makes it the latest version.")
                    }
                }
            }
        }
    }

    AnimatedDialog {
        id: restoreConfirmationDialog
        title: qsTr("Restore This Version")
        modal: true
        anchors.centerIn: parent
        width: 600
        Label {
            width: restoreConfirmationDialog.availableWidth
            wrapMode: Label.WordWrap
            text: editorService.isModified ? qsTr("The song has unsaved changes, which are lost. Committed versions stay in the history.") : qsTr("The song is replaced by this version. Committed versions stay in the history.")
        }
        footer: DialogButtonBox {
            AppButton {
                text: qsTr("Restore")
                implicitWidth: Constants.defaultButtonWidth
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: restoreConfirmationDialog.accept()
            }
            AppButton {
                text: qsTr("Cancel")
                implicitWidth: Constants.defaultButtonWidth
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: restoreConfirmationDialog.reject()
            }
        }
        onAccepted: {
            uiLogger.info(rootItem._tag, "Restoring " + rootItem.selected.hash);
            versionHistoryService.restore(rootItem.selected.hash);
            rootItem.close();
        }
    }
}
