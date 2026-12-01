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

    property bool dialogVisible: false
    readonly property bool patternMode: stereoPercussionsController.mode !== 0
    readonly property bool manualPatternMode: stereoPercussionsController.mode === 2
    readonly property int playheadStep: stereoPercussionsController.playheadStep

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    spacing: 10

    Timer {
        interval: 20
        repeat: true
        running: root.dialogVisible && root.patternMode
        onTriggered: stereoPercussionsController.pollPlayhead()
        onRunningChanged: {
            if (!running) {
                stereoPercussionsController.pollPlayhead();
            }
        }
    }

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
        Layout.preferredWidth: 145
        ToolTip.visible: hovered
        ToolTip.delay: Constants.toolTipDelay
        ToolTip.text: qsTr("Manual: every note is one hit. Euclidean: a note plays an evenly spread pattern while held. Manual Pattern: click or drag steps to edit the pattern.")
    }

    // The pattern, a cell per step: lit where a step plays, with live playhead and click/drag editing
    Item {
        id: stepContainer
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.preferredHeight: 22
        opacity: root.patternMode ? 1.0 : 0.35

        Row {
            id: stepRow
            anchors.fill: parent
            spacing: 3

            readonly property var pattern: stereoPercussionsController.pattern
            readonly property real cellWidth: (width - spacing * Math.max(0, pattern.length - 1)) / Math.max(1, pattern.length)

            Repeater {
                model: stepRow.pattern
                delegate: Rectangle {
                    required property int index
                    required property bool modelData
                    readonly property bool isCurrentStep: root.patternMode && root.playheadStep === index
                    readonly property bool isBeatStart: index % 4 === 0

                    width: stepRow.cellWidth
                    height: stepRow.height
                    radius: 2
                    color: modelData
                        ? (isCurrentStep ? Qt.lighter(themeService.accentColor, 1.35) : themeService.accentColor)
                        : (isCurrentStep ? Theme.surfaceRaised : (isBeatStart ? Theme.borderMedium : Theme.separator))
                    border.width: isCurrentStep ? 2 : (isBeatStart ? 1 : 0)
                    border.color: isCurrentStep ? Theme.textBright : Theme.borderStrong
                }
            }
        }

        MouseArea {
            id: stepMouseArea
            anchors.fill: parent
            enabled: root.patternMode
            hoverEnabled: true
            cursorShape: root.patternMode ? Qt.PointingHandCursor : Qt.ArrowCursor

            property bool paintValue: true
            property int lastStep: -1

            function stepAt(xPos) {
                const stepCount = stepRow.pattern.length;
                if (stepCount <= 0 || stepRow.width <= 0) {
                    return -1;
                }
                const stride = stepRow.cellWidth + stepRow.spacing;
                const step = Math.floor(xPos / stride);
                return Math.max(0, Math.min(stepCount - 1, step));
            }

            onPressed: mouse => {
                const step = stepAt(mouse.x);
                if (step < 0) {
                    return;
                }
                paintValue = !Boolean(stepRow.pattern[step]);
                lastStep = step;
                stereoPercussionsController.setStepEnabled(step, paintValue);
            }
            onPositionChanged: mouse => {
                if (!pressed) {
                    return;
                }
                const step = stepAt(mouse.x);
                if (step >= 0 && step !== lastStep) {
                    lastStep = step;
                    stereoPercussionsController.setStepEnabled(step, paintValue);
                }
            }
            onReleased: lastStep = -1
            onCanceled: lastStep = -1

            ToolTip.visible: containsMouse && root.patternMode
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.text: qsTr("Click or drag steps to toggle hits. Editing in Euclidean mode switches to Manual Pattern.")
        }
    }

    AppButton {
        text: qsTr("Clear")
        enabled: root.manualPatternMode
        implicitWidth: 56
        Layout.preferredHeight: 24
        toolTipText: qsTr("Clear all steps in the manual pattern.")
        onClicked: stereoPercussionsController.clearManualSteps()
    }
}
