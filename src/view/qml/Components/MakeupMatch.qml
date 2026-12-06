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

//! A compressor's average reduction over the last second that was heard, and the button that sets
//! its makeup gain to put that back. Read by the dialog's meter timer; the average and the match
//! are worked out in C++.
GridLayout {
    id: root
    //! The average reduction in dB, 0 or below.
    property real averageDb: 0
    //! Stacked into one narrow column in a small font, under a vertical meter. Set once.
    property bool compact: false
    //! What the button sets, for compressors whose makeup knob is called something else.
    property string toolTipText: qsTr("Set the makeup gain to put back the average reduction")
    signal matchClicked
    columns: compact ? 1 : 3
    columnSpacing: 8
    rowSpacing: 4
    Label {
        id: caption
        text: qsTr("Avg")
        color: Theme.textSecondary
        Layout.alignment: Qt.AlignHCenter
        HoverHandler {
            id: hover
        }
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.timeout: Constants.toolTipTimeout
        ToolTip.visible: hover.hovered
        ToolTip.text: qsTr("The average gain reduction over the last second that was heard. Silence does not count, so it holds when the music stops.")
    }
    Label {
        id: value
        // Padded with U+2007 FIGURE SPACE, as wide as a digit, so the button does not jog sideways
        // as the number grows
        text: root.averageDb.toFixed(1).padStart(5, " ") + (root.compact ? "" : " dB")
        color: Theme.textBright
        font.family: "Monospace"
        Layout.alignment: Qt.AlignHCenter
    }
    AppButton {
        id: button
        text: qsTr("Match")
        toolTipText: root.toolTipText
        enabled: root.averageDb < -0.05
        implicitWidth: Math.max(root.compact ? 48 : 64, implicitContentWidth + leftPadding + rightPadding)
        Layout.alignment: Qt.AlignHCenter
        onClicked: root.matchClicked()
    }
    Component.onCompleted: {
        if (root.compact) {
            caption.font.pixelSize = 11;
            value.font.pixelSize = 11;
            button.font.pixelSize = 11;
            button.leftPadding = 4;
            button.rightPadding = 4;
        }
    }
}
