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

import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import ".."
import "../Components"

Menu {
    title: qsTr("Column")
    width: rootItem.width
    Action {
        text: qsTr("Settings...")
        onTriggered: UiService.requestColumnSettingsDialog(editorService.position.track, editorService.position.column)
    }
    // Muted at the play order position shown only, apart from the Mute button. Not a checkable
    // action: triggering one would break the binding of its check mark.
    Action {
        readonly property bool muted: {
            editorService.positionMutesRevision;
            return editorService.isColumnMutedAtPosition(editorService.songPosition, editorService.position.track, editorService.position.column);
        }
        text: (muted ? qsTr("Unmute at position %1") : qsTr("Mute at position %1")).arg(editorService.songPosition)
        enabled: !UiService.isPlaying()
        onTriggered: editorService.setColumnMutedAtPosition(editorService.songPosition, editorService.position.track, editorService.position.column, !muted)
    }
    MenuSeparator {}
    Action {
        text: qsTr("Cut")
        shortcut: "Alt+F3"
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestColumnCut()
    }
    Action {
        text: qsTr("Copy")
        shortcut: "Alt+F4"
        onTriggered: editorService.requestColumnCopy()
    }
    Action {
        text: qsTr("Paste")
        shortcut: "Alt+F5"
        enabled: !UiService.isPlaying() && editorService.hasColumnToPaste
        onTriggered: editorService.requestColumnPaste()
    }
    // A sub-menu rather than three more rows: flat, they made the menu taller than a 768 px window
    Menu {
        title: qsTr("In all patterns")
        width: rootItem.width
        Action {
            text: qsTr("Cut")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnCutAllPatterns()
        }
        Action {
            text: qsTr("Copy")
            onTriggered: editorService.requestColumnCopyAllPatterns()
        }
        Action {
            text: qsTr("Paste")
            enabled: !UiService.isPlaying() && editorService.hasColumnToPasteAllPatterns
            onTriggered: editorService.requestColumnPasteAllPatterns()
        }
        delegate: MenuItemDelegate {}
    }
    Menu {
        title: qsTr("Audio clips")
        width: rootItem.width
        Action {
            text: qsTr("Record from input 1")
            enabled: !UiService.isPlaying()
            onTriggered: audioClipRecordingService.armInput1(editorService.position.track, editorService.position.column)
        }
        Action {
            text: qsTr("Record from input 2")
            enabled: !UiService.isPlaying()
            onTriggered: audioClipRecordingService.armInput2(editorService.position.track, editorService.position.column)
        }
        Action {
            text: qsTr("Record in stereo from inputs 1+2")
            enabled: !UiService.isPlaying()
            onTriggered: audioClipRecordingService.armStereo(editorService.position.track, editorService.position.column)
        }
        Action {
            text: qsTr("Disarm recording")
            enabled: !UiService.isPlaying() && audioClipRecordingService.hasArmedColumn
            onTriggered: audioClipRecordingService.disarm()
        }
        MenuSeparator {}
        Action {
            text: qsTr("Paste audio clip")
            enabled: !UiService.isPlaying() && audioClipService.hasClipToPaste
            onTriggered: audioClipService.pasteAudioClip()
        }
        Action {
            text: qsTr("Import audio...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestAudioClipImport()
        }
        delegate: MenuItemDelegate {}
    }
    Action {
        text: qsTr("Split by note...")
        enabled: !UiService.isPlaying()
        onTriggered: UiService.requestColumnSplitDialog(editorService.position.track, editorService.position.column)
    }
    // In a sub-menu of its own: eight steps each way, and the all-patterns ones under that, made the
    // menu taller than a small window. The shortcuts still work, as Qt finds the window of an action
    // in a sub-menu through its parent menus.
    Menu {
        title: qsTr("Transpose")
        width: rootItem.width
        Action {
            text: qsTr("Transpose <b>+1</b> semitones")
            shortcut: "Alt+F10"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(1)
        }
        Action {
            text: qsTr("Transpose <b>-1</b> semitones")
            shortcut: "Alt+F9"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(-1)
        }
        Action {
            text: qsTr("Transpose <b>+2</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(2)
        }
        Action {
            text: qsTr("Transpose <b>-2</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(-2)
        }
        Action {
            text: qsTr("Transpose <b>+6</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(6)
        }
        Action {
            text: qsTr("Transpose <b>-6</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(-6)
        }
        Action {
            text: qsTr("Transpose <b>+12</b> semitones")
            shortcut: "Alt+F12"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(12)
        }
        Action {
            text: qsTr("Transpose <b>-12</b> semitones")
            shortcut: "Alt+F11"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestColumnTranspose(-12)
        }
        MenuSeparator {}
        Menu {
            title: qsTr("Transpose in all patterns")
            width: rootItem.width
            Action {
                text: qsTr("Transpose <b>+1</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(1)
            }
            Action {
                text: qsTr("Transpose <b>-1</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(-1)
            }
            Action {
                text: qsTr("Transpose <b>+2</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(2)
            }
            Action {
                text: qsTr("Transpose <b>-2</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(-2)
            }
            Action {
                text: qsTr("Transpose <b>+6</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(6)
            }
            Action {
                text: qsTr("Transpose <b>-6</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(-6)
            }
            Action {
                text: qsTr("Transpose <b>+12</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(12)
            }
            Action {
                text: qsTr("Transpose <b>-12</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestColumnTransposeAllPatterns(-12)
            }
            delegate: MenuItemDelegate {}
        }
        delegate: MenuItemDelegate {}
    }
    // In a sub-menu of their own, one or two entries for each kind, to keep the menu short
    Menu {
        title: qsTr("Automation")
        width: rootItem.width
        Action {
            text: qsTr("Add MIDI CC automation...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestColumnAddMidiCcAutomationDialog()
        }
        Action {
            text: qsTr("Edit MIDI CC automations...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestEditMidiCcAutomationsDialogByColumn()
        }
        MenuSeparator {}
        Action {
            text: qsTr("Add Pitch Bend automation...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestColumnAddPitchBendAutomationDialog()
        }
        Action {
            text: qsTr("Edit Pitch Bend automations...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestEditPitchBendAutomationsDialogByColumn()
        }
        MenuSeparator {}
        Action {
            text: qsTr("Add parameter automation...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestColumnAddParameterAutomationDialog()
        }
        Action {
            text: qsTr("Edit parameter automations...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestEditParameterAutomationsDialogByColumn()
        }
        delegate: MenuItemDelegate {}
    }
    MenuSeparator {}
    Action {
        text: qsTr("Add Note OFF")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestNoteOffAtColumnFirstLine()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Interpolate velocity...")
        enabled: !UiService.isPlaying()
        onTriggered: UiService.requestColumnVelocityInterpolationDialog()
    }
    Action {
        text: qsTr("Interpolate pan...")
        enabled: !UiService.isPlaying()
        onTriggered: UiService.requestColumnPanInterpolationDialog()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Insert a new column to the left")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestNewColumnToLeft()
    }
    Action {
        text: qsTr("Insert a new column to the right")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestNewColumnToRight()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Move column to the left")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestColumnMoveLeft()
    }
    Action {
        text: qsTr("Move column to the right")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestColumnMoveRight()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Delete current column")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestCurrentColumnDeletion()
    }
    delegate: MenuItemDelegate {}
}
