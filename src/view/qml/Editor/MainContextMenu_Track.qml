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
    title: qsTr("Track")
    width: rootItem.width

    Action {
        text: qsTr("Settings...")
        onTriggered: UiService.requestTrackSettingsDialog(editorService.position.track)
    }
    // Muted at the play order position shown only, apart from the Mute button. Not a checkable
    // action: triggering one would break the binding of its check mark.
    Action {
        readonly property bool muted: {
            editorService.positionMutesRevision;
            return editorService.isTrackMutedAtPosition(editorService.songPosition, editorService.position.track);
        }
        text: (muted ? qsTr("Unmute at position %1") : qsTr("Mute at position %1")).arg(editorService.songPosition)
        enabled: !UiService.isPlaying()
        onTriggered: editorService.setTrackMutedAtPosition(editorService.songPosition, editorService.position.track, !muted)
    }
    MenuSeparator {}
    Action {
        text: qsTr("Cut")
        shortcut: "Shift+F3"
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestTrackCut()
    }
    Action {
        text: qsTr("Copy")
        shortcut: "Shift+F4"
        onTriggered: editorService.requestTrackCopy()
    }
    Action {
        text: qsTr("Paste")
        shortcut: "Shift+F5"
        enabled: !UiService.isPlaying() && editorService.hasTrackToPaste
        onTriggered: editorService.requestTrackPaste()
    }
    // A sub-menu rather than three more rows: flat, they made the menu taller than a 768 px window
    Menu {
        title: qsTr("In all patterns")
        width: rootItem.width
        Action {
            text: qsTr("Cut")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackCutAllPatterns()
        }
        Action {
            text: qsTr("Copy")
            onTriggered: editorService.requestTrackCopyAllPatterns()
        }
        Action {
            text: qsTr("Paste")
            enabled: !UiService.isPlaying() && editorService.hasTrackToPasteAllPatterns
            onTriggered: editorService.requestTrackPasteAllPatterns()
        }
        delegate: MenuItemDelegate {}
    }
    MenuSeparator {}
    // In a sub-menu of its own: eight steps each way, and the all-patterns ones under that, made the
    // menu taller than a small window. The shortcuts still work, as Qt finds the window of an action
    // in a sub-menu through its parent menus.
    Menu {
        title: qsTr("Transpose")
        width: rootItem.width
        Action {
            text: qsTr("Transpose <b>+1</b> semitones")
            shortcut: "Shift+F10"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(1)
        }
        Action {
            text: qsTr("Transpose <b>-1</b> semitones")
            shortcut: "Shift+F9"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(-1)
        }
        Action {
            text: qsTr("Transpose <b>+2</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(2)
        }
        Action {
            text: qsTr("Transpose <b>-2</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(-2)
        }
        Action {
            text: qsTr("Transpose <b>+6</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(6)
        }
        Action {
            text: qsTr("Transpose <b>-6</b> semitones")
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(-6)
        }
        Action {
            text: qsTr("Transpose <b>+12</b> semitones")
            shortcut: "Shift+F12"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(12)
        }
        Action {
            text: qsTr("Transpose <b>-12</b> semitones")
            shortcut: "Shift+F11"
            enabled: !UiService.isPlaying()
            onTriggered: editorService.requestTrackTranspose(-12)
        }
        MenuSeparator {}
        Menu {
            title: qsTr("Transpose in all patterns")
            width: rootItem.width
            Action {
                text: qsTr("Transpose <b>+1</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(1)
            }
            Action {
                text: qsTr("Transpose <b>-1</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(-1)
            }
            Action {
                text: qsTr("Transpose <b>+2</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(2)
            }
            Action {
                text: qsTr("Transpose <b>-2</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(-2)
            }
            Action {
                text: qsTr("Transpose <b>+6</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(6)
            }
            Action {
                text: qsTr("Transpose <b>-6</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(-6)
            }
            Action {
                text: qsTr("Transpose <b>+12</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(12)
            }
            Action {
                text: qsTr("Transpose <b>-12</b> semitones")
                enabled: !UiService.isPlaying()
                onTriggered: editorService.requestTrackTransposeAllPatterns(-12)
            }
            delegate: MenuItemDelegate {}
        }
        delegate: MenuItemDelegate {}
    }
    MenuSeparator {}
    // In a sub-menu of their own, one or two entries for each kind, to keep the menu short
    Menu {
        title: qsTr("Automation")
        width: rootItem.width
        Action {
            text: qsTr("Edit MIDI CC automations...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestEditMidiCcAutomationsDialogByTrack()
        }
        MenuSeparator {}
        Action {
            text: qsTr("Edit Pitch Bend automations...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestEditPitchBendAutomationsDialogByTrack()
        }
        MenuSeparator {}
        Action {
            text: qsTr("Add parameter automation...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestTrackAddParameterAutomationDialog()
        }
        Action {
            text: qsTr("Edit parameter automations...")
            enabled: !UiService.isPlaying()
            onTriggered: UiService.requestEditParameterAutomationsDialogByTrack()
        }
        delegate: MenuItemDelegate {}
    }
    MenuSeparator {}
    Action {
        text: qsTr("Add Note OFF")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestNoteOffAtTrackFirstLine()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Interpolate velocity...")
        enabled: !UiService.isPlaying()
        onTriggered: UiService.requestTrackVelocityInterpolationDialog()
    }
    Action {
        text: qsTr("Interpolate pan...")
        enabled: !UiService.isPlaying()
        onTriggered: UiService.requestTrackPanInterpolationDialog()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Insert a new track to the left")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestNewTrackToLeft()
    }
    Action {
        text: qsTr("Insert a new track to the right")
        shortcut: "Shift+I"
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestNewTrackToRight()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Move track to the left")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestTrackMoveLeft()
    }
    Action {
        text: qsTr("Move track to the right")
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestTrackMoveRight()
    }
    MenuSeparator {}
    Action {
        text: qsTr("Delete current track")
        shortcut: "Shift+D"
        enabled: !UiService.isPlaying()
        onTriggered: editorService.requestTrackDeletion()
    }
    delegate: MenuItemDelegate {}
}
