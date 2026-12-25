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
        text: qsTr("Global")
        Layout.topMargin: 10
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Voice Mode")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Poly"), qsTr("Mono"), qsTr("Legato")];
            }
            currentIndex: synthSawController.voiceMode
            onActivated: i => synthSawController.voiceMode = i
            Layout.fillWidth: true
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Osc Octave")
        }
        ComboBox {
            model: ["-2", "-1", "0", "+1", "+2"]
            currentIndex: synthSawController.oscOctave
            onActivated: i => synthSawController.oscOctave = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: qsTr("Tune")
        from: 0
        to: synthSawController.fineKnobScaling
        mapping: "bipolar"
        mapMin: -2
        mapMax: 2
        suffix: " st"
        value: synthSawController.tune
        onMoved: v => synthSawController.tune = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Glide")
        value: synthSawController.glide
        onMoved: v => synthSawController.glide = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan Spread")
        value: synthSawController.panSpread
        onMoved: v => synthSawController.panSpread = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pitch Bend Range")
        from: 0
        to: 24
        stepSize: 1
        mapping: "integer"
        suffix: " st"
        value: synthSawController.pitchBendRange
        onMoved: v => synthSawController.pitchBendRange = Math.round(v)
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Velocity Sensitivity")
        value: synthSawController.velocitySensitivity
        onMoved: v => synthSawController.velocitySensitivity = v
        Layout.fillWidth: true
    }

    FilterKnob {
        label: qsTr("LPF Cutoff")
        controller: synthSawController
        value: synthSawController.lpfCutoff
        onMoved: v => synthSawController.lpfCutoff = v
        Layout.fillWidth: true
    }
    FilterKnob {
        label: qsTr("HPF Cutoff")
        controller: synthSawController
        isHpf: true
        value: synthSawController.hpfCutoff
        onMoved: v => synthSawController.hpfCutoff = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: synthSawController.gain
        onMoved: v => synthSawController.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: synthSawController.volume
        onMoved: v => synthSawController.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: synthSawController.pan
        onMoved: v => synthSawController.pan = v
        Layout.fillWidth: true
    }
    OctaveKnob {
        controller: synthSawController
    }
}
