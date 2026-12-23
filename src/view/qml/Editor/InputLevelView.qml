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
import QtQuick.Layouts 1.15
import Noteahead 1.0
import ".."
import "../Components"

//! What comes in for the column armed for recording
RowLayout {
    id: root
    spacing: 10

    property var levels: ({})
    //! The highest peak since the column was armed, the take started, or the reading was clicked
    property real highestDb: -120

    function resetHighest(): void {
        highestDb = -120;
    }

    onVisibleChanged: resetHighest()

    Timer {
        interval: 50
        repeat: true
        running: root.visible
        onTriggered: {
            root.levels = audioService.inputLevels();
            root.highestDb = Math.max(root.highestDb, root.levels.leftPeakDb ?? -120, root.levels.rightPeakDb ?? -120);
        }
    }

    Connections {
        target: audioService
        function onIsRecordingChanged() {
            if (audioService.isRecording) {
                root.resetHighest();
            }
        }
    }

    Connections {
        target: audioClipRecordingService
        function onArmedColumnChanged() {
            root.resetHighest();
        }
    }

    Label {
        text: (audioService.isRecording ? qsTr("Recording") + " | " : "") + audioClipRecordingService.armedText
        color: audioService.isRecording ? "#ff4040" : Theme.textBright
        font.bold: audioService.isRecording
        elide: Text.ElideRight
        Layout.leftMargin: 6
        Layout.maximumWidth: 360
    }

    ColumnLayout {
        spacing: 2
        Layout.fillWidth: true
        LevelMeterBar {
            peakDb: root.levels.leftPeakDb ?? -120
            rmsDb: root.levels.leftRmsDb ?? -120
            toolTipText: meterToolTip
            Layout.fillWidth: true
            Layout.preferredHeight: audioClipRecordingService.isStereo ? 10 : 16
        }
        LevelMeterBar {
            visible: audioClipRecordingService.isStereo
            peakDb: root.levels.rightPeakDb ?? -120
            rmsDb: root.levels.rightRmsDb ?? -120
            toolTipText: meterToolTip
            Layout.fillWidth: true
            Layout.preferredHeight: 10
        }
    }

    readonly property string meterToolTip: qsTr("Input level. Leave some room at the top: a take that reaches 0 dBFS is distorted.")

    Label {
        text: root.highestDb > -120 ? root.highestDb.toFixed(1) + " dB" : "-∞ dB"
        color: root.highestDb > -1 ? Theme.danger : Theme.textBright
        font.bold: root.highestDb > -1
        horizontalAlignment: Text.AlignRight
        Layout.preferredWidth: 70
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.visible: highestMouseArea.containsMouse
        ToolTip.text: qsTr("Highest peak. Click to reset.")
        MouseArea {
            id: highestMouseArea
            anchors.fill: parent
            hoverEnabled: true
            onClicked: root.resetHighest()
        }
    }
}
