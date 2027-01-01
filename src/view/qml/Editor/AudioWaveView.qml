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
import Noteahead 1.0
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import QtQuick.Layouts 1.15
import ".."
import "../Components"

Rectangle {
    id: rootItem
    color: "#222222"
    border.color: Theme.borderMedium
    border.width: 1

    property var waveformData: []

    onWidthChanged: requestWaveform()

    Connections {
        target: audioService
        function onLatestRecordingFileNameChanged() {
            requestWaveform();
        }
    }

    function requestWaveform() {
        if (width > 0) {
            const availableWidth = waveform.width - 12;
            if (availableWidth > 0) {
                const data = audioService.getWaveformData(availableWidth);
                waveformData = data || [];
            } else {
                waveformData = [];
            }
        }
    }

    Menu {
        id: contextMenu
        delegate: MenuItemDelegate {}
        MenuItem {
            text: qsTr("Open location...")
            enabled: audioService.latestRecordingFileName && !audioService.isRecording
            onTriggered: {
                if (audioService.latestRecordingFileName) {
                    const fileUrl = "file://" + audioService.latestRecordingFileName.substring(0, audioService.latestRecordingFileName.lastIndexOf('/'));
                    Qt.openUrlExternally(fileUrl);
                }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !inputLevelView.visible
            opacity: !UiService.isPlaying() ? 1.0 : 0.5

            WaveformView {
                id: waveform
                anchors.fill: parent
                waveformData: rootItem.waveformData
                accentColor: themeService.audioClipColor
                playbackPosition: audioService.playbackPosition
                showPlayhead: audioService.latestRecordingFileName && !audioService.isRecording
                fileName: audioService.latestRecordingFileName ? audioService.latestRecordingFileName.split("/").pop() : ""
                visible: !audioService.isRecording

                onSeekRequested: pos => {
                    if (!audioService.isRecording && !UiService.isPlaying()) {
                        const totalTicks = editorService.totalTicks();
                        if (audioService.latestRecordingFileName && totalTicks > 0) {
                            audioService.playbackPosition = pos;
                            const startTick = audioService.latestRecordingStartTick;
                            const endTick = audioService.latestRecordingEndTick;
                            const recordedTicks = (endTick > startTick) ? (endTick - startTick) : 0;

                            if (recordedTicks > 0) {
                                const targetTick = startTick + Math.floor(pos * recordedTicks);
                                editorService.requestPositionByTick(targetTick);
                            }
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.RightButton
                    onClicked: mouse => {
                        if (mouse.button === Qt.RightButton) {
                            contextMenu.popup();
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                text: qsTr("Recording...")
                color: "red"
                font.pixelSize: rootItem.height * 0.5
                font.bold: true
                visible: audioService.isRecording
            }
        }

        InputLevelView {
            id: inputLevelView
            visible: audioClipRecordingService.hasArmedColumn
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        Button {
            id: playbackButton
            Layout.fillHeight: true
            Layout.preferredWidth: height
            enabled: audioService.latestRecordingFileName && !audioService.isRecording && !UiService.isPlaying()
            opacity: enabled ? 1.0 : 0.5
            focusPolicy: Qt.NoFocus
            onClicked: {
                if (audioService.isPlayingPlayback) {
                    audioService.stopPlayback();
                } else {
                    audioService.startPlayback(audioService.latestRecordingFileName, settingsService.audioBufferSize());
                }
            }

            ToolTip.visible: hovered
            ToolTip.text: audioService.isPlayingPlayback ? qsTr("Stop playback") : qsTr("Start playback")

            background: Rectangle {
                radius: height / 2
                color: audioService.isPlayingPlayback ? "#004400" : Theme.separator
                border.color: audioService.isPlayingPlayback ? "#00FF00" : Theme.borderStrong
                border.width: 1
            }

            contentItem: Item {
                Image {
                    source: audioService.isPlayingPlayback ? "../Graphics/stop.png" : "../Graphics/play.png"
                    width: parent.height * 0.8
                    height: width
                    sourceSize.width: width
                    sourceSize.height: height
                    fillMode: Image.PreserveAspectFit
                    x: Math.floor((parent.width - width) / 2)
                    y: Math.floor((parent.height - height) / 2)
                }
            }
        }

        Button {
            id: enableRecordingButton
            Layout.fillHeight: true
            Layout.preferredWidth: height
            // It records to a file of its own, not onto the armed column
            visible: !audioClipRecordingService.hasArmedColumn

            checkable: true
            checked: settingsService.recordingEnabled
            enabled: !UiService.isPlaying()
            opacity: enabled ? 1.0 : 0.5
            focusPolicy: Qt.NoFocus
            onClicked: {
                if (settingsService.recordingEnabled !== checked) {
                    settingsService.recordingEnabled = checked;
                }
            }

            ToolTip.visible: hovered
            ToolTip.text: qsTr("Record the input to a separate file whenever the song plays. To record onto a track, use the record button in the toolbar.")

            background: Rectangle {
                radius: height / 2
                color: enableRecordingButton.checked ? "#440000" : Theme.separator
                border.color: enableRecordingButton.checked ? "#FF0000" : Theme.borderStrong
                border.width: 1
            }

            contentItem: Item {
                Image {
                    source: "../Graphics/record.png"
                    width: parent.height * 0.8
                    height: width
                    sourceSize.width: width
                    sourceSize.height: height
                    fillMode: Image.PreserveAspectFit
                    x: Math.floor((parent.width - width) / 2)
                    y: Math.floor((parent.height - height) / 2)
                }
            }
        }
    }
}
