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
    title: "<strong>" + qsTr("De-Esser (Slot %1)").arg(effectIndex + 1) + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 900
    height: parent ? parent.height * Constants.largeDialogScale : 650

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    readonly property int splitBandType: 0
    readonly property int dualMonoStereoMode: 1
    readonly property int filterType: {
        effectRackController.revision;
        return Math.round(root.parameter(NahdXml.filterType));
    }
    readonly property int detectorMode: {
        effectRackController.revision;
        return Math.round(root.parameter(NahdXml.mode));
    }
    readonly property int stereoMode: {
        effectRackController.revision;
        return Math.round(root.parameter(NahdXml.stereoMode));
    }
    readonly property int listenMode: {
        effectRackController.revision;
        return Math.round(root.parameter(NahdXml.listen));
    }
    readonly property real thresholdDb: {
        effectRackController.revision;
        return -60 + root.parameter(NahdXml.threshold) * 60;
    }

    property real currentReductionDb: 0.0
    property real currentReductionDbL: 0.0
    property real currentReductionDbR: 0.0
    property real detectorDb: -120.0
    property var reductionHistory: []
    property var liveResponse: []

    function parameter(key: string): real {
        return effectRackController.parameterValue(root.effectIndex, key);
    }
    function setParameter(key: string, value: real): void {
        effectRackController.setParameterValue(root.effectIndex, key, value);
    }

    onVisibleChanged: dialogModel.setActive(visible)

    Timer {
        interval: 33
        running: root.opened
        repeat: true
        onTriggered: {
            root.currentReductionDb = dialogModel.reductionDb();
            root.currentReductionDbL = dialogModel.reductionDbL();
            root.currentReductionDbR = dialogModel.reductionDbR();
            root.detectorDb = dialogModel.detectorLevelDb();
            root.reductionHistory = dialogModel.reductionHistory();
            root.liveResponse = dialogModel.response(Math.max(64, Math.round(curve.width / 2)));
            historyCanvas.requestPaint();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        RowLayout {
            spacing: 15
            Layout.fillWidth: true

            EffectPresetRow {
                effectIndex: root.effectIndex
                showWhenEmpty: true
            }
            Label {
                text: qsTr("Spectrum")
                font.bold: true
            }
            SpectrumModeComboBox {
                effectIndex: root.effectIndex
                renderer: curve
                active: root.visible
                ToolTip.text: qsTr("The live spectrum behind the curve. Pre − Post shows what sibilance is being removed.")
            }
        }

        RowLayout {
            spacing: 12
            Layout.fillWidth: true

            Label {
                text: qsTr("Mode")
                font.bold: true
            }
            ComboBox {
                implicitWidth: 125
                model: [qsTr("Split-Band"), qsTr("Bell"), qsTr("Wideband")]
                currentIndex: root.filterType
                onActivated: index => root.setParameter(NahdXml.filterType, index)
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Split-Band attenuates only above Freq; Bell notches around Freq leaving air above; Wideband dips the whole signal")
            }

            Label {
                text: qsTr("Detector")
                font.bold: true
            }
            ComboBox {
                implicitWidth: 115
                model: [qsTr("Relative"), qsTr("Absolute")]
                currentIndex: root.detectorMode
                onActivated: index => root.setParameter(NahdXml.mode, index)
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Relative compares sibilance to the overall voice level; Absolute triggers at fixed dBFS thresholds for hats or synths")
            }

            Label {
                text: qsTr("Stereo")
                font.bold: true
            }
            ComboBox {
                implicitWidth: 115
                model: [qsTr("Linked"), qsTr("Dual Mono"), qsTr("Mid"), qsTr("Side")]
                currentIndex: root.stereoMode
                onActivated: index => root.setParameter(NahdXml.stereoMode, index)
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Linked applies equal reduction to both channels; Dual Mono acts independently; Mid targets center vocals; Side tames wide fizz")
            }

            Label {
                text: qsTr("Listen")
                font.bold: true
            }
            RowLayout {
                spacing: 4
                Repeater {
                    model: [
                        { label: qsTr("Off"), tip: qsTr("Normal processed output") },
                        { label: qsTr("Sidechain"), tip: qsTr("Audition the isolated detector filter to sweep Freq and Q") },
                        { label: qsTr("Delta"), tip: qsTr("Audition only the removed sibilance") }
                    ]
                    delegate: AppButton {
                        required property int index
                        required property var modelData
                        text: modelData.label
                        highlighted: root.listenMode === index
                        implicitWidth: 74
                        onClicked: root.setParameter(NahdXml.listen, index)
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: modelData.tip
                    }
                }
            }
        }

        RowLayout {
            spacing: 10
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 90

            EqCurveView {
                id: curve
                response: root.liveResponse
                secondaryResponse: {
                    effectRackController.revision;
                    dialogModel.effectIndex;
                    return dialogModel.rangeResponse(Math.max(64, Math.round(width / 2)));
                }
                dbRange: 24
                accentColor: themeService.accentColor
                spectrumPostColor: themeService.spectrumPostColor
                spectrumPreColor: themeService.spectrumPreColor
                Layout.fillWidth: true
                Layout.preferredWidth: 500
                Layout.fillHeight: true
            }

            ColumnLayout {
                spacing: 4
                Layout.preferredWidth: 280
                Layout.maximumWidth: 280
                Layout.fillHeight: true

                ColumnLayout {
                    spacing: 2
                    Label {
                        text: root.stereoMode === root.dualMonoStereoMode
                              ? `${qsTr("Reduction")} L -${root.currentReductionDbL.toFixed(1)} / R -${root.currentReductionDbR.toFixed(1)} dB`
                              : `${qsTr("Reduction")} -${root.currentReductionDb.toFixed(1)} dB`
                        color: themeService.accentColor
                        font.family: "Monospace"
                    }
                    Label {
                        text: `${qsTr("Detector")} ${root.detectorDb <= -100 ? "-inf" : root.detectorDb.toFixed(1)} dB`
                        color: root.detectorDb > root.thresholdDb ? themeService.accentColor : Theme.textSecondary
                        font.family: "Monospace"
                    }
                }

                RowLayout {
                    spacing: 6
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Canvas {
                        id: historyCanvas
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        onPaint: {
                            const ctx = getContext("2d");
                            ctx.fillStyle = "#111";
                            ctx.fillRect(0, 0, width, height);
                            const span = Math.max(1, dialogModel.rangeDb());
                            const topY = 2;
                            const yOf = reductionDb => topY + Math.max(0, reductionDb) / span * (height - 4);
                            ctx.strokeStyle = "#444";
                            ctx.lineWidth = 1;
                            ctx.beginPath();
                            ctx.moveTo(0, topY);
                            ctx.lineTo(width, topY);
                            ctx.stroke();
                            const history = root.reductionHistory;
                            if (history.length < 2) {
                                return;
                            }
                            ctx.strokeStyle = themeService.accentColor;
                            ctx.lineWidth = 2;
                            ctx.beginPath();
                            for (let i = 0; i < history.length; i++) {
                                const x = i / (history.length - 1) * width;
                                const y = Math.max(0, Math.min(height, yOf(history[i])));
                                if (i === 0) {
                                    ctx.moveTo(x, y);
                                } else {
                                    ctx.lineTo(x, y);
                                }
                            }
                            ctx.stroke();
                        }
                    }

                    Rectangle {
                        id: detectorMeter
                        readonly property real floorDb: -60
                        function yOf(db: real): real {
                            return (1 - Math.max(0, Math.min(1, (db - floorDb) / -floorDb))) * height;
                        }
                        color: Theme.surfaceSunken
                        border.color: Theme.borderSubtle
                        Layout.preferredWidth: 14
                        Layout.fillHeight: true
                        Rectangle {
                            x: 1
                            width: parent.width - 2
                            y: detectorMeter.yOf(root.detectorDb)
                            height: Math.max(0, parent.height - 1 - y)
                            color: root.detectorDb > root.thresholdDb ? themeService.accentColor : "#666"
                        }
                        Rectangle {
                            y: detectorMeter.yOf(root.thresholdDb) - 1
                            width: parent.width
                            height: 2
                            color: "white"
                        }
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: detectorMeterHover.hovered
                        ToolTip.text: qsTr("What the detector hears against the threshold in white. Attenuation engages only above this line.")
                        HoverHandler {
                            id: detectorMeterHover
                        }
                    }
                }
            }
        }

        ScrollView {
            id: parametersScrollView
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical.policy: ScrollBar.AsNeeded
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: parametersColumn.implicitHeight
            Layout.maximumHeight: parametersColumn.implicitHeight
            Layout.minimumHeight: 100

            ColumnLayout {
                id: parametersColumn
                width: parametersScrollView.availableWidth
                spacing: 12

                GridLayout {
                    columns: 4
                    columnSpacing: 20
                    rowSpacing: 10
                    Layout.fillWidth: true

                    Knob {
                        label: qsTr("Freq")
                        suffix: "Hz"
                        mapping: "logFrequency"
                        mapMin: 1500
                        mapMax: 16000
                        from: 0
                        to: 1000
                        value: {
                            effectRackController.revision;
                            return root.parameter(NahdXml.frequency) * 1000;
                        }
                        onMoved: v => root.setParameter(NahdXml.frequency, v / 1000)
                        Layout.fillWidth: true
                    }
                    Knob {
                        label: qsTr("Q")
                        suffix: ""
                        mapping: "exponential"
                        isInteger: false
                        mapMin: 0.5
                        mapMax: 8.0
                        from: 0
                        to: 1000
                        value: {
                            effectRackController.revision;
                            return root.parameter(NahdXml.q) * 1000;
                        }
                        onMoved: v => root.setParameter(NahdXml.q, v / 1000)
                        enabled: root.filterType !== root.splitBandType
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Detector focus in Wideband, and notch width in Bell mode")
                        Layout.fillWidth: true
                    }
                    Knob {
                        label: qsTr("Threshold")
                        suffix: "dB"
                        isInteger: false
                        from: -60
                        to: 0
                        value: {
                            effectRackController.revision;
                            return -60 + root.parameter(NahdXml.threshold) * 60;
                        }
                        onMoved: v => root.setParameter(NahdXml.threshold, (v + 60) / 60)
                        Layout.fillWidth: true
                    }
                    Knob {
                        label: qsTr("Range")
                        suffix: "dB"
                        isInteger: false
                        from: 0
                        to: 24
                        value: {
                            effectRackController.revision;
                            return root.parameter(NahdXml.range) * 24;
                        }
                        onMoved: v => root.setParameter(NahdXml.range, v / 24)
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Maximum attenuation depth in decibels")
                        Layout.fillWidth: true
                    }
                    Knob {
                        label: qsTr("Ratio")
                        suffix: ":1"
                        isInteger: false
                        from: 1
                        to: 20
                        value: {
                            effectRackController.revision;
                            return 1 + root.parameter(NahdXml.ratio) * 19;
                        }
                        onMoved: v => root.setParameter(NahdXml.ratio, (v - 1) / 19)
                        Layout.fillWidth: true
                    }
                    Knob {
                        label: qsTr("Attack")
                        suffix: "ms"
                        mapping: "exponential"
                        isInteger: false
                        mapMin: 0.1
                        mapMax: 20
                        from: 0
                        to: 1000
                        value: {
                            effectRackController.revision;
                            return root.parameter(NahdXml.attack) * 1000;
                        }
                        onMoved: v => root.setParameter(NahdXml.attack, v / 1000)
                        Layout.fillWidth: true
                    }
                    Knob {
                        label: qsTr("Release")
                        suffix: "ms"
                        mapping: "exponential"
                        isInteger: false
                        mapMin: 5
                        mapMax: 300
                        from: 0
                        to: 1000
                        value: {
                            effectRackController.revision;
                            return root.parameter(NahdXml.release) * 1000;
                        }
                        onMoved: v => root.setParameter(NahdXml.release, v / 1000)
                        Layout.fillWidth: true
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    DeEsserDialogModel {
        id: dialogModel
        rack: effectRackController
        effectIndex: root.effectIndex
    }
}
