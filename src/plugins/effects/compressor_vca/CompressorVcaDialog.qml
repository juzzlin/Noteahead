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
    title: "<strong>" + qsTr("Compressor VCA (Slot %1)").arg(effectIndex + 1) + "</strong>"
    width: parent ? parent.width * Constants.defaultDialogScale : 760
    height: parent ? parent.height * Constants.defaultDialogScale : 600
    modal: true
    focus: true

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    //! The reduction the meter's full width stands for, in dB.
    readonly property real meterRangeDb: 20
    property real currentReductionDb: 0.0
    property real currentReductionDbL: 0.0
    property real currentReductionDbR: 0.0
    property real averageReductionDb: 0.0

    readonly property int ratioIndex: {
        effectRackController.revision;
        return Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.ratio));
    }
    readonly property int attackIndex: {
        effectRackController.revision;
        return Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.attack));
    }
    readonly property int releaseIndex: {
        effectRackController.revision;
        return Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.release));
    }
    readonly property int releaseModeIndex: {
        effectRackController.revision;
        return Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.mode));
    }
    readonly property bool stereoLinkEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.stereoLink) > 0.5;
    }

    ScrollView {
        id: scrollView
        anchors.fill: parent
        anchors.margins: 20
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AsNeeded

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 12

            EffectPresetRow {
                effectIndex: root.effectIndex
                showWhenEmpty: true
            }

            Label {
                text: qsTr("A bus glue VCA compressor with stepped attack and ratio controls, Classic or BPM-synced dual-stage Auto release, internal sidechain high-pass, and VCA output Drive.")
                color: Theme.textSecondary
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            RowLayout {
                spacing: 10
                Layout.fillWidth: true

                Label {
                    text: qsTr("Ratio")
                    font.bold: true
                    Layout.preferredWidth: 88
                }

                RowLayout {
                    spacing: 4
                    Layout.fillWidth: true

                    Repeater {
                        model: ["2:1", "4:1", "10:1"]
                        delegate: AppButton {
                            required property int index
                            required property string modelData
                            text: modelData
                            highlighted: root.ratioIndex === index
                            implicitWidth: 52
                            Layout.fillWidth: true
                            onClicked: effectRackController.setParameterValue(root.effectIndex, NahdXml.ratio, index)
                        }
                    }
                }

                Switch {
                    text: qsTr("Stereo Link")
                    checked: root.stereoLinkEnabled
                    onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.stereoLink, checked ? 1 : 0)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Link left and right RMS detectors for cohesive bus gluing, or disable for dual-mono operation")
                }
            }

            RowLayout {
                spacing: 10
                Layout.fillWidth: true

                Label {
                    text: qsTr("Attack")
                    font.bold: true
                    Layout.preferredWidth: 88
                }

                RowLayout {
                    spacing: 4
                    Layout.fillWidth: true

                    Repeater {
                        model: ["0.1ms", "0.3ms", "1ms", "3ms", "10ms", "30ms"]
                        delegate: AppButton {
                            required property int index
                            required property string modelData
                            text: modelData
                            highlighted: root.attackIndex === index
                            implicitWidth: 48
                            Layout.fillWidth: true
                            onClicked: effectRackController.setParameterValue(root.effectIndex, NahdXml.attack, index)
                        }
                    }
                }
            }

            RowLayout {
                spacing: 10
                Layout.fillWidth: true

                Label {
                    text: qsTr("Release Mode")
                    font.bold: true
                    Layout.preferredWidth: 88
                }

                RowLayout {
                    spacing: 4
                    Layout.fillWidth: true

                    Repeater {
                        model: [qsTr("Classic Auto"), qsTr("BPM-synced Auto"), qsTr("Manual")]
                        delegate: AppButton {
                            required property int index
                            required property string modelData
                            text: modelData
                            highlighted: root.releaseModeIndex === index
                            Layout.fillWidth: true
                            onClicked: effectRackController.setParameterValue(root.effectIndex, NahdXml.mode, index)
                        }
                    }
                }
            }

            RowLayout {
                spacing: 10
                Layout.fillWidth: true
                enabled: root.releaseModeIndex === 2
                opacity: root.releaseModeIndex === 2 ? 1.0 : 0.45

                Label {
                    text: qsTr("Release")
                    font.bold: true
                    Layout.preferredWidth: 88
                }

                RowLayout {
                    spacing: 4
                    Layout.fillWidth: true

                    Repeater {
                        model: ["0.1s", "0.3s", "0.6s", "1.2s"]
                        delegate: AppButton {
                            required property int index
                            required property string modelData
                            text: modelData
                            highlighted: root.releaseIndex === index
                            Layout.fillWidth: true
                            onClicked: effectRackController.setParameterValue(root.effectIndex, NahdXml.release, index)
                        }
                    }
                }
            }

            RowLayout {
                spacing: 16
                Layout.fillWidth: true

                Label {
                    text: qsTr("Gain Reduction")
                    font.bold: true
                }

                // Filling from the left, with a tick every 5 dB up to 20 dB
                Rectangle {
                    color: Theme.surfaceSunken
                    border.color: Theme.borderSubtle
                    Layout.fillWidth: true
                    Layout.preferredHeight: 24

                    Rectangle {
                        visible: root.stereoLinkEnabled
                        anchors.left: parent.left
                        anchors.leftMargin: 2
                        anchors.verticalCenter: parent.verticalCenter
                        height: parent.height - 4
                        width: Math.min(parent.width - 4, Math.abs(root.currentReductionDb) / root.meterRangeDb * (parent.width - 4))
                        color: themeService.accentColor
                    }

                    Rectangle {
                        visible: !root.stereoLinkEnabled
                        anchors.left: parent.left
                        anchors.leftMargin: 2
                        y: 2
                        height: (parent.height - 5) * 0.5
                        width: Math.min(parent.width - 4, Math.abs(root.currentReductionDbL) / root.meterRangeDb * (parent.width - 4))
                        color: themeService.accentColor
                    }

                    Rectangle {
                        visible: !root.stereoLinkEnabled
                        anchors.left: parent.left
                        anchors.leftMargin: 2
                        y: 3 + (parent.height - 5) * 0.5
                        height: (parent.height - 5) * 0.5
                        width: Math.min(parent.width - 4, Math.abs(root.currentReductionDbR) / root.meterRangeDb * (parent.width - 4))
                        color: themeService.accentColor
                    }
                    // The average, the reduction Makeup has to put back
                    Rectangle {
                        visible: root.averageReductionDb < -0.05
                        x: 2 + Math.min(parent.width - 4, Math.abs(root.averageReductionDb) / root.meterRangeDb * (parent.width - 4)) - 1
                        y: 1
                        width: 2
                        height: parent.height - 2
                        color: Theme.textBright
                    }

                    Repeater {
                        model: 5
                        Rectangle {
                            width: 1
                            height: parent.height - 4
                            y: 2
                            x: 2 + (index / 4) * (parent.width - 5)
                            color: Theme.separatorStrong
                            opacity: 0.5
                        }
                    }
                }

                Label {
                    text: root.currentReductionDb.toFixed(1) + " dB"
                    color: themeService.accentColor
                    font.family: "Monospace"
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: 70
                }
                MakeupMatch {
                    averageDb: root.averageReductionDb
                    onMatchClicked: dialogModel.matchMakeup()
                }
            }

            GridLayout {
                columns: 3
                columnSpacing: 24
                rowSpacing: 14
                Layout.fillWidth: true

                Knob {
                    Layout.row: 0
                    Layout.column: 0
                    label: qsTr("Threshold")
                    suffix: "dB"
                    from: -40
                    to: 0
                    isInteger: false
                    value: {
                        effectRackController.revision;
                        return -40 + effectRackController.parameterValue(root.effectIndex, NahdXml.threshold) * 40;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.threshold, (v + 40) / 40)
                    Layout.fillWidth: true
                }

                Knob {
                    Layout.row: 0
                    Layout.column: 1
                    label: qsTr("Makeup")
                    suffix: "dB"
                    from: -6
                    to: 20
                    isInteger: false
                    value: {
                        effectRackController.revision;
                        return -6 + effectRackController.parameterValue(root.effectIndex, NahdXml.makeup) * 26;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.makeup, (v + 6) / 26)
                    Layout.fillWidth: true
                }

                Knob {
                    Layout.row: 0
                    Layout.column: 2
                    label: qsTr("Drive")
                    suffix: "%"
                    from: 0
                    to: 100
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.drive) * 100;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.drive, v / 100)
                    Layout.fillWidth: true
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Amount of VCA core and transformer output saturation")
                }

                Knob {
                    Layout.row: 1
                    Layout.column: 0
                    label: qsTr("Low Cut")
                    suffix: "Hz"
                    mapping: "logFrequencyHighPass"
                    mapMin: 20
                    mapMax: 250
                    from: 0
                    to: 1000
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.hpfCutoff) * 1000;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.hpfCutoff, v / 1000)
                    Layout.fillWidth: true
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Keeps sub-bass out of the detector without filtering the audio. Fully down it is off")
                }

                Knob {
                    Layout.row: 1
                    Layout.column: 1
                    label: qsTr("Mix")
                    suffix: "%"
                    from: 0
                    to: 100
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.mix) * 100;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.mix, v / 100)
                    Layout.fillWidth: true
                }
            }
        }
    }

    Timer {
        interval: 33 // ~30 FPS
        running: root.opened
        repeat: true
        onTriggered: {
            root.currentReductionDb = dialogModel.reductionDb();
            root.currentReductionDbL = dialogModel.reductionDbL();
            root.currentReductionDbR = dialogModel.reductionDbR();
            root.averageReductionDb = dialogModel.averageReductionDb();
        }
    }

    CompressorVcaDialogModel {
        id: dialogModel
        rack: effectRackController
        effectIndex: root.effectIndex
    }
}
