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
        Layout.alignment: Qt.AlignLeft
    }

    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: kickSynthFmController.gain
        onMoved: v => kickSynthFmController.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: kickSynthFmController.volume
        onMoved: v => kickSynthFmController.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: kickSynthFmController.pan
        onMoved: v => kickSynthFmController.pan = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Drive")
        value: kickSynthFmController.drive
        onMoved: v => kickSynthFmController.drive = v
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("Waveshaping output drive applied after the FM drum engine.")
    }
    ComboBox {
        model: kickSynthFmController.driveModeNames
        currentIndex: kickSynthFmController.driveMode
        onActivated: i => kickSynthFmController.driveMode = i
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Velocity Sensitivity")
        value: kickSynthFmController.velocitySensitivity
        onMoved: v => kickSynthFmController.velocitySensitivity = v
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("How much quieter a soft hit is than a hard one.")
    }
    Knob {
        label: qsTr("Vel > FM")
        value: kickSynthFmController.modVelocitySensitivity
        onMoved: v => kickSynthFmController.modVelocitySensitivity = v
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("How much duller a soft hit is than a hard one: velocity scales how deep the operators modulate.")
    }
    FilterKnob {
        label: qsTr("LPF Cutoff")
        controller: kickSynthFmController
        value: kickSynthFmController.lpfCutoff
        onMoved: v => kickSynthFmController.lpfCutoff = v
        Layout.fillWidth: true
    }
    FilterKnob {
        label: qsTr("HPF Cutoff")
        controller: kickSynthFmController
        isHpf: true
        value: kickSynthFmController.hpfCutoff
        onMoved: v => kickSynthFmController.hpfCutoff = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Chromatic")
        checked: kickSynthFmController.chromatic
        onToggled: kickSynthFmController.chromatic = checked
        Layout.fillWidth: true
        Layout.topMargin: 5
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("Plays the kick at the note's pitch, C-3 as set.")
    }
}
