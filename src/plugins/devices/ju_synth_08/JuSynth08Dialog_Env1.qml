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
        text: qsTr("ENV-1 (Mod)")
        Layout.topMargin: 10
    }
    Knob {
        label: qsTr("Attack")
        suffix: "ms"
        mapping: "exponential"
        mapMin: 1
        mapMax: 3000
        value: juSynth08Controller.env1Attack
        opacity: juSynth08Controller.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (juSynth08Controller.envLink) {
                juSynth08Controller.envLink = false;
            }
            juSynth08Controller.env1Attack = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Decay")
        suffix: "ms"
        mapping: "exponential"
        mapMin: 2
        mapMax: 12000
        value: juSynth08Controller.env1Decay
        opacity: juSynth08Controller.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (juSynth08Controller.envLink) {
                juSynth08Controller.envLink = false;
            }
            juSynth08Controller.env1Decay = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Sustain")
        value: juSynth08Controller.env1Sustain
        opacity: juSynth08Controller.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (juSynth08Controller.envLink) {
                juSynth08Controller.envLink = false;
            }
            juSynth08Controller.env1Sustain = v;
        }
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Release")
        suffix: "ms"
        mapping: "exponential"
        mapMin: 2
        mapMax: 12000
        value: juSynth08Controller.env1Release
        opacity: juSynth08Controller.envLink ? 0.5 : 1.0
        onMoved: v => {
            if (juSynth08Controller.envLink) {
                juSynth08Controller.envLink = false;
            }
            juSynth08Controller.env1Release = v;
        }
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Key Follow")
        checked: juSynth08Controller.env1KeyFollow
        opacity: juSynth08Controller.envLink ? 0.5 : 1.0
        onToggled: {
            if (juSynth08Controller.envLink) {
                juSynth08Controller.envLink = false;
            }
            juSynth08Controller.env1KeyFollow = checked;
        }
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Link to Amp")
        checked: juSynth08Controller.envLink
        onToggled: juSynth08Controller.envLink = checked
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Syncs this envelope to the Amp envelope")
        Layout.fillWidth: true
    }
}
