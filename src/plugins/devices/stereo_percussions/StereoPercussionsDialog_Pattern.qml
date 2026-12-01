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
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import Noteahead 1.0
import "../Components"

// The engine, the mode, and the pattern a held note plays in Pattern mode, drawn step by step
RowLayout {
    id: root

    readonly property bool patternMode: stereoPercussionsController.mode === 1

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    spacing: 10

    Label {
        text: qsTr("Engine:")
    }
    ComboBox {
        model: stereoPercussionsController.engineNames
        currentIndex: stereoPercussionsController.engine
        onActivated: index => stereoPercussionsController.engine = index
        Layout.preferredWidth: 150
    }

    Label {
        text: qsTr("Mode:")
        Layout.leftMargin: 10
    }
    ComboBox {
        model: stereoPercussionsController.modeNames
        currentIndex: stereoPercussionsController.mode
        onActivated: index => stereoPercussionsController.mode = index
        Layout.preferredWidth: 120
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("Manual: every note is one hit. Pattern: a note plays the pattern for as long as it is held.")
    }

    // The pattern, a cell per step: lit where a step plays
    Row {
        id: stepRow
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.preferredHeight: 14
        spacing: 3
        opacity: root.patternMode ? 1.0 : 0.35

        readonly property var pattern: stereoPercussionsController.pattern
        readonly property real cellWidth: (width - spacing * Math.max(0, pattern.length - 1)) / Math.max(1, pattern.length)

        Repeater {
            model: stepRow.pattern
            delegate: Rectangle {
                required property var modelData
                width: stepRow.cellWidth
                height: stepRow.height
                radius: 2
                color: modelData ? themeService.accentColor : Theme.separator
            }
        }
    }
}
