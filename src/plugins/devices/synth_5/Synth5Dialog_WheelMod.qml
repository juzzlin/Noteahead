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
        text: qsTr("Wheel-Mod")
        Layout.topMargin: 10
    }
    Knob {
        label: qsTr("Source Mix (LFO / Noise)")
        value: synth5Controller.wheelModMix
        onMoved: v => synth5Controller.wheelModMix = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Mod Depth")
        value: synth5Controller.wheelModDepth
        onMoved: v => synth5Controller.wheelModDepth = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Freq A")
        checked: synth5Controller.wheelModFreqA
        onToggled: synth5Controller.wheelModFreqA = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Freq B")
        checked: synth5Controller.wheelModFreqB
        onToggled: synth5Controller.wheelModFreqB = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("PW A")
        checked: synth5Controller.wheelModPwA
        onToggled: synth5Controller.wheelModPwA = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("PW B")
        checked: synth5Controller.wheelModPwB
        onToggled: synth5Controller.wheelModPwB = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Filter")
        checked: synth5Controller.wheelModFilter
        onToggled: synth5Controller.wheelModFilter = checked
        Layout.fillWidth: true
    }
}
