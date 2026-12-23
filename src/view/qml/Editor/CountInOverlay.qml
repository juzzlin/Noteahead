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
import ".."

//! The beats of a count-in as big numbers over the editor, each shrinking away until the next one.
Item {
    id: root
    readonly property int beat: playerService.countInBeat
    readonly property real _beatDuration: 60000 / playerService.beatsPerMinute
    visible: beat > 0
    onBeatChanged: {
        beatAnimation.stop();
        if (beat > 0) {
            beatAnimation.start();
        }
    }
    Text {
        id: number
        anchors.centerIn: parent
        text: root.beat
        color: "white"
        style: Text.Outline
        styleColor: "black"
        font.bold: true
        font.pixelSize: Math.max(1, Math.round(root.height * 0.7))
    }
    ParallelAnimation {
        id: beatAnimation
        NumberAnimation {
            target: number
            property: "scale"
            from: 1.0
            to: 0.2
            duration: root._beatDuration
            easing.type: Easing.InOutQuad
        }
        NumberAnimation {
            target: number
            property: "opacity"
            from: 1.0
            to: 0.0
            duration: root._beatDuration
            easing.type: Easing.InQuad
        }
    }
}
