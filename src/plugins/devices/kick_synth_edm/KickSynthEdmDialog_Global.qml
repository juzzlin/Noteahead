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

    function knobValue(key) {
        kickSynthEdmController.knobRevision;
        return kickSynthEdmController.knob(key);
    }

    SectionHeading {
        text: qsTr("Global")
        Layout.alignment: Qt.AlignLeft
    }

    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: kickSynthEdmController.gain
        onMoved: v => kickSynthEdmController.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: kickSynthEdmController.volume
        onMoved: v => kickSynthEdmController.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: kickSynthEdmController.pan
        onMoved: v => kickSynthEdmController.pan = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Drive")
        value: knobValue(NahdXml.drive)
        onMoved: v => kickSynthEdmController.setKnob(NahdXml.drive, v)
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("Drives both layers together, after each layer's own drive")
    }
    ComboBox {
        model: kickSynthEdmController.driveModeNames
        currentIndex: {
            kickSynthEdmController.knobRevision;
            return kickSynthEdmController.choice(NahdXml.driveMode);
        }
        onActivated: i => kickSynthEdmController.setChoice(NahdXml.driveMode, i)
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Velocity Sensitivity")
        value: knobValue(NahdXml.velocitySensitivity)
        onMoved: v => kickSynthEdmController.setKnob(NahdXml.velocitySensitivity, v)
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("How much softer notes play softer. A soft hit also drives the drive less.")
    }
    FilterKnob {
        label: qsTr("LPF Cutoff")
        controller: kickSynthEdmController
        value: knobValue(NahdXml.lpfCutoff)
        onMoved: v => kickSynthEdmController.setKnob(NahdXml.lpfCutoff, v)
        Layout.fillWidth: true
    }
    FilterKnob {
        label: qsTr("HPF Cutoff")
        controller: kickSynthEdmController
        isHpf: true
        value: knobValue(NahdXml.hpfCutoff)
        onMoved: v => kickSynthEdmController.setKnob(NahdXml.hpfCutoff, v)
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Chromatic")
        checked: {
            kickSynthEdmController.knobRevision;
            return kickSynthEdmController.isOn(-1, NahdXml.chromaticMode);
        }
        onToggled: kickSynthEdmController.setOn(-1, NahdXml.chromaticMode, checked)
        Layout.fillWidth: true
        Layout.topMargin: 5
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("Plays the body at the note's pitch, C-3 as set. The beater and the click stay as they are.")
    }
}
