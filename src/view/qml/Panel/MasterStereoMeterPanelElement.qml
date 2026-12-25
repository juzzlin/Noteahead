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
import "../Components"

//! The body of the built-in Master L/R & Balance panel element: vertical L/R peak+RMS meters,
//! numeric L/R peak readouts, master clip LED, and a center-zero L/C/R balance bar. Reads
//! AudioEngine::masterStereoMeter() directly so no master insert slot is used.
Item {
    id: root

    required property string sourceId

    readonly property bool running: root.visible && root.width > 0
    property bool _meterActive: false
    property int _tick: 0

    readonly property var levels: {
        root._tick;
        return deviceMetersController.masterStereoLevels();
    }
    readonly property real leftPeakDb: root.levels.leftPeakDb !== undefined ? root.levels.leftPeakDb : -120
    readonly property real leftRmsDb: root.levels.leftRmsDb !== undefined ? root.levels.leftRmsDb : -120
    readonly property real rightPeakDb: root.levels.rightPeakDb !== undefined ? root.levels.rightPeakDb : -120
    readonly property real rightRmsDb: root.levels.rightRmsDb !== undefined ? root.levels.rightRmsDb : -120
    readonly property real balance: root.levels.balance !== undefined ? root.levels.balance : 0
    readonly property real balanceDb: root.levels.balanceDb !== undefined ? root.levels.balanceDb : 0
    readonly property bool clipped: root.levels.clipped === true
    readonly property bool activeSignal: root.leftRmsDb > -60 || root.rightRmsDb > -60

    implicitWidth: 164

    function formatPeak(db: real): string {
        return db <= -60 ? "–" : db.toFixed(1);
    }

    function _setActive(active: bool): void {
        if (root._meterActive === active) {
            return;
        }
        root._meterActive = active;
        deviceMetersController.setMasterMeterActive(active);
        if (active) {
            root._tick++;
        }
    }

    onRunningChanged: root._setActive(root.running)
    Component.onCompleted: root._setActive(root.running)
    Component.onDestruction: root._setActive(false)

    Timer {
        interval: 33
        running: root.running
        repeat: true
        onTriggered: root._tick++
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        RowLayout {
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignHCenter
            spacing: 12

            VerticalLevelMeterBar {
                label: "L"
                showMarker: false
                Layout.preferredWidth: 18
                Layout.fillHeight: true
                peakDb: root.leftPeakDb
                rmsDb: root.leftRmsDb
            }

            VerticalLevelMeterBar {
                label: "R"
                showMarker: false
                Layout.preferredWidth: 18
                Layout.fillHeight: true
                peakDb: root.rightPeakDb
                rmsDb: root.rightRmsDb
            }

            ColumnLayout {
                Layout.alignment: Qt.AlignVCenter
                spacing: 4

                Label {
                    text: "L " + root.formatPeak(root.leftPeakDb)
                    color: root.leftPeakDb > -1 ? Theme.danger : (root.leftPeakDb > -60 ? "white" : Theme.textDim)
                    font.family: "Monospace"
                    font.pointSize: 9
                }

                Label {
                    text: "R " + root.formatPeak(root.rightPeakDb)
                    color: root.rightPeakDb > -1 ? Theme.danger : (root.rightPeakDb > -60 ? "white" : Theme.textDim)
                    font.family: "Monospace"
                    font.pointSize: 9
                }

                RowLayout {
                    spacing: 4
                    ClipLed {
                        clipped: root.clipped
                        onClicked: {
                            deviceMetersController.clearMasterClip();
                            root._tick++;
                        }
                    }
                    Label {
                        text: qsTr("Clip")
                        font.pointSize: 8
                        color: root.clipped ? Theme.danger : Theme.textMuted
                    }
                }
            }
        }

        StereoBalanceBar {
            Layout.fillWidth: true
            showReadout: true
            balance: root.balance
            balanceDb: root.balanceDb
            activeSignal: root.activeSignal
        }
    }
}
