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

    property string section: "main"

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.section === "main"

        SectionHeading {
            text: qsTr("Non-Linear Filter")
            Layout.topMargin: 10
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: Constants.dropDownBottomMargin
            Label {
                text: qsTr("Model")
            }
            ComboBox {
                model: {
                    languageService.activeLanguage;
                    return [qsTr("Ladder (24 dB)"), qsTr("MS (Sallen-Key)"), qsTr("SVF (12 dB)")];
                }
                currentIndex: synthSawController.filterModel
                onActivated: i => synthSawController.filterModel = i
                Layout.fillWidth: true
            }
        }
        Knob {
            label: qsTr("Cutoff")
            mapping: "exponentialHz"
            suffix: "Hz"
            mapMin: 20
            mapMax: 20000
            value: synthSawController.cutoff
            onMoved: v => synthSawController.cutoff = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Resonance")
            value: synthSawController.resonance
            onMoved: v => synthSawController.resonance = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Drive")
            value: synthSawController.filterDrive
            onMoved: v => synthSawController.filterDrive = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Stereo Width")
            value: synthSawController.filterWidth
            onMoved: v => synthSawController.filterWidth = v
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.section === "mod"

        SectionHeading {
            text: qsTr("Filter Mod & Phase")
            Layout.topMargin: 10
        }
        Knob {
            label: qsTr("Env Amount")
            mapping: "bipolar"
            mapMin: -100
            mapMax: 100
            suffix: "%"
            value: synthSawController.filterEnvAmount
            onMoved: v => synthSawController.filterEnvAmount = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Key Tracking")
            value: synthSawController.filterKeyTrack
            onMoved: v => synthSawController.filterKeyTrack = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Velocity -> Filter")
            value: synthSawController.velocityToFilter
            onMoved: v => synthSawController.velocityToFilter = v
            Layout.fillWidth: true
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: Constants.dropDownBottomMargin
            Label {
                text: qsTr("Phase Mode")
            }
            ComboBox {
                model: {
                    languageService.activeLanguage;
                    return [qsTr("Free"), qsTr("Retrigger")];
                }
                currentIndex: synthSawController.phaseMode
                onActivated: i => synthSawController.phaseMode = i
                Layout.fillWidth: true
            }
        }
        Knob {
            label: qsTr("Phase Random")
            value: synthSawController.phaseRandom
            onMoved: v => synthSawController.phaseRandom = v
            Layout.fillWidth: true
        }
    }
}
