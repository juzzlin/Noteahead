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
        text: qsTr("Voice & Keyboard")
        Layout.topMargin: 10
    }
    CheckBox {
        text: qsTr("Unison")
        checked: synth5Controller.unison
        onToggled: synth5Controller.unison = checked
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Stacks all five voices on a single note")
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Unison Detune")
        value: synth5Controller.unisonDetune
        onMoved: v => synth5Controller.unisonDetune = v
        enabled: synth5Controller.unison
        Layout.fillWidth: true
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        enabled: synth5Controller.unison
        Label {
            text: qsTr("Priority")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Low"), qsTr("High"), qsTr("Last")];
            }
            currentIndex: synth5Controller.notePriority
            onActivated: i => synth5Controller.notePriority = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: qsTr("Glide")
        value: synth5Controller.glide
        onMoved: v => synth5Controller.glide = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Vintage")
        value: synth5Controller.vintage
        onMoved: v => synth5Controller.vintage = v
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Per-voice tolerance and analog drift across oscillators, filters, and envelopes")
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan Spread")
        value: synth5Controller.panSpread
        onMoved: v => synth5Controller.panSpread = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Velocity Sensitivity")
        value: synth5Controller.velocitySensitivity
        onMoved: v => synth5Controller.velocitySensitivity = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pitch Bend Range")
        from: 0
        to: 24
        stepSize: 1
        suffix: ""
        value: synth5Controller.pitchBendRange
        onMoved: v => synth5Controller.pitchBendRange = Math.round(v)
        Layout.fillWidth: true
    }
    SectionHeading {
        text: qsTr("Output")
        Layout.topMargin: 10
    }
    FilterKnob {
        label: qsTr("LPF Cutoff")
        controller: synth5Controller
        value: synth5Controller.lpfCutoff
        onMoved: v => synth5Controller.lpfCutoff = v
        Layout.fillWidth: true
    }
    FilterKnob {
        label: qsTr("HPF Cutoff")
        controller: synth5Controller
        isHpf: true
        value: synth5Controller.hpfCutoff
        onMoved: v => synth5Controller.hpfCutoff = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: synth5Controller.gain
        onMoved: v => synth5Controller.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: synth5Controller.volume
        onMoved: v => synth5Controller.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: synth5Controller.pan
        onMoved: v => synth5Controller.pan = v
        Layout.fillWidth: true
    }
    OctaveKnob {
        controller: synth5Controller
    }
}
