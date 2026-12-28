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

    property string section: "amp"

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.section === "amp"

        SectionHeading {
            text: qsTr("Amp Envelope")
            Layout.topMargin: 10
        }
        Knob {
            label: qsTr("Attack")
            mapping: "cubic"
            mapMin: 0.8
            mapMax: 5000
            suffix: "ms"
            value: synthSawController.ampAttack
            onMoved: v => synthSawController.ampAttack = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Decay")
            mapping: "cubic"
            mapMin: 5
            mapMax: 12000
            suffix: "ms"
            value: synthSawController.ampDecay
            onMoved: v => synthSawController.ampDecay = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Sustain")
            value: synthSawController.ampSustain
            onMoved: v => synthSawController.ampSustain = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Release")
            mapping: "cubic"
            mapMin: 5
            mapMax: 12000
            suffix: "ms"
            value: synthSawController.ampRelease
            onMoved: v => synthSawController.ampRelease = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Curve")
            value: synthSawController.ampCurve
            onMoved: v => synthSawController.ampCurve = v
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.section === "filter"

        SectionHeading {
            text: qsTr("Filter Envelope")
            Layout.topMargin: 10
        }
        CheckBox {
            text: qsTr("Link to Amp")
            checked: synthSawController.envLink
            onToggled: synthSawController.envLink = checked
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Syncs this envelope to the Amp envelope")
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Attack")
            mapping: "cubic"
            mapMin: 0.8
            mapMax: 5000
            suffix: "ms"
            value: synthSawController.filterAttack
            opacity: synthSawController.envLink ? 0.5 : 1.0
            onMoved: v => {
                if (synthSawController.envLink) {
                    synthSawController.envLink = false;
                }
                synthSawController.filterAttack = v;
            }
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Decay")
            mapping: "cubic"
            mapMin: 5
            mapMax: 12000
            suffix: "ms"
            value: synthSawController.filterDecay
            opacity: synthSawController.envLink ? 0.5 : 1.0
            onMoved: v => {
                if (synthSawController.envLink) {
                    synthSawController.envLink = false;
                }
                synthSawController.filterDecay = v;
            }
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Sustain")
            value: synthSawController.filterSustain
            opacity: synthSawController.envLink ? 0.5 : 1.0
            onMoved: v => {
                if (synthSawController.envLink) {
                    synthSawController.envLink = false;
                }
                synthSawController.filterSustain = v;
            }
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Release")
            mapping: "cubic"
            mapMin: 5
            mapMax: 12000
            suffix: "ms"
            value: synthSawController.filterRelease
            opacity: synthSawController.envLink ? 0.5 : 1.0
            onMoved: v => {
                if (synthSawController.envLink) {
                    synthSawController.envLink = false;
                }
                synthSawController.filterRelease = v;
            }
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Curve")
            value: synthSawController.filterCurve
            opacity: synthSawController.envLink ? 0.5 : 1.0
            onMoved: v => {
                if (synthSawController.envLink) {
                    synthSawController.envLink = false;
                }
                synthSawController.filterCurve = v;
            }
            Layout.fillWidth: true
        }
    }
}
