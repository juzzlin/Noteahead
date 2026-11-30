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

    RowLayout {
        Layout.topMargin: 10
        SectionHeading {
            text: qsTr("LFO")
        }
        LfoLed {
            controller: synth5Controller
            lfoIndex: 0
        }
    }
    Knob {
        label: qsTr("Rate")
        suffix: "Hz"
        mapping: "exponentialHz"
        mapMin: 0.05
        mapMax: 30.0
        value: synth5Controller.lfoRate
        onMoved: v => synth5Controller.lfoRate = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Saw")
        checked: synth5Controller.lfoSaw
        onToggled: synth5Controller.lfoSaw = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Triangle")
        checked: synth5Controller.lfoTriangle
        onToggled: synth5Controller.lfoTriangle = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Square")
        checked: synth5Controller.lfoSquare
        onToggled: synth5Controller.lfoSquare = checked
        Layout.fillWidth: true
    }
}
