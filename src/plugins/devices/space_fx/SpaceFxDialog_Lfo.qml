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
        text: qsTr("LFO")
        Layout.topMargin: 10
    }
    ColumnLayout {
        spacing: 2
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Waveform")
        }
        ComboBox {
            // In Lfo::Waveform order, plus SpaceFxDevice::SmoothRandomWaveform
            model: {
                languageService.activeLanguage;
                return [qsTr("Saw"), qsTr("Triangle"), qsTr("Square"), qsTr("Sine"), qsTr("Random"), qsTr("Smooth Random")];
            }
            currentIndex: spaceFxController.lfoWaveform
            onActivated: i => spaceFxController.lfoWaveform = i
            Layout.fillWidth: true
        }
    }
    CheckBox {
        text: qsTr("Sync")
        checked: spaceFxController.lfoSync
        onToggled: spaceFxController.lfoSync = checked
    }
    ColumnLayout {
        spacing: 2
        visible: spaceFxController.lfoSync
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Rate")
        }
        ComboBox {
            model: spaceFxController.lfoSyncNames
            currentIndex: spaceFxController.lfoSyncDivision
            onActivated: i => spaceFxController.lfoSyncDivision = i
            Layout.fillWidth: true
        }
    }
    Knob {
        visible: !spaceFxController.lfoSync
        label: qsTr("Rate")
        suffix: "Hz"
        mapping: "exponential"
        mapMin: 0.05
        mapMax: 50
        value: spaceFxController.lfoRate
        onMoved: v => spaceFxController.lfoRate = v
        Layout.fillWidth: true
    }
    SpaceFxDialog_Route {
        isLfo: true
        target1: spaceFxController.lfoTarget1
        target2: spaceFxController.lfoTarget2
        depth1: spaceFxController.lfoDepth1
        depth2: spaceFxController.lfoDepth2
        onTarget1Activated: target => spaceFxController.lfoTarget1 = target
        onTarget2Activated: target => spaceFxController.lfoTarget2 = target
        onDepth1Moved: depth => spaceFxController.lfoDepth1 = depth
        onDepth2Moved: depth => spaceFxController.lfoDepth2 = depth
    }
}
