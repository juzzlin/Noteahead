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

SectionBox {
    title: qsTr("General")
    width: parent.width
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 10

        SectionBox {
            title: qsTr("Playback")
            Layout.fillWidth: true
            // Every section's grid is a label column and a control column of equal weight, so that the
            // controls of all sections start at the same x whatever their labels say
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Disable UI updates during playback:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: uiUpdatesDisabledCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.uiUpdatesDisabledDuringPlayback
                    onCheckedChanged: settingsService.setUiUpdatesDisabledDuringPlayback(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Reduces CPU usage by disabling UI updates (except time) during playback")
                }
            }
        }

        SectionBox {
            title: qsTr("Session Timer")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Idle timeout (min):")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    from: 1
                    to: 60
                    stepSize: 1
                    editable: true
                    value: settingsService.idleTimeoutMinutes
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Minutes without input or playback after which the session timer stops counting")
                    onValueModified: settingsService.idleTimeoutMinutes = value
                }
            }
        }

        SectionBox {
            title: qsTr("Version History")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Commit on save:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: commitOnSaveCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.commitOnSave
                    onCheckedChanged: settingsService.setCommitOnSave(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("When the song is in a Git repository, saving also commits it, with a message that says what changed. Only the song file is committed.")
                }
            }
        }

        SectionBox {
            title: qsTr("Updates")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Check for new versions:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: checkForNewVersionsCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.checkForNewVersions
                    onCheckedChanged: settingsService.setCheckForNewVersions(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("At most once a day, ask GitHub for the latest release of Noteahead. Nothing but the request is sent. When off, Noteahead connects only when you choose Help > Check for New Version.")
                }
            }
        }
    }
}
