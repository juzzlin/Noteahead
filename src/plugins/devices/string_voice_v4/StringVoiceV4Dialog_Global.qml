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
    id: root
    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop
    spacing: 12

    SectionHeading {
        text: qsTr("Global")
        Layout.alignment: Qt.AlignLeft
        Layout.topMargin: 5
    }

    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: stringVoiceV4Controller.gain
        onMoved: v => stringVoiceV4Controller.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: stringVoiceV4Controller.volume
        onMoved: v => stringVoiceV4Controller.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: stringVoiceV4Controller.pan
        onMoved: v => stringVoiceV4Controller.pan = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan Spread")
        value: stringVoiceV4Controller.panSpread
        onMoved: v => stringVoiceV4Controller.panSpread = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pitch Bend Range")
        from: 0
        to: 24
        stepSize: 1
        suffix: ""
        value: stringVoiceV4Controller.pitchBendRange
        onMoved: v => stringVoiceV4Controller.pitchBendRange = Math.round(v)
        Layout.fillWidth: true
    }

    SectionHeading {
        text: qsTr("Filter")
        Layout.topMargin: 10
    }

    FilterKnob {
        label: qsTr("LPF Cutoff")
        controller: stringVoiceV4Controller
        value: stringVoiceV4Controller.lpfCutoff
        onMoved: v => stringVoiceV4Controller.lpfCutoff = v
        Layout.fillWidth: true
    }

    FilterKnob {
        label: qsTr("HPF Cutoff")
        controller: stringVoiceV4Controller
        isHpf: true
        value: stringVoiceV4Controller.hpfCutoff
        onMoved: v => stringVoiceV4Controller.hpfCutoff = v
        Layout.fillWidth: true
    }
    OctaveKnob {
        controller: stringVoiceV4Controller
    }
}
