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
    title: stringVoiceV4Controller.displayName
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 1400
    height: parent ? parent.height * Constants.largeDialogScale : 700

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    onAboutToShow: () => {
        stringVoiceV4Controller.requestSettings();
    }

    footer: DialogButtonBox {
        DeviceMenuButton {
            controller: stringVoiceV4Controller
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
            stringVoiceV4Controller.accept();
        }
        onRejected: () => {
            stringVoiceV4Controller.reject();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 12

        StringVoiceV4Dialog_Presets {
        }

        RowLayout {
            id: mainRow
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 20

            // Global settings
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                Layout.alignment: Qt.AlignTop

                ScrollView {
                    id: globalScrollView
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    StringVoiceV4Dialog_Global {
                        width: globalScrollView.availableWidth
                    }
                }
            }

            // Vertical Separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
            }

            // Ensemble section
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                Layout.alignment: Qt.AlignTop

                ScrollView {
                    id: ensembleScrollView
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    StringVoiceV4Dialog_Ensemble {
                        width: ensembleScrollView.availableWidth
                    }
                }
            }

            // Vertical Separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
            }

            // Strings section
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                Layout.alignment: Qt.AlignTop

                ScrollView {
                    id: stringsScrollView
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    StringVoiceV4Dialog_Strings {
                        width: stringsScrollView.availableWidth
                    }
                }
            }

            // Vertical Separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
            }

            // Voice Section
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                Layout.alignment: Qt.AlignTop

                ScrollView {
                    id: voiceScrollView
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    StringVoiceV4Dialog_Voice {
                        width: voiceScrollView.availableWidth
                    }
                }
            }

            // Vertical Separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
            }

            // Balance, Velocity, and Vocoder
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                Layout.alignment: Qt.AlignTop

                ScrollView {
                    id: balanceScrollView
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        width: balanceScrollView.availableWidth
                        spacing: 12

                        StringVoiceV4Dialog_Balance {
                            Layout.fillWidth: true
                        }

                        LayoutSeparator {
                            Layout.fillWidth: true
                            Layout.topMargin: 8
                        }

                        StringVoiceV4Dialog_Velocity {
                            Layout.fillWidth: true
                        }

                        LayoutSeparator {
                            Layout.fillWidth: true
                            Layout.topMargin: 8
                        }

                        StringVoiceV4Dialog_Vocoder {
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }

        // Virtual Keyboard
        VirtualKeyboard {
            controller: stringVoiceV4Controller
            Layout.fillWidth: true
            Layout.topMargin: 10
            onNoteOnRequested: note => stringVoiceV4Controller.playNote(note, UiService._activeVelocity / 127.0)
            onNoteOffRequested: note => stringVoiceV4Controller.stopNote(note)
        }
    }
}
