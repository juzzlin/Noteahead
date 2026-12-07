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
    id: root
    title: "<strong>" + qsTr("Mixing Overview") + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 940
    height: parent ? parent.height * Constants.largeDialogScale : 640

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    onAboutToShow: mixingOverviewController.refresh()

    function severityColor(sev: int): color {
        if (sev === 2) {
            return "#e05a5a";
        }
        if (sev === 1) {
            return "#e0a444";
        }
        return themeService.accentColor;
    }

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    footer: DialogButtonBox {
        Universal.theme: Universal.Dark
        Universal.accent: themeService.accentColor
        AppButton {
            text: qsTr("Master Effects...")
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: mixingOverviewController.openMasterEffects()
        }
        AppButton {
            text: qsTr("Mixer...")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: {
                root.close();
                UiService.requestMixerDialog();
            }
        }
        AppButton {
            text: mixingOverviewController.isScanning ? qsTr("Cancel Scan") : qsTr("Scan Audio (1x)")
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            toolTipText: qsTr("Run a fast 1x offline audio pass to measure LUFS, true peak, stereo phase, and per-device peaks")
            onClicked: {
                if (mixingOverviewController.isScanning) {
                    mixingOverviewController.cancelScan();
                } else {
                    mixingOverviewController.scanAudio();
                }
            }
        }
        AppButton {
            visible: mixingOverviewController.hasAudioScan && !mixingOverviewController.isScanning
            text: qsTr("Clear Scan")
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: mixingOverviewController.clearAudioScan()
        }
        AppButton {
            text: qsTr("Refresh")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: mixingOverviewController.refresh()
        }
        AppButton {
            text: qsTr("Ok")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: mixingOverviewController.hasAudioScan
                      ? qsTr("Static audit merged with 1x offline audio measurements.")
                      : qsTr("Static audit of gain staging, EQ balance, dynamics, routing, and the master chain.")
                color: Theme.textSecondary
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Rectangle {
                radius: 4
                color: Theme.surfacePanel
                border.color: Theme.borderSubtle
                implicitWidth: statusRow.implicitWidth + 16
                implicitHeight: statusRow.implicitHeight + 8

                RowLayout {
                    id: statusRow
                    anchors.centerIn: parent
                    spacing: 10

                    Label {
                        visible: mixingOverviewController.issueCount === 0 && mixingOverviewController.warningCount === 0 && mixingOverviewController.infoCount === 0
                        text: qsTr("No mixing issues detected")
                        color: "#5ec47a"
                        font.bold: true
                        font.pixelSize: 12
                    }
                    Label {
                        visible: mixingOverviewController.issueCount > 0
                        text: qsTr("%1 Issue(s)").arg(mixingOverviewController.issueCount)
                        color: "#e05a5a"
                        font.bold: true
                        font.pixelSize: 12
                    }
                    Label {
                        visible: mixingOverviewController.warningCount > 0
                        text: qsTr("%1 Warning(s)").arg(mixingOverviewController.warningCount)
                        color: "#e0a444"
                        font.bold: true
                        font.pixelSize: 12
                    }
                    Label {
                        visible: mixingOverviewController.infoCount > 0
                        text: qsTr("%1 Note(s)").arg(mixingOverviewController.infoCount)
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }
                }
            }
        }

        // Optional 1x Audio Scan Progress / Summary
        RowLayout {
            visible: mixingOverviewController.isScanning
            Layout.fillWidth: true
            spacing: 10

            ProgressBar {
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: mixingOverviewController.scanProgress
            }
            Label {
                text: Math.round(mixingOverviewController.scanProgress * 100) + "%"
                color: Theme.headingText
                font.pixelSize: 11
                Layout.preferredWidth: 36
            }
            Label {
                text: mixingOverviewController.scanStatus
                color: Theme.textSecondary
                font.pixelSize: 11
            }
        }

        Rectangle {
            visible: mixingOverviewController.hasAudioScan && !mixingOverviewController.isScanning
            Layout.fillWidth: true
            implicitHeight: scanSummaryRow.implicitHeight + 12
            radius: 4
            color: Theme.surfacePanel
            border.color: Theme.borderSubtle

            RowLayout {
                id: scanSummaryRow
                anchors.fill: parent
                anchors.margins: 6
                spacing: 16

                Label {
                    text: qsTr("1x Audio Scan (%1):").arg(mixingOverviewController.audioSummary.durationText || "")
                    color: themeService.accentColor
                    font.bold: true
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("Loudness %1").arg(mixingOverviewController.audioSummary.lufsText || "")
                    color: Theme.headingText
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("True Peak %1").arg(mixingOverviewController.audioSummary.truePeakText || "")
                    color: mixingOverviewController.audioSummary.truePeakHot ? "#e05a5a" : Theme.textSecondary
                    font.bold: Boolean(mixingOverviewController.audioSummary.truePeakHot)
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("LRA %1").arg(mixingOverviewController.audioSummary.lraText || "")
                    color: Theme.textSecondary
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("Tilt %1").arg(mixingOverviewController.audioSummary.tiltText || "")
                    color: Theme.textSecondary
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("Corr %1 (Bass %2)")
                          .arg(mixingOverviewController.audioSummary.corrAllText || "")
                          .arg(mixingOverviewController.audioSummary.corrBassText || "")
                    color: mixingOverviewController.audioSummary.bassCorrLow ? "#e0a444" : Theme.textSecondary
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("Width S/M %1").arg(mixingOverviewController.audioSummary.widthText || "")
                    color: Theme.textSecondary
                    font.pixelSize: 11
                }
                Label {
                    text: qsTr("L/R %1").arg(mixingOverviewController.audioSummary.lrBalanceText || "")
                    color: mixingOverviewController.audioSummary.lrBalanceWarn ? "#e0a444" : Theme.textSecondary
                    font.bold: Boolean(mixingOverviewController.audioSummary.lrBalanceWarn)
                    font.pixelSize: 11
                }
                Item {
                    Layout.fillWidth: true
                }
            }
        }

        TabBar {
            id: tabBar
            Layout.fillWidth: true
            TabButton {
                text: qsTr("Findings (%1)").arg(mixingOverviewController.findings.length)
            }
            TabButton {
                text: qsTr("Channels & Chain (%1)").arg(mixingOverviewController.tracks.length)
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabBar.currentIndex

            // Tab 0: Findings
            ColumnLayout {
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { value: -1, label: qsTr("All") },
                            { value: 0, label: qsTr("Gain") },
                            { value: 1, label: qsTr("EQ") },
                            { value: 2, label: qsTr("Dynamics") },
                            { value: 3, label: qsTr("Master") },
                            { value: 4, label: qsTr("Routing") }
                        ]
                        delegate: AppButton {
                            required property var modelData
                            text: modelData.label
                            implicitHeight: 28
                            implicitWidth: Math.max(64, implicitContentWidth + 18)
                            checked: mixingOverviewController.categoryFilter === modelData.value
                            highlighted: checked
                            onClicked: mixingOverviewController.categoryFilter = modelData.value
                        }
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Label {
                        anchors.centerIn: parent
                        visible: mixingOverviewController.findings.length === 0
                        text: qsTr("No findings match the current filter.")
                        color: Theme.textSecondary
                        font.pixelSize: 13
                    }

                    ListView {
                        id: findingsListView
                        anchors.fill: parent
                        visible: count > 0
                        clip: true
                        spacing: 8
                        ScrollBar.vertical: ScrollBar {}
                        model: mixingOverviewController.findings

                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            width: findingsListView.width - 12
                            implicitHeight: cardRow.implicitHeight + 16
                            radius: 4
                            color: Theme.surfacePanel
                            border.color: Theme.borderSubtle

                            RowLayout {
                                id: cardRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 10

                                Rectangle {
                                    width: 4
                                    Layout.fillHeight: true
                                    radius: 2
                                    color: root.severityColor(modelData.severity)
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Label {
                                            text: modelData.severityLabel
                                            color: root.severityColor(modelData.severity)
                                            font.bold: true
                                            font.pixelSize: 11
                                        }
                                        Label {
                                            text: "[" + modelData.categoryLabel + "]"
                                            color: Theme.textSecondary
                                            font.pixelSize: 11
                                        }
                                        Label {
                                            visible: Boolean(modelData.measured)
                                            text: qsTr("[Measured]")
                                            color: themeService.accentColor
                                            font.bold: true
                                            font.pixelSize: 11
                                        }
                                        Label {
                                            text: modelData.targetLabel
                                            color: Theme.textSecondary
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }

                                    Label {
                                        text: modelData.title
                                        color: Theme.headingText
                                        font.bold: true
                                        font.pixelSize: 13
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }

                                    Label {
                                        text: modelData.detail
                                        color: Theme.textSecondary
                                        font.pixelSize: 12
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }

                                    Label {
                                        text: qsTr("Tip: %1").arg(modelData.suggestion)
                                        color: Theme.textSecondary
                                        font.italic: true
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                AppButton {
                                    visible: modelData.hasTarget
                                    text: qsTr("Open")
                                    implicitWidth: 72
                                    Layout.alignment: Qt.AlignVCenter
                                    onClicked: mixingOverviewController.openFindingTarget(index)
                                }
                            }
                        }
                    }
                }
            }

            // Tab 1: Channels & Master Chain
            ColumnLayout {
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: masterInfoCol.implicitHeight + 14
                    radius: 4
                    color: Theme.surfacePanel
                    border.color: Theme.borderSubtle

                    ColumnLayout {
                        id: masterInfoCol
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Label {
                                text: qsTr("Master Chain: %1").arg(mixingOverviewController.masterSummary.chainSummary || "")
                                color: Theme.headingText
                                font.bold: true
                                font.pixelSize: 12
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Label {
                                visible: !mixingOverviewController.masterSummary.rackEnabled
                                text: qsTr("RACK BYPASSED")
                                color: "#e0a444"
                                font.bold: true
                                font.pixelSize: 11
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16
                            Label {
                                text: mixingOverviewController.masterSummary.hasMagicMaster
                                      ? qsTr("Magic Master: %1 (%2)").arg(mixingOverviewController.masterSummary.magicMasterProfile || "").arg(mixingOverviewController.masterSummary.magicMasterCalibrated ? qsTr("Calibrated") : qsTr("Live / Uncalibrated"))
                                      : (mixingOverviewController.masterSummary.hasLimiter ? qsTr("Limiter: Active") : qsTr("Limiter: None"))
                                color: Theme.textSecondary
                                font.pixelSize: 11
                            }
                            Label {
                                text: qsTr("Export: %1").arg(mixingOverviewController.masterSummary.bitDepthLabel || "24-bit")
                                color: Theme.textSecondary
                                font.pixelSize: 11
                            }
                            Label {
                                text: qsTr("Master Latency: %1 ms").arg(mixingOverviewController.masterSummary.masterLatencyMs || "0.0")
                                color: Theme.textSecondary
                                font.pixelSize: 11
                            }
                        }
                    }
                }

                // Header row
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
                    Layout.rightMargin: 20
                    spacing: 8

                    Label { text: qsTr("Channel / Device"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 190 }
                    Label { text: qsTr("Bus"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 95 }
                    Label { text: qsTr("Fader"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 68 }
                    Label { text: qsTr("Gain"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 68 }
                    Label { visible: mixingOverviewController.hasAudioScan; text: qsTr("Peak"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 68 }
                    Label { text: qsTr("HPF"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 62 }
                    Label { text: qsTr("EQ"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.fillWidth: true }
                    Label { text: qsTr("Ducking"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 130 }
                    Label { text: qsTr("Flags"); font.bold: true; font.pixelSize: 11; color: Theme.textSecondary; Layout.preferredWidth: 50 }
                }

                ListView {
                    id: tracksListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    ScrollBar.vertical: ScrollBar {}
                    model: mixingOverviewController.tracks

                    delegate: Rectangle {
                        required property var modelData
                        width: tracksListView.width - 12
                        implicitHeight: 34
                        radius: 3
                        color: rowMouse.containsMouse ? themeService.accentColor : Theme.surfacePanel
                        opacity: modelData.muted ? 0.55 : 1.0
                        border.color: Theme.borderSubtle

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: mixingOverviewController.openTrackSlot(modelData.slot)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 8

                            Label {
                                text: modelData.trackNames.length > 0 ? (modelData.trackNames + " (" + modelData.typeName + ")") : modelData.name + " (" + modelData.typeName + ")"
                                color: rowMouse.containsMouse ? "white" : Theme.headingText
                                font.bold: modelData.isSubMixer
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.preferredWidth: 190
                            }
                            Label {
                                text: modelData.routedTo
                                color: rowMouse.containsMouse ? "white" : Theme.textSecondary
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.preferredWidth: 95
                            }
                            Label {
                                text: modelData.faderText
                                color: !rowMouse.containsMouse && modelData.faderDb > 0.5 ? "#e0a444" : (rowMouse.containsMouse ? "white" : Theme.textSecondary)
                                font.pixelSize: 11
                                Layout.preferredWidth: 68
                            }
                            Label {
                                text: modelData.gainText
                                color: rowMouse.containsMouse ? "white" : Theme.textSecondary
                                font.pixelSize: 11
                                Layout.preferredWidth: 68
                            }
                            Label {
                                visible: mixingOverviewController.hasAudioScan
                                text: modelData.peakText
                                color: !rowMouse.containsMouse && modelData.clipped ? "#e05a5a" : (!rowMouse.containsMouse && modelData.peakDb >= -1.5 ? "#e0a444" : (rowMouse.containsMouse ? "white" : Theme.textSecondary))
                                font.bold: Boolean(modelData.clipped)
                                font.pixelSize: 11
                                Layout.preferredWidth: 68
                            }
                            Label {
                                text: modelData.hpfText
                                color: rowMouse.containsMouse ? "white" : Theme.textSecondary
                                font.pixelSize: 11
                                Layout.preferredWidth: 62
                            }
                            Label {
                                text: modelData.eqSummary
                                color: rowMouse.containsMouse ? "white" : Theme.textSecondary
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Label {
                                text: modelData.duckingSummary
                                color: rowMouse.containsMouse ? "white" : Theme.textSecondary
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.preferredWidth: 130
                            }
                            Label {
                                text: modelData.muted ? qsTr("Muted") : (modelData.hasFindings ? String(modelData.findingCount) : "-")
                                color: modelData.hasFindings && !rowMouse.containsMouse ? root.severityColor(modelData.worstSeverity) : (rowMouse.containsMouse ? "white" : Theme.textSecondary)
                                font.bold: modelData.hasFindings
                                font.pixelSize: 11
                                Layout.preferredWidth: 50
                            }
                        }
                    }
                }
            }
        }
    }
}
