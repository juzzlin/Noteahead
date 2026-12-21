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

AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Audio Overview") + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 900
    height: parent ? parent.height * Constants.largeDialogScale : 600

    property real zoom: 1.0
    property real panX: 0.0
    property real panY: 0.0
    readonly property real minZoom: 0.35
    readonly property real maxZoom: 3.0
    property bool showPulses: true
    property bool showSidechains: true
    property bool showModulation: true
    property bool showCpu: true
    property bool needsInitialCenter: false

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    function clampPanX(x: real): real {
        const scaledW = mapRenderer.logicalWidth * root.zoom;
        if (viewport.width <= 0 || scaledW <= 0) {
            return x;
        }
        const minVisible = Math.min(64.0, scaledW);
        return Math.min(Math.max(x, minVisible - scaledW), viewport.width - minVisible);
    }

    function clampPanY(y: real): real {
        const scaledH = mapRenderer.logicalHeight * root.zoom;
        if (viewport.height <= 0 || scaledH <= 0) {
            return y;
        }
        const minVisible = Math.min(64.0, scaledH);
        return Math.min(Math.max(y, minVisible - scaledH), viewport.height - minVisible);
    }

    function applyZoom(newZoom: real, anchorX: real, anchorY: real): void {
        const clamped = Math.min(Math.max(newZoom, root.minZoom), root.maxZoom);
        if (Math.abs(clamped - root.zoom) < 0.001) {
            return;
        }
        const logicalX = (anchorX - root.panX) / root.zoom;
        const logicalY = (anchorY - root.panY) / root.zoom;
        root.zoom = clamped;
        root.panX = root.clampPanX(anchorX - logicalX * root.zoom);
        root.panY = root.clampPanY(anchorY - logicalY * root.zoom);
    }

    function fitToView(): void {
        if (mapRenderer.logicalWidth <= 0 || mapRenderer.logicalHeight <= 0 || viewport.width <= 0 || viewport.height <= 0) {
            return;
        }
        const fitX = viewport.width / mapRenderer.logicalWidth;
        const fitY = viewport.height / mapRenderer.logicalHeight;
        root.zoom = Math.min(Math.max(Math.min(fitX, fitY), root.minZoom), 1.0);
        root.panX = (viewport.width - mapRenderer.logicalWidth * root.zoom) * 0.5;
        root.panY = (viewport.height - mapRenderer.logicalHeight * root.zoom) * 0.5;
    }

    function centerView(): void {
        const scaledW = mapRenderer.logicalWidth * root.zoom;
        const scaledH = mapRenderer.logicalHeight * root.zoom;
        root.panX = (viewport.width > 0 && scaledW > 0)
            ? (viewport.width - scaledW) * 0.5
            : 0.0;
        root.panY = (viewport.height > 0 && scaledH > 0 && scaledH < viewport.height)
            ? (viewport.height - scaledH) * 0.5
            : 0.0;
    }

    function tryInitialCenter(): void {
        if (!root.needsInitialCenter || viewport.width <= 0 || viewport.height <= 0 || mapRenderer.logicalWidth <= 0) {
            return;
        }
        root.centerView();
        root.needsInitialCenter = false;
    }

    function handleWheel(wheel): void {
        if (wheel.modifiers & Qt.ControlModifier) {
            const factor = wheel.angleDelta.y > 0 ? 1.15 : (1.0 / 1.15);
            const anchorX = wheel.x !== undefined ? wheel.x : viewport.width * 0.5;
            const anchorY = wheel.y !== undefined ? wheel.y : viewport.height * 0.5;
            applyZoom(root.zoom * factor, anchorX, anchorY);
            wheel.accepted = true;
            return;
        }
        let dx = 0;
        let dy = 0;
        if (wheel.pixelDelta && (wheel.pixelDelta.x !== 0 || wheel.pixelDelta.y !== 0)) {
            dx = wheel.pixelDelta.x;
            dy = wheel.pixelDelta.y;
        } else if (wheel.modifiers & Qt.ShiftModifier) {
            dx = wheel.angleDelta.y * 0.5;
        } else {
            dx = wheel.angleDelta.x * 0.5;
            dy = wheel.angleDelta.y * 0.5;
        }
        if (dx !== 0 || dy !== 0) {
            root.panX = root.clampPanX(root.panX + dx);
            root.panY = root.clampPanY(root.panY + dy);
            const hit = mapRenderer.hitTest(wheel.x, wheel.y);
            mapRenderer.hoveredNode = hit.nodeIndex;
            mapRenderer.hoveredCell = hit.cellIndex;
            wheel.accepted = true;
        }
    }

    // Nothing is cached in the controller, so the map is built fresh each time it is shown and
    // cannot show a rack that has since been changed.
    onAboutToShow: {
        root.needsInitialCenter = true;
        audioOverviewController.refresh();
        audioOverviewController.setLiveActive(true);
        root.tryInitialCenter();
        Qt.callLater(root.tryInitialCenter);
        mapRenderer.hoveredNode = -1;
        mapRenderer.hoveredCell = -1;
        contentHost.forceActiveFocus();
    }

    onClosed: {
        audioOverviewController.setLiveActive(false);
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
            text: qsTr("Ok")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    Timer {
        id: telemetryTimer
        interval: 33
        repeat: true
        running: root.visible
        onTriggered: audioOverviewController.pollTelemetry()
    }

    Item {
        id: contentHost
        anchors.fill: parent
        focus: true

        Keys.onSpacePressed: event => {
            UiService.togglePlay();
            event.accepted = true;
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Signal flow as the engine runs it. Drag to pan, Ctrl+wheel to zoom, Space to play/stop, click a box to edit.")
                    wrapMode: Text.WordWrap
                    color: Theme.textSecondary
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }

                CheckBox {
                    text: qsTr("Pulses")
                    checked: root.showPulses
                    onToggled: root.showPulses = checked
                    Universal.theme: Universal.Dark
                    Universal.accent: themeService.accentColor
                }

                CheckBox {
                    text: qsTr("Sidechains")
                    checked: root.showSidechains
                    onToggled: root.showSidechains = checked
                    Universal.theme: Universal.Dark
                    Universal.accent: themeService.accentColor
                }

                CheckBox {
                    text: qsTr("Modulation")
                    checked: root.showModulation
                    onToggled: root.showModulation = checked
                    Universal.theme: Universal.Dark
                    Universal.accent: themeService.accentColor
                }

                CheckBox {
                    text: qsTr("CPU")
                    checked: root.showCpu
                    onToggled: root.showCpu = checked
                    Universal.theme: Universal.Dark
                    Universal.accent: themeService.accentColor
                }

                AppButton {
                    text: "-"
                    implicitWidth: 28
                    toolTipText: qsTr("Zoom out")
                    onClicked: root.applyZoom(root.zoom / 1.2, viewport.width * 0.5, viewport.height * 0.5)
                }

                AppButton {
                    text: Math.round(root.zoom * 100) + "%"
                    implicitWidth: 52
                    toolTipText: qsTr("Reset zoom to 100%")
                    onClicked: root.applyZoom(1.0, viewport.width * 0.5, viewport.height * 0.5)
                }

                AppButton {
                    text: "+"
                    implicitWidth: 28
                    toolTipText: qsTr("Zoom in")
                    onClicked: root.applyZoom(root.zoom * 1.2, viewport.width * 0.5, viewport.height * 0.5)
                }

                AppButton {
                    text: qsTr("Fit")
                    implicitWidth: 44
                    toolTipText: qsTr("Fit graph to view")
                    onClicked: root.fitToView()
                }

                ToolBarButtonBase {
                    id: playButton
                    Layout.preferredWidth: Constants.mainToolBarButtonSize
                    Layout.preferredHeight: Constants.mainToolBarButtonSize
                    Layout.alignment: Qt.AlignVCenter
                    toolTipText: playerService.isPlaying ? qsTr("Stop playing") : qsTr("Start playing from the current position")
                    onLeftClicked: UiService.togglePlay()
                    function updateImage(): void {
                        setImageSource(playerService.isPlaying ? "../Graphics/stop.png" : "../Graphics/play.png");
                    }
                    Component.onCompleted: {
                        setScale(1.0);
                        updateImage();
                    }
                    Connections {
                        target: playerService
                        function onIsPlayingChanged() {
                            playButton.updateImage();
                        }
                    }
                }
            }

            Item {
                id: viewport
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                onWidthChanged: root.tryInitialCenter()
                onHeightChanged: root.tryInitialCenter()

                AudioOverviewRenderer {
                    id: mapRenderer
                    anchors.fill: parent
                    accentColor: themeService.accentColor
                    trackColors: themeService.trackHeaderTextColors
                    zoom: root.zoom
                    panX: root.panX
                    panY: root.panY
                    showPulses: root.showPulses
                    showSidechains: root.showSidechains
                    showModulation: root.showModulation
                    showCpu: root.showCpu
                    nodeTelemetry: audioOverviewController.nodeTelemetry
                    edgeTelemetry: audioOverviewController.edgeTelemetry
                    nodes: {
                        audioOverviewController.graphChanged;
                        return audioOverviewController.nodes;
                    }
                    edges: {
                        audioOverviewController.graphChanged;
                        return audioOverviewController.edges;
                    }
                }

                MouseArea {
                    id: canvasMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton

                    property bool dragging: false
                    property bool movedBeyondThreshold: false
                    property real pressX: 0
                    property real pressY: 0
                    property real lastX: 0
                    property real lastY: 0

                    cursorShape: dragging ? Qt.ClosedHandCursor : (mapRenderer.hoveredNode >= 0 ? Qt.PointingHandCursor : Qt.OpenHandCursor)

                    onPressed: mouse => {
                        contentHost.forceActiveFocus();
                        dragging = true;
                        movedBeyondThreshold = false;
                        pressX = mouse.x;
                        pressY = mouse.y;
                        lastX = mouse.x;
                        lastY = mouse.y;
                    }

                    onPositionChanged: mouse => {
                        if (dragging) {
                            const dx = mouse.x - lastX;
                            const dy = mouse.y - lastY;
                            if (!movedBeyondThreshold) {
                                const totalDx = mouse.x - pressX;
                                const totalDy = mouse.y - pressY;
                                if (totalDx * totalDx + totalDy * totalDy > 16) {
                                    movedBeyondThreshold = true;
                                }
                            }
                            if (movedBeyondThreshold) {
                                root.panX = root.clampPanX(root.panX + dx);
                                root.panY = root.clampPanY(root.panY + dy);
                            }
                            lastX = mouse.x;
                            lastY = mouse.y;
                        } else {
                            const hit = mapRenderer.hitTest(mouse.x, mouse.y);
                            mapRenderer.hoveredNode = hit.nodeIndex;
                            mapRenderer.hoveredCell = hit.cellIndex;
                        }
                    }

                    onReleased: mouse => {
                        const wasClick = dragging && !movedBeyondThreshold && (mouse.button === Qt.LeftButton);
                        dragging = false;
                        movedBeyondThreshold = false;
                        const hit = mapRenderer.hitTest(mouse.x, mouse.y);
                        if (wasClick && hit.nodeIndex >= 0) {
                            audioOverviewController.openNode(hit.nodeIndex, hit.cellIndex);
                        }
                        mapRenderer.hoveredNode = hit.nodeIndex;
                        mapRenderer.hoveredCell = hit.cellIndex;
                    }

                    onCanceled: {
                        dragging = false;
                        movedBeyondThreshold = false;
                    }

                    onExited: {
                        if (!dragging) {
                            mapRenderer.hoveredNode = -1;
                            mapRenderer.hoveredCell = -1;
                        }
                    }

                    onWheel: wheel => root.handleWheel(wheel)
                }
            }
        }
    }
}
