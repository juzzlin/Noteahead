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
import Noteahead 1.0
import ".."
import "../Components"

AnimatedDialog {
    id: rootItem
    title: "<strong>" + qsTr("Commit This Version") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.defaultDialogScale : 700
    height: parent ? parent.height * Constants.defaultDialogScale : 500
    readonly property string _tag: "CommitVersionDialog"

    onAboutToShow: {
        versionHistoryService.refresh();
        messageTextArea.text = versionHistoryService.suggestedMessage();
        messageTextArea.forceActiveFocus();
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Commit")
            implicitWidth: Constants.defaultButtonWidth
            enabled: messageTextArea.text.trim() !== ""
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            onClicked: rootItem.accept()
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.timeout: Constants.toolTipTimeout
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Save the song and commit it with this message")
        }
        AppButton {
            text: qsTr("Cancel")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            onClicked: rootItem.reject()
        }
    }

    onAccepted: {
        uiLogger.info(_tag, "Committing");
        versionHistoryService.commitVersion(messageTextArea.text);
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: versionHistoryService.inRepository ? qsTr("What changed since the last version. Edit it as you like.") : qsTr("The song's folder has no version history yet. Committing starts one with Git.")
        }
        ScrollView {
            id: messageScrollView
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 100
            clip: true
            ScrollBar.vertical.policy: ScrollBar.AsNeeded
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            TextArea {
                id: messageTextArea
                width: messageScrollView.availableWidth
                wrapMode: TextArea.Wrap
                selectByMouse: true
                font.family: "Monospace"
                placeholderText: qsTr("What changed in this version")
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: themeService.accentColor
            text: qsTr("Commits only the song file, never anything else in the repository.")
        }
    }
}
