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

    property int slotIndex: 1
    readonly property string prefix: slotIndex === 2 ? "mod2" : "mod1"

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop

    SectionHeading {
        text: qsTr("Mod Slot %1").arg(root.slotIndex)
        Layout.topMargin: 10
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Source")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("LFO Free"), qsTr("LFO Sync"), qsTr("Envelope"), qsTr("LFO 1-Shot")];
            }
            currentIndex: synthSawController[root.prefix + "Source"]
            onActivated: i => synthSawController[root.prefix + "Source"] = i
            Layout.fillWidth: true
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        enabled: synthSawController[root.prefix + "Source"] !== 2
        Label {
            text: qsTr("Wave")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Saw"), qsTr("Triangle"), qsTr("Square"), qsTr("Sine"), qsTr("Random"), qsTr("Smooth Rnd")];
            }
            currentIndex: synthSawController[root.prefix + "Waveform"]
            onActivated: i => synthSawController[root.prefix + "Waveform"] = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: qsTr("Rate")
        mapping: "lfoFrequency"
        mapMin: 0.05
        mapMax: 20.0
        suffix: "Hz"
        value: synthSawController[root.prefix + "Rate"]
        onMoved: v => synthSawController[root.prefix + "Rate"] = v
        Layout.fillWidth: true
        visible: synthSawController[root.prefix + "Source"] === 0 || synthSawController[root.prefix + "Source"] === 3
    }
    SyncSlider {
        label: qsTr("Rate")
        value: synthSawController[root.prefix + "Rate"]
        onMoved: v => synthSawController[root.prefix + "Rate"] = v
        Layout.fillWidth: true
        visible: synthSawController[root.prefix + "Source"] === 1
    }
    Knob {
        label: qsTr("Decay")
        mapping: "cubic"
        mapMin: 5
        mapMax: 3600
        suffix: "ms"
        value: synthSawController[root.prefix + "Rate"]
        onMoved: v => synthSawController[root.prefix + "Rate"] = v
        Layout.fillWidth: true
        visible: synthSawController[root.prefix + "Source"] === 2
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        Label {
            text: qsTr("Target")
        }
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [
                    qsTr("Off"),
                    qsTr("Cutoff"),
                    qsTr("Resonance"),
                    qsTr("Model Morph"),
                    qsTr("Curve"),
                    qsTr("Character"),
                    qsTr("Odd / Even"),
                    qsTr("Pitch"),
                    qsTr("Unison Detune"),
                    qsTr("Unison Width"),
                    qsTr("Amp")
                ];
            }
            currentIndex: synthSawController[root.prefix + "Dest"]
            onActivated: i => synthSawController[root.prefix + "Dest"] = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: qsTr("Amount")
        mapping: "bipolar"
        mapMin: -100
        mapMax: 100
        suffix: "%"
        value: synthSawController[root.prefix + "Amount"]
        onMoved: v => synthSawController[root.prefix + "Amount"] = v
        Layout.fillWidth: true
    }
    RowLayout {
        Layout.fillWidth: true
        enabled: synthSawController[root.prefix + "Source"] !== 2
        Knob {
            label: qsTr("Delay")
            mapping: "cubic"
            mapMin: 0
            mapMax: Constants.maxLfoEnvelopeTimeMs
            suffix: "ms"
            value: synthSawController[root.prefix + "Delay"]
            onMoved: v => synthSawController[root.prefix + "Delay"] = v
            Layout.fillWidth: true
        }
        Knob {
            label: qsTr("Fade")
            mapping: "cubic"
            mapMin: 0
            mapMax: Constants.maxLfoEnvelopeTimeMs
            suffix: "ms"
            value: synthSawController[root.prefix + "Fade"]
            onMoved: v => synthSawController[root.prefix + "Fade"] = v
            Layout.fillWidth: true
        }
    }
}
