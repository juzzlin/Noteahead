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

    WaveShapeHeading {
        id: heading
        text: qsTr("Oscillator B")
        samples: {
            synth5Controller.oscillatorPreviewRevision;
            return synth5Controller.oscillatorPreview(1, heading.previewPoints);
        }
        dimmed: synth5Controller.oscBLevel === 0
        Layout.fillWidth: true
        Layout.topMargin: 10
    }
    Knob {
        label: qsTr("Frequency")
        mapping: "integer"
        from: -24
        to: 24
        stepSize: 1
        suffix: "st"
        value: synth5Controller.oscBCoarse
        onMoved: v => synth5Controller.oscBCoarse = Math.round(v)
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fine")
        mapping: "bipolar"
        suffix: "c"
        to: synth5Controller.fineKnobScaling
        mapMin: -50
        mapMax: 50
        value: synth5Controller.oscBFine
        onMoved: v => synth5Controller.oscBFine = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Saw")
        checked: synth5Controller.oscBSaw
        onToggled: synth5Controller.oscBSaw = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Triangle")
        checked: synth5Controller.oscBTriangle
        onToggled: synth5Controller.oscBTriangle = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Pulse")
        checked: synth5Controller.oscBPulse
        onToggled: synth5Controller.oscBPulse = checked
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pulse Width")
        value: synth5Controller.oscBPulseWidth
        onMoved: v => synth5Controller.oscBPulseWidth = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Low Freq")
        checked: synth5Controller.oscBLowFreq
        onToggled: synth5Controller.oscBLowFreq = checked
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Drops Oscillator B to sub-audio rates for use as a per-voice modulation source")
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Keyboard")
        checked: synth5Controller.oscBKeyboardControl
        onToggled: synth5Controller.oscBKeyboardControl = checked
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Tracks keyboard pitch; off holds Oscillator B at a fixed pitch")
        Layout.fillWidth: true
    }
}
