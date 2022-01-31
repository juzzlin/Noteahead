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
        text: qsTr("Oscillator 2")
        // The revision is what a control change moves; the call itself has nothing to depend on
        samples: {
            wavetableSynthController.oscillatorPreviewRevision;
            return wavetableSynthController.oscillatorPreview(1, heading.previewPoints);
        }
        dimmed: wavetableSynthController.osc2Level === 0
        Layout.fillWidth: true
        Layout.topMargin: 10
    }

    ComboBox {
        model: wavetableSynthController.octaveNames
        currentIndex: wavetableSynthController.octaveNames.length > 0 ? wavetableSynthController.osc2Octave + 2 : 0
        onActivated: i => wavetableSynthController.osc2Octave = i - 2
        Layout.fillWidth: true
    }

    Knob {
        label: qsTr("Position")
        value: wavetableSynthController.osc2Pos
        onMoved: v => wavetableSynthController.osc2Pos = v
        Layout.fillWidth: true
    }

    Knob {
        label: qsTr("Pitch")
        mapping: "cubicCentered"
        mapMin: -1200
        mapMax: 1200
        suffix: "c"
        value: wavetableSynthController.osc2Pitch
        onMoved: v => wavetableSynthController.osc2Pitch = v
        Layout.fillWidth: true
    }

    Knob {
        label: qsTr("Level")
        value: wavetableSynthController.osc2Level
        onMoved: v => wavetableSynthController.osc2Level = v
        Layout.fillWidth: true
    }

    RowLayout {
        CheckBox {
            text: qsTr("Sync")
            checked: wavetableSynthController.osc2Sync
            onToggled: wavetableSynthController.osc2Sync = checked
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.timeout: Constants.toolTipTimeout
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Hard sync to Oscillator 1: Oscillator 2 restarts its cycle every time Oscillator 1 starts a new one")
        }
        CheckBox {
            text: qsTr("Ring")
            checked: wavetableSynthController.osc2Ring
            onToggled: wavetableSynthController.osc2Ring = checked
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.timeout: Constants.toolTipTimeout
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Ring modulation with Oscillator 1: Oscillator 2 sounds as its product with Oscillator 1, at Oscillator 2's level")
        }
    }
}
