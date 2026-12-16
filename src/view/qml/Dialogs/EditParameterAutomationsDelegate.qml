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
import QtQuick.Layouts
import ".."
import "../Components"
import "ParameterAutomationTargets.js" as Targets

//! One parameter automation in the edit dialog, what it drives included.
SectionBox {
    id: delegateRoot
    title: qsTr("Pattern: %1, Track: %2, Column: %3").arg(model.pattern).arg(model.track).arg(model.column)

    property var targets: []
    readonly property int targetIndex: Targets.findTargetIndex(targets, model.owner, model.ownerId, model.parameter)
    readonly property var target: targets[targetIndex] || null
    readonly property var parameter: Targets.findParameter(target, model.parameter)
    readonly property bool isRelative: model.mode === 1
    readonly property real maxPosition: isRelative ? 2.0 : 1.0
    readonly property var knobSetup: Targets.knobSetup(parameter, isRelative)
    //! A ComboBox shadows the delegate's model with its own, so everything the combo boxes below read
    //! or write goes through the row as it is seen from here.
    readonly property var rowModel: model
    // The title with the curve after it, so each row shows its shape without opening it
    label: AutomationRowHeading {
        x: delegateRoot.leftPadding
        width: delegateRoot.availableWidth
        text: delegateRoot.title
        shape: delegateRoot.rowModel.curveShape
        line0: delegateRoot.rowModel.line0
        line1: delegateRoot.rowModel.line1
        minValue: 0
        maxValue: delegateRoot.maxPosition
    }
    //! Draws this automation's curve, in the dialog that writes it back into this row.
    function openCurveDialog(): void {
        UiService.requestAutomationCurveDialog("parameter", index, {
            "drawnCurve": delegateRoot.rowModel.drawnCurve,
            "line0": delegateRoot.rowModel.line0,
            "line1": delegateRoot.rowModel.line1,
            "value0": delegateRoot.rowModel.value0,
            "value1": delegateRoot.rowModel.value1,
            "minValue": 0,
            "maxValue": delegateRoot.maxPosition,
            "valueStep": 0,
            "formatValue": value => knobController.format(value / delegateRoot.maxPosition, delegateRoot.knobSetup.mapping, delegateRoot.knobSetup.suffix, delegateRoot.knobSetup.min, delegateRoot.knobSetup.max),
            "title": qsTr("Draw parameter automation curve")
        });
    }
    readonly property bool hasLineRange: model.line0 !== model.line1
    readonly property int curve: model.curve
    readonly property int modulationType: model.modulationType
    function setCurve(curve: int): void {
        rowModel.curve = curve;
    }
    function setMode(mode: int): void {
        rowModel.mode = mode;
    }
    function setModulationType(type: int): void {
        rowModel.modulationType = type;
    }
    //! Moves the automation to parameter @p key of the target at @p index in targets.
    function setTarget(index: int, key: string): void {
        const target = targets[index];
        if (target) {
            parameterAutomationsModel.setTarget(rowIndex, target.owner, target.ownerId, key);
        }
    }
    readonly property int rowIndex: index

    // A copy replaces this automation wholesale, and a control typed into no longer follows the
    // model, so the row is read again rather than left showing what it was replaced from.
    Connections {
        target: parameterAutomationsModel
        function onAutomationReplaced(replacedIndex: int): void {
            if (replacedIndex === index) {
                startLineSpinBox.value = delegateRoot.rowModel.line0;
                endLineSpinBox.value = delegateRoot.rowModel.line1;
                cyclesSpinBox.value = delegateRoot.rowModel.modulationCycles;
                amplitudeSpinBox.value = delegateRoot.rowModel.modulationAmplitude;
                offsetSpinBox.value = delegateRoot.rowModel.modulationOffset;
                invertedCheckBox.checked = delegateRoot.rowModel.modulationInverted;
                commentEdit.text = delegateRoot.rowModel.comment;
            }
        }
    }

    GridLayout {
        anchors.fill: parent
        columns: 4
        rowSpacing: 10
        CheckBox {
            text: qsTr("Enabled")
            checked: model.enabled
            onToggled: model.enabled = checked
            Layout.column: 0
            Layout.row: 0
        }
        ComboBox {
            id: targetComboBox
            model: delegateRoot.targets.map(target => Targets.targetLabel(target))
            currentIndex: delegateRoot.targetIndex
            //! One bool per target: whether the automation's own track plays it, as of the list
            //! opening, so that after a device change the track's new device stands out
            property var activeTrackFlags: []
            popup.onAboutToShow: activeTrackFlags = propertyService.targetsOfPort(delegateRoot.targets, editorService.instrumentPortName(delegateRoot.rowModel.track))
            delegate: AutomationTargetDelegate {
                comboBox: targetComboBox
                activeTrackTarget: targetComboBox.activeTrackFlags[index] === true
            }
            // A target that is gone renders nothing, and says so here rather than silently
            displayText: currentIndex >= 0 ? currentText : qsTr("Missing target: this automation does nothing")
            // The same parameter where the new target has one, as on another of the same device;
            // otherwise its first
            onActivated: index => {
                const target = delegateRoot.targets[index];
                const keeps = Targets.findParameter(target, delegateRoot.rowModel.parameter);
                delegateRoot.setTarget(index, keeps ? keeps.key : (target.parameters.length ? target.parameters[0].key : ""));
                currentIndex = Qt.binding(() => delegateRoot.targetIndex);
            }
            Layout.column: 1
            Layout.row: 0
            Layout.fillWidth: true
            Layout.preferredWidth: delegateRoot.width * 0.45
        }
        ComboBox {
            id: parameterComboBox
            model: delegateRoot.target ? delegateRoot.target.parameters.map(parameter => parameter.label) : []
            currentIndex: Targets.findParameterIndex(delegateRoot.target, delegateRoot.rowModel.parameter)
            enabled: delegateRoot.target !== null
            onActivated: index => {
                delegateRoot.setTarget(delegateRoot.targetIndex, delegateRoot.target.parameters[index].key);
                currentIndex = Qt.binding(() => Targets.findParameterIndex(delegateRoot.target, delegateRoot.rowModel.parameter));
            }
            Layout.column: 2
            Layout.row: 0
            Layout.fillWidth: true
            Layout.preferredWidth: delegateRoot.width * 0.3
        }
        SectionBox {
            title: qsTr("Interpolation")
            Layout.row: 1
            Layout.column: 0
            Layout.columnSpan: 4
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 5
                Label {
                    text: qsTr("Start line")
                }
                Label {
                    text: qsTr("End line")
                }
                Label {
                    text: qsTr("Curve")
                }
                Label {
                    text: qsTr("Mode")
                }
                Item {
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: startLineSpinBox
                    from: 0
                    to: 999
                    editable: true
                    value: model.line0
                    Keys.onReturnPressed: focus = false
                    onValueModified: model.line0 = value
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: endLineSpinBox
                    from: 0
                    to: 999
                    editable: true
                    value: model.line1
                    Keys.onReturnPressed: focus = false
                    onValueModified: model.line1 = value
                    Layout.fillWidth: true
                }
                InterpolationCurveComboBox {
                    enabled: delegateRoot.hasLineRange
                    currentIndex: delegateRoot.curve
                    // Drawn starts from the ramp it replaces, and goes straight on to drawing
                    onActivated: comboBoxIndex => {
                        delegateRoot.setCurve(comboBoxIndex);
                        if (comboBoxIndex === drawnIndex) {
                            delegateRoot.openCurveDialog();
                        }
                    }
                    Layout.fillWidth: true
                }
                ComboBox {
                    model: [qsTr("Absolute"), qsTr("Relative")]
                    currentIndex: delegateRoot.isRelative ? 1 : 0
                    onActivated: comboBoxIndex => delegateRoot.setMode(comboBoxIndex)
                    Layout.fillWidth: true
                }
                Item {
                    Layout.fillWidth: true
                }
                Knob {
                    label: qsTr("Start value")
                    suffix: delegateRoot.knobSetup.suffix
                    mapping: delegateRoot.knobSetup.mapping
                    mapMin: delegateRoot.knobSetup.min
                    mapMax: delegateRoot.knobSetup.max
                    value: (model.value0 / delegateRoot.maxPosition) * Constants.uiInternalScaling
                    onMoved: v => model.value0 = (v / Constants.uiInternalScaling) * delegateRoot.maxPosition
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                }
                Knob {
                    label: qsTr("End value")
                    enabled: delegateRoot.hasLineRange
                    suffix: delegateRoot.knobSetup.suffix
                    mapping: delegateRoot.knobSetup.mapping
                    mapMin: delegateRoot.knobSetup.min
                    mapMax: delegateRoot.knobSetup.max
                    value: (model.value1 / delegateRoot.maxPosition) * Constants.uiInternalScaling
                    onMoved: v => model.value1 = (v / Constants.uiInternalScaling) * delegateRoot.maxPosition
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                }
                Item {
                    Layout.fillWidth: true
                }
                Label {
                    // A row of its own across the whole grid: in a column of the grid, the text that
                    // appears with Relative took its share of the width from every other column,
                    // which narrowed the dropdowns above whenever the mode was switched. The line is
                    // kept, blank, in Absolute, so the dialog does not jump either.
                    text: delegateRoot.isRelative && delegateRoot.parameter ? qsTr("At the current setting: %1 to %2").arg(Targets.relativeReadout(delegateRoot.parameter, model.value0)).arg(Targets.relativeReadout(delegateRoot.parameter, model.value1)) : " "
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    Layout.columnSpan: 5
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                }
            }
        }
        SectionBox {
            title: qsTr("Modulation")
            Layout.row: 2
            Layout.column: 0
            Layout.columnSpan: 4
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 5
                Label {
                    text: qsTr("Type")
                }
                Label {
                    text: qsTr("Cycles")
                }
                Label {
                    text: qsTr("Amplitude (%)")
                }
                Label {
                    text: qsTr("Offset (%)")
                }
                Item {
                    Layout.fillWidth: true
                }
                ComboBox {
                    model: [qsTr("Sine Wave"), qsTr("Random"), qsTr("Half Sine")]
                    currentIndex: delegateRoot.modulationType
                    onActivated: comboBoxIndex => delegateRoot.setModulationType(comboBoxIndex)
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: cyclesSpinBox
                    from: 0
                    to: 127
                    editable: true
                    value: model.modulationCycles
                    Keys.onReturnPressed: focus = false
                    onValueModified: model.modulationCycles = value
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: amplitudeSpinBox
                    from: 0
                    to: 200
                    editable: true
                    value: model.modulationAmplitude
                    Keys.onReturnPressed: focus = false
                    onValueModified: model.modulationAmplitude = value
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: offsetSpinBox
                    from: -100
                    to: 100
                    editable: true
                    value: model.modulationOffset
                    Keys.onReturnPressed: focus = false
                    onValueModified: model.modulationOffset = value
                    Layout.fillWidth: true
                }
                CheckBox {
                    id: invertedCheckBox
                    text: qsTr("Inverted")
                    checked: model.modulationInverted
                    onToggled: model.modulationInverted = checked
                }
            }
        }
        TextField {
            id: commentEdit
            placeholderText: qsTr("Comment")
            text: model.comment
            onEditingFinished: model.comment = text
            Keys.onReturnPressed: focus = false
            Layout.row: 3
            Layout.column: 0
            Layout.columnSpan: 4
            Layout.fillWidth: true
        }
        // Under the comment field and exactly as wide as it, the two sharing that width evenly, as
        // in the other automation dialogs.
        RowLayout {
            Layout.row: 4
            Layout.column: 0
            Layout.columnSpan: 4
            Layout.fillWidth: true
            spacing: 10
            AppButton {
                text: qsTr("Copy...")
                Layout.fillWidth: true
                // An even split has to be asked for: fillWidth shares out what is left over from each
                // item's own implicit width, and a labelled button starts wider than an icon.
                Layout.preferredWidth: 0
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Replace this automation with the settings of another one")
                onClicked: UiService.requestCopyAutomationDialog("parameter", index)
            }
            AppButton {
                text: qsTr("Draw curve...")
                enabled: delegateRoot.hasLineRange
                Layout.fillWidth: true
                Layout.preferredWidth: 0
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Draw the curve node by node")
                onClicked: delegateRoot.openCurveDialog()
            }
            AppButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 0
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Delete this automation")
                Image {
                    source: "../Graphics/delete.png"
                    sourceSize: Qt.size(parent.height, parent.height)
                    height: parent.height
                    anchors.centerIn: parent
                    fillMode: Image.PreserveAspectFit
                }
                onClicked: parameterAutomationsModel.removeAt(index)
            }
        }
    }
}
