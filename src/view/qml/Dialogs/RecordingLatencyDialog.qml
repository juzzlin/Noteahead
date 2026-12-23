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
import "../Components"

//! Measures the recording latency through a cable from an output to an input.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Measure recording latency") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.defaultDialogScale : 400

    onAboutToShow: recordingLatencyService.reset()
    onClosed: recordingLatencyService.cancel()

    contentItem: ColumnLayout {
        spacing: 10
        Label {
            text: qsTr("Connect an output of the audio interface to one of its inputs with a cable, and turn the headphones and speakers down. Five clicks are played.")
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: recordingLatencyService.text
            wrapMode: Text.WordWrap
            font.bold: true
            // Room for the longest one, so that the dialog does not jump
            Layout.minimumHeight: 60
            Layout.fillWidth: true
        }
        ProgressBar {
            indeterminate: recordingLatencyService.isMeasuring
            // Keeps its place in the layout
            opacity: recordingLatencyService.isMeasuring ? 1 : 0
            Layout.fillWidth: true
        }
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Measure")
            enabled: !recordingLatencyService.isMeasuring
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: recordingLatencyService.start()
        }
        AppButton {
            text: qsTr("Use")
            enabled: recordingLatencyService.hasResult
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: {
                recordingLatencyService.apply();
                root.close();
            }
        }
        AppButton {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
