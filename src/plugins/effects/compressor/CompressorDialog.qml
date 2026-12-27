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
import QtQuick.Window 2.15
import Noteahead 1.0
import "../Components"

EffectDialog {
    id: root
    title: "<strong>" + qsTr("Compressor Parameters (Slot %1)").arg(effectIndex + 1) + "</strong>"
    width: parent ? parent.width * Constants.defaultDialogScale : 650
    height: parent ? parent.height * Constants.defaultDialogScale : 550

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16

        EffectPresetRow {
            effectIndex: root.effectIndex
        }

        ScrollView {
            id: parametersScrollView
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical.policy: ScrollBar.AsNeeded
            Layout.fillWidth: true
            Layout.fillHeight: true

            RowLayout {
                width: parametersScrollView.availableWidth
                spacing: 30

                GridLayout {
                    columns: 3
                    columnSpacing: 30
                    rowSpacing: 20
                    Layout.fillWidth: true

                    Knob {
                        Layout.row: 0
                        Layout.column: 0
                        label: qsTr("Threshold")
                        suffix: "dB"
                        from: -60
                        to: 0
                        value: {
                            effectRackController.revision;
                            return -60 + effectRackController.parameterValue(root.effectIndex, NahdXml.threshold) * 60;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.threshold, (v + 60) / 60)
                        Layout.fillWidth: true
                    }

                    Knob {
                        Layout.row: 0
                        Layout.column: 1
                        label: qsTr("Ratio")
                        suffix: ":1"
                        from: 1
                        to: 20
                        value: {
                            effectRackController.revision;
                            return 1 + effectRackController.parameterValue(root.effectIndex, NahdXml.ratio) * 19;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.ratio, (v - 1) / 19)
                        Layout.fillWidth: true
                    }

                    Knob {
                        Layout.row: 0
                        Layout.column: 2
                        label: qsTr("Knee")
                        suffix: "dB"
                        from: 0
                        to: 24
                        value: {
                            effectRackController.revision;
                            return effectRackController.parameterValue(root.effectIndex, NahdXml.knee) * 24;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.knee, v / 24)
                        Layout.fillWidth: true
                    }

                    Knob {
                        Layout.row: 1
                        Layout.column: 0
                        label: qsTr("Attack")
                        suffix: "ms"
                        mapping: "exponential"
                        mapMin: 0.1
                        mapMax: 500
                        from: 0
                        to: 1000
                        value: {
                            effectRackController.revision;
                            return effectRackController.parameterValue(root.effectIndex, NahdXml.attack) * 1000;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.attack, v / 1000)
                        Layout.fillWidth: true
                    }

                    Knob {
                        Layout.row: 1
                        Layout.column: 1
                        label: qsTr("Release")
                        suffix: "ms"
                        mapping: "exponential"
                        mapMin: 1.0
                        mapMax: 2000
                        from: 0
                        to: 1000
                        enabled: !root.autoReleaseEnabled
                        opacity: root.autoReleaseEnabled ? 0.45 : 1.0
                        value: {
                            effectRackController.revision;
                            return effectRackController.parameterValue(root.effectIndex, NahdXml.release) * 1000;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.release, v / 1000)
                        Layout.fillWidth: true
                    }

                    Knob {
                        Layout.row: 1
                        Layout.column: 2
                        label: qsTr("Makeup")
                        suffix: "dB"
                        from: -12
                        to: 12
                        value: {
                            effectRackController.revision;
                            return -12 + effectRackController.parameterValue(root.effectIndex, NahdXml.makeup) * 24;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.makeup, (v + 12) / 24)
                        Layout.fillWidth: true
                    }

                    Knob {
                        Layout.row: 2
                        Layout.column: 0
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

                    ColumnLayout {
                        Layout.row: 2
                        Layout.column: 1
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Label {
                                text: qsTr("Detector:")
                                font.bold: true
                            }
                            ComboBox {
                                id: detectorModeCombo
                                Layout.fillWidth: true
                                model: [qsTr("Peak"), qsTr("RMS")]
                                currentIndex: {
                                    effectRackController.revision;
                                    return effectRackController.parameterValue(root.effectIndex, NahdXml.mode);
                                }
                                onActivated: index => effectRackController.setParameterValue(root.effectIndex, NahdXml.mode, index)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Label {
                                text: qsTr("Auto Release:")
                                font.bold: true
                            }
                            Switch {
                                checked: root.autoReleaseEnabled
                                onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.autoRelease, checked ? 1 : 0)
                            }
                        }
                    }

                    RowLayout {
                        Layout.row: 3
                        Layout.column: 0
                        Layout.columnSpan: 3
                        Layout.fillWidth: true
                        spacing: 10
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            spacing: 4
                            Label {
                                text: qsTr("Side Chain Source:")
                                font.bold: true
                            }
                            ComboBox {
                                id: sideChainCombo
                                Layout.fillWidth: true
                                model: {
                                    // A JS block is not a translation binding, so a language change does not re-evaluate it
                                    // on its own. Reading the active language makes the dependency explicit.
                                    languageService.activeLanguage;
                                    deviceRackController.revision;
                                    let items = [qsTr("None")];
                                    for (let i = 0; i < deviceRackController.deviceCount; i++) {
                                        // The type and the tracks are what identify a source, the way the Device Rack names one.
                                        // An empty slot has neither and stays a bare number.
                                        const typeName = deviceRackController.deviceTypeName(i);
                                        const trackNames = deviceRackController.trackNames(i);
                                        if (typeName === "") {
                                            items.push(qsTr("Device %1").arg(i + 1));
                                        } else if (trackNames === "") {
                                            items.push(qsTr("Device %1: %2").arg(i + 1).arg(typeName));
                                        } else {
                                            items.push(qsTr("Device %1: %2 — %3").arg(i + 1).arg(typeName).arg(trackNames));
                                        }
                                    }
                                    return items;
                                }
                                // The labels name the device and the tracks it plays on, so they run long: the list
                                // opens as wide as its longest entry, as far as the window allows, rather than eliding
                                // them all to the box's width.
                                popup.width: Math.max(width, Math.min(longestLabelWidth + 2 * edgeMargin + leftPadding + rightPadding, (Window.width > 0 ? Window.width : 1024) - 2 * edgeMargin))
                                popup.leftMargin: edgeMargin
                                popup.rightMargin: edgeMargin
                                readonly property int edgeMargin: 10
                                readonly property real longestLabelWidth: model.reduce((widest, label) => Math.max(widest, labelMetrics.advanceWidth(label)), 0)
                                FontMetrics {
                                    id: labelMetrics
                                    font: sideChainCombo.font
                                }
                                ToolTip.visible: hovered && currentIndex > 0 && contentItem.truncated === true
                                ToolTip.text: displayText
                                ToolTip.delay: Constants.toolTipDelay
                                currentIndex: {
                                    effectRackController.revision;
                                    return effectRackController.parameterValue(root.effectIndex, NahdXml.sideChainSourceDevice) + 1;
                                }
                                onActivated: index => effectRackController.setParameterValue(root.effectIndex, NahdXml.sideChainSourceDevice, index - 1)
                            }
                        }
                        FilterKnob {
                            label: qsTr("HPF")
                            isHpf: true
                            value: {
                                effectRackController.revision;
                                return effectRackController.parameterValue(root.effectIndex, NahdXml.sideChainHpf) * Constants.uiInternalScaling;
                            }
                            onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.sideChainHpf, v / Constants.uiInternalScaling)
                        }
                        FilterKnob {
                            label: qsTr("LPF")
                            value: {
                                effectRackController.revision;
                                return effectRackController.parameterValue(root.effectIndex, NahdXml.sideChainLpf) * Constants.uiInternalScaling;
                            }
                            onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.sideChainLpf, v / Constants.uiInternalScaling)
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
                        height: 150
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

                        // The average, the reduction Makeup has to put back
                        Rectangle {
                            visible: root.averageReductionDb < -0.05
                            x: 1
                            y: 2 + Math.min(parent.height - 4, (Math.abs(root.averageReductionDb) / 30.0) * (parent.height - 4)) - 1
                            width: parent.width - 2
                            height: 2
                            color: Theme.textBright
                        }

                        // Tick marks
                        Item {
                            anchors.fill: parent
                            anchors.margins: 2
                            Repeater {
                                model: 7 // 0, -5, -10, -15, -20, -25, -30
                                Rectangle {
                                    width: parent.width
                                    height: 1
                                    color: Theme.separatorStrong
                                    opacity: 0.5
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: (index / 6) * parent.height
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
                    MakeupMatch {
                        compact: true
                        averageDb: root.averageReductionDb
                        Layout.alignment: Qt.AlignHCenter
                        onMatchClicked: dialogModel.matchMakeup()
                    }
                }
            } // RowLayout
        } // ScrollView
    } // ColumnLayout

    property real currentReductionDb: 0.0
    property real averageReductionDb: 0.0
    readonly property bool autoReleaseEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.autoRelease) > 0.5;
    }

    Timer {
        interval: 33 // ~30 FPS
        running: root.opened
        repeat: true
        onTriggered: {
            root.currentReductionDb = dialogModel.reductionDb();
            root.averageReductionDb = dialogModel.averageReductionDb();
        }
    }

    CompressorDialogModel {
        id: dialogModel
        rack: effectRackController
        effectIndex: root.effectIndex
    }
}
