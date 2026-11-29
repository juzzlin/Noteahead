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

    title: "<strong>" + qsTr("RTA — Slot %1").arg(effectIndex + 1) + "</strong>"
    modal: true
    focus: true
    width: 700
    height: 480
    padding: 10

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    property var fpsIntervals: [67, 33, 16]

    // The band count is what a project stores, so 96 was appended to the modes rather than slotted
    // between 64 and 128. The panel shows them in the order a reader expects and maps back here.
    property var bandCountModes: [0, 1, 3, 4, 2, 5]

    Timer {
        id: updateTimer
        interval: root.fpsIntervals[fpsCombo.currentIndex]
        running: root.visible && root.effectIndex >= 0
        repeat: true
        // One call: it copies the levels into the renderer and the layout only when that moved.
        onTriggered: effectRackController.rtaUpdateRenderer(root.effectIndex, renderer)
    }

    onVisibleChanged: {
        if (effectIndex >= 0) {
            effectRackController.rtaSetActive(effectIndex, visible);
        }
        if (visible && effectIndex >= 0) {
            syncRendererParams();
        }
    }

    function syncRendererParams() {
        renderer.dbRange = dbRangeValue();
        renderer.showPinkNoise = effectRackController.parameterValue(effectIndex, NahdXml.showPinkNoise) >= 0.5;
        renderer.pinkNoiseLevel = effectRackController.parameterValue(effectIndex, NahdXml.pinkNoiseLevel);
        renderer.graphStyle = effectRackController.parameterValue(effectIndex, NahdXml.graphStyle) >= 0.5;
        effectRackController.rtaUpdateRenderer(effectIndex, renderer);
    }

    function dbRangeValue() {
        const idx = Math.round(effectRackController.parameterValue(effectIndex, NahdXml.dbRange));
        const ranges = [30, 45, 60, 80];
        return ranges[Math.max(0, Math.min(3, idx))];
    }

    // No anchors here: a Control sizes its own contentItem, and anchoring it to the dialog makes
    // this layout cover the header and footer as well, which puts the controls row below the
    // visible content area. The inset the anchors used to provide is the padding above.
    contentItem: ColumnLayout {
        spacing: 8

        RtaRenderer {
            id: renderer
            Layout.fillWidth: true
            Layout.fillHeight: true
            dbRange: 60
            showPinkNoise: true
            pinkNoiseLevel: -18.0
            accentColor: Universal.accent
        }

        // Wraps rather than running past a 700 px dialog: the settings no longer fit on one line
        Flow {
            Layout.fillWidth: true
            spacing: 16

            // Band count
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("Bands"); color: Theme.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: bandCountCombo
                    // In the order of bandCountModes; the last two are 1/12 and 1/24 octave
                    model: ["32", "64", "96", "120", "128", "240"]
                    currentIndex: root.bandCountModes.indexOf(Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.bandCount)))
                    onActivated: {
                        effectRackController.setParameterValue(root.effectIndex, NahdXml.bandCount, root.bandCountModes[currentIndex]);
                    }
                    Universal.theme: Universal.Dark
                    implicitWidth: 80
                }
            }

            // Bars or graph
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("Style"); color: Theme.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: styleCombo
                    model: [qsTr("Bars"), qsTr("Graph")]
                    currentIndex: effectRackController.parameterValue(root.effectIndex, NahdXml.graphStyle) >= 0.5 ? 1 : 0
                    onActivated: {
                        effectRackController.setParameterValue(root.effectIndex, NahdXml.graphStyle, currentIndex);
                        renderer.graphStyle = currentIndex === 1;
                    }
                    Universal.theme: Universal.Dark
                    implicitWidth: 90
                }
            }

            // dB range
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("dB Range"); color: Theme.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: dbRangeCombo
                    model: ["-30 dB", "-45 dB", "-60 dB", "-80 dB"]
                    currentIndex: Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.dbRange))
                    onActivated: {
                        effectRackController.setParameterValue(root.effectIndex, NahdXml.dbRange, currentIndex);
                        const ranges = [30, 45, 60, 80];
                        renderer.dbRange = ranges[currentIndex];
                    }
                    Universal.theme: Universal.Dark
                    implicitWidth: 100
                }
            }

            // Speed
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("Speed"); color: Theme.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: speedCombo
                    model: [qsTr("Fast"), qsTr("Normal"), qsTr("Slow")]
                    currentIndex: Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.speed))
                    onActivated: {
                        effectRackController.setParameterValue(root.effectIndex, NahdXml.speed, currentIndex);
                    }
                    Universal.theme: Universal.Dark
                    implicitWidth: 90
                }
            }

            // FFT Rate
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("FFT Rate"); color: Theme.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: fftRateCombo
                    model: [qsTr("Fast"), qsTr("Normal"), qsTr("Slow")]
                    currentIndex: Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.fftRate))
                    onActivated: {
                        effectRackController.setParameterValue(root.effectIndex, NahdXml.fftRate, currentIndex);
                    }
                    Universal.theme: Universal.Dark
                    implicitWidth: 90
                }
            }

            // FPS
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("FPS"); color: Theme.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: fpsCombo
                    model: ["15", "30", "60"]
                    currentIndex: 2
                    Universal.theme: Universal.Dark
                    implicitWidth: 70
                }
            }

            // Pink noise toggle
            ColumnLayout {
                spacing: 2
                Label { text: qsTr("Pink Noise"); color: Theme.textSecondary; font.pixelSize: 11 }
                CheckBox {
                    id: pinkNoiseCheck
                    checked: renderer.showPinkNoise
                    onToggled: {
                        renderer.showPinkNoise = checked;
                        effectRackController.setParameterValue(root.effectIndex,
                            NahdXml.showPinkNoise, checked ? 1.0 : 0.0);
                    }
                    Universal.theme: Universal.Dark
                }
            }

            // Pink noise level
            ColumnLayout {
                spacing: 2
                enabled: renderer.showPinkNoise
                Label { text: qsTr("Pink Level"); color: Theme.textSecondary; font.pixelSize: 11 }
                Knob {
                    id: pinkLevelKnob
                    label: ""
                    suffix: "dB"
                    from: -80
                    to: 0
                    value: effectRackController.parameterValue(root.effectIndex, NahdXml.pinkNoiseLevel)
                    onMoved: v => {
                        renderer.pinkNoiseLevel = v;
                        effectRackController.setParameterValue(root.effectIndex, NahdXml.pinkNoiseLevel, v);
                    }
                    implicitWidth: 80
                }
            }
        }
    }
}
