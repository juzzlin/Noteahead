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
            controller: bassSynthTdController
            value: bassSynthTdController.lpfCutoff
            onMoved: v => bassSynthTdController.lpfCutoff = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Resonance")
            value: bassSynthTdController.lpfResonance
            onMoved: v => bassSynthTdController.lpfResonance = v
            Layout.fillWidth: true
        }

        FilterKnob {
            label: qsTr("HPF Cutoff")
            controller: bassSynthTdController
            isHpf: true
            value: bassSynthTdController.hpfCutoff
            onMoved: v => bassSynthTdController.hpfCutoff = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Env Mod")
            value: bassSynthTdController.envMod
            onMoved: v => bassSynthTdController.envMod = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Decay")
            value: bassSynthTdController.decay
            onMoved: v => bassSynthTdController.decay = v
            Layout.fillWidth: true
        }
    }
}
