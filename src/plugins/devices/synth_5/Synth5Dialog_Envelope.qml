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
    id: root

    property bool amplitude: false
    readonly property string prefix: amplitude ? "amp" : "filter"

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop

    SectionHeading {
        text: root.amplitude ? qsTr("Amplifier Envelope") : qsTr("Filter Envelope")
        Layout.topMargin: 10
    }
    Knob {
        label: qsTr("Attack")
        value: synth5Controller[root.prefix + "Attack"]
        onMoved: v => synth5Controller[root.prefix + "Attack"] = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Decay")
        value: synth5Controller[root.prefix + "Decay"]
        onMoved: v => synth5Controller[root.prefix + "Decay"] = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Sustain")
        value: synth5Controller[root.prefix + "Sustain"]
        onMoved: v => synth5Controller[root.prefix + "Sustain"] = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Release")
        value: synth5Controller[root.prefix + "Release"]
        onMoved: v => synth5Controller[root.prefix + "Release"] = v
        Layout.fillWidth: true
    }
}
