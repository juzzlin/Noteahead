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

//! The input device audio is recorded from, and a button to look for new ones. The choice is one and
//! the same wherever this is shown.
RowLayout {
    id: root
    spacing: 10

    function _showSelected(): void {
        deviceComboBox.currentIndex = deviceComboBox.indexOfValue(audioSettingsModel.selectedInputDeviceId);
    }

    ComboBox {
        id: deviceComboBox
        Layout.fillWidth: true
        enabled: settingsService.audioBackend !== 3
        model: audioSettingsModel.inputDevices
        textRole: "name"
        valueRole: "id"
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.timeout: Constants.toolTipTimeout
        ToolTip.visible: hovered
        ToolTip.text: settingsService.audioBackend === 3 ? qsTr("Device selection is managed by JACK routing") : qsTr("Select audio input device")
        Component.onCompleted: root._showSelected()
        onActivated: audioSettingsModel.selectedInputDeviceId = currentValue
        Connections {
            target: audioSettingsModel
            function onInputDevicesChanged(): void {
                root._showSelected();
            }
            function onSelectedInputDeviceIdChanged(): void {
                root._showSelected();
            }
        }
    }
    AppButton {
        text: qsTr("Refresh")
        enabled: settingsService.audioBackend !== 3
        onClicked: audioSettingsModel.refreshInputDevices()
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Refresh input device list")
    }
}
