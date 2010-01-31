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

// One layer's tab: both layers have the same knobs, so this is used for each with its own index.
// The knobs come from the controller, column by column, with their ranges and units.
ColumnLayout {
    id: root

    property int layerIndex: 0

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    spacing: 6

    readonly property var sectionTitles: [qsTr("Body"), qsTr("Amp"), qsTr("Beater"), qsTr("Click"), qsTr("Output")]
    readonly property var sectionToggleKeys: [NahdXml.bodyEnabled, "", NahdXml.beaterEnabled, NahdXml.clickEnabled, NahdXml.enabled]
    readonly property var sectionToggleToolTips: [
        qsTr("Enables the pitched body oscillator and its amp envelope."),
        "",
        qsTr("Enables the low-mid beater knock."),
        qsTr("Enables the transient attack click."),
        qsTr("Plays this layer. A layer that is off costs nothing.")
    ]
    readonly property bool layerEnabled: {
        kickSynthEdmController.knobRevision;
        return kickSynthEdmController.isOn(root.layerIndex, NahdXml.enabled);
    }
    // The sections by column: the amp envelope shapes the body, so it stands under it, and four
    // columns fit beside the global ones at 1024 px where five do not
    readonly property var columns: [[0, 1], [2], [3], [4]]

    ScrollView {
        id: scrollView
        Layout.fillWidth: true
        Layout.fillHeight: true
        // Scrolls rather than asking for its content's height, which would push the tab bar and the
        // keyboard out of a short dialog
        Layout.preferredHeight: 0
        clip: true
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        RowLayout {
            width: scrollView.availableWidth
            spacing: 10

            Repeater {
                model: root.columns.length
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

                        Repeater {
                            model: root.columns[column.index]
                            delegate: ColumnLayout {
                                id: section
                                required property int modelData
                                readonly property string toggleKey: root.sectionToggleKeys[section.modelData]
                                readonly property bool sectionOn: {
                                    kickSynthEdmController.knobRevision;
                                    if (section.modelData === 1) {
                                        return kickSynthEdmController.isOn(root.layerIndex, NahdXml.bodyEnabled);
                                    }
                                    return toggleKey === "" || kickSynthEdmController.isOn(root.layerIndex, toggleKey);
                                }
                                Layout.fillWidth: true

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: section.modelData === 1 ? 10 : 0
                                    spacing: 4

                                    SectionHeading {
                                        text: root.sectionTitles[section.modelData]
                                        Layout.alignment: Qt.AlignVCenter
                                    }
                                    Item {
                                        Layout.fillWidth: true
                                    }
                                    Switch {
                                        visible: section.toggleKey !== ""
                                        leftPadding: 0
                                        rightPadding: 0
                                        topPadding: 0
                                        bottomPadding: 0
                                        checked: {
                                            kickSynthEdmController.knobRevision;
                                            return section.toggleKey !== "" && kickSynthEdmController.isOn(root.layerIndex, section.toggleKey);
                                        }
                                        onToggled: kickSynthEdmController.setOn(root.layerIndex, section.toggleKey, checked)
                                        ToolTip.visible: hovered
                                        ToolTip.delay: Constants.toolTipDelay
                                        ToolTip.text: root.sectionToggleToolTips[section.modelData]
                                    }
                                }

                                CheckBox {
                                    visible: section.modelData === 4
                                    text: qsTr("Invert")
                                    opacity: root.layerEnabled ? 1.0 : 0.45
                                    checked: {
                                        kickSynthEdmController.knobRevision;
                                        return kickSynthEdmController.isOn(root.layerIndex, NahdXml.polarity);
                                    }
                                    onToggled: kickSynthEdmController.setOn(root.layerIndex, NahdXml.polarity, checked)
                                    ToolTip.visible: hovered
                                    ToolTip.delay: Constants.toolTipDelay
                                    ToolTip.text: qsTr("Turns this layer upside down: where two layers cancel each other in the low end, inverting one makes them add up instead.")
                                }

                                AppButton {
                                    visible: section.modelData === 4
                                    text: root.layerIndex === 0 ? qsTr("Copy from B") : qsTr("Copy from A")
                                    toolTipText: root.layerIndex === 0
                                                 ? qsTr("Copy all parameters from Layer B into Layer A.")
                                                 : qsTr("Copy all parameters from Layer A into Layer B.")
                                    Layout.fillWidth: true
                                    onClicked: kickSynthEdmController.copyLayer(root.layerIndex === 0 ? 1 : 0, root.layerIndex)
                                }

                                Repeater {
                                    model: kickSynthEdmController.layerKnobs[section.modelData]
                                    delegate: ColumnLayout {
                                        id: knobItem
                                        required property var modelData
                                        readonly property bool isFilter: modelData.key === NahdXml.lpfCutoff || modelData.key === NahdXml.hpfCutoff
                                        readonly property var noteChoices: modelData.noteChoices || []
                                        readonly property bool hasNoteChoices: noteChoices.length > 0
                                        readonly property int knobValue: {
                                            kickSynthEdmController.knobRevision;
                                            return kickSynthEdmController.layerKnob(root.layerIndex, modelData.key);
                                        }
                                        readonly property int matchedNoteIndex: {
                                            kickSynthEdmController.knobRevision;
                                            return hasNoteChoices ? kickSynthEdmController.layerNoteIndex(root.layerIndex, modelData.key) : -1;
                                        }
                                        Layout.fillWidth: true
                                        opacity: (root.layerEnabled && section.sectionOn) ? 1.0 : 0.45

                                        Knob {
                                            visible: !knobItem.isFilter
                                            label: knobItem.modelData.label
                                            mapping: knobItem.modelData.mapping
                                            mapMin: knobItem.modelData.min
                                            mapMax: knobItem.modelData.max
                                            suffix: knobItem.modelData.unit
                                            value: knobItem.knobValue
                                            onMoved: v => kickSynthEdmController.setLayerKnob(root.layerIndex, knobItem.modelData.key, v)
                                            Layout.fillWidth: true
                                            ToolTip.visible: hovered && knobItem.modelData.toolTip !== ""
                                            ToolTip.delay: Constants.toolTipDelay
                                            ToolTip.text: knobItem.modelData.toolTip
                                        }
                                        RowLayout {
                                            visible: knobItem.hasNoteChoices
                                            Layout.fillWidth: true
                                            Layout.bottomMargin: 4
                                            spacing: 6

                                            Label {
                                                text: qsTr("Note")
                                                font.pixelSize: 11
                                                color: Theme.textSecondary
                                                Layout.fillWidth: true
                                            }
                                            ComboBox {
                                                id: noteCombo
                                                model: knobItem.noteChoices
                                                textRole: "label"
                                                font.pixelSize: 11
                                                implicitHeight: 26
                                                topPadding: 1
                                                bottomPadding: 1
                                                Layout.preferredWidth: 84
                                                displayText: currentIndex >= 0 && currentIndex < knobItem.noteChoices.length ? knobItem.noteChoices[currentIndex].note : "—"
                                                popup: ColumnsPopup {
                                                    comboBox: noteCombo
                                                }
                                                Binding {
                                                    target: noteCombo
                                                    property: "currentIndex"
                                                    value: knobItem.matchedNoteIndex
                                                }
                                                onActivated: idx => {
                                                    if (idx >= 0 && idx < knobItem.noteChoices.length) {
                                                        kickSynthEdmController.setLayerNote(root.layerIndex, knobItem.modelData.key, knobItem.noteChoices[idx].midiNote);
                                                    }
                                                }
                                                ToolTip.visible: hovered
                                                ToolTip.delay: Constants.toolTipDelay
                                                ToolTip.text: qsTr("Sets the frequency in Hz to a musical note.")
                                            }
                                        }
                                        FilterKnob {
                                            visible: knobItem.isFilter
                                            label: knobItem.modelData.label
                                            controller: kickSynthEdmController
                                            isHpf: knobItem.modelData.key === NahdXml.hpfCutoff
                                            value: knobItem.knobValue
                                            onMoved: v => kickSynthEdmController.setLayerKnob(root.layerIndex, knobItem.modelData.key, v)
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
