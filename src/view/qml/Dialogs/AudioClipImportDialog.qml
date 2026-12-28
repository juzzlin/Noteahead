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
import "../Components"

//! Asks whether an audio file that is longer than the rest of the pattern plays on over the next ones.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Import Audio") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.defaultDialogScale : 760

    property url fileUrl
    property string text: ""

    function openFor(fileUrl: url, text: string): void {
        root.fileUrl = fileUrl;
        root.text = text;
        root.open();
    }

    Label {
        width: root.availableWidth
        text: root.text
        wrapMode: Label.Wrap
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Also the next patterns")
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            onClicked: root.accept()
        }
        AppButton {
            text: qsTr("Only this pattern")
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: {
                root.close();
                audioClipService.importAudioClipToPattern(root.fileUrl);
            }
        }
        AppButton {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            onClicked: root.reject()
        }
    }

    onAccepted: audioClipService.importAudioClipOverPatterns(root.fileUrl)
}
