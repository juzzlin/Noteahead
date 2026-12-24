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
    title: "<strong>" + qsTr("Reverb Random Hall (Slot %1)").arg(effectIndex + 1) + "</strong>"
    width: parent ? parent.width * Constants.largeDialogScale : 900
    height: parent ? parent.height * Constants.largeDialogScale : 700

    readonly property real sizeMeters: {
        effectRackController.revision;
        return 15.0 + effectRackController.parameterValue(root.effectIndex, NahdXml.size) * 45.0;
    }
    readonly property real decaySeconds: {
        effectRackController.revision;
        const p = effectRackController.parameterValue(root.effectIndex, NahdXml.decay);
        return 0.3 * Math.pow(25.0 / 0.3, p);
    }
    readonly property real bassMultiply: {
        effectRackController.revision;
        return 0.2 + effectRackController.parameterValue(root.effectIndex, NahdXml.bassMultiply) * 1.8;
    }
    readonly property real preDelayMs: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.preDelay) * 250.0;
    }
    readonly property real shapePos: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.shape);
    }
    readonly property real spreadPos: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.spread);
    }
    readonly property real depthPos: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.depth);
    }

    onSizeMetersChanged: contourCanvas.requestPaint()
    onDecaySecondsChanged: contourCanvas.requestPaint()
    onBassMultiplyChanged: contourCanvas.requestPaint()
    onPreDelayMsChanged: contourCanvas.requestPaint()
    onShapePosChanged: contourCanvas.requestPaint()
    onSpreadPosChanged: contourCanvas.requestPaint()
    onDepthPosChanged: contourCanvas.requestPaint()

    component ParameterKnob: EffectParameterKnob {
        effectIndex: root.effectIndex
    }

    component SectionLabel: Label {
        font.bold: true
        color: "#ccc"
        Layout.topMargin: 2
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
            spacing: 10

            EffectPresetRow {
                effectIndex: root.effectIndex
                showWhenEmpty: true
            }

            Label {
                text: qsTr("Lush concert hall reverb with non-periodic Spin/Wander tank modulation, Shape/Spread onset bloom, two-band RT60 decay, and optional Vintage converter stage.")
                color: Theme.textSecondary
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            // Live hall onset bloom & two-band RT60 contour preview
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 68
                color: Theme.surfacePanel
                border.color: Theme.borderSubtle
                radius: 2

                Canvas {
                    id: contourCanvas
                    anchors.fill: parent
                    anchors.margins: 6
                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.clearRect(0, 0, width, height);

                        const maxWindowSec = Math.max(2.0, Math.min(8.0, root.decaySeconds * Math.max(1.0, root.bassMultiply) * 1.15));
                        const preSec = root.preDelayMs * 0.001;
                        const spreadSec = 0.015 + root.spreadPos * 0.145;
                        const shape = root.shapePos;
                        const steps = 120;

                        const evalCurve = (rt60, t) => {
                            if (t < preSec) {
                                return 0.0;
                            }
                            const dt = t - preSec;
                            const bloom = shape < 0.02
                                ? 1.0
                                : Math.pow(Math.min(1.0, dt / Math.max(0.01, spreadSec)), 0.35 + shape * 2.2);
                            const decay = Math.pow(10.0, -3.0 * dt / Math.max(0.1, rt60));
                            return Math.max(0.0, Math.min(1.0, bloom * decay));
                        };

                        // Bass RT60 curve (accent tint)
                        ctx.strokeStyle = Qt.rgba(0.45, 0.72, 1.0, 0.55);
                        ctx.lineWidth = 1.5;
                        ctx.beginPath();
                        for (let i = 0; i <= steps; i++) {
                            const frac = i / steps;
                            const t = frac * maxWindowSec;
                            const env = evalCurve(root.decaySeconds * root.bassMultiply, t);
                            const x = frac * width;
                            const y = height - 4 - env * (height - 10);
                            if (i === 0) {
                                ctx.moveTo(x, y);
                            } else {
                                ctx.lineTo(x, y);
                            }
                        }
                        ctx.stroke();

                        // Mid RT60 curve (primary)
                        ctx.strokeStyle = themeService.accentColor;
                        ctx.lineWidth = 2.0;
                        ctx.beginPath();
                        for (let i = 0; i <= steps; i++) {
                            const frac = i / steps;
                            const t = frac * maxWindowSec;
                            const env = evalCurve(root.decaySeconds, t);
                            const x = frac * width;
                            const y = height - 4 - env * (height - 10);
                            if (i === 0) {
                                ctx.moveTo(x, y);
                            } else {
                                ctx.lineTo(x, y);
                            }
                        }
                        ctx.stroke();
                    }
                }

                Label {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 6
                    text: qsTr("Mid %1 s | Bass %2 s").arg(root.decaySeconds.toFixed(1)).arg((root.decaySeconds * root.bassMultiply).toFixed(1))
                    font.pixelSize: 10
                    color: Theme.textSecondary
                }
            }

            SectionLabel {
                text: qsTr("Space & Bloom")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Size")
                    suffix: "m"
                    mapping: "value"
                    mapMin: 15
                    mapMax: 60
                    isInteger: false
                    scale: 1000
                    key: NahdXml.size
                }
                ParameterKnob {
                    label: qsTr("Pre-Delay")
                    suffix: "ms"
                    mapping: "integer"
                    mapMin: 0
                    mapMax: 250
                    scale: 1000
                    key: NahdXml.preDelay
                }
                ParameterKnob {
                    label: qsTr("Shape")
                    suffix: "%"
                    key: NahdXml.shape
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Sculpts attack contour from immediate hall onset to a slow enveloping bloom")
                }
                ParameterKnob {
                    label: qsTr("Spread")
                    suffix: "%"
                    key: NahdXml.spread
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Time window over which the Shape bloom builds")
                }
            }

            SectionLabel {
                text: qsTr("Decay & Damping")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Decay")
                    suffix: "s"
                    mapping: "exponential"
                    mapMin: 0.3
                    mapMax: 25.0
                    isInteger: false
                    scale: 1000
                    key: NahdXml.decay
                }
                ParameterKnob {
                    label: qsTr("Bass Multiply")
                    suffix: "x"
                    mapping: "fineValue"
                    mapMin: 0.2
                    mapMax: 2.0
                    isInteger: false
                    scale: 1000
                    key: NahdXml.bassMultiply
                }
                ParameterKnob {
                    label: qsTr("Crossover")
                    suffix: "Hz"
                    mapping: "logFrequency"
                    mapMin: 100
                    mapMax: 2000
                    scale: 1000
                    key: NahdXml.crossoverFreq(0)
                }
                ParameterKnob {
                    label: qsTr("HF Damping")
                    suffix: "Hz"
                    mapping: "logFrequency"
                    mapMin: 1000
                    mapMax: 20000
                    scale: 1000
                    key: NahdXml.damping
                }
            }

            SectionLabel {
                text: qsTr("Density & Random Modulation")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Diffusion")
                    suffix: "%"
                    key: NahdXml.diffusion
                }
                ParameterKnob {
                    label: qsTr("Spin")
                    suffix: "%"
                    key: NahdXml.spin
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Rate of non-periodic random delay motion inside the tank")
                }
                ParameterKnob {
                    label: qsTr("Wander")
                    suffix: "%"
                    key: NahdXml.wander
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Depth of random modulation that breaks up metallic ringing without chorus warble")
                }
                ParameterKnob {
                    label: qsTr("Depth")
                    suffix: "%"
                    key: NahdXml.depth
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Balances early reflections against the late reverb tail")
                }
            }

            SectionLabel {
                text: qsTr("Output")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Width")
                    suffix: "%"
                    key: NahdXml.width
                }
                ParameterKnob {
                    label: qsTr("Low Cut")
                    suffix: "Hz"
                    mapping: "logFrequencyHighPass"
                    mapMin: 20
                    mapMax: 1000
                    scale: 1000
                    key: NahdXml.hpfCutoff
                }
                ParameterKnob {
                    label: qsTr("High Cut")
                    suffix: "Hz"
                    mapping: "logFrequency"
                    mapMin: 1000
                    mapMax: 20000
                    scale: 1000
                    key: NahdXml.lpfCutoff
                }
                ParameterKnob {
                    label: qsTr("Mix")
                    suffix: "%"
                    key: NahdXml.mix
                }
            }

            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                Switch {
                    text: qsTr("Vintage")
                    checked: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.vintage) > 0.5;
                    }
                    onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.vintage, checked ? 1 : 0)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Adds subtle 480L converter warmth and gentle 14.5 kHz top-end roll-off")
                }
                Switch {
                    text: qsTr("Solo")
                    checked: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.solo) > 0.5;
                    }
                    onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.solo, checked ? 1 : 0)
                }
                Item {
                    Layout.fillWidth: true
                }
            }
        }
    }
}
