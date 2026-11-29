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

//! A drum's preview: one hit's waveform, or the live spectrum of the device's output, picked with
//! the buttons stacked beside it.
//!
//! Only what is shown is rendered or polled. The mode belongs to the dialog rather than to the
//! project, and is not saved. A drum whose model offers no spectrum shows the waveform alone.
RowLayout {
    id: root

    //! The drum's DrumHitWaveformModel, its dialog model's `waveform`.
    required property var model
    //! The dialog holding this, so nothing is rendered or polled while it is shut.
    property bool dialogVisible: false

    readonly property int mode: root.model.mode

    // The spectrum's scale. Kept while the dialog lives, not saved with the project.
    readonly property var dbRanges: [30, 45, 60, 80]
    readonly property int defaultDbRangeIndex: 2
    property int dbRangeIndex: defaultDbRangeIndex
    readonly property int topDbStep: 6
    readonly property int minTopDb: -60
    readonly property int maxTopDb: 12
    readonly property real fullMinFrequency: 20
    readonly property real fullMaxFrequency: 20000
    property real minFrequency: fullMinFrequency
    property real maxFrequency: fullMaxFrequency
    //! Per wheel step, and the narrowest the view gets: an octave
    readonly property real zoomStep: 1.25
    readonly property real minSpan: Math.LN2

    //! Scales the log-frequency span by @p factor around @p centre, a log frequency
    function zoom(centre: real, factor: real): void {
        const low = Math.log(minFrequency);
        const high = Math.log(maxFrequency);
        const span = Math.max(minSpan, Math.min(Math.log(fullMaxFrequency / fullMinFrequency), (high - low) * factor));
        const share = high > low ? (centre - low) / (high - low) : 0.5;
        setSpan(centre - share * span, span);
    }

    //! Moves the view by @p shift, in log frequency
    function pan(shift: real): void {
        const low = Math.log(minFrequency);
        setSpan(low + shift, Math.log(maxFrequency) - low);
    }

    //! Shows @p span from @p low, both in log frequency, kept inside the full range
    function setSpan(low: real, span: real): void {
        const clampedLow = Math.max(Math.log(fullMinFrequency), Math.min(Math.log(fullMaxFrequency) - span, low));
        minFrequency = Math.exp(clampedLow);
        maxFrequency = Math.exp(clampedLow + span);
    }

    function resetScale(): void {
        minFrequency = fullMinFrequency;
        maxFrequency = fullMaxFrequency;
        dbRangeIndex = defaultDbRangeIndex;
        // The top is fitted again rather than put back at 0 dB
        spectrum.autoTop = true;
    }

    Layout.fillWidth: true
    Layout.preferredHeight: 150
    spacing: 6

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        // Kept laid out while hidden, so that its width is there to render against when it is picked
        DrumHitWaveformView {
            anchors.fill: parent
            model: root.model
            dialogVisible: root.dialogVisible
            shown: root.mode === 0
            visible: root.mode === 0
        }

        RtaRenderer {
            id: spectrum
            anchors.fill: parent
            visible: root.mode !== 0
            graphStyle: true
            dbRange: root.dbRanges[root.dbRangeIndex]
            // Fitted to the loudest band until the top is moved by hand
            autoTop: true
            minFrequency: root.minFrequency
            maxFrequency: root.maxFrequency
            showPinkNoise: false
            accentColor: Universal.accent

            // Wheel zooms the frequencies around the cursor and a drag pans them. On the dB scale a
            // click changes the range and the wheel moves the top. A double-click resets both.
            MouseArea {
                id: spectrumMouse
                anchors.fill: parent
                hoverEnabled: true
                property real lastX: 0
                cursorShape: spectrum.isOnDbScale(mouseX) ? Qt.PointingHandCursor : pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onWheel: wheel => {
                    if (wheel.angleDelta.y === 0) {
                        return;
                    }
                    const up = wheel.angleDelta.y > 0;
                    if (spectrum.isOnDbScale(wheel.x)) {
                        spectrum.autoTop = false;
                        spectrum.topDb = Math.max(root.minTopDb, Math.min(root.maxTopDb, spectrum.topDb + (up ? -root.topDbStep : root.topDbStep)));
                    } else {
                        root.zoom(Math.log(spectrum.frequencyAt(wheel.x)), up ? 1 / root.zoomStep : root.zoomStep);
                    }
                }
                onPressed: mouse => lastX = mouse.x
                onPositionChanged: mouse => {
                    if (pressed && !spectrum.isOnDbScale(lastX)) {
                        root.pan(Math.log(spectrum.frequencyAt(lastX)) - Math.log(spectrum.frequencyAt(mouse.x)));
                        lastX = mouse.x;
                    }
                }
                onClicked: mouse => {
                    if (spectrum.isOnDbScale(mouse.x)) {
                        root.dbRangeIndex = (root.dbRangeIndex + 1) % root.dbRanges.length;
                    }
                }
                onDoubleClicked: root.resetScale()
                ToolTip.visible: containsMouse && !pressed
                ToolTip.delay: Constants.toolTipDelay * 3
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.text: qsTr("Wheel zooms the frequencies and dragging moves them. On the dB scale, a click changes the range and the wheel moves the top. Double-click resets.")
            }

            // Over the plot's top-right corner, after the mouse area so that it gets its clicks first
            Rectangle {
                id: autoButton
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 9
                anchors.rightMargin: 11
                width: autoLabel.implicitWidth + 10
                height: autoLabel.implicitHeight + 4
                radius: 2
                color: spectrum.autoTop ? Universal.accent : "#303030"
                border.color: autoMouse.containsMouse ? Universal.baseMediumLowColor : "transparent"
                Text {
                    id: autoLabel
                    anchors.centerIn: parent
                    text: qsTr("Auto")
                    font.pixelSize: 10
                    color: spectrum.autoTop ? "#111111" : "#aaaaaa"
                }
                MouseArea {
                    id: autoMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: spectrum.autoTop = !spectrum.autoTop
                    ToolTip.visible: containsMouse
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.text: qsTr("Fits the top of the scale to the loudest band. Moving the top by hand turns it off.")
                }
            }
        }
    }

    ColumnLayout {
        visible: root.model.hasSpectrum
        Layout.fillHeight: true
        // Said outright: the buttons filling its width would otherwise make the column take the row
        Layout.fillWidth: false
        Layout.preferredWidth: 48
        Layout.maximumWidth: 48
        spacing: 2

        Repeater {
            model: [
                { label: qsTr("Wave"), toolTip: qsTr("One hit's waveform, with the amp envelope drawn over it.") },
                { label: "RTA", toolTip: qsTr("The live spectrum of the device's output while it plays.") }
            ]
            delegate: AppButton {
                required property var modelData
                required property int index
                text: modelData.label
                toolTipText: modelData.toolTip
                checked: root.mode === index
                font.pixelSize: 11
                padding: 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 18
                onClicked: root.model.mode = index
            }
        }
    }

    // The spectrum, only while it is shown
    Timer {
        interval: 33
        running: root.dialogVisible && root.mode === 1
        repeat: true
        triggeredOnStart: true
        onTriggered: root.model.updateSpectrumRenderer(spectrum)
    }
}
