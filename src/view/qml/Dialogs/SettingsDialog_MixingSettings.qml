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
    title: qsTr("Mixing")
    width: parent.width
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 10

        SectionBox {
            title: qsTr("New Device Defaults")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    color: themeService.accentColor
                    text: qsTr("How a device added to an empty slot starts. Devices already in a project keep their own settings, so changing these never changes a song.")
                }
                Label {
                    text: qsTr("Fader position:")
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                ComboBox {
                    id: faderPositionComboBox
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    model: [qsTr("Before insert effects"), qsTr("After insert effects")]
                    currentIndex: settingsService.newDeviceEffectiveFaderPosition
                    enabled: !settingsService.newDeviceFaderPositionForced
                    onActivated: index => settingsService.newDeviceFaderPosition = index
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: faderPositionComboBox.currentIndex === 0 ? qsTr("The fader feeds the insert effects, so moving it changes how hard a compressor or saturator is driven.") : qsTr("The insert effects run at the level Gain sets, and the fader only balances what comes out of them. Gain stage the device first, then balance without disturbing its dynamics.")
                }
                Label {
                    text: qsTr("Send tap:")
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                ComboBox {
                    id: sendTapComboBox
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    model: [qsTr("Post-fader"), qsTr("Pre-fader")]
                    currentIndex: settingsService.newDeviceSendTap
                    onActivated: index => settingsService.newDeviceSendTap = index
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: sendTapComboBox.currentIndex === 0 ? qsTr("Sends follow the fader, so pulling the device down takes its reverb with it and the wet/dry ratio stays put.") : qsTr("Sends keep their level whatever the fader does, so the device gets wetter as you pull it down.") + " " + qsTr("Pre-fader sends tap the insert effects' output, so the fader sits after them.")
                }
            }
        }

        SectionBox {
            title: qsTr("Gain Staging")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 2
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Gain staging target (dBFS):")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    id: gainStagingTargetSpinBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    from: -30
                    to: 0
                    stepSize: 1
                    editable: true
                    value: settingsService.gainStagingTargetDb
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Where the marker sits on the Device Rack level meters, i.e. the level a gain staged device should read. Common choices are -18 (EBU R128), -20 (SMPTE), -14 and -12.")
                    onValueModified: settingsService.gainStagingTargetDb = value
                }
                Label {
                    text: qsTr("Gain staging speed (%):")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    id: gainStagingSpeedSpinBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    from: 1
                    to: 100
                    stepSize: 5
                    editable: true
                    value: settingsService.gainStagingSpeedPercent
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("How much of the way to the target Gain moves every tenth of a second while Stage is held in the Mixer. Above about 30 it can overshoot.")
                    onValueModified: settingsService.gainStagingSpeedPercent = value
                }
            }
        }
    }
}
