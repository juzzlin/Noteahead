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
import Noteahead 1.0

// Horizontal peak/RMS meter with a gain-staging target marker. The bar shows RMS, the thin line
// shows peak, and the marker is where a gain staged device should be sitting.
Item {
    id: root

    property real peakDb: -120
    property real rmsDb: -120
    property real minimumDb: -60
    property real maximumDb: 0
    property real markerDb: -18
    property bool showMarker: true
    property bool smooth: false
    property string toolTipPrefix: qsTr("Pre-insert level")
    //! What the tooltip says; a meter of something else gives its own
    property string toolTipText: {
        const peakText = root.peakDb <= root.minimumDb ? "-∞" : root.peakDb.toFixed(1);
        const rmsText = root.rmsDb <= root.minimumDb ? "-∞" : root.rmsDb.toFixed(1);
        const baseText = qsTr("%1: %2 dBFS peak, %3 dBFS RMS.").arg(root.toolTipPrefix).arg(peakText).arg(rmsText);
        return root.showMarker ? baseText + " " + qsTr("The marker is %1 dBFS.").arg(root.markerDb) : baseText;
    }

    implicitHeight: 18

    property real _rmsPos: positionOf(rmsDb)
    property real _peakPos: positionOf(peakDb)

    Behavior on _rmsPos {
        enabled: root.smooth && root.visible
        NumberAnimation {
            duration: 45
            easing.type: Easing.Linear
        }
    }

    Behavior on _peakPos {
        enabled: root.smooth && root.visible
        NumberAnimation {
            duration: 35
            easing.type: Easing.Linear
        }
    }

    function positionOf(db) {
        const clamped = Math.max(root.minimumDb, Math.min(root.maximumDb, db));
        return (clamped - root.minimumDb) / (root.maximumDb - root.minimumDb);
    }

    Rectangle {
        id: track
        anchors.fill: parent
        color: "#1a1a1a"
        border.color: Theme.borderStrong
        radius: 2

        Rectangle {
            id: rmsBar
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 1
            width: Math.max(0, (track.width - 2) * root._rmsPos)
            radius: 1
            // Accent normally, red once it is close to clipping. The target marker below already
            // shows where the gain staging aim is, so the bar itself needs no second warning colour.
            color: root.peakDb > -1 ? "#d04040" : themeService.accentColor
        }

        Rectangle {
            id: peakLine
            width: 2
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 1
            x: Math.max(1, Math.min(track.width - 3, (track.width - 2) * root._peakPos))
            color: root.peakDb > -1 ? Theme.danger : "#e0e0e0"
            visible: root.peakDb > root.minimumDb
        }

        Rectangle {
            width: 1
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            x: (track.width - 2) * root.positionOf(root.markerDb) + 1
            color: "#8899cc"
            opacity: 0.9
            visible: root.showMarker
        }
    }

    ToolTip.visible: hoverArea.containsMouse
    ToolTip.delay: Constants.toolTipDelay
    ToolTip.text: root.toolTipText

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
    }
}
