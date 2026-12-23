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
import ".."
import "../Components"

//! Lists the recordings the project does not need, for moving to the trash.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Clean up recordings") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.largeDialogScale : 800
    height: parent ? parent.height * Constants.largeDialogScale : 600

    onAboutToShow: recordingFilesModel.refresh()

    contentItem: ColumnLayout {
        spacing: 10
        Label {
            text: qsTr("Recordings next to the project file that the project does not need. Recordings of the whole song are listed too, so select only what you want to remove.")
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        ListView {
            id: listView
            model: recordingFilesModel
            clip: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }
            delegate: RowLayout {
                id: row
                required property int index
                required property string fileName
                required property string details
                required property bool isSelected
                width: listView.width - 20
                CheckBox {
                    checked: row.isSelected
                    onToggled: recordingFilesModel.setSelected(row.index, checked)
                }
                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    Layout.bottomMargin: 6
                    Label {
                        text: row.fileName
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    Label {
                        text: row.details
                        opacity: 0.7
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: recordingFilesModel.count === 0
                text: qsTr("There is nothing to clean up.")
                opacity: 0.7
            }
        }
        RowLayout {
            spacing: 10
            visible: recordingFilesModel.count > 0
            CheckBox {
                text: qsTr("Select all")
                checked: recordingFilesModel.count > 0 && recordingFilesModel.selectedCount === recordingFilesModel.count
                onToggled: {
                    recordingFilesModel.setAllSelected(checked);
                    checked = Qt.binding(() => recordingFilesModel.count > 0 && recordingFilesModel.selectedCount === recordingFilesModel.count);
                }
            }
            Label {
                text: recordingFilesModel.selectionText
                horizontalAlignment: Text.AlignRight
                Layout.fillWidth: true
            }
        }
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Move to trash")
            enabled: recordingFilesModel.selectedCount > 0
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: recordingFilesModel.moveSelectedToTrash()
        }
        AppButton {
            text: qsTr("Close")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
