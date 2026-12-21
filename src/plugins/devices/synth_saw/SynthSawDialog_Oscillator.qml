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

    property string section: "saw"

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.section === "saw"

        SectionHeading {
            text: qsTr("Saw Oscillator")
            Layout.topMargin: 10
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Layout.bottomMargin: 4
            Repeater {
                model: [
                    { label: qsTr("Fourier"), morph: 0.0 },
                    { label: qsTr("Lanczos"), morph: 1.0 / 3.0 },
                    { label: qsTr("PolyBLEP"), morph: 2.0 / 3.0 },
                    { label: qsTr("Curved"), morph: 1.0 }
                ]
                delegate: AppButton {
                    required property var modelData
                    required property int index
                    text: modelData.label
                    highlighted: Math.abs((synthSawController.modelMorph / Constants.uiInternalScaling) - modelData.morph) < 0.167
                    Layout.fillWidth: true
                    onClicked: synthSawController.modelMorph = Math.round(modelData.morph * Constants.uiInternalScaling)
                }
            }
        }
        Knob {
            label: qsTr("Model Morph")
            mapping: "fineValue"
            mapMin: 0
            mapMax: 3
            suffix: ""
            value: synthSawController.modelMorph
            onMoved: v => synthSawController.modelMorph = v
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Crossfades seamlessly between 01 Fourier/Gibbs, 02 Lanczos Smooth, 03 PolyBLEP, and 04 Curved Ramp")
            Layout.fillWidth: true
        }
        Knob {
            label: {
                const m = synthSawController.modelMorph / Constants.uiInternalScaling * 3.0;
                if (m < 0.5) {
                    return qsTr("Gibbs Ringing");
                }
                if (m < 1.5) {
                    return qsTr("Lanczos Smooth");
                }
                if (m < 2.5) {
                    return qsTr("Fold / Character");
                }
                return qsTr("Reset Slew");
            }
            value: synthSawController.character
            onMoved: v => synthSawController.character = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Curve / Tilt")
            mapping: "bipolar"
            mapMin: -100
            mapMax: 100
            suffix: "%"
            value: synthSawController.curve
            onMoved: v => synthSawController.curve = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Odd / Even")
            mapping: "bipolar"
            mapMin: -100
            mapMax: 100
            suffix: "%"
            value: synthSawController.oddEven
            onMoved: v => synthSawController.oddEven = v
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.section === "sub"

        SectionHeading {
            text: qsTr("Spectrum")
            Layout.topMargin: 10
        }
        Knob {
            label: qsTr("Spectral Tilt")
            mapping: "bipolar"
            mapMin: -100
            mapMax: 100
            suffix: "%"
            value: synthSawController.spectralTilt
            onMoved: v => synthSawController.spectralTilt = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Harmonic Limit")
            value: synthSawController.harmonicLimit
            onMoved: v => synthSawController.harmonicLimit = v
            Layout.fillWidth: true
        }

        SectionHeading {
            text: qsTr("Sub Oscillator (-1 Oct)")
            Layout.topMargin: 10
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: Constants.dropDownBottomMargin
            Label {
                text: qsTr("Waveform")
            }
            ComboBox {
                model: {
                    languageService.activeLanguage;
                    return [qsTr("Sine"), qsTr("Triangle"), qsTr("Saw")];
                }
                currentIndex: synthSawController.subWaveform
                onActivated: i => synthSawController.subWaveform = i
                Layout.fillWidth: true
            }
        }
        Knob {
            label: qsTr("Sub Level")
            value: synthSawController.subLevel
            onMoved: v => synthSawController.subLevel = v
            Layout.fillWidth: true
        }
    }
}
