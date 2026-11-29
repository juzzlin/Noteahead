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

EffectDialog {
    id: root
    title: "<strong>" + qsTr("Limiter Parameters (Slot %1)").arg(effectIndex + 1) + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.effectDialogScale : 560
    height: parent ? parent.height * Constants.effectDialogScale : 460

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    ScrollView {
        id: dialogScrollView
        anchors.fill: parent
        anchors.margins: 2
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AsNeeded

        ColumnLayout {
            width: dialogScrollView.availableWidth
            spacing: 20

            EffectPresetRow {
                effectIndex: root.effectIndex
                showWhenEmpty: true
            }

            RowLayout {
                spacing: 30
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    spacing: 20
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop

                    GridLayout {
                        columns: 2
                        columnSpacing: 30
                        rowSpacing: 20
                        Layout.fillWidth: true

                        Knob {
                            Layout.row: 0
                            Layout.column: 0
                            label: qsTr("Threshold")
                            suffix: "dB"
                            from: -24
                            to: 0
                            value: {
                                effectRackController.revision;
                                return -24 + effectRackController.parameterValue(root.effectIndex, NahdXml.threshold) * 24;
                            }
                            onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.threshold, (v + 24) / 24)
                            Layout.fillWidth: true
                        }

                        Knob {
                            Layout.row: 0
                            Layout.column: 1
                            label: qsTr("Ceiling")
                            suffix: "dB"
                            from: -3
                            to: 0
                            stepSize: 0.1
                            value: {
                                effectRackController.revision;
                                return -3 + effectRackController.parameterValue(root.effectIndex, NahdXml.ceiling) * 3;
                            }
                            onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.ceiling, (v + 3) / 3)
                            Layout.fillWidth: true
                        }

                        Knob {
                            Layout.row: 1
                            Layout.column: 0
                            label: qsTr("Release")
                            suffix: "ms"
                            mapping: "exponential"
                            mapMin: 1.0
                            mapMax: 1000
                            from: 0
                            to: 1000
                            value: {
                                effectRackController.revision;
                                return effectRackController.parameterValue(root.effectIndex, NahdXml.release) * 1000;
                            }
                            onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.release, v / 1000)
                            Layout.fillWidth: true
                        }

                        Knob {
                            Layout.row: 1
                            Layout.column: 1
                            label: qsTr("Lookahead")
                            suffix: "ms"
                            from: 0
                            to: 10
                            value: {
                                effectRackController.revision;
                                return effectRackController.parameterValue(root.effectIndex, NahdXml.lookahead) * 10;
                            }
                            onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.lookahead, v / 10)
                            Layout.fillWidth: true
                        }
                    }

                    RowLayout {
                        spacing: 20
                        Layout.fillWidth: true

                        Label {
                            text: qsTr("Boost")
                            font.bold: true
                        }

                        Switch {
                            checked: {
                                effectRackController.revision;
                                return effectRackController.parameterValue(root.effectIndex, NahdXml.boost) > 0.5;
                            }
                            onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.boost, checked ? 1 : 0)
                        }

                        Label {
                            text: qsTr("Lift threshold to ceiling for maximum loudness")
                            color: Theme.textSecondary
                            font.italic: true
                            font.pointSize: 10
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                // Gain Reduction Meter
                ColumnLayout {
                    spacing: 5
                    Layout.alignment: Qt.AlignTop
                    Label {
                        text: qsTr("Reduction")
                        font.bold: true
                        Layout.alignment: Qt.AlignHCenter
                    }
                    Rectangle {
                        id: meterContainer
                        width: 30
                        height: 260
                        color: Theme.surfaceSunken
                        border.color: Theme.borderSubtle
                        Layout.alignment: Qt.AlignHCenter

                        Rectangle {
                            id: meterFill
                            anchors.top: parent.top
                            anchors.topMargin: 2
                            width: parent.width - 4
                            anchors.horizontalCenter: parent.horizontalCenter
                            height: Math.min(parent.height - 4, (Math.abs(root.currentReductionDb) / 30.0) * (parent.height - 4))
                            color: themeService.accentColor
                        }

                        // Tick marks
                        Item {
                            anchors.fill: parent
                            Repeater {
                                model: 7 // 0, -5, -10, -15, -20, -25, -30
                                Rectangle {
                                    width: parent.width - 2
                                    height: 1
                                    color: Theme.separatorStrong
                                    opacity: 0.5
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: 2 + (index / 6) * (parent.height - 5)
                                }
                            }
                        }
                    }
                    Label {
                        text: root.currentReductionDb.toFixed(1) + " dB"
                        color: themeService.accentColor
                        font.family: "Monospace"
                        Layout.alignment: Qt.AlignHCenter
                    }
                }
            }
        }
    }

    property real currentReductionDb: 0.0

    Timer {
        interval: 33 // ~30 FPS
        running: root.opened
        repeat: true
        onTriggered: {
            root.currentReductionDb = dialogModel.reductionDb();
        }
    }

    LimiterDialogModel {
        id: dialogModel
        rack: effectRackController
        effectIndex: root.effectIndex
    }
}
