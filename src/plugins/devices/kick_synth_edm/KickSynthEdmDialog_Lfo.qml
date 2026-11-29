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

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    spacing: 6

    function knobValue(key) {
        kickSynthEdmController.knobRevision;
        return kickSynthEdmController.knob(key);
    }
    function choiceOf(key) {
        kickSynthEdmController.knobRevision;
        return kickSynthEdmController.choice(key);
    }

    readonly property bool synced: choiceOf(NahdXml.lfoMode) === 1

    RowLayout {
        Layout.fillWidth: true
        SectionHeading {
            text: qsTr("LFO")
        }
        LfoLed {
            controller: kickSynthEdmController
            lfoIndex: 0
        }
        Item {
            Layout.fillWidth: true
        }
        CheckBox {
            text: qsTr("Free Run")
            checked: {
                kickSynthEdmController.knobRevision;
                return kickSynthEdmController.isOn(-1, NahdXml.lfoFreeRun);
            }
            onToggled: kickSynthEdmController.setOn(-1, NahdXml.lfoFreeRun, checked)
            ToolTip.visible: hovered
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.text: qsTr("Runs on regardless of the hits. Off, every hit restarts the LFO, so it moves every hit the same way.")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: 20

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop

            Label {
                text: qsTr("Target")
            }
            ComboBox {
                model: kickSynthEdmController.lfoTargetNames
                currentIndex: root.choiceOf(NahdXml.lfoTarget)
                onActivated: i => kickSynthEdmController.setChoice(NahdXml.lfoTarget, i)
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("Waveform")
            }
            ComboBox {
                model: kickSynthEdmController.lfoWaveformNames
                currentIndex: root.choiceOf(NahdXml.lfoWaveform)
                onActivated: i => kickSynthEdmController.setChoice(NahdXml.lfoWaveform, i)
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("Mode")
            }
            ComboBox {
                model: kickSynthEdmController.lfoModeNames
                currentIndex: root.choiceOf(NahdXml.lfoMode)
                onActivated: i => kickSynthEdmController.setChoice(NahdXml.lfoMode, i)
                Layout.fillWidth: true
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop

            Knob {
                label: qsTr("Intensity")
                mapping: "cubicCentered"
                mapMin: -100
                mapMax: 100
                value: root.knobValue(NahdXml.lfoIntensity)
                onMoved: v => kickSynthEdmController.setKnob(NahdXml.lfoIntensity, v)
                Layout.fillWidth: true
            }
            Knob {
                label: qsTr("Rate")
                mapping: "lfoFrequency"
                mapMin: 0.05
                mapMax: 20
                suffix: "Hz"
                visible: !root.synced
                value: root.knobValue(NahdXml.lfoRate)
                onMoved: v => kickSynthEdmController.setKnob(NahdXml.lfoRate, v)
                Layout.fillWidth: true
            }
            SyncSlider {
                label: qsTr("Rate")
                visible: root.synced
                value: root.knobValue(NahdXml.lfoRate)
                onMoved: v => kickSynthEdmController.setKnob(NahdXml.lfoRate, v)
                Layout.fillWidth: true
            }
            Knob {
                label: qsTr("Rate Divider")
                mapping: "integer"
                suffix: ""
                from: 1
                to: kickSynthEdmController.maxLfoRateDivider
                stepSize: 1
                value: root.choiceOf(NahdXml.lfoRateDivider)
                onMoved: v => kickSynthEdmController.setChoice(NahdXml.lfoRateDivider, Math.round(v))
                Layout.fillWidth: true
                ToolTip.visible: hovered
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.text: qsTr("Divides the Rate by up to %1, in both modes.").arg(kickSynthEdmController.maxLfoRateDivider)
            }
        }
    }

}
