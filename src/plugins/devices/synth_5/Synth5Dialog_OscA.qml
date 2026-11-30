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
        text: qsTr("Oscillator A")
        samples: {
            synth5Controller.oscillatorPreviewRevision;
            return synth5Controller.oscillatorPreview(0, heading.previewPoints);
        }
        dimmed: synth5Controller.oscALevel === 0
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
        value: synth5Controller.oscACoarse
        onMoved: v => synth5Controller.oscACoarse = Math.round(v)
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Saw")
        checked: synth5Controller.oscASaw
        onToggled: synth5Controller.oscASaw = checked
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Pulse")
        checked: synth5Controller.oscAPulse
        onToggled: synth5Controller.oscAPulse = checked
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Pulse Width")
        value: synth5Controller.oscAPulseWidth
        onMoved: v => synth5Controller.oscAPulseWidth = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Sync")
        checked: synth5Controller.oscASync
        onToggled: synth5Controller.oscASync = checked
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Hard-syncs Oscillator A's phase to Oscillator B")
        Layout.fillWidth: true
    }
}
