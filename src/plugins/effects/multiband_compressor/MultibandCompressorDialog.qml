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
    property var bandReductionDb: [0.0, 0.0, 0.0]
    property var bandAverageReductionDb: [0.0, 0.0, 0.0]
    title: "<strong>" + qsTr("Multiband Compressor (Slot %1)").arg(effectIndex + 1) + "</strong>"
    height: parent ? parent.height * Constants.defaultDialogScale : 600
    width: parent ? parent.width * Constants.defaultDialogScale : 800

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16

        EffectPresetRow {
            effectIndex: root.effectIndex
            showWhenEmpty: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 20

            Knob {
                label: qsTr("Low/Mid")
                suffix: "Hz"
                mapping: "logFrequency"
                mapMin: 20
                mapMax: 20000
                from: 0
                to: 1000
                value: {
                    effectRackController.revision;
                    return effectRackController.parameterValue(root.effectIndex, NahdXml.crossoverFreq(0)) * 1000;
                }
                onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.crossoverFreq(0), v / 1000)
            }

            Knob {
                label: qsTr("Mid/High")
                suffix: "Hz"
                mapping: "logFrequency"
                mapMin: 20
                mapMax: 20000
                from: 0
                to: 1000
                value: {
                    effectRackController.revision;
                    return effectRackController.parameterValue(root.effectIndex, NahdXml.crossoverFreq(1)) * 1000;
                }
                onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.crossoverFreq(1), v / 1000)
            }

            Knob {
                label: qsTr("Output")
                suffix: "dB"
                from: -12
                to: 12
                value: {
                    effectRackController.revision;
                    return -12 + effectRackController.parameterValue(root.effectIndex, NahdXml.gain) * 24;
                }
                onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.gain, (v + 12) / 24)
            }

            ColumnLayout {
                spacing: 5
                Label {
                    text: qsTr("Detector")
                    font.bold: true
                    font.pixelSize: 11
                    color: Theme.textSecondary
                }
                ComboBox {
                    implicitWidth: 110
                    model: [qsTr("Peak"), qsTr("RMS")]
                    currentIndex: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.mode);
                    }
                    onActivated: index => effectRackController.setParameterValue(root.effectIndex, NahdXml.mode, index)
                }
            }

            ColumnLayout {
                spacing: 5
                Layout.fillWidth: true
                Label {
                    text: qsTr("Side Chain Source")
                    font.bold: true
                    font.pixelSize: 11
                    color: Theme.textSecondary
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
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.separator
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 20

            Repeater {
                model: [qsTr("Low"), qsTr("Mid"), qsTr("High")]
                delegate: BandSettings {
                    bandIndex: index
                    bandName: modelData
                    effectIndex: root.effectIndex
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                }
            }
        }
    }

    component BandSettings: RowLayout {
        id: band
        property int bandIndex: -1
        property int effectIndex: -1
        property string bandName: ""
        spacing: 12

        // Every band but the first is fenced off from the one before it.
        Rectangle {
            width: 1
            color: Theme.separator
            visible: band.bandIndex > 0
            Layout.fillHeight: true
            Layout.rightMargin: 8
        }

        ColumnLayout {
            spacing: 12
            Layout.fillWidth: true
            Layout.fillHeight: true

            Label {
                text: "<strong>" + band.bandName + "</strong>"
                font.pointSize: 12
                color: themeService.accentColor
                Layout.alignment: Qt.AlignHCenter
            }

            GridLayout {
                columns: 2
                columnSpacing: 15
                rowSpacing: 12
                Layout.fillWidth: true

                Knob {
                    label: qsTr("Threshold")
                    suffix: "dB"
                    from: -60
                    to: 0
                    value: {
                        effectRackController.revision;
                        return -60 + effectRackController.parameterValue(band.effectIndex, NahdXml.bandThreshold(band.bandIndex)) * 60;
                    }
                    onMoved: v => effectRackController.setParameterValue(band.effectIndex, NahdXml.bandThreshold(band.bandIndex), (v + 60) / 60)
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("Ratio")
                    suffix: ":1"
                    from: 1
                    to: 20
                    value: {
                        effectRackController.revision;
                        return 1 + effectRackController.parameterValue(band.effectIndex, NahdXml.bandRatio(band.bandIndex)) * 19;
                    }
                    onMoved: v => effectRackController.setParameterValue(band.effectIndex, NahdXml.bandRatio(band.bandIndex), (v - 1) / 19)
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("Attack")
                    suffix: "ms"
                    mapping: "exponential"
                    mapMin: 0.1
                    mapMax: 500
                    from: 0
                    to: 1000
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(band.effectIndex, NahdXml.bandAttack(band.bandIndex)) * 1000;
                    }
                    onMoved: v => effectRackController.setParameterValue(band.effectIndex, NahdXml.bandAttack(band.bandIndex), v / 1000)
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("Release")
                    suffix: "ms"
                    mapping: "exponential"
                    mapMin: 1
                    mapMax: 2000
                    from: 0
                    to: 1000
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(band.effectIndex, NahdXml.bandRelease(band.bandIndex)) * 1000;
                    }
                    onMoved: v => effectRackController.setParameterValue(band.effectIndex, NahdXml.bandRelease(band.bandIndex), v / 1000)
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("Knee")
                    suffix: "dB"
                    from: 0
                    to: 24
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(band.effectIndex, NahdXml.bandKnee(band.bandIndex)) * 24;
                    }
                    onMoved: v => effectRackController.setParameterValue(band.effectIndex, NahdXml.bandKnee(band.bandIndex), v / 24)
                    Layout.fillWidth: true
                }

                Knob {
                    label: qsTr("Makeup")
                    suffix: "dB"
                    from: -12
                    to: 12
                    value: {
                        effectRackController.revision;
                        return -12 + effectRackController.parameterValue(band.effectIndex, NahdXml.bandMakeup(band.bandIndex)) * 24;
                    }
                    onMoved: v => effectRackController.setParameterValue(band.effectIndex, NahdXml.bandMakeup(band.bandIndex), (v + 12) / 24)
                    Layout.fillWidth: true
                }
            }

            RowLayout {
                spacing: 10
                Layout.alignment: Qt.AlignHCenter

                Switch {
                    text: qsTr("Bypass")
                    checked: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(band.effectIndex, NahdXml.bandBypass(band.bandIndex)) > 0.5;
                    }
                    onToggled: effectRackController.setParameterValue(band.effectIndex, NahdXml.bandBypass(band.bandIndex), checked ? 1 : 0)
                }

                Switch {
                    text: qsTr("Solo")
                    checked: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(band.effectIndex, NahdXml.bandSolo(band.bandIndex)) > 0.5;
                    }
                    onToggled: effectRackController.setParameterValue(band.effectIndex, NahdXml.bandSolo(band.bandIndex), checked ? 1 : 0)
                }
            }

            Item {
                Layout.fillHeight: true
            }
        }

        Rectangle {
            width: 1
            color: Theme.separator
            Layout.fillHeight: true
        }

        ColumnLayout {
            spacing: 4
            Layout.fillHeight: true
            // Fixed, so that nothing the meter displays can feed back into the band's width.
            Layout.preferredWidth: 52
            Layout.fillWidth: false

            Label {
                text: qsTr("GR")
                font.bold: true
                font.pixelSize: 11
                color: Theme.textSecondary
                Layout.alignment: Qt.AlignHCenter
            }

            Rectangle {
                width: 24
                color: Theme.surfaceSunken
                border.color: Theme.borderSubtle
                Layout.fillHeight: true
                Layout.alignment: Qt.AlignHCenter

                Rectangle {
                    anchors.top: parent.top
                    anchors.topMargin: 2
                    width: parent.width - 4
                    anchors.horizontalCenter: parent.horizontalCenter
                    height: Math.min(parent.height - 4, (Math.abs(root.bandReductionDb[band.bandIndex]) / 30.0) * (parent.height - 4))
                    color: themeService.accentColor
                }
                // The average, the reduction the band's makeup has to put back
                Rectangle {
                    visible: root.bandAverageReductionDb[band.bandIndex] < -0.05
                    x: 1
                    y: 2 + Math.min(parent.height - 4, (Math.abs(root.bandAverageReductionDb[band.bandIndex]) / 30.0) * (parent.height - 4)) - 1
                    width: parent.width - 2
                    height: 2
                    color: Theme.textBright
                }

                // Tick marks every 5 dB down to -30 dB.
                Item {
                    anchors.fill: parent
                    anchors.margins: 2
                    Repeater {
                        model: 7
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
                // Padded to the width of the widest reading with U+2007 FIGURE SPACE, which is
                // exactly as wide as a digit. Without it the minus sign coming and going as the
                // band crosses into reduction would jog the number sideways thirty times a second.
                text: root.bandReductionDb[band.bandIndex].toFixed(1).padStart(5, "\u2007")
                color: themeService.accentColor
                font.family: "Monospace"
                font.pixelSize: 11
                Layout.alignment: Qt.AlignHCenter
            }
            MakeupMatch {
                compact: true
                averageDb: root.bandAverageReductionDb[band.bandIndex]
                toolTipText: qsTr("Set this band's makeup gain to put back its average reduction")
                Layout.alignment: Qt.AlignHCenter
                onMatchClicked: dialogModel.matchBandMakeup(band.bandIndex)
            }
        }
    }

    Timer {
        interval: 33 // ~30 FPS
        running: root.opened
        repeat: true
        onTriggered: {
            root.bandReductionDb = [dialogModel.bandReductionDb(0), dialogModel.bandReductionDb(1), dialogModel.bandReductionDb(2)];
            root.bandAverageReductionDb = [dialogModel.bandAverageReductionDb(0), dialogModel.bandAverageReductionDb(1), dialogModel.bandAverageReductionDb(2)];
        }
    }

    MultibandCompressorDialogModel {
        id: dialogModel
        rack: effectRackController
        effectIndex: root.effectIndex
    }
}
