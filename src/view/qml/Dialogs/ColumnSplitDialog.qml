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

// Moves the notes picked out of a column into new columns of their own, say the open hats out of a
// column of closed and open ones. What it lists and suggests comes from columnSplitService.
AnimatedDialog {
    id: rootItem
    title: "<strong>" + qsTr("Split column by note") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.largeDialogScale : 700
    height: parent ? parent.height * Constants.largeDialogScale : 600
    readonly property string _tag: "ColumnSplitDialog"
    property int trackIndex: 0
    property int columnIndex: 0
    property var noteList: []
    property var movedNotes: []
    property var suggestedNames: ({
            "source": "",
            "newColumns": []
        })
    function setColumn(trackIndex: int, columnIndex: int): void {
        uiLogger.info(_tag, "Setting column " + columnIndex + " of track " + trackIndex);
        rootItem.trackIndex = trackIndex;
        rootItem.columnIndex = columnIndex;
        allPatternsRadioButton.checked = true;
        columnPerNoteCheckBox.checked = false;
        keepNoteLengthsCheckBox.checked = false;
        movedNotes = [];
        _refreshNotes();
    }
    function _refreshNotes(): void {
        noteList = columnSplitService.notes(trackIndex, columnIndex, allPatternsRadioButton.checked);
        const available = noteList.map(entry => entry.note);
        movedNotes = movedNotes.filter(note => available.indexOf(note) >= 0);
        _refreshNames();
    }
    function _refreshNames(): void {
        suggestedNames = columnSplitService.suggestedNames(trackIndex, columnIndex, movedNotes, columnPerNoteCheckBox.checked, allPatternsRadioButton.checked);
        // Set rather than bound, so that a name typed in stays a name typed in until the notes change
        sourceNameField.text = suggestedNames.source;
    }
    function _setMoved(note: int, moved: bool): void {
        const others = movedNotes.filter(value => value !== note);
        movedNotes = moved ? others.concat([note]).sort((a, b) => a - b) : others;
        _refreshNames();
    }
    function _newColumnNames(): var {
        const names = [];
        for (let i = 0; i < newColumnNamesRepeater.count; i++) {
            names.push(newColumnNamesRepeater.itemAt(i).text);
        }
        return names;
    }
    footer: DialogButtonBox {
        AppButton {
            text: qsTr("Split")
            implicitWidth: Constants.defaultButtonWidth
            enabled: rootItem.suggestedNames.newColumns.length > 0
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            onClicked: rootItem.accept()
        }
        AppButton {
            text: qsTr("Cancel")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            onClicked: rootItem.reject()
        }
    }
    onAccepted: {
        uiLogger.info(_tag, "Splitting off notes " + movedNotes);
        columnSplitService.split(trackIndex, columnIndex, movedNotes, allPatternsRadioButton.checked, columnPerNoteCheckBox.checked, keepNoteLengthsCheckBox.checked, sourceNameField.text, _newColumnNames());
    }
    ScrollView {
        id: scrollView
        anchors.fill: parent
        clip: true
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 10
            SectionBox {
                title: qsTr("Patterns")
                Layout.fillWidth: true
                RowLayout {
                    RadioButton {
                        id: allPatternsRadioButton
                        text: qsTr("All patterns")
                        checked: true
                        onToggled: rootItem._refreshNotes()
                    }
                    RadioButton {
                        text: qsTr("This pattern")
                        onToggled: rootItem._refreshNotes()
                    }
                }
            }
            SectionBox {
                title: qsTr("Notes to move to a new column")
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    Label {
                        visible: rootItem.noteList.length === 0
                        text: qsTr("The column has no notes.")
                    }
                    Repeater {
                        model: rootItem.noteList
                        RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            CheckBox {
                                text: modelData.name + (modelData.sound ? "  " + modelData.sound : "")
                                checked: rootItem.movedNotes.indexOf(modelData.note) >= 0
                                onToggled: rootItem._setMoved(modelData.note, checked)
                                Layout.fillWidth: true
                            }
                            Label {
                                // How many times the note is struck, a number needing no words
                                text: "\u00d7 " + modelData.count
                            }
                        }
                    }
                }
            }
            SectionBox {
                title: qsTr("Options")
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    CheckBox {
                        id: columnPerNoteCheckBox
                        text: qsTr("A column for each note")
                        onToggled: rootItem._refreshNames()
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Each note picked gets a new column of its own instead of all of them sharing one.")
                    }
                    CheckBox {
                        id: keepNoteLengthsCheckBox
                        text: qsTr("Keep note lengths")
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.timeout: Constants.toolTipTimeout
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Moves note-offs with their notes and adds one wherever another note used to cut a note off, so every note still ends where it did. Off, only the notes move, and a note that another one used to cut off rings on.")
                    }
                }
            }
            SectionBox {
                title: qsTr("Column names")
                Layout.fillWidth: true
                GridLayout {
                    columns: 2
                    rowSpacing: 6
                    columnSpacing: 12
                    width: parent.width
                    Label {
                        text: qsTr("This column")
                    }
                    TextField {
                        id: sourceNameField
                        Layout.fillWidth: true
                        selectByMouse: true
                    }
                    Repeater {
                        id: newColumnNamesRepeater
                        model: rootItem.suggestedNames.newColumns
                        TextField {
                            required property var modelData
                            required property int index
                            Layout.column: 1
                            Layout.row: index + 1
                            Layout.fillWidth: true
                            text: modelData
                            selectByMouse: true
                        }
                    }
                    Repeater {
                        model: rootItem.suggestedNames.newColumns.length
                        Label {
                            required property int index
                            Layout.column: 0
                            Layout.row: index + 1
                            text: qsTr("New column %1").arg(index + 1)
                        }
                    }
                }
            }
        }
    }
}
