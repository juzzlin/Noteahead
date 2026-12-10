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
    title: qsTr("Distortion")
    Layout.fillWidth: true

    RowLayout {
        anchors.fill: parent
        spacing: 15

        Knob {
            label: qsTr("Drive")
            value: bassSynthTdV2Controller.distDrive
            onMoved: v => bassSynthTdV2Controller.distDrive = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Tone")
            value: bassSynthTdV2Controller.distTone
            onMoved: v => bassSynthTdV2Controller.distTone = v
            Layout.fillWidth: true
        }

        Knob {
            label: qsTr("Level")
            value: bassSynthTdV2Controller.distLevel
            onMoved: v => bassSynthTdV2Controller.distLevel = v
            Layout.fillWidth: true
        }
    }
}
