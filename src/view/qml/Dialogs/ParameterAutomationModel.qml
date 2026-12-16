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
import Noteahead 1.0
import "../Components"
import "ParameterAutomationTargets.js" as Targets

//! The form of a parameter automation: which effect and parameter it drives, how, and over which
//! lines. Values are knob positions, 0 to 1, and are shown and typed in the parameter's own units.
Item {
    id: rootItem

    implicitHeight: column.implicitHeight

    //! Read when the form is opened rather than bound: the list is built by walking every rack.
    property var targets: []
    readonly property var currentTarget: targetComboBox.currentIndex >= 0 && targetComboBox.currentIndex < targets.length ? targets[targetComboBox.currentIndex] : null
    readonly property var currentParameter: currentTarget && parameterComboBox.currentIndex >= 0 && parameterComboBox.currentIndex < currentTarget.parameters.length ? currentTarget.parameters[parameterComboBox.currentIndex] : null
    readonly property bool isRelative: modeComboBox.currentIndex === 1
    readonly property real maxPosition: isRelative ? 2.0 : 1.0
    readonly property var knobSetup: Targets.knobSetup(currentParameter, isRelative)
    property real startPosition: 0
    property real endPosition: 1

    //! Whether the track plays an internal device, which is then all the list offers.
    property bool narrowedToTrackDevice: false

    //! Reads the targets the project has now for a track playing @p portName: only its own device
    //! and that device's effects when it plays an internal one, as everything else in a project of
    //! any size buries them. A track that plays none has nothing to narrow the list down to, so it
    //! gets every target. The master and the sends are reached through the editing dialog's "All".
    function refreshTargets(portName: string): void {
        narrowedToTrackDevice = deviceService.isInternalDevice(portName);
        targets = narrowedToTrackDevice ? propertyService.automationTargetsForPort(portName) : propertyService.automationTargets();
        targetComboBox.currentIndex = targets.length ? 0 : -1;
        parameterComboBox.currentIndex = 0;
    }
    function hasTarget(): bool {
        return currentTarget !== null && currentParameter !== null;
    }
    function owner(): string {
        return currentTarget ? currentTarget.owner : "";
    }
    function ownerId(): string {
        return currentTarget ? currentTarget.ownerId : "";
    }
    function parameterKey(): string {
        return currentParameter ? currentParameter.key : "";
    }
    function mode(): int {
        return modeComboBox.currentIndex;
    }
    function startValue(): real {
        return startPosition;
    }
    function endValue(): real {
        return endPosition;
    }
    function startLine(): int {
        return startLineSpinBox.value;
    }
    function setStartLine(value: int): void {
        startLineSpinBox.value = value;
    }
    function endLine(): int {
        return endLineSpinBox.value;
    }
    function setEndLine(value: int): void {
        endLineSpinBox.value = value;
    }
    function curve(): int {
        return curveComboBox.currentIndex;
    }
    //! The nodes drawn for the new automation, [{ line, value }, ...], or none yet: held until it is
    //! added, as there is no automation to hold them before that.
    property var drawnCurve: []
    //! Takes the nodes the curve dialog drew, whose ends are then the start and end values.
    function setDrawnCurve(nodes: var): void {
        drawnCurve = nodes || [];
        if (drawnCurve.length) {
            startPosition = drawnCurve[0].value;
            endPosition = drawnCurve[drawnCurve.length - 1].value;
        }
    }
    function openCurveDialog(): void {
        UiService.requestAutomationCurveDialog("parameter", -1, {
            "drawnCurve": drawnCurve,
            "line0": startLine(),
            "line1": endLine(),
            "value0": startValue(),
            "value1": endValue(),
            "minValue": 0,
            "maxValue": maxPosition,
            "valueStep": 0,
            "formatValue": value => knobController.format(value / maxPosition, knobSetup.mapping, knobSetup.suffix, knobSetup.min, knobSetup.max),
            "title": qsTr("Draw parameter automation curve")
        });
    }
    //! 0 for every tick, which is what makes a sweep smooth; otherwise that many a beat, on the lines.
    function eventsPerBeat(): int {
        return smoothCheckBox.checked ? 0 : eventsPerBeatSpinBox.value;
    }
    function lineOffset(): int {
        return smoothCheckBox.checked ? 0 : lineOffsetSpinBox.value;
    }
    function modulationType(): int {
        return modulationGroupBox.modulationType;
    }
    function cycles(): int {
        return modulationGroupBox.cycles;
    }
    function amplitude(): int {
        return modulationGroupBox.amplitude;
    }
    function offset(): int {
        return modulationGroupBox.offset;
    }
    function inverted(): bool {
        return modulationGroupBox.inverted;
    }
    function comment(): string {
        return commentEdit.text;
    }
    //! Fills the form from an automation that already exists, what it drives included when that
    //! effect is still in the project. Its location is left out: the new automation belongs where
    //! the form was opened.
    function applyValues(values: var): void {
        // The entry holding the parameter: a device is listed once for each of its pads
        const index = Targets.findTargetIndex(targets, values.owner, values.ownerId, values.parameter);
        if (index >= 0) {
            targetComboBox.currentIndex = index;
            const parameters = targets[index].parameters;
            for (let j = 0; j < parameters.length; j++) {
                if (parameters[j].key === values.parameter) {
                    parameterComboBox.currentIndex = j;
                }
            }
        }
        modeComboBox.currentIndex = values.mode;
        setStartLine(values.line0);
        setEndLine(values.line1);
        startPosition = values.value0;
        endPosition = values.value1;
        curveComboBox.currentIndex = values.curve;
        setDrawnCurve(values.drawnCurve);
        smoothCheckBox.checked = values.eventsPerBeat === 0;
        if (values.eventsPerBeat > 0) {
            eventsPerBeatSpinBox.value = values.eventsPerBeat;
        }
        lineOffsetSpinBox.value = values.lineOffset;
        modulationGroupBox.modulationType = values.modulationType;
        modulationGroupBox.cycles = values.modulationCycles;
        modulationGroupBox.amplitude = values.modulationAmplitude;
        modulationGroupBox.offset = values.modulationOffset;
        modulationGroupBox.inverted = values.modulationInverted;
        commentEdit.text = values.comment;
    }
    function reset(): void {
        modeComboBox.currentIndex = 0;
        startPosition = 0;
        endPosition = 1;
        curveComboBox.currentIndex = 0;
        drawnCurve = [];
        smoothCheckBox.checked = true;
        lineOffsetSpinBox.value = 0;
        modulationGroupBox.modulationType = 0;
        modulationGroupBox.cycles = 0;
        modulationGroupBox.amplitude = 0;
        modulationGroupBox.offset = 0;
        modulationGroupBox.inverted = false;
        commentEdit.text = "";
    }

    ColumnLayout {
        id: column
        width: rootItem.width
        spacing: 10
        Label {
            text: rootItem.narrowedToTrackDevice ? qsTr("The track's device offers nothing to automate. Add an effect to its insert rack first.") : qsTr("There is nothing to automate. Add an effect to a rack, or a device that offers parameters, first.")
            visible: !rootItem.targets.length
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        SectionBox {
            title: qsTr("Target")
            enabled: rootItem.targets.length > 0
            Layout.fillWidth: true
            GridLayout {
                id: targetGrid
                // Sized from the row rather than left to the layout, which shares out width by what
                // each combo box holds: a target name is long, a parameter name not much shorter,
                // and Mode only ever says Absolute or Relative.
                readonly property real share: (width - 2 * columnSpacing) / 10
                width: parent.width
                columns: 3
                rowSpacing: 10
                Label {
                    text: qsTr("Target")
                }
                Label {
                    text: qsTr("Parameter")
                }
                Label {
                    text: qsTr("Mode")
                }
                ComboBox {
                    id: targetComboBox
                    model: rootItem.targets.map(target => Targets.targetLabel(target))
                    onActivated: parameterComboBox.currentIndex = 0
                    Layout.preferredWidth: targetGrid.share * 4
                }
                ComboBox {
                    id: parameterComboBox
                    model: rootItem.currentTarget ? rootItem.currentTarget.parameters.map(parameter => parameter.label) : []
                    Layout.preferredWidth: targetGrid.share * 4
                }
                ComboBox {
                    id: modeComboBox
                    model: [qsTr("Absolute"), qsTr("Relative")]
                    onActivated: comboBoxIndex => {
                        if (comboBoxIndex === 0) {
                            rootItem.startPosition = Math.min(1.0, rootItem.startPosition);
                            rootItem.endPosition = Math.min(1.0, rootItem.endPosition);
                            if (rootItem.drawnCurve.length) {
                                rootItem.drawnCurve = rootItem.drawnCurve.map(node => ({
                                    "line": node.line,
                                    "value": Math.min(1.0, node.value)
                                }));
                            }
                        }
                    }
                    Layout.preferredWidth: targetGrid.share * 2
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Absolute sets the value itself. Relative scales the knob's own setting from 0% (rest) through 100% (current setting) up to 200%.")
                }
            }
        }
        SectionBox {
            title: qsTr("Interpolation settings")
            Layout.fillWidth: true
            GridLayout {
                width: parent.width
                columns: 3
                rowSpacing: 10
                Label {
                    text: qsTr("Start line")
                }
                Label {
                    text: qsTr("End line")
                }
                Label {
                    text: qsTr("Curve")
                }
                SpinBox {
                    id: startLineSpinBox
                    from: 0
                    to: 999
                    editable: true
                    Keys.onReturnPressed: focus = false
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: endLineSpinBox
                    from: 0
                    to: 999
                    editable: true
                    Keys.onReturnPressed: focus = false
                    Layout.fillWidth: true
                }
                InterpolationCurveComboBox {
                    id: curveComboBox
                    enabled: rootItem.startLine() !== rootItem.endLine()
                    // Drawn goes straight on to drawing; any other curve has no nodes to keep
                    onActivated: comboBoxIndex => {
                        if (comboBoxIndex === drawnIndex) {
                            rootItem.openCurveDialog();
                        } else {
                            rootItem.drawnCurve = [];
                        }
                    }
                    Layout.fillWidth: true
                }
                Knob {
                    label: qsTr("Start value")
                    suffix: rootItem.knobSetup.suffix
                    mapping: rootItem.knobSetup.mapping
                    mapMin: rootItem.knobSetup.min
                    mapMax: rootItem.knobSetup.max
                    value: (rootItem.startPosition / rootItem.maxPosition) * Constants.uiInternalScaling
                    onMoved: v => rootItem.startPosition = (v / Constants.uiInternalScaling) * rootItem.maxPosition
                    Layout.fillWidth: true
                }
                Knob {
                    label: qsTr("End value")
                    enabled: rootItem.startLine() !== rootItem.endLine()
                    suffix: rootItem.knobSetup.suffix
                    mapping: rootItem.knobSetup.mapping
                    mapMin: rootItem.knobSetup.min
                    mapMax: rootItem.knobSetup.max
                    value: (rootItem.endPosition / rootItem.maxPosition) * Constants.uiInternalScaling
                    onMoved: v => rootItem.endPosition = (v / Constants.uiInternalScaling) * rootItem.maxPosition
                    Layout.fillWidth: true
                }
                Label {
                    // What the percentages come to with the knob where it is now
                    text: rootItem.isRelative && rootItem.currentParameter ? qsTr("At the current setting: %1 to %2").arg(Targets.relativeReadout(rootItem.currentParameter, rootItem.startPosition)).arg(Targets.relativeReadout(rootItem.currentParameter, rootItem.endPosition)) : ""
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
        SectionBox {
            title: qsTr("Output settings")
            Layout.fillWidth: true
            GridLayout {
                width: parent.width
                columns: 3
                rowSpacing: 10
                CheckBox {
                    id: smoothCheckBox
                    text: qsTr("Smooth")
                    checked: true
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Move the value on every tick. Turn off to step it on the lines instead.")
                }
                Label {
                    text: qsTr("Events per beat")
                    enabled: !smoothCheckBox.checked
                }
                Label {
                    text: qsTr("Line offset")
                    enabled: !smoothCheckBox.checked
                }
                Item {
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: eventsPerBeatSpinBox
                    from: 1
                    to: editorService.linesPerBeat
                    value: editorService.linesPerBeat
                    enabled: !smoothCheckBox.checked
                    editable: true
                    Keys.onReturnPressed: focus = false
                    Layout.fillWidth: true
                }
                SpinBox {
                    id: lineOffsetSpinBox
                    from: 0
                    to: editorService.linesPerBeat - 1
                    enabled: !smoothCheckBox.checked
                    editable: true
                    Keys.onReturnPressed: focus = false
                    Layout.fillWidth: true
                }
            }
        }
        ModulationGroupBox {
            id: modulationGroupBox
        }
        SectionBox {
            title: qsTr("Comment")
            Layout.fillWidth: true
            TextField {
                id: commentEdit
                width: parent.width
                Keys.onReturnPressed: focus = false
            }
        }
    }
}
