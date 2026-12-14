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

EffectDialog {
    id: root
    title: "<strong>" + qsTr("Shimmer Reverb (Slot %1)").arg(effectIndex + 1) + "</strong>"
    width: parent ? parent.width * Constants.largeDialogScale : 800
    height: parent ? parent.height * Constants.largeDialogScale : 600

    //! A knob on one of the effect's parameters, which run 0..1 and are shown over 0..scale.
    component ParameterKnob: EffectParameterKnob {
        effectIndex: root.effectIndex
    }

    component SectionLabel: Label {
        font.bold: true
        color: "#ccc"
        Layout.topMargin: 4
    }

    ScrollView {
        id: scrollView
        anchors.fill: parent
        anchors.margins: 20
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AsNeeded

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 12

            EffectPresetRow {
                effectIndex: root.effectIndex
                showWhenEmpty: true
            }

            Label {
                text: qsTr("A long reverb whose tail is shifted up an octave and fed back into itself, so that it blooms into a choir above the source.")
                color: Theme.textSecondary
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            SectionLabel {
                text: qsTr("Space")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Size")
                    suffix: "%"
                    key: NahdXml.size
                }
                ParameterKnob {
                    label: qsTr("Decay")
                    suffix: "%"
                    key: NahdXml.decay
                }
                ParameterKnob {
                    label: qsTr("Damping")
                    suffix: "%"
                    key: NahdXml.damping
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("How fast the top end dies away in the tail")
                }
                ParameterKnob {
                    label: qsTr("Pre-Delay")
                    suffix: "ms"
                    scale: 250
                    key: NahdXml.preDelay
                }
            }

            SectionLabel {
                text: qsTr("Shimmer")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Shimmer")
                    suffix: "%"
                    key: NahdXml.shimmer
                    // One column of the Space row above, not the whole row
                    Layout.fillWidth: false
                    Layout.preferredWidth: (scrollView.availableWidth - 3 * 24) / 4
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("How much of the tail is fed back an octave up, to climb on every pass")
                }
                Switch {
                    text: qsTr("Freeze")
                    checked: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.freeze) > 0.5;
                    }
                    onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.freeze, checked ? 1 : 0)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Hold the tail as it is and let nothing new in")
                    Layout.alignment: Qt.AlignVCenter
                }
                Item {
                    Layout.fillWidth: true
                }
            }

            SectionLabel {
                text: qsTr("Filter")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                // Two columns of the Space row above, not the whole row
                FilterKnob {
                    label: qsTr("LPF")
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.lpfCutoff) * Constants.uiInternalScaling;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.lpfCutoff, v / Constants.uiInternalScaling)
                    Layout.preferredWidth: (scrollView.availableWidth - 3 * 24) / 4
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Cut the top of the tail")
                }
                FilterKnob {
                    label: qsTr("HPF")
                    isHpf: true
                    value: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.hpfCutoff) * Constants.uiInternalScaling;
                    }
                    onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.hpfCutoff, v / Constants.uiInternalScaling)
                    Layout.preferredWidth: (scrollView.availableWidth - 3 * 24) / 4
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Cut the low end of the tail, to keep it out of the bass")
                }
                Item {
                    Layout.fillWidth: true
                }
            }

            SectionLabel {
                text: qsTr("Motion & Output")
            }
            RowLayout {
                spacing: 24
                Layout.fillWidth: true
                ParameterKnob {
                    label: qsTr("Mod Depth")
                    suffix: "%"
                    key: NahdXml.depth
                }
                ParameterKnob {
                    label: qsTr("Mod Rate")
                    suffix: "Hz"
                    mapping: "exponential"
                    mapMin: 0.05
                    mapMax: 5.0
                    isInteger: false
                    scale: 1000
                    key: NahdXml.rate
                }
                ParameterKnob {
                    label: qsTr("Width")
                    suffix: "%"
                    mapping: "value"
                    mapMin: 0
                    mapMax: 200
                    scale: 200
                    key: NahdXml.width
                }
                ParameterKnob {
                    label: qsTr("Mix")
                    suffix: "%"
                    key: NahdXml.mix
                }
                Switch {
                    text: qsTr("Solo")
                    checked: {
                        effectRackController.revision;
                        return effectRackController.parameterValue(root.effectIndex, NahdXml.solo) > 0.5;
                    }
                    onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.solo, checked ? 1 : 0)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Pass only the reverb, so the tail can be heard without the source")
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }
}
