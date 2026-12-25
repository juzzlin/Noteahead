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
import QtQuick.Layouts 1.15
import Noteahead 1.0

// Horizontal center-zero L/C/R stereo RMS balance indicator, shared by the Mixer's master strip
// and the Performance Panel's Master L/R & Balance element.
Item {
    id: root

    property real balance: 0
    property real balanceDb: 0
    property bool activeSignal: false
    property bool showReadout: true

    readonly property real clampedBalance: Math.max(-1.0, Math.min(1.0, root.balance))
    readonly property bool skewed: root.activeSignal && Math.abs(root.balanceDb) >= 3.0
    readonly property real leaveCenterDb: 0.5
    readonly property real enterCenterDb: 0.25
    property string balanceState: "silent"
    readonly property string displayText: formatBalance()

    implicitWidth: 140
    implicitHeight: column.implicitHeight

    function updateBalanceState(): void {
        if (!root.activeSignal) {
            root.balanceState = "silent";
            return;
        }
        const db = root.balanceDb;
        if (root.balanceState === "left") {
            if (db >= root.leaveCenterDb) {
                root.balanceState = "right";
            } else if (db >= -root.enterCenterDb) {
                root.balanceState = "center";
            }
        } else if (root.balanceState === "right") {
            if (db <= -root.leaveCenterDb) {
                root.balanceState = "left";
            } else if (db <= root.enterCenterDb) {
                root.balanceState = "center";
            }
        } else {
            if (db <= -root.leaveCenterDb) {
                root.balanceState = "left";
            } else if (db >= root.leaveCenterDb) {
                root.balanceState = "right";
            } else {
                root.balanceState = "center";
            }
        }
    }

    onActiveSignalChanged: root.updateBalanceState()
    onBalanceDbChanged: root.updateBalanceState()
    Component.onCompleted: root.updateBalanceState()

    function formatBalance(): string {
        if (root.balanceState === "silent") {
            return "- --.- dB";
        }
        if (root.balanceState === "center") {
            return "C  0.0 dB";
        }
        const side = root.balanceState === "left" ? "L" : "R";
        const absDb = Math.abs(root.balanceDb);
        if (absDb >= 20.0 || Math.abs(root.balance) >= 0.99) {
            return side + "  >20 dB";
        }
        const num = absDb.toFixed(1);
        return side + (num.length < 4 ? "  " : " ") + num + " dB";
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        spacing: 2

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                text: "L"
                color: Theme.textTertiary
                font.pointSize: 8
            }

            Rectangle {
                id: track
                Layout.fillWidth: true
                Layout.preferredHeight: 12
                color: "#1a1a1a"
                border.color: Theme.borderStrong
                radius: 2

                readonly property real innerWidth: Math.max(0, width - 2)
                readonly property real centerX: 1 + innerWidth / 2
                readonly property real halfWidth: innerWidth / 2
                readonly property real offset: root.clampedBalance * halfWidth

                // Active fill extending from center toward L or R.
                Rectangle {
                    y: 1
                    height: Math.max(0, track.height - 2)
                    x: root.clampedBalance >= 0 ? track.centerX : track.centerX + track.offset
                    width: Math.abs(track.offset)
                    color: root.skewed ? "#d0a040" : themeService.accentColor
                    opacity: root.activeSignal ? 0.75 : 0.25
                }

                // Center reference hairline.
                Rectangle {
                    x: Math.round(track.centerX)
                    y: 1
                    width: 1
                    height: Math.max(0, track.height - 2)
                    color: Theme.separatorStrong
                }

                // Crisp balance marker needle.
                Rectangle {
                    width: 2
                    y: 1
                    height: Math.max(0, track.height - 2)
                    x: Math.max(1, Math.min(track.width - 3, track.centerX + track.offset - 1))
                    color: root.skewed ? "#f0c050" : (root.activeSignal ? "#e0e0e0" : Theme.textDim)
                }
            }

            Label {
                text: "R"
                color: Theme.textTertiary
                font.pointSize: 8
            }
        }

        Label {
            visible: root.showReadout
            text: root.displayText
            color: root.skewed ? "#d0a040" : (root.activeSignal ? Theme.textSecondary : Theme.textDim)
            font.family: "Monospace"
            font.pointSize: 9
            font.bold: true
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
        }
    }

    ToolTip.visible: hoverArea.containsMouse
    ToolTip.delay: Constants.toolTipDelay
    ToolTip.text: qsTr("Master L/R balance: %1. Negative leans left, positive leans right.").arg(root.displayText)

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
    }
}
