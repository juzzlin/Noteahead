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
import "../ToolBar"

// One row per populated device slot: the mixing controls of every device in one place. The knobs
// drive the very same device parameters the device dialogs do, so nothing is mirrored or cached
// here -- opening a device shows whatever was set from the mixer, and the other way round.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Mixer") + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 900
    height: parent ? parent.height * Constants.largeDialogScale : 640

    // The level taps are a no-op until switched on, so they only run while the mixer is on screen.
    onVisibleChanged: {
        deviceMetersController.setMetersActive(visible);
        // Gain Stage only runs under a held button, and a closed dialog holds nothing
        if (!visible) {
            deviceMixerController.stopGainStaging();
        }
    }

    onAboutToShow: deviceMixerController.snapshotMixer()
    // Cleared in onClosed rather than onVisibleChanged so DialogButtonBox.onRejected can still
    // read the snapshot when Cancel is clicked.
    onClosed: deviceMixerController.discardMixerSnapshot()

    readonly property int populatedCount: {
        deviceRackController.revision;
        return deviceRackController.populatedDevices().length;
    }

    readonly property bool hasSoloed: {
        deviceRackController.revision;
        return deviceMixerController.hasSoloedDevices();
    }

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Clear solo")
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            enabled: root.hasSoloed
            toolTipText: qsTr("Turn off Solo on every device in the mixer")
            onClicked: deviceMixerController.clearAllDeviceSolos()
        }
        AppButton {
            text: qsTr("Clear clips")
            // The one button in the dialog whose label runs past the standard width in most
            // translations, so it takes whatever its own text needs and the standard width is
            // only the floor. ActionRole keeps the dialog open, which is the point of a button
            // that resets the meters while they are being watched.
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            toolTipText: qsTr("Reset every clip indicator in the mixer")
            onClicked: {
                deviceMetersController.clearAllDeviceClips();
                deviceMetersController.clearMasterClip();
                mainLayout.meterTick++;
                mainLayout.masterMeterTick++;
            }
        }
        AppButton {
            text: qsTr("Reset loudness")
            // Same reasoning as the button above: a label that runs long in most translations, and
            // an ActionRole so the dialog stays open while the readings build up again.
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            toolTipText: qsTr("Start every device's integrated loudness measurement over")
            onClicked: {
                deviceMetersController.resetAllDeviceLoudness();
                mainLayout.meterTick++;
            }
        }
        AppButton {
            text: qsTr("Mixing Overview...")
            implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + leftPadding + rightPadding)
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            toolTipText: qsTr("Inspect gain staging, EQ balance, dynamics, and master chain checks")
            onClicked: {
                root.accept();
                UiService.requestMixingOverviewDialog();
            }
        }
        AppButton {
            text: qsTr("Ok")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        AppButton {
            text: qsTr("Cancel")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        // The handler belongs to the button box rather than to the dialog: only clicking Cancel is
        // meant to revert, while Ok, Escape, Ctrl+M, and Mixing Overview... close keeping live edits.
        onRejected: deviceMixerController.revertMixer()
    }

    ColumnLayout {
        id: mainLayout
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20

        // Bumped by the timers below; the meter bindings depend on them, which is what makes them
        // re-read the taps without each row owning a timer of its own.
        property int meterTick: 0
        property int masterMeterTick: 0

        readonly property var masterMeters: {
            mainLayout.masterMeterTick;
            deviceRackController.revision;
            return deviceMetersController.masterStereoLevels();
        }
        readonly property real masterLeftPeakDb: masterMeters.leftPeakDb !== undefined ? masterMeters.leftPeakDb : -120
        readonly property real masterLeftRmsDb: masterMeters.leftRmsDb !== undefined ? masterMeters.leftRmsDb : -120
        readonly property real masterRightPeakDb: masterMeters.rightPeakDb !== undefined ? masterMeters.rightPeakDb : -120
        readonly property real masterRightRmsDb: masterMeters.rightRmsDb !== undefined ? masterMeters.rightRmsDb : -120
        readonly property real masterBalance: masterMeters.balance !== undefined ? masterMeters.balance : 0
        readonly property real masterBalanceDb: masterMeters.balanceDb !== undefined ? masterMeters.balanceDb : 0
        readonly property bool masterActiveSignal: masterLeftRmsDb > -60 || masterRightRmsDb > -60

        function formatPeak(db: real): string {
            return db <= -60 ? "–" : db.toFixed(1);
        }

        Timer {
            interval: 50
            running: root.visible
            repeat: true
            onTriggered: mainLayout.meterTick++
        }

        Timer {
            interval: 16
            running: root.visible
            repeat: true
            onTriggered: mainLayout.masterMeterTick++
        }

        // Permanent horizontal Master L/R level and balance strip, pinned above the device strips.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 64
            color: Theme.surfacePanel
            radius: 5
            border.color: Theme.borderStrong

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: false
                    Layout.preferredWidth: 120
                    Layout.maximumWidth: 120
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 2

                    Text {
                        text: qsTr("Master")
                        color: themeService.accentColor
                        font.pointSize: 12
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Text {
                        text: qsTr("L/R & Balance")
                        color: Theme.textSecondary
                        font.pointSize: 9
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 160
                    Layout.alignment: Qt.AlignVCenter
                    columns: 3
                    columnSpacing: 6
                    rowSpacing: 4

                    Text {
                        text: "L"
                        color: Theme.textSecondary
                        font.pointSize: 9
                        font.bold: true
                    }

                    LevelMeterBar {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 100
                        Layout.preferredHeight: 14
                        showMarker: false
                        smooth: true
                        toolTipPrefix: qsTr("Master L")
                        peakDb: mainLayout.masterLeftPeakDb
                        rmsDb: mainLayout.masterLeftRmsDb
                    }

                    Text {
                        text: mainLayout.formatPeak(mainLayout.masterLeftPeakDb)
                        color: mainLayout.masterLeftPeakDb > -1 ? Theme.danger : (mainLayout.masterLeftPeakDb > -60 ? "white" : Theme.textDim)
                        font.family: "Monospace"
                        font.pointSize: 9
                        Layout.preferredWidth: 48
                        Layout.minimumWidth: 48
                        Layout.maximumWidth: 48
                        horizontalAlignment: Text.AlignRight
                    }

                    Text {
                        text: "R"
                        color: Theme.textSecondary
                        font.pointSize: 9
                        font.bold: true
                    }

                    LevelMeterBar {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 100
                        Layout.preferredHeight: 14
                        showMarker: false
                        smooth: true
                        toolTipPrefix: qsTr("Master R")
                        peakDb: mainLayout.masterRightPeakDb
                        rmsDb: mainLayout.masterRightRmsDb
                    }

                    Text {
                        text: mainLayout.formatPeak(mainLayout.masterRightPeakDb)
                        color: mainLayout.masterRightPeakDb > -1 ? Theme.danger : (mainLayout.masterRightPeakDb > -60 ? "white" : Theme.textDim)
                        font.family: "Monospace"
                        font.pointSize: 9
                        Layout.preferredWidth: 48
                        Layout.minimumWidth: 48
                        Layout.maximumWidth: 48
                        horizontalAlignment: Text.AlignRight
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    color: Theme.separatorStrong
                }

                ColumnLayout {
                    Layout.fillWidth: false
                    Layout.preferredWidth: 200
                    Layout.maximumWidth: 200
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Balance")
                            color: Theme.textSecondary
                            font.pointSize: 9
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Text {
                            text: balanceBar.displayText
                            color: balanceBar.skewed ? "#d0a040" : (mainLayout.masterActiveSignal ? "white" : Theme.textDim)
                            font.family: "Monospace"
                            font.pointSize: 9
                            font.bold: true
                            horizontalAlignment: Text.AlignRight
                        }
                    }

                    StereoBalanceBar {
                        id: balanceBar
                        Layout.fillWidth: true
                        showReadout: false
                        balance: mainLayout.masterBalance
                        balanceDb: mainLayout.masterBalanceDb
                        activeSignal: mainLayout.masterActiveSignal
                    }
                }

                ClipLed {
                    Layout.alignment: Qt.AlignVCenter
                    clipped: mainLayout.masterMeters.clipped === true
                    onClicked: {
                        deviceMetersController.clearMasterClip();
                        mainLayout.masterMeterTick++;
                    }
                }
            }
        }

        Label {
            text: qsTr("No devices yet. Add them in the Device Rack.")
            color: Theme.textSecondary
            font.italic: true
            font.pointSize: 12
            visible: root.populatedCount === 0
            Layout.alignment: Qt.AlignHCenter
        }

        ScrollView {
            id: mixerScrollView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical.policy: ScrollBar.AsNeeded

            ColumnLayout {
                width: mixerScrollView.availableWidth
                spacing: 10

                // The slot count is the model rather than the list of populated devices: that list
                // is rebuilt whenever a knob moves, which would tear down the delegate mid-drag.
                // Empty slots are simply left out of the layout instead.
                Repeater {
                    model: deviceRackController.deviceCount

                    delegate: Rectangle {
                        id: strip
                        Layout.fillWidth: true
                        Layout.preferredHeight: 76
                        // A modulator makes no sound, so a strip would be controls that do nothing
                        visible: deviceType !== "" && producesAudio
                        color: Theme.surfacePanel
                        radius: 5
                        border.color: Theme.borderStrong

                        // In the Device Rack's order; everything below takes the slot
                        readonly property int slotIndex: {
                            deviceRackController.revision;
                            return deviceRackController.slotAt(index);
                        }
                        readonly property string deviceType: {
                            deviceRackController.revision;
                            return deviceRackController.deviceType(slotIndex);
                        }
                        readonly property bool producesAudio: {
                            deviceRackController.revision;
                            return deviceRackController.deviceProducesAudio(slotIndex);
                        }
                        readonly property string deviceTypeName: {
                            deviceRackController.revision;
                            return deviceRackController.deviceTypeName(slotIndex);
                        }
                        readonly property string displayName: {
                            deviceRackController.revision;
                            return deviceRackController.deviceDisplayName(slotIndex);
                        }
                        readonly property string deviceName: {
                            deviceRackController.revision;
                            return deviceRackController.deviceName(slotIndex);
                        }
                        readonly property bool isSubMixer: {
                            deviceRackController.revision;
                            return deviceRackController.isSubMixer(slotIndex);
                        }
                        readonly property string trackNames: {
                            deviceRackController.revision;
                            return deviceRackController.trackNames(slotIndex);
                        }
                        readonly property var meterLevels: {
                            mainLayout.meterTick;
                            deviceRackController.revision;
                            return deviceMetersController.deviceMeterLevels(slotIndex);
                        }
                        readonly property var outputMeters: {
                            mainLayout.meterTick;
                            deviceRackController.revision;
                            return deviceMetersController.deviceOutputMeters(slotIndex);
                        }
                        readonly property bool muted: {
                            deviceRackController.revision;
                            return deviceMixerController.deviceMuted(slotIndex);
                        }
                        readonly property bool soloed: {
                            deviceRackController.revision;
                            return deviceMixerController.deviceSoloed(slotIndex);
                        }
                        readonly property bool soloSilenced: {
                            deviceRackController.revision;
                            return deviceMixerController.deviceSoloSilenced(slotIndex);
                        }
                        // What a muted or solo-silenced strip still shows is what the device
                        // would contribute, so it stays readable, only set back
                        readonly property real mutedOpacity: (muted || soloSilenced) ? 0.4 : 1.0
                        readonly property bool deviceClipped: {
                            mainLayout.meterTick;
                            deviceRackController.revision;
                            return deviceMetersController.deviceClipped(slotIndex);
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 12

                            // The same M and S the track headers have, so mute and solo read the
                            // same everywhere. Stacked vertically to cost the strip zero width.
                            ColumnLayout {
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 4

                                ToolBarButtonBase {
                                    Layout.preferredWidth: 24
                                    Layout.preferredHeight: 24
                                    _toggled: strip.muted
                                    toolTipText: strip.muted ? qsTr("Unmute the device (right-click to invert mute)") : qsTr("Mute the device: silences it on the master, the sends and any side chain, in playback and in an export (right-click to invert mute)")
                                    onLeftClicked: deviceMixerController.setDeviceMuted(slotIndex, !strip.muted)
                                    onRightClicked: deviceMixerController.invertDeviceMute(slotIndex)
                                    Component.onCompleted: {
                                        setScale(0.9);
                                        setImageSource("../Graphics/mute.png");
                                        setToggleColor("#ff0000");
                                    }
                                }

                                ToolBarButtonBase {
                                    Layout.preferredWidth: 24
                                    Layout.preferredHeight: 24
                                    _toggled: strip.soloed
                                    toolTipText: strip.soloed ? qsTr("Unsolo the device (right-click to invert solo)") : qsTr("Solo the device: silences non-soloed devices on the master, sends, and side chains while keeping its own sends and SubMixer routing active (right-click to invert solo)")
                                    onLeftClicked: deviceMixerController.setDeviceSoloed(slotIndex, !strip.soloed)
                                    onRightClicked: deviceMixerController.invertDeviceSolo(slotIndex)
                                    Component.onCompleted: {
                                        setScale(0.9);
                                        setImageSource("../Graphics/solo.png");
                                        setToggleColor("#00ff00");
                                    }
                                }
                            }

                            // The name block is the way into the device, the way the Device Rack row
                            // already is. A button of its own would only cost the strip the width
                            // the second meter needs.
                            Rectangle {
                                Layout.preferredWidth: 180
                                Layout.fillWidth: true
                                Layout.minimumWidth: 110
                                Layout.maximumWidth: 260
                                Layout.fillHeight: true
                                color: nameArea.containsMouse ? "#3f3f3f" : "transparent"
                                border.color: nameArea.containsMouse ? "#666" : "transparent"
                                radius: 3

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 4
                                    anchors.rightMargin: 4
                                    spacing: 2

                                    Text {
                                        // What it is, not the port name the tracks route to
                                        text: qsTr("%1: %2").arg(slotIndex + 1).arg(strip.displayName)
                                        // A SubMixer sums other devices, so it stands out from the ones it carries
                                        color: nameArea.containsMouse || strip.isSubMixer ? themeService.accentColor : "white"
                                        font.pointSize: 12
                                        font.bold: true
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }

                                    Text {
                                        text: strip.trackNames === "" ? strip.deviceName : strip.trackNames
                                        color: Theme.textSecondary
                                        font.pointSize: 10
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                ToolTip.visible: nameArea.containsMouse
                                ToolTip.delay: Constants.toolTipDelay
                                ToolTip.text: qsTr("Open the device dialog. Right-click for Device Settings.")

                                MouseArea {
                                    id: nameArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    onClicked: mouse => {
                                        if (mouse.button === Qt.RightButton) {
                                            UiService.requestDeviceSettingsDialog(strip.deviceName);
                                        } else {
                                            deviceRackController.openDevice(slotIndex);
                                        }
                                    }
                                }
                            }

                            // Each setter reaches revisionChanged via Device::dataChanged, so
                            // referencing revision is what makes these bindings re-evaluate -- both
                            // after a drag and when MIDI CC moves a value underneath them.
                            Knob {
                                label: qsTr("Gain")
                                mapping: "decibel"
                                mapMin: -30
                                mapMax: 30
                                Layout.preferredWidth: 105
                                Layout.maximumWidth: 200
                                opacity: strip.mutedOpacity
                                value: {
                                    deviceRackController.revision;
                                    return deviceMixerController.deviceGain(slotIndex);
                                }
                                onMoved: v => deviceMixerController.setDeviceGain(slotIndex, v)
                            }

                            Knob {
                                label: qsTr("Fader")
                                mapping: "fader"
                                Layout.preferredWidth: 105
                                Layout.maximumWidth: 200
                                opacity: strip.mutedOpacity
                                value: {
                                    deviceRackController.revision;
                                    return deviceMixerController.deviceVolume(slotIndex);
                                }
                                onMoved: v => deviceMixerController.setDeviceVolume(slotIndex, v)
                            }

                            Knob {
                                label: qsTr("Pan")
                                mapping: "pan"
                                Layout.preferredWidth: 105
                                Layout.maximumWidth: 200
                                opacity: strip.mutedOpacity
                                value: {
                                    deviceRackController.revision;
                                    return deviceMixerController.devicePan(slotIndex);
                                }
                                onMoved: v => deviceMixerController.setDevicePan(slotIndex, v)
                            }

                            Knob {
                                label: qsTr("Width")
                                Layout.preferredWidth: 105
                                Layout.maximumWidth: 200
                                opacity: strip.mutedOpacity
                                value: {
                                    deviceRackController.revision;
                                    return deviceMixerController.deviceWidth(slotIndex);
                                }
                                onMoved: v => deviceMixerController.setDeviceWidth(slotIndex, v)
                            }

                            // Vertical Separator
                            Rectangle {
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                color: Theme.separatorStrong
                            }

                            // Two taps of the same device, at the two points each is actually read
                            // at: IN is the level before the inserts, against the gain staging
                            // target; OUT is what the device finally hands over, in whichever unit
                            // the mixer is currently showing. Kept in a row of their own so the pair
                            // reads as one block rather than as four things among the controls.
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 6
                                opacity: strip.mutedOpacity

                                Text {
                                    text: "IN:"
                                    color: Theme.textSecondary
                                    font.pointSize: 9
                                    Layout.alignment: Qt.AlignVCenter
                                }

                                // Gain Stage sits under the reading it stages against, which costs the
                                // strip no width: at 1024 px the knobs have none left to give.
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 90
                                    Layout.maximumWidth: 180
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 4

                                    LevelMeterBar {
                                        // The one thing here that reads better the longer it is, so its
                                        // column takes what the strip has spare -- up to the point where
                                        // a level meter stops telling you anything more.
                                        Layout.fillWidth: true
                                        peakDb: strip.meterLevels.length ? strip.meterLevels[0] : -120
                                        rmsDb: strip.meterLevels.length ? strip.meterLevels[1] : -120
                                        // The device's own target: its trim moves it off the common one
                                        markerDb: {
                                            deviceRackController.revision;
                                            return settingsService.gainStagingTargetDb + deviceMixerController.deviceGainStagingTrim(slotIndex);
                                        }
                                    }

                                    AppButton {
                                        text: qsTr("Stage")
                                        font.pointSize: 8
                                        Layout.preferredHeight: 20
                                        Layout.fillWidth: true
                                        highlighted: deviceMixerController.gainStagingSlot === slotIndex
                                        toolTipText: qsTr("Hold while the device plays: Gain moves until the loudest part reads at the gain staging target")
                                        onHoldStarted: deviceMixerController.startGainStaging(slotIndex)
                                        onHoldEnded: deviceMixerController.stopGainStaging()
                                    }
                                }

                                Text {
                                    text: "OUT:"
                                    color: Theme.textSecondary
                                    font.pointSize: 9
                                    Layout.leftMargin: 6
                                    Layout.alignment: Qt.AlignVCenter
                                }

                                // Every strip shows the same reading, and switching one switches
                                // them all: a column of strips is only comparable when it is one
                                // column of the same thing.
                                OutputMeter {
                                    // The footprint the loudness readout alone used to have. At the
                                    // minimum window size the strip has nothing spare, and what the
                                    // OUT region takes comes off the knob labels.
                                    Layout.preferredWidth: 90
                                    Layout.minimumWidth: 84
                                    Layout.alignment: Qt.AlignVCenter
                                    readings: strip.outputMeters
                                    viewId: settingsService.mixerOutputMeterView
                                    onViewChangeRequested: id => settingsService.mixerOutputMeterView = id
                                }

                                ClipLed {
                                    Layout.leftMargin: 2
                                    Layout.alignment: Qt.AlignVCenter
                                    clipped: strip.deviceClipped
                                    onClicked: {
                                        deviceMetersController.clearDeviceClip(slotIndex);
                                        mainLayout.meterTick++;
                                    }
                                }
                            }

                            // Vertical Separator
                            Rectangle {
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                color: Theme.separatorStrong
                            }

                            AppButton {
                                text: qsTr("Insert FX")
                                Layout.preferredWidth: 80
                                toolTipText: qsTr("Insert effects of this device")
                                onClicked: UiService.requestDeviceInsertEffectsDialog(strip.deviceName)
                            }

                            AppButton {
                                text: qsTr("Sends")
                                Layout.preferredWidth: 80
                                toolTipText: qsTr("Send levels of this device to the master send effects")
                                onClicked: UiService.requestEffectSendsDialog(strip.deviceName)
                            }
                        }
                    }
                }
            }
        }

        Text {
            text: qsTr("These are the very same controls as in each device's own dialog: Gain trims the device into its insert effects, the Fader balances it, Pan places it.") + " " + qsTr("Width narrows it towards mono where it is placed.") + " " + qsTr("IN meters the level Gain is set against. OUT is the loudness the device finally contributes: to place one device 2 dB under another, aim for an integrated reading 2 LU lower.")
            color: Theme.textSecondary
            font.italic: true
            font.pointSize: 11
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
    }
}
