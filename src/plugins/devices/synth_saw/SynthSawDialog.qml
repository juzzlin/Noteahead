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
    title: synthSawController.displayName
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 1020
    height: parent ? parent.height * Constants.largeDialogScale : 820

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    onAboutToShow: () => {
        synthSawController.requestSettings();
    }

    footer: DialogButtonBox {
        DeviceMenuButton {
            controller: synthSawController
            hostDialog: root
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
            synthSawController.accept();
        }
        onRejected: () => {
            synthSawController.reject();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 10

        SynthSawDialog_Presets {
        }

        RowLayout {
            id: mainRow
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            readonly property real sidebarWidth: parent.width * 0.19
            readonly property real synthAreaWidth: parent.width - sidebarWidth - separator.width - 20
            readonly property real moduleWidth: (synthAreaWidth - (20 * 2) - 30) / 3

            ScrollView {
                id: globalScrollView
                Layout.preferredWidth: mainRow.sidebarWidth
                Layout.fillHeight: true
                clip: true
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                SynthSawDialog_Global {
                    width: globalScrollView.availableWidth
                }
            }

            Rectangle {
                id: separator
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
                Layout.leftMargin: 10
                Layout.rightMargin: 10
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                // Live oscillator shape strip updates immediately with morph, curve, tilt, and character
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 68
                    color: Theme.surfacePanel
                    border.color: Theme.borderSubtle
                    radius: 2

                    OscilloscopeRenderer {
                        anchors.fill: parent
                        anchors.margins: 4
                        samples: synthSawController.oscillatorPreview
                        accentColor: themeService.accentColor
                        gain: 0.9
                        showGrid: true
                    }

                    Label {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.margins: 6
                        text: {
                            const m = synthSawController.modelMorph / Constants.uiInternalScaling * 3.0;
                            if (m < 0.5) {
                                return qsTr("01 Fourier / Gibbs");
                            }
                            if (m < 1.5) {
                                return qsTr("02 Lanczos Smooth");
                            }
                            if (m < 2.5) {
                                return qsTr("03 PolyBLEP");
                            }
                            return qsTr("04 Curved Ramp");
                        }
                        font.pixelSize: 10
                        color: Theme.textSecondary
                    }
                }

                StackLayout {
                    currentIndex: synthTabBar.currentIndex
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.bottomMargin: 6

                    ScrollView {
                        clip: true
                        GridLayout {
                            columns: 3
                            columnSpacing: 20
                            width: parent.width - 20
                            SynthSawDialog_Oscillator {
                                section: "saw"
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                            SynthSawDialog_Oscillator {
                                section: "sub"
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                            SynthSawDialog_Unison {
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                        }
                    }

                    ScrollView {
                        clip: true
                        GridLayout {
                            columns: 3
                            columnSpacing: 20
                            width: parent.width - 20
                            SynthSawDialog_Filter {
                                section: "main"
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                            SynthSawDialog_Envelopes {
                                section: "amp"
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                            SynthSawDialog_Envelopes {
                                section: "filter"
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                        }
                    }

                    ScrollView {
                        clip: true
                        GridLayout {
                            columns: 3
                            columnSpacing: 20
                            width: parent.width - 20
                            SynthSawDialog_Filter {
                                section: "mod"
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                            SynthSawDialog_Mod {
                                slotIndex: 1
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                            SynthSawDialog_Mod {
                                slotIndex: 2
                                Layout.preferredWidth: mainRow.moduleWidth
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                            }
                        }
                    }

                    SynthSawDialog_Scope {
                        scopeActive: root.visible && synthTabBar.currentIndex === 3
                    }
                }

                AppTabBar {
                    id: synthTabBar
                    Layout.fillWidth: true
                    AppTabButton {
                        text: qsTr("Oscillator & Unison")
                    }
                    AppTabButton {
                        text: qsTr("Filter & Envelopes")
                    }
                    AppTabButton {
                        text: qsTr("Modulation")
                    }
                    AppTabButton {
                        text: qsTr("Scope")
                    }
                }
            }
        }

        VirtualKeyboard {
            controller: synthSawController
            Layout.fillWidth: true
            Layout.topMargin: 8
            onNoteOnRequested: note => synthSawController.playNote(note, UiService._activeVelocity / 127.0)
            onNoteOffRequested: note => synthSawController.stopNote(note)
        }
    }
}
