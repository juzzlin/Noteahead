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
    ColumnLayout {
        spacing: 2
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Type")
        }
        ComboBox {
            // In SpaceFxDevice::FilterType order
            model: {
                languageService.activeLanguage;
                return ["LP", "BP", "HP", "Notch", qsTr("Formant"), "LP 24", "BP 24"];
            }
            currentIndex: spaceFxController.filterType
            onActivated: i => spaceFxController.filterType = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: spaceFxController.filterType === 4 ? qsTr("Vowel") : qsTr("Cutoff")
        suffix: spaceFxController.filterType === 4 ? "%" : "Hz"
        mapping: spaceFxController.filterType === 4 ? "linear" : "exponential"
        mapMin: spaceFxController.filterType === 4 ? 0 : 20
        mapMax: spaceFxController.filterType === 4 ? Constants.uiInternalScaling : 20000
        value: spaceFxController.cutoff
        onMoved: v => spaceFxController.cutoff = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Resonance")
        value: spaceFxController.resonance
        onMoved: v => spaceFxController.resonance = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Stereo Offset")
        mapping: "bipolar"
        mapMin: -100
        mapMax: 100
        value: spaceFxController.stereoOffset
        onMoved: v => spaceFxController.stereoOffset = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Drive")
        value: spaceFxController.drive
        onMoved: v => spaceFxController.drive = v
        Layout.fillWidth: true
    }
}
