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
import "../Components"

AnimatedDialog {
    id: rootItem
    title: "<strong>" + qsTr("Rendering audio") + "</strong>"
    modal: true
    closePolicy: Popup.NoAutoClose
    implicitWidth: 450
    implicitHeight: 240

    function _formatElapsed(totalSeconds: int): string {
        const hours = Math.floor(totalSeconds / 3600);
        const minutes = Math.floor((totalSeconds % 3600) / 60);
        const seconds = totalSeconds % 60;
        return String(hours).padStart(2, "0") + ":" + String(minutes).padStart(2, "0") + ":" + String(seconds).padStart(2, "0");
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: renderService.isCanceling ? qsTr("Canceling...") : qsTr("Rendering...")
        }

        ProgressBar {
            Layout.fillWidth: true
            from: 0
            to: 1
            value: renderService.progress
        }

        Label {
            Layout.alignment: Qt.AlignRight
            text: Math.round(renderService.progress * 100) + " %"
        }
    }

    footer: RowLayout {
        spacing: 0

        Label {
            text: rootItem._formatElapsed(renderService.elapsedSeconds)
            font.family: "monospace"
            Layout.fillWidth: true
            Layout.leftMargin: 24
            // Centred on Cancel, which the box's padding keeps off the row's centre
            Layout.topMargin: buttonBox.topPadding - buttonBox.bottomPadding
        }

        DialogButtonBox {
            id: buttonBox
            leftPadding: 12
            Layout.preferredWidth: leftPadding + Constants.defaultButtonWidth + rightPadding
            AppButton {
                text: qsTr("Cancel")
                implicitWidth: Constants.defaultButtonWidth
                enabled: !renderService.isCanceling
                onClicked: renderService.cancelRender()
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: rootItem.visible
        onActivated: {
            if (renderService.isRendering && !renderService.isCanceling) {
                renderService.cancelRender();
            }
        }
    }

    Connections {
        target: renderService
        function onRenderingFinished(success, message) {
            rootItem.close();
        }
        function onRenderingCanceled() {
            rootItem.close();
        }
    }

    Component.onCompleted: visible = false
}
