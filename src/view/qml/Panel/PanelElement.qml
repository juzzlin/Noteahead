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
import "../Components"
import "../Dialogs/ParameterAutomationTargets.js" as Targets

//! One element of the Performance Panel: a title bar naming the device or effect, with its settings
//! and a remove button, over a body chosen by the element's type.
Rectangle {
    id: root

    required property string type
    required property string sourceId
    property int customWidth: 0

    signal removeRequested
    //! The title bar is the element's handle: dragged, it moves the element along the panel, and
    //! right-clicked it offers the same moves from a menu. The body is left to what it shows, so a
    //! hand on a pad never moves the element.
    signal dragStarted(string title)
    signal dragMoved(point scenePosition)
    signal dragFinished
    signal widthCommitted(int newWidth)
    signal menuRequested

    readonly property bool isEffect: performancePanelController.isEffectType(root.type)
    readonly property bool isMaster: performancePanelController.isMasterType(root.type)
    //! The device's rack slot, read again whenever the rack changes; -1 once it is gone.
    readonly property int slot: !root.isEffect && !root.isMaster && performancePanelController.revision >= 0 ? performancePanelController.deviceSlot(root.sourceId) : -1
    //! Where the effect sits, read again whenever a rack changes; empty once it is gone.
    readonly property var location: root.isEffect && performancePanelController.revision >= 0 ? performancePanelController.effectLocation(root.sourceId) : ({})
    //! Whether what the element shows is still in the project. An element of a type this version
    //! does not know is kept for the version that does, but shows nothing.
    readonly property bool found: root.isMaster ? true : (root.isEffect ? root.location.ownerId !== undefined : root.slot >= 0)

    function _title(): string {
        if (root.isMaster) {
            return qsTr("Master L/R & Balance");
        }
        if (root.isEffect) {
            return root.found ? Targets.targetLabel(root.location) : qsTr("Effect missing");
        }
        return root.found ? qsTr("Slot %1: %2").arg(root.slot + 1).arg(deviceRackController.deviceDisplayName(root.slot)) : qsTr("Device missing");
    }

    function _body(): Component {
        switch (root.type) {
        case performancePanelController.masterStereoMeterType:
            return masterStereoMeterBody;
        case performancePanelController.xyPadType:
            return xyPadBody;
        case performancePanelController.rtaType:
            return rtaBody;
        case performancePanelController.lufsMeterType:
            return lufsMeterBody;
        case performancePanelController.dbtpMeterType:
            return dbtpMeterBody;
        case performancePanelController.stereoFieldMeterType:
            return stereoFieldBody;
        default:
            return null;
        }
    }

    //! Loads the body for what the element shows: the panel's own, or the one an effect plugin
    //! brings, which lives beside the dialogs. Nothing once what it shows is gone.
    function _loadBody(): void {
        if (!root.found) {
            body.sourceComponent = null;
            return;
        }
        const file = performancePanelController.elementFile(root.type);
        if (file !== "") {
            body.setSource(Qt.resolvedUrl("../Dialogs/" + file), {
                "sourceId": root.sourceId
            });
        } else {
            body.sourceComponent = root._body();
        }
    }

    onFoundChanged: root._loadBody()
    Component.onCompleted: root._loadBody()

    //! Opens the settings of what the element shows, as its own rack would
    function _openSettings(): void {
        if (root.isMaster) {
            UiService.requestMixerDialog();
            return;
        }
        if (!root.isEffect) {
            deviceRackController.openDevice(root.slot);
            return;
        }
        // The rack numbers are DeviceService::EffectLocation::Rack
        const rack = root.location.rack;
        effectRackController.targetDeviceName = rack === 0 || rack === 1 ? root.location.deviceName : "";
        effectRackController.isInsertRack = rack === 0 || rack === 1 || rack === 2;
        effectRackController.targetSubIndex = rack === 1 || rack === 4 ? root.location.rackIndex : -1;
        effectDialogLauncher.open(effectRackController.effectType(root.location.effectSlot), root.location.effectSlot);
    }

    readonly property real defaultWidth: Math.max(body.item ? body.item.implicitWidth : 0, 180) + 12
    readonly property int bodyMaxWidth: performancePanelController.maxElementWidth(root.type)
    readonly property real maxWidth: root.bodyMaxWidth > 0 ? Math.max(root.defaultWidth, root.bodyMaxWidth + 12) : root.defaultWidth
    readonly property bool resizable: root.found && root.maxWidth > root.defaultWidth
    property real _dragWidth: 0
    property bool _resizing: false

    implicitWidth: root.defaultWidth
    width: root.resizable ? Math.max(root.defaultWidth, Math.min(root.maxWidth, root._resizing ? root._dragWidth : (root.customWidth > 0 ? root.customWidth : root.defaultWidth))) : root.defaultWidth
    color: Theme.surfaceInset
    border.color: Theme.borderSubtle
    radius: 2

    // The right edge drags the element wider or narrower when its C++ type allows stretching
    MouseArea {
        id: horizontalResizeHandle
        property real startWidth: 0
        property real startX: 0
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 6
        z: 2
        visible: root.resizable
        enabled: root.resizable
        hoverEnabled: true
        cursorShape: Qt.SizeHorCursor
        onPressed: mouse => {
            startWidth = root.width;
            startX = mapToItem(null, mouse.x, mouse.y).x;
            root._dragWidth = startWidth;
            root._resizing = true;
        }
        onPositionChanged: mouse => {
            if (pressed && root._resizing) {
                const rawWidth = startWidth + (mapToItem(null, mouse.x, mouse.y).x - startX);
                root._dragWidth = Math.round(Math.max(root.defaultWidth, Math.min(rawWidth, root.maxWidth)));
            }
        }
        onReleased: {
            if (!root._resizing) {
                return;
            }
            const finalWidth = Math.round(root._dragWidth);
            root._resizing = false;
            root.widthCommitted(finalWidth <= Math.round(root.defaultWidth) ? 0 : finalWidth);
        }
        onCanceled: root._resizing = false
        onDoubleClicked: {
            root._resizing = false;
            root.widthCommitted(0);
        }

        Rectangle {
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            width: 2
            color: themeService.accentColor
            visible: horizontalResizeHandle.containsMouse || horizontalResizeHandle.pressed
            opacity: horizontalResizeHandle.pressed ? 0.9 : 0.5
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 4

        RowLayout {
            id: header
            Layout.fillWidth: true
            spacing: 4
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: titleLabel.implicitHeight
                HoverHandler {
                    cursorShape: titleDragHandler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                }
                DragHandler {
                    id: titleDragHandler
                    // The panel draws where the element would land; the element stays put meanwhile
                    target: null
                    onActiveChanged: active ? root.dragStarted(root._title()) : root.dragFinished()
                    onCentroidChanged: {
                        if (active) {
                            root.dragMoved(centroid.scenePosition);
                        }
                    }
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: root.menuRequested()
                }
                Label {
                    id: titleLabel
                    text: root._title()
                    color: root.found ? Theme.textSecondary : Theme.danger
                    font.pixelSize: Theme.bodyPixelSize
                    elide: Text.ElideRight
                    anchors.verticalCenter: parent.verticalCenter
                    // Clear of the recording note in the middle
                    width: recordingLabel.visible ? Math.max(0, Math.min(parent.width, recordingLabel.x - 6 - 8)) : parent.width
                }
            }
            AppButton {
                text: "..."
                implicitWidth: 28
                implicitHeight: 20
                focusPolicy: Qt.NoFocus
                enabled: root.found
                toolTipText: root.isMaster ? qsTr("Open Mixer") : qsTr("Settings")
                onClicked: root._openSettings()
            }
            AppButton {
                text: "×"
                implicitWidth: 28
                implicitHeight: 20
                focusPolicy: Qt.NoFocus
                toolTipText: qsTr("Remove from the panel")
                onClicked: root.removeRequested()
            }
        }

        Loader {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }

    //! What a hand on the pads does while the song plays in edit mode, in the middle of the title bar
    Label {
        id: recordingLabel
        visible: root.found && root.type === performancePanelController.xyPadType && xyPadRecordingService.armed
        text: qsTr("Recording on column")
        color: Theme.danger
        font.pixelSize: Theme.bodyPixelSize
        font.bold: true
        x: (root.width - width) / 2
        y: header.y + 6 + (header.height - height) / 2
    }

    Component {
        id: rtaBody
        RtaPanelElement {
            sourceId: root.sourceId
        }
    }

    Component {
        id: lufsMeterBody
        LevelMeterPanelElement {
            sourceId: root.sourceId
            barCount: 3
        }
    }

    Component {
        id: dbtpMeterBody
        LevelMeterPanelElement {
            sourceId: root.sourceId
            barCount: 2
        }
    }

    Component {
        id: stereoFieldBody
        StereoFieldPanelElement {
            sourceId: root.sourceId
        }
    }

    Component {
        id: xyPadBody
        XyPadPanelElement {
            sourceId: root.sourceId
        }
    }

    Component {
        id: masterStereoMeterBody
        MasterStereoMeterPanelElement {
            sourceId: root.sourceId
        }
    }
}
