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
    title: "<strong>" + qsTr("Device Rack") + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 800
    height: parent ? parent.height * Constants.largeDialogScale : 600

    //! The device last opened or changed here, which the track the rack was opened for is offered
    //! when no device was added
    property string pickedDeviceName: ""

    function updateUsage(): void {
        deviceRackController.refresh();
    }

    // The level taps are a no-op until switched on, so they only run while the rack is on screen.
    onVisibleChanged: deviceMetersController.setMetersActive(visible)

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Ok")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20

        Timer {
            interval: 50
            running: root.visible
            repeat: true
            onTriggered: deviceListView.meterTick++
        }


        ListView {
            id: deviceListView
            model: deviceRackController.deviceCount
            property int hoveredIndex: -1
            // Bumped by the timer below; the delegates' level bindings depend on it, which is what
            // makes them re-read the meters without each row owning a timer of its own.
            property int meterTick: 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 10
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                width: deviceListView.width
                height: 60
                color: (deviceListView.hoveredIndex === index && root.activeFocus) ? themeService.accentColor : Theme.surfacePanel
                radius: 5
                border.color: Theme.borderStrong
                // The rows are positions; the rack can draw its slots in any order, and everything
                // below takes the slot.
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
                readonly property string usageSummary: {
                    deviceRackController.revision;
                    return deviceRackController.usageSummary(slotIndex);
                }
                readonly property var meterLevels: {
                    deviceListView.meterTick;
                    deviceRackController.revision;
                    return deviceMetersController.deviceMeterLevels(slotIndex);
                }
                readonly property real deviceLoad: {
                    deviceListView.meterTick;
                    deviceRackController.revision;
                    return deviceMetersController.deviceLoad(slotIndex);
                }
                readonly property bool deviceClipped: {
                    deviceListView.meterTick;
                    deviceRackController.revision;
                    return deviceMetersController.deviceClipped(slotIndex);
                }

                Menu {
                    id: manageMenu
                    delegate: MenuItemDelegate {}
                    MenuItem {
                        text: qsTr("Change Device...")
                        onClicked: {
                            root.pickedDeviceName = deviceName;
                            UiService.requestDeviceGalleryDialog(slotIndex);
                        }
                    }
                    MenuSeparator {}
                    // Only the drawing order changes: the slot keeps its number, and everything
                    // routed to it stays routed to it.
                    MenuItem {
                        text: qsTr("Move Up")
                        enabled: index > 0
                        onClicked: {
                            if (index > 0) {
                                deviceRackController.moveSlot(slotIndex, index - 1);
                            }
                        }
                    }
                    MenuItem {
                        text: qsTr("Move Down")
                        enabled: index < deviceRackController.deviceCount - 1
                        onClicked: {
                            if (index < deviceRackController.deviceCount - 1) {
                                deviceRackController.moveSlot(slotIndex, index + 1);
                            }
                        }
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("Export Settings...")
                        onClicked: UiService.requestExportDeviceSettings(slotIndex, deviceName, deviceTypeName)
                    }
                    MenuItem {
                        text: qsTr("Import Settings...")
                        onClicked: UiService.requestImportDeviceSettings(slotIndex)
                    }
                }
                MouseArea {
                    id: mouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    // The buttons on the row take the left button themselves, but they do not want
                    // the right one, so it falls through to here wherever it is pressed on the row
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onEntered: deviceListView.hoveredIndex = index
                    onExited: deviceListView.hoveredIndex = -1
                    onClicked: mouse => {
                        if (mouse.button === Qt.RightButton) {
                            if (deviceType !== "") {
                                manageMenu.popup();
                            }
                            return;
                        }
                        deviceListView.hoveredIndex = -1;
                        if (deviceType === "") {
                            UiService.requestDeviceGalleryDialog(slotIndex);
                        } else {
                            root.pickedDeviceName = deviceName;
                            deviceRackController.openDevice(slotIndex);
                        }
                    }
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 10

                    Text {
                        text: deviceType === "" ? "" : qsTr("Slot %1: %2").arg(slotIndex + 1).arg(displayName)
                        // A SubMixer sums other devices, so it stands out from the ones it carries;
                        // a hovered row is drawn in the accent color, so its name goes back to white
                        color: isSubMixer && !(deviceListView.hoveredIndex === index && root.activeFocus) ? themeService.accentColor : "white"
                        font.pointSize: 13
                        font.bold: deviceListView.hoveredIndex === index && root.activeFocus
                        // The buttons and meters on the row have fixed widths, so the name is what
                        // gives way on a narrow rack instead of running over them
                        Layout.fillWidth: true
                        Layout.preferredWidth: implicitWidth
                        Layout.minimumWidth: 0
                        elide: Text.ElideRight
                        visible: deviceType !== ""
                    }

                    Text {
                        text: usageSummary
                        color: Theme.textSecondary
                        font.pointSize: 11
                        // Shares the slack with the name in proportion to their lengths, so a long
                        // list of tracks is not cut to a fixed stub while the name has room to spare
                        Layout.fillWidth: true
                        Layout.preferredWidth: implicitWidth
                        Layout.minimumWidth: 0
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        visible: deviceType !== ""
                        ToolTip.visible: truncated && summaryHover.hovered
                        ToolTip.text: usageSummary
                        HoverHandler {
                            id: summaryHover
                        }
                    }

                    Image {
                        source: "../Graphics/add_box.png"
                        sourceSize.width: 32
                        sourceSize.height: 32
                        Layout.alignment: Qt.AlignCenter
                        visible: deviceType === ""
                        opacity: (deviceListView.hoveredIndex === index && root.activeFocus) ? 1.0 : 0.5
                    }

                    LevelMeterBar {
                        Layout.preferredWidth: 110
                        Layout.alignment: Qt.AlignVCenter
                        visible: deviceType !== ""
                        peakDb: meterLevels.length ? meterLevels[0] : -120
                        rmsDb: meterLevels.length ? meterLevels[1] : -120
                        markerDb: settingsService.gainStagingTargetDb
                    }

                    ClipLed {
                        Layout.alignment: Qt.AlignVCenter
                        visible: deviceType !== ""
                        clipped: deviceClipped
                        onClicked: {
                            deviceMetersController.clearDeviceClip(slotIndex);
                            deviceListView.meterTick++;
                        }
                    }

                    Text {
                        text: deviceLoad.toFixed(1) + " %"
                        // Amber past a third of the budget, red past two thirds: one device eating
                        // that much of a callback is what tips a busy song over.
                        color: deviceLoad > 66 ? Theme.danger : (deviceLoad > 33 ? "#d0a040" : Theme.textSecondary)
                        font.pointSize: 11
                        Layout.preferredWidth: 55
                        horizontalAlignment: Text.AlignRight
                        visible: deviceType !== ""
                    }

                    AppButton {
                        text: qsTr("Insert FX")
                        toolTipText: qsTr("Insert effects of this device")
                        onClicked: UiService.requestDeviceInsertEffectsDialog(deviceName)
                        Layout.preferredWidth: 80
                        visible: deviceType !== ""
                        // Shown on a modulator too, so that the buttons line up row to row
                        enabled: producesAudio
                    }

                    AppButton {
                        text: qsTr("Sends")
                        toolTipText: qsTr("Send levels of this device to the master send effects")
                        onClicked: UiService.requestEffectSendsDialog(deviceName)
                        Layout.preferredWidth: 80
                        visible: deviceType !== ""
                        // Shown on a modulator too, so that the buttons line up row to row
                        enabled: producesAudio
                    }

                    AppButton {
                        text: qsTr("Settings")
                        toolTipText: qsTr("Name and MIDI settings of this device")
                        onClicked: UiService.requestDeviceSettingsDialog(deviceName)
                        Layout.preferredWidth: 80
                        visible: deviceType !== ""
                    }

                    AppButton {
                        id: manageButton
                        text: qsTr("Manage")
                        Layout.preferredWidth: 80
                        visible: deviceType !== ""
                        toolTipText: qsTr("Change the device, or export and import its settings")
                        onClicked: manageMenu.popup(manageButton, 0, manageButton.height)
                    }

                    AppButton {
                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        visible: deviceType !== ""
                        flat: true
                        padding: 0
                        toolTipText: qsTr("Remove the device from this slot")
                        Image {
                            source: "../Graphics/delete.png"
                            anchors.fill: parent
                            anchors.margins: 4
                            sourceSize.width: 24
                            sourceSize.height: 24
                            fillMode: Image.PreserveAspectFit
                            opacity: parent.hovered ? 1.0 : 0.6
                        }
                        onClicked: deviceRackController.clearDevice(slotIndex)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Text {
                // The tick has to be read inside each binding: a property declared on the parent
                // creates no dependency here, so these would evaluate once and never update.
                readonly property real load: {
                    deviceListView.meterTick;
                    return deviceMetersController.totalLoad();
                }
                readonly property real peak: {
                    deviceListView.meterTick;
                    return deviceMetersController.totalPeakLoad();
                }
                text: qsTr("DSP load: %1 % (peak %2 %)").arg(load.toFixed(1)).arg(peak.toFixed(1))
                color: peak > 90 ? Theme.danger : Theme.textSecondary
                font.pointSize: 11
            }

            Text {
                readonly property int dropouts: {
                    deviceListView.meterTick;
                    return deviceMetersController.overrunCount();
                }
                text: qsTr("Dropouts: %1").arg(dropouts)
                color: dropouts > 0 ? Theme.danger : Theme.textSecondary
                font.pointSize: 11
            }

            Item {
                Layout.fillWidth: true
            }
        }

        Text {
            text: qsTr("To assign an internal device to a track, select its name from the port list in the Track Settings dialog, or click the faded device icon in the track header.")
            color: Theme.textSecondary
            font.italic: true
            font.pointSize: 11
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
