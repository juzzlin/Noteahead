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

    SectionHeading {
        text: qsTr("Mod EG")
        Layout.alignment: Qt.AlignLeft
        Layout.topMargin: 10
    }

    Knob {
        label: qsTr("Attack")
        mapping: "exponential"
        mapMin: 0.000001
        mapMax: 20.0
        suffix: "s"
        value: synthController.modAttack
        opacity: synthController.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (synthController.envLink) {
                synthController.envLink = false;
            }
            synthController.modAttack = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Decay")
        mapping: "exponential"
        mapMin: 0.01
        mapMax: 60.0
        suffix: "s"
        value: synthController.modDecay
        opacity: synthController.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (synthController.envLink) {
                synthController.envLink = false;
            }
            synthController.modDecay = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Sustain")
        value: synthController.modSustain
        opacity: synthController.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (synthController.envLink) {
                synthController.envLink = false;
            }
            synthController.modSustain = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Curve")
        value: synthController.modCurve
        opacity: synthController.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (synthController.envLink) {
                synthController.envLink = false;
            }
            synthController.modCurve = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Intensity")
        mapping: "cubicCentered"
        mapMin: -100
        mapMax: 100
        value: synthController.modInt
        onMoved: v => synthController.modInt = v
        Layout.fillWidth: true
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        ComboBox {
            model: synthController.modTargetNames
            currentIndex: synthController.modTarget
            onActivated: i => synthController.modTarget = i
            Layout.fillWidth: true
        }
        CheckBox {
            text: qsTr("Link to Amp")
            checked: synthController.envLink
            onToggled: synthController.envLink = checked
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Syncs this envelope to the Amp envelope")
        }
    }
}
