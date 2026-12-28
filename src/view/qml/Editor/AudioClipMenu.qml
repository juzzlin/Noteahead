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

import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import ".."
import "../Components"

//! What a right click on an audio clip in the editor offers for that clip.
FittedMenu {
    id: root

    property int trackIndex: 0
    property int columnIndex: 0
    property int audioClipId: 0
    property bool canContinue: false

    function openFor(trackIndex: int, columnIndex: int, audioClipId: int, globalX: int, globalY: int): void {
        root.trackIndex = trackIndex;
        root.columnIndex = columnIndex;
        root.audioClipId = audioClipId;
        root.canContinue = audioClipService.canContinueAudioClip(trackIndex, columnIndex, audioClipId);
        root.x = globalX;
        root.y = globalY;
        root.open();
    }

    MenuItem {
        text: qsTr("Cut")
        onTriggered: audioClipService.cutAudioClip(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Copy")
        onTriggered: audioClipService.copyAudioClip(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Delete")
        onTriggered: audioClipService.deleteAudioClip(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuSeparator {}
    MenuItem {
        text: qsTr("Move to cursor line")
        onTriggered: audioClipService.moveAudioClipToCursor(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Nudge...")
        onTriggered: UiService.requestAudioClipNudgeDialog(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Continue over the next patterns")
        enabled: root.canContinue
        onTriggered: audioClipService.continueAudioClip(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Trim silence")
        onTriggered: audioClipService.autoTrimAudioClip(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Normalize")
        onTriggered: audioClipService.normalizeAudioClip(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuItem {
        text: qsTr("Level and fades...")
        onTriggered: UiService.requestAudioClipLevelDialog(root.trackIndex, root.columnIndex, root.audioClipId)
    }
    MenuSeparator {}
    // A clip can cover the whole column, which would leave no place to open the usual menu from
    MenuItem {
        text: qsTr("Editor menu...")
        onTriggered: UiService.requestContextMenu(root.x, root.y)
    }
}
