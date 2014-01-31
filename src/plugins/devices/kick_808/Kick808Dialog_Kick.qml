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
        text: qsTr("Kick")
        Layout.alignment: Qt.AlignLeft
        Layout.topMargin: 10
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Knob {
            label: qsTr("Tuning")
            mapping: "value"
            mapMin: 0
            mapMax: 10
            suffix: ""
            value: kick808Controller.tune
            onMoved: v => kick808Controller.tune = v
            Layout.fillWidth: true
        }
        NoteTuneSelector {
            choices: kick808Controller.noteChoices
            matchedIndex: kick808Controller.noteIndex
            toolTipText: qsTr("Sets Tuning to a note, as heard at C-3. With Key Track on, the notes played move it from there.")
            onNoteSelected: midiNote => kick808Controller.setNote(midiNote)
        }
    }
    Knob {
        label: qsTr("Tone")
        mapping: "value"
        mapMin: 0
        mapMax: 10
        suffix: ""
        value: kick808Controller.tone
        onMoved: v => kick808Controller.tone = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Decay")
        mapping: "value"
        mapMin: 0
        mapMax: 10
        suffix: ""
        value: kick808Controller.decay
        onMoved: v => kick808Controller.decay = v
        Layout.fillWidth: true
    }
    Knob {
        label: qsTr("Drive")
        mapping: "value"
        mapMin: 0
        mapMax: 10
        suffix: ""
        value: kick808Controller.drive
        onMoved: v => kick808Controller.drive = v
        Layout.fillWidth: true
    }
}
