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
    spacing: 12

    RowLayout {
        Layout.fillWidth: true
        spacing: 15

        ColumnLayout {
            Layout.preferredWidth: 220
            Layout.alignment: Qt.AlignTop
            spacing: 6

            SectionHeading {
                text: qsTr("Algorithm")
            }

            ComboBox {
                Layout.fillWidth: true
                model: kickSynthFmController.algorithmNames
                currentIndex: kickSynthFmController.algorithm
                onActivated: i => kickSynthFmController.algorithm = i
            }

            KickSynthFmDialog_AlgorithmDiagram {
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            color: Theme.separator
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 6

            SectionHeading {
                text: qsTr("Pitch & Feedback")
            }

            GridLayout {
                columns: 2
                columnSpacing: 15
                rowSpacing: 6
                Layout.fillWidth: true

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Knob {
                        label: qsTr("Tune")
                        mapping: "exponential"
                        mapMin: 20
                        mapMax: 300
                        suffix: "Hz"
                        value: kickSynthFmController.tune
                        onMoved: v => kickSynthFmController.tune = v
                        Layout.fillWidth: true
                    }

                    ComboBox {
                        id: noteCombo
                        model: kickSynthFmController.tuneNoteChoices
                        textRole: "label"
                        font.pixelSize: 11
                        implicitHeight: 26
                        topPadding: 1
                        bottomPadding: 1
                        Layout.preferredWidth: 70
                        Layout.alignment: Qt.AlignVCenter
                        displayText: currentIndex >= 0 && currentIndex < model.length ? model[currentIndex].note : qsTr("Note")
                        popup: ColumnsPopup {
                            comboBox: noteCombo
                        }
                        Binding {
                            target: noteCombo
                            property: "currentIndex"
                            value: kickSynthFmController.tuneNoteIndex
                        }
                        onActivated: idx => {
                            if (idx >= 0 && idx < model.length) {
                                kickSynthFmController.setTuneNote(model[idx].midiNote);
                            }
                        }
                        ToolTip.visible: hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("Sets Tune in Hz to a musical note.")
                    }
                }

                Knob {
                    label: qsTr("Feedback")
                    value: kickSynthFmController.feedback
                    onMoved: v => kickSynthFmController.feedback = v
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("P.Depth")
                    mapping: "cubicCentered"
                    mapMin: -48
                    mapMax: 48
                    suffix: " st"
                    value: kickSynthFmController.pitchDepth
                    onMoved: v => kickSynthFmController.pitchDepth = v
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("P.Decay")
                    mapping: "exponential"
                    mapMin: 0.001
                    mapMax: 1.0
                    suffix: "s"
                    value: kickSynthFmController.pitchDecay
                    onMoved: v => kickSynthFmController.pitchDecay = v
                    Layout.fillWidth: true
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: Theme.separator
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 15

        Repeater {
            model: kickSynthFmController.operators
            delegate: KickSynthFmDialog_Operator {
                required property var modelData
                op: modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
            }
        }
    }
}
