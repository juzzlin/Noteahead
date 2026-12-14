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
import Noteahead 1.0

Slider {
    id: control

    property real fineDragFactor: 0.1
    property real coarseKeyFactor: 5
    signal leftDoubleClicked()

    function handleExtent(): real {
        return control.handle ? (control.horizontal ? control.handle.width : control.handle.height) : 0;
    }

    function availableExtent(): real {
        return control.horizontal ? control.availableWidth : control.availableHeight;
    }

    function axisPadding(): real {
        return control.horizontal ? control.leftPadding : control.topPadding;
    }

    function isInverted(): bool {
        return control.horizontal ? control.mirrored : true;
    }

    function isOnHandle(x: real, y: real): bool {
        if (!control.handle) {
            return false;
        }
        return control.horizontal
            ? (x >= control.handle.x && x <= control.handle.x + control.handle.width)
            : (y >= control.handle.y && y <= control.handle.y + control.handle.height);
    }

    function finishDrag() {
        dragArea.dragActive = false;
        dragArea.fineDragging = false;
        control.pressed = false;
    }

    onEnabledChanged: {
        if (!enabled && dragArea.dragActive) {
            finishDrag();
        }
    }

    Keys.onPressed: (event) => {
        let dir = 0;
        if (control.horizontal) {
            if (event.key === Qt.Key_Right) {
                dir = control.mirrored ? -1 : 1;
            } else if (event.key === Qt.Key_Left) {
                dir = control.mirrored ? 1 : -1;
            }
        } else {
            if (event.key === Qt.Key_Up) {
                dir = 1;
            } else if (event.key === Qt.Key_Down) {
                dir = -1;
            }
        }
        if (dir !== 0) {
            const baseStep = control.stepSize > 0 ? control.stepSize : Math.abs(control.to - control.from) / 100.0;
            const factor = (event.modifiers & Qt.ControlModifier) ? control.fineDragFactor : ((event.modifiers & Qt.ShiftModifier) ? control.coarseKeyFactor : 1.0);
            const lo = Math.min(control.from, control.to);
            const hi = Math.max(control.from, control.to);
            const sign = control.to >= control.from ? 1 : -1;
            const nextVal = Math.max(lo, Math.min(hi, control.value + dir * sign * baseStep * factor));
            control.value = nextVal;
            control.moved();
            event.accepted = true;
        }
    }

    MouseArea {
        id: dragArea
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        hoverEnabled: false
        preventStealing: true

        property bool dragActive: false
        property bool fineDragging: false
        property real lastAxisPos: 0
        property real dragValue: 0

        cursorShape: fineDragging ? (control.horizontal ? Qt.SizeHorCursor : Qt.SizeVerCursor) : Qt.ArrowCursor

        onPressed: (mouse) => {
            if (control.focusPolicy !== Qt.NoFocus) {
                control.forceActiveFocus();
            }
            const isFine = Boolean(mouse.modifiers & Qt.ControlModifier);
            const axisPos = control.horizontal ? mouse.x : mouse.y;
            control.pressed = true;
            dragActive = true;
            fineDragging = isFine;
            lastAxisPos = axisPos;
            if (isFine || control.isOnHandle(mouse.x, mouse.y)) {
                dragValue = control.value;
            } else {
                const jumped = knobController.positionToValue(axisPos, control.axisPadding(), control.handleExtent(), control.availableExtent(), control.from, control.to, control.isInverted());
                dragValue = jumped;
                control.value = jumped;
                control.moved();
            }
        }

        onPositionChanged: (mouse) => {
            if (!dragActive) {
                return;
            }
            const axisPos = control.horizontal ? mouse.x : mouse.y;
            const rawDelta = axisPos - lastAxisPos;
            const deltaPx = control.isInverted() ? -rawDelta : rawDelta;
            lastAxisPos = axisPos;
            const isFine = Boolean(mouse.modifiers & Qt.ControlModifier);
            fineDragging = isFine;
            const factor = isFine ? control.fineDragFactor : 1.0;
            const travel = control.availableExtent() - control.handleExtent();
            dragValue = knobController.stepDragValue(dragValue, deltaPx, travel, control.from, control.to, factor);
            control.value = dragValue;
            control.moved();
        }

        onDoubleClicked: (mouse) => {
            control.finishDrag();
            control.leftDoubleClicked();
        }

        onReleased: control.finishDrag()
        onCanceled: control.finishDrag()
    }
}
