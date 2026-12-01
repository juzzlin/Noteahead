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
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import Noteahead 1.0
import "../Components"

// The knobs, a column per section, with their ranges and units from the controller
ScrollView {
    id: root

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    clip: true
    ScrollBar.vertical.policy: ScrollBar.AsNeeded
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

    readonly property var sectionTitles: [qsTr("Sound"), qsTr("Random"), qsTr("Pattern"), qsTr("Output")]

    RowLayout {
        width: root.availableWidth
        spacing: 10

        Repeater {
            model: root.sectionTitles.length
            delegate: RowLayout {
                id: column
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: 10

                // Vertical separator, between the columns only
                Rectangle {
                    visible: column.index > 0
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    color: Theme.separator
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    // The pattern's knobs do nothing in Manual mode
                    enabled: column.index !== 2 || stereoPercussionsController.mode !== 0

                    SectionHeading {
                        text: root.sectionTitles[column.index]
                        Layout.alignment: Qt.AlignLeft
                    }

                    // The pattern's shape, above its knobs
                    Knob {
                        visible: column.index === 2
                        label: qsTr("Steps")
                        from: 1
                        to: stereoPercussionsController.maxSteps
                        mapMin: from
                        mapMax: to
                        stepSize: 1
                        mapping: "integer"
                        suffix: ""
                        value: stereoPercussionsController.steps
                        onMoved: v => stereoPercussionsController.steps = Math.round(v)
                        Layout.fillWidth: true
                    }
                    Knob {
                        visible: column.index === 2
                        enabled: stereoPercussionsController.mode === 1
                        label: qsTr("Pulses")
                        from: 0
                        to: stereoPercussionsController.maxSteps
                        mapMin: from
                        mapMax: to
                        stepSize: 1
                        mapping: "integer"
                        suffix: ""
                        value: stereoPercussionsController.pulses
                        onMoved: v => stereoPercussionsController.pulses = Math.round(v)
                        Layout.fillWidth: true
                        ToolTip.visible: hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("How many of the steps play, spread over them as evenly as they go.")
                    }
                    Knob {
                        visible: column.index === 2
                        enabled: stereoPercussionsController.mode === 1
                        label: qsTr("Rotate")
                        from: 0
                        to: stereoPercussionsController.maxSteps - 1
                        mapMin: from
                        mapMax: to
                        stepSize: 1
                        mapping: "integer"
                        suffix: ""
                        value: stereoPercussionsController.rotate
                        onMoved: v => stereoPercussionsController.rotate = Math.round(v)
                        Layout.fillWidth: true
                        ToolTip.visible: hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("Moves the pattern later by this many steps.")
                    }
                    Label {
                        visible: column.index === 2
                        text: qsTr("Rate")
                        font.pixelSize: 11
                        color: themeService.accentColor
                        horizontalAlignment: Text.AlignHCenter
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        visible: column.index === 2
                        model: stereoPercussionsController.rateNames
                        currentIndex: stereoPercussionsController.rate
                        onActivated: index => stereoPercussionsController.rate = index
                        Layout.fillWidth: true
                        ToolTip.visible: hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("How long a step is.")
                    }

                    Repeater {
                        model: stereoPercussionsController.knobColumns[column.index]
                        delegate: ColumnLayout {
                            id: knobItem
                            required property var modelData
                            readonly property bool isFilter: modelData.filter !== ""
                            readonly property int knobValue: {
                                stereoPercussionsController.knobRevision;
                                return stereoPercussionsController.knob(modelData.key);
                            }
                            readonly property string resolvedToolTip: modelData.key === NahdXml.color ? stereoPercussionsController.colorToolTip : modelData.toolTip
                            Layout.fillWidth: true

                            Knob {
                                visible: !knobItem.isFilter
                                label: knobItem.modelData.label
                                mapping: knobItem.modelData.mapping
                                mapMin: knobItem.modelData.min
                                mapMax: knobItem.modelData.max
                                suffix: knobItem.modelData.unit
                                value: knobItem.knobValue
                                onMoved: v => stereoPercussionsController.setKnob(knobItem.modelData.key, v)
                                Layout.fillWidth: true
                                ToolTip.visible: hovered && knobItem.resolvedToolTip !== ""
                                ToolTip.delay: Constants.toolTipDelay
                                ToolTip.text: knobItem.resolvedToolTip
                            }
                            FilterKnob {
                                visible: knobItem.isFilter
                                label: knobItem.modelData.label
                                controller: stereoPercussionsController
                                isHpf: knobItem.modelData.filter === "hpf"
                                value: knobItem.knobValue
                                onMoved: v => stereoPercussionsController.setKnob(knobItem.modelData.key, v)
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }
        }
    }
}
