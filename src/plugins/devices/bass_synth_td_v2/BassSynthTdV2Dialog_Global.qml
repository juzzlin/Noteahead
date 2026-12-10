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
        Layout.topMargin: 10
    }

    Knob {
        label: qsTr("Gain")
        mapping: "decibel"
        mapMin: -30
        mapMax: 30
        value: bassSynthTdV2Controller.gain
        onMoved: v => bassSynthTdV2Controller.gain = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fader")
        mapping: "fader"
        value: bassSynthTdV2Controller.volume
        onMoved: v => bassSynthTdV2Controller.volume = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pan")
        mapping: "pan"
        value: bassSynthTdV2Controller.pan
        onMoved: v => bassSynthTdV2Controller.pan = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Accent")
        value: bassSynthTdV2Controller.accent
        onMoved: v => bassSynthTdV2Controller.accent = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Slide")
        value: bassSynthTdV2Controller.slide
        onMoved: v => bassSynthTdV2Controller.slide = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pitch Bend Range")
        from: 0
        to: 24
        stepSize: 1
        suffix: ""
        value: bassSynthTdV2Controller.pitchBendRange
        onMoved: v => bassSynthTdV2Controller.pitchBendRange = Math.round(v)
        Layout.fillWidth: true
    }
    OctaveKnob {
        controller: bassSynthTdV2Controller
    }
}
