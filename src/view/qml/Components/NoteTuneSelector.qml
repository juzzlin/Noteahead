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
import QtQuick.Controls.Universal
import QtQuick.Layouts
import ".."

// Sets a pitch knob to a note. The note is only a starting point: the knob can be moved off it, and
// the box then shows "Note" again.
ComboBox {
    id: rootItem
    //! Maps of midiNote, note and label, from the dialog model
    property var choices: []
    //! The index in choices the knob is on, or -1 when it is between notes
    property int matchedIndex: -1
    property string toolTipText: qsTr("Sets the frequency in Hz to a musical note.")
    signal noteSelected(int midiNote)

    model: choices
    textRole: "label"
    font.pixelSize: 11
    implicitHeight: 26
    topPadding: 1
    bottomPadding: 1
    Layout.preferredWidth: 70
    Layout.alignment: Qt.AlignVCenter
    displayText: currentIndex >= 0 && currentIndex < choices.length ? choices[currentIndex].note : qsTr("Note")
    popup: ColumnsPopup {
        comboBox: rootItem
        maxSingleColumnCount: 0
        columns: Math.min(4, Math.max(1, rootItem.count))
    }
    Binding {
        target: rootItem
        property: "currentIndex"
        value: rootItem.matchedIndex
    }
    onModelChanged: rootItem.currentIndex = rootItem.matchedIndex
    onActivated: index => {
        if (index >= 0 && index < choices.length) {
            rootItem.noteSelected(choices[index].midiNote);
        }
    }
    ToolTip.visible: hovered
    ToolTip.delay: Constants.toolTipDelay
    ToolTip.timeout: Constants.toolTipTimeout
    ToolTip.text: toolTipText
}
