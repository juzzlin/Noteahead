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
import Noteahead 1.0
import "../Components"

//! The body of Magic Master's panel element: its readings beside its Threshold and Ceiling, the two
//! knobs worth reaching for while the song plays. The meters always measure, so the element only
//! reads them, and only while it is shown.
Item {
    id: root

    required property string sourceId

    readonly property bool running: root.visible && root.width > 0

    implicitWidth: 470

    function _update(): void {
        performancePanelController.updateRenderer(root.sourceId, renderer);
    }

    Component.onCompleted: root._update()

    // The renderer translates its words as it paints, and paints only when its readings change,
    // which they do not while the song is stopped
    Connections {
        target: languageService
        function onActiveLanguageChanged() {
            renderer.update();
        }
    }

    Timer {
        interval: 33
        running: root.running
        repeat: true
        onTriggered: root._update()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 10

        MagicMasterPanelRenderer {
            id: renderer
            accentColor: themeService.accentColor
            Layout.preferredWidth: 220
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        // Side by side, so that both fit the panel at its shortest
        RowLayout {
            spacing: 8
            Layout.preferredWidth: 230
            Layout.maximumWidth: 230
            Layout.alignment: Qt.AlignTop

            // Never takes the keyboard: the tracker keeps it while a knob is turned
            Knob {
                label: qsTr("Threshold")
                mapping: "value"
                suffix: "dB"
                from: -24
                to: 0
                stepSize: 0.1
                isInteger: false
                sliderFocusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 0
                value: {
                    performancePanelController.revision;
                    return -24 + performancePanelController.parameterValue(root.sourceId, NahdXml.threshold) * 24;
                }
                onMoved: v => performancePanelController.setParameterValue(root.sourceId, NahdXml.threshold, (v + 24) / 24)
            }

            Knob {
                label: qsTr("Ceiling")
                mapping: "value"
                suffix: renderer.truePeak ? "dBTP" : "dBFS"
                from: -6
                to: 0
                stepSize: 0.1
                isInteger: false
                sliderFocusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 0
                value: {
                    performancePanelController.revision;
                    return -6 + performancePanelController.parameterValue(root.sourceId, NahdXml.ceiling) * 6;
                }
                onMoved: v => performancePanelController.setParameterValue(root.sourceId, NahdXml.ceiling, (v + 6) / 6)
            }
        }
    }
}
