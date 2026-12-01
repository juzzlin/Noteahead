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

AnimatedDialog {
    id: root
    title: bassSynthTdController.displayName
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 900
    height: parent ? parent.height * Constants.largeDialogScale : 700

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    onAboutToShow: () => {
        bassSynthTdController.requestSettings();
    }

    footer: DialogButtonBox {
        DeviceMenuButton {
            controller: bassSynthTdController
            hostDialog: root
            // Reset role: the leftmost group of the box, and like Action it leaves the dialog open
            DialogButtonBox.buttonRole: DialogButtonBox.ResetRole
        }
        AppButton {
            text: qsTr("Ok")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        AppButton {
            text: qsTr("Cancel")
            implicitWidth: Constants.defaultButtonWidth
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        onAccepted: () => {
            bassSynthTdController.accept();
        }
        onRejected: () => {
            bassSynthTdController.reject();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 15

        BassSynthTdDialog_Presets {
        }

        RowLayout {
            id: mainRow
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 20

            // Fixed Sidebar: Global settings
            ScrollView {
                id: globalScrollView
                Layout.preferredWidth: 200
                Layout.fillHeight: true
                clip: true
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                BassSynthTdDialog_Global {
                    width: globalScrollView.availableWidth
                }
            }

            // Vertical Separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
            }

            // Synthesis Area
            ScrollView {
                id: synthesisScrollView
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    width: synthesisScrollView.availableWidth
                    spacing: 20

                    BassSynthTdDialog_Oscillator {
                        Layout.fillWidth: true
                    }

                    BassSynthTdDialog_Filter {
                        Layout.fillWidth: true
                    }

                    BassSynthTdDialog_Distortion {
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Virtual Keyboard
        VirtualKeyboard {
            controller: bassSynthTdController
            Layout.fillWidth: true
            Layout.topMargin: 10
            onNoteOnRequested: note => bassSynthTdController.playNote(note, UiService._activeVelocity / 127.0)
            onNoteOffRequested: note => bassSynthTdController.stopNote(note)
        }
    }
}
