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
        text: qsTr("Filter")
        Layout.topMargin: 10
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Rev 3 (CEM3320)"), qsTr("Rev 2 (SSM2040)")];
            }
            currentIndex: synth5Controller.filterRevision
            onActivated: i => synth5Controller.filterRevision = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: qsTr("Cutoff")
        mapping: "exponentialHz"
        suffix: "Hz"
        mapMin: 20
        mapMax: 20000
        value: synth5Controller.cutoff
        onMoved: v => synth5Controller.cutoff = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Resonance")
        value: synth5Controller.resonance
        onMoved: v => synth5Controller.resonance = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Env Amount")
        value: synth5Controller.envAmount
        onMoved: v => synth5Controller.envAmount = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Keyboard")
        value: synth5Controller.keyTrack
        onMoved: v => synth5Controller.keyTrack = v
        Layout.fillWidth: true
    }
}
