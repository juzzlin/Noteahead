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

SectionBox {
    title: qsTr("Filter")
    Layout.fillWidth: true

    RowLayout {
        anchors.fill: parent
        spacing: 15

        FilterKnob {
            label: qsTr("LPF Cutoff")
            controller: bassSynthTdV2Controller
            value: bassSynthTdV2Controller.lpfCutoff
            onMoved: v => bassSynthTdV2Controller.lpfCutoff = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Resonance")
            value: bassSynthTdV2Controller.lpfResonance
            onMoved: v => bassSynthTdV2Controller.lpfResonance = v
            Layout.fillWidth: true
        }

        FilterKnob {
            label: qsTr("HPF Cutoff")
            controller: bassSynthTdV2Controller
            isHpf: true
            value: bassSynthTdV2Controller.hpfCutoff
            onMoved: v => bassSynthTdV2Controller.hpfCutoff = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Env Mod")
            value: bassSynthTdV2Controller.envMod
            onMoved: v => bassSynthTdV2Controller.envMod = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Decay")
            value: bassSynthTdV2Controller.decay
            onMoved: v => bassSynthTdV2Controller.decay = v
            Layout.fillWidth: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Knob {
                label: qsTr("Amp Decay")
                suffix: "ms"
                mapping: "exponential"
                mapMin: 30
                mapMax: 10000
                value: bassSynthTdV2Controller.ampDecay
                opacity: bassSynthTdV2Controller.ampDecayLink ? 0.5 : 1.0
                onMoved: v => {
                    if (bassSynthTdV2Controller.ampDecayLink) {
                        bassSynthTdV2Controller.ampDecayLink = false;
                    }
                    bassSynthTdV2Controller.ampDecay = v;
                }
                Layout.fillWidth: true
            }

            CheckBox {
                text: qsTr("Link")
                checked: bassSynthTdV2Controller.ampDecayLink
                onToggled: bassSynthTdV2Controller.ampDecayLink = checked
                Layout.alignment: Qt.AlignHCenter
            }
        }
    }
}
