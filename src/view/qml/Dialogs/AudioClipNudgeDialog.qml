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
import QtQuick.Layouts
import ".."

//! Asks how much earlier or later the audio of a clip is to be heard.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Nudge audio clip") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.defaultDialogScale : 400
    standardButtons: Dialog.Ok | Dialog.Cancel

    property int trackIndex: 0
    property int columnIndex: 0
    property int audioClipId: 0

    function openFor(trackIndex: int, columnIndex: int, audioClipId: int): void {
        root.trackIndex = trackIndex;
        root.columnIndex = columnIndex;
        root.audioClipId = audioClipId;
        spinBox.value = 0;
        root.open();
    }

    onAccepted: audioClipService.nudgeAudioClip(root.trackIndex, root.columnIndex, root.audioClipId, spinBox.value)

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            spacing: 10
            Label {
                text: qsTr("Milliseconds:")
            }
            SpinBox {
                id: spinBox
                from: -1000
                to: 1000
                editable: true
                focus: true
                Keys.onReturnPressed: {
                    focus = false; // Takes the number being typed
                    root.accept();
                }
                Layout.fillWidth: true
            }
        }
        Label {
            text: qsTr("Negative is earlier. Moves every clip of the same recording, so that a take over several patterns stays whole.")
            wrapMode: Text.WordWrap
            opacity: 0.7
            Layout.fillWidth: true
        }
    }
}
