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
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import Noteahead 1.0
import "../Components"

ColumnLayout {
    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop
    spacing: 12

    SectionHeading {
        text: qsTr("Strings Section")
        Layout.alignment: Qt.AlignLeft
        Layout.topMargin: 5
    }

    CheckBox {
        text: qsTr("Upper")
        checked: stringVoiceV4Controller.stringsUpper
        onToggled: stringVoiceV4Controller.stringsUpper = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Lower")
        checked: stringVoiceV4Controller.stringsLower
        onToggled: stringVoiceV4Controller.stringsLower = checked
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Tone")
        value: stringVoiceV4Controller.stringsTone
        onMoved: v => stringVoiceV4Controller.stringsTone = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Attack Time")
        value: stringVoiceV4Controller.stringsAttack
        onMoved: v => stringVoiceV4Controller.stringsAttack = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Release Time")
        value: stringVoiceV4Controller.stringsRelease
        onMoved: v => stringVoiceV4Controller.stringsRelease = v
        Layout.fillWidth: true
    }
}
