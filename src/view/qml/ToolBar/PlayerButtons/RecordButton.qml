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
import ".."
import "../.."

ToolBarButtonBase {
    id: rootItem
    enabled: !UiService.isPlaying()
    // The dot rather than a frame tells of an armed column, as in the column's header
    property bool armed: audioClipRecordingService.hasArmedColumn
    Rectangle {
        anchors.centerIn: parent
        width: Math.floor(parent.width * 0.55)
        height: width
        radius: width / 2
        color: rootItem.armed ? "#ff0000" : "#c04040"
        border.width: rootItem.armed ? 2 : 0
        border.color: "#ffffff"
        opacity: rootItem.dimmed && !rootItem.armed ? 0.4 : 1.0
    }
    onClicked: {
        focus = false;
        UiService.requestRecordAudioDialog();
    }
    toolTipText: armed ? qsTr("Armed for recording: %1").arg(audioClipRecordingService.armedText) : qsTr("Record audio onto a track")
}
