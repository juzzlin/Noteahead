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
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import QtQuick.Layouts 1.15
import Noteahead 1.0
import "../Components"

ColumnLayout {
    id: root

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    spacing: 10

    RowLayout {
        Layout.fillWidth: true
        spacing: 10

        SectionHeading {
            text: qsTr("Noise")
        }

        CheckBox {
            text: qsTr("Enabled")
            checked: kickSynthFmController.noiseEnabled
            onToggled: kickSynthFmController.noiseEnabled = checked
        }

        Item {
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 10
        opacity: kickSynthFmController.noiseEnabled ? 1.0 : 0.45

        RowLayout {
            Layout.fillWidth: true
            spacing: 15

            ColumnLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("Filter")
                }
                ComboBox {
                    Layout.fillWidth: true
                    model: kickSynthFmController.noiseFilterModeNames
                    currentIndex: kickSynthFmController.noiseFilterMode
                    onActivated: i => kickSynthFmController.noiseFilterMode = i
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("FM Target")
                }
                ComboBox {
                    Layout.fillWidth: true
                    model: ["Op 1", "Op 2", "Op 3", "Op 4"]
                    currentIndex: kickSynthFmController.noiseTarget
                    onActivated: i => kickSynthFmController.noiseTarget = i
                }
            }
        }

        GridLayout {
            columns: 4
            columnSpacing: 15
            rowSpacing: 8
            Layout.fillWidth: true

            Knob {
                label: qsTr("Level")
                value: kickSynthFmController.noiseLevel
                onMoved: v => kickSynthFmController.noiseLevel = v
            }
            Knob {
                label: qsTr("FM")
                value: kickSynthFmController.noiseModulation
                onMoved: v => kickSynthFmController.noiseModulation = v
                ToolTip.visible: hovered
                ToolTip.text: qsTr("How much the noise modulates the target operator's phase.")
            }
            Knob {
                label: qsTr("Cutoff")
                mapping: "exponential"
                mapMin: 20
                mapMax: 20000
                suffix: "Hz"
                value: kickSynthFmController.noiseCutoff
                onMoved: v => kickSynthFmController.noiseCutoff = v
            }
            Knob {
                label: qsTr("Reso")
                value: kickSynthFmController.noiseResonance
                onMoved: v => kickSynthFmController.noiseResonance = v
            }
            Knob {
                label: qsTr("Attack")
                mapping: "cubic"
                mapMin: 0
                mapMax: 1.0
                suffix: "s"
                value: kickSynthFmController.noiseAttack
                onMoved: v => kickSynthFmController.noiseAttack = v
            }
            Knob {
                label: qsTr("Decay")
                mapping: "exponential"
                mapMin: 0.005
                mapMax: 8.0
                suffix: "s"
                value: kickSynthFmController.noiseDecay
                onMoved: v => kickSynthFmController.noiseDecay = v
            }
            Knob {
                label: qsTr("Curve")
                value: kickSynthFmController.noiseCurve
                onMoved: v => kickSynthFmController.noiseCurve = v
            }
        }
    }
}
