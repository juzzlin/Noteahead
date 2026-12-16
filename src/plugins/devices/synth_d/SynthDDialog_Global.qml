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
        text: qsTr("Keyboard")
        Layout.topMargin: 10
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Priority")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Low"), qsTr("High"), qsTr("Last")];
            }
            currentIndex: synthDController.notePriority
            onActivated: i => synthDController.notePriority = i
            Layout.fillWidth: true
        }
    }
    CheckBox {
        text: qsTr("Multi-Trigger")
        checked: synthDController.multiTrigger
        onToggled: synthDController.multiTrigger = checked
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Every new note restarts the contours. Off, notes played legato share the contours of the first.")
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pitch Bend Range")
        from: 0
        to: 24
        stepSize: 1
        suffix: ""
        value: synthDController.pitchBendRange
        onMoved: v => synthDController.pitchBendRange = Math.round(v)
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Velocity Sensitivity")
        value: synthDController.velocitySensitivity
        onMoved: v => synthDController.velocitySensitivity = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan Spread")
        value: synthDController.panSpread
        onMoved: v => synthDController.panSpread = v
        ToolTip.visible: hovered
        ToolTip.text: synthDController.panSpreadMode === 1
                      ? qsTr("Alternates each triggered note left and right")
                      : qsTr("OSC 1 to the left and OSC 2 to the right, each through a filter of its own")
        Layout.fillWidth: true
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Spread Mode")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Oscillators"), qsTr("Alternating")];
            }
            currentIndex: synthDController.panSpreadMode
            onActivated: i => synthDController.panSpreadMode = i
            Layout.fillWidth: true
        }
    }
    SectionHeading {
        text: qsTr("Output")
        Layout.topMargin: 10
    }
    FilterKnob {
        label: qsTr("LPF Cutoff")
        controller: synthDController
        value: synthDController.lpfCutoff
        onMoved: v => synthDController.lpfCutoff = v
        Layout.fillWidth: true
    }
    FilterKnob {
        label: qsTr("HPF Cutoff")
        controller: synthDController
        isHpf: true
        value: synthDController.hpfCutoff
        onMoved: v => synthDController.hpfCutoff = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: synthDController.gain
        onMoved: v => synthDController.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: synthDController.volume
        onMoved: v => synthDController.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: synthDController.pan
        onMoved: v => synthDController.pan = v
        Layout.fillWidth: true
    }
    OctaveKnob {
        controller: synthDController
    }
}
