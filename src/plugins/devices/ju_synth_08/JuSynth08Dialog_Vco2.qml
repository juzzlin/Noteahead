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
    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop

    SectionHeading {
        text: qsTr("VCO 2")
        Layout.topMargin: 10
    }
    // Wave and footage side by side, as in the Synth: both read for themselves without a label
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Constants.dropDownBottomMargin
        ComboBox {
            model: {
                languageService.activeLanguage;
                return [qsTr("Saw"), qsTr("Square"), qsTr("Triangle"), qsTr("Noise")];
            }
            currentIndex: juSynth08Controller.vco2Waveform
            onActivated: i => juSynth08Controller.vco2Waveform = i
            Layout.fillWidth: true
        }
        ComboBox {
            model: ["16'", "8'", "4'", "2'", qsTr("Low")]
            currentIndex: juSynth08Controller.vco2Range
            onActivated: i => juSynth08Controller.vco2Range = i
            Layout.fillWidth: true
        }
    }
    Knob {
        label: qsTr("Coarse Tune")
        from: -24
        to: 24
        stepSize: 1
        suffix: "st"
        value: juSynth08Controller.vco2CoarseTune
        onMoved: v => juSynth08Controller.vco2CoarseTune = Math.round(v)
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Fine Tune")
        suffix: "c"
        mapping: "bipolar"
        mapMin: -50
        mapMax: 50
        value: juSynth08Controller.vco2FineTune
        onMoved: v => juSynth08Controller.vco2FineTune = v
        Layout.fillWidth: true
    }
    CheckBox {
        text: qsTr("Sync")
        checked: juSynth08Controller.sync
        onToggled: juSynth08Controller.sync = checked
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Level")
        value: juSynth08Controller.vco2Level
        onMoved: v => juSynth08Controller.vco2Level = v
        Layout.fillWidth: true
    }
    // The third source of the mixer, beside the two VCOs rather than after the VCA
    SectionHeading {
        text: qsTr("Noise")
        Layout.topMargin: 10
    }
    Knob {
        label: qsTr("Level")
        value: juSynth08Controller.noiseLevel
        onMoved: v => juSynth08Controller.noiseLevel = v
        Layout.fillWidth: true
    }
}
