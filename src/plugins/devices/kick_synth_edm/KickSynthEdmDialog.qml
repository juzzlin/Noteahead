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
    title: kickSynthEdmController.displayName
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 920
    height: parent ? parent.height * Constants.largeDialogScale : 680

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    onAboutToShow: () => {
        kickSynthEdmController.requestSettings();
    }

    footer: DialogButtonBox {
        DeviceMenuButton {
            controller: kickSynthEdmController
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
            kickSynthEdmController.accept();
        }
        onRejected: () => {
            kickSynthEdmController.reject();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 12

        KickSynthEdmDialog_Presets {
            Layout.fillWidth: true
        }

        // Both layers as heard, with the envelope of the layer whose tab is open drawn over them, or
        // the spectrum of the hit or of the output
        DrumHitPreviewPanel {
            model: kickSynthEdmController.waveform
            dialogVisible: root.visible
            // Shorter in a short dialog: the knobs below need the room more than the picture does
            Layout.preferredHeight: Math.min(150, Math.max(70, root.height * 0.17))
        }

        // Horizontal separator under the waveform
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.separator
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 15

            // Global sidebar
            ScrollView {
                id: globalScrollView
                Layout.preferredWidth: 180
                Layout.fillHeight: true
                clip: true
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                KickSynthEdmDialog_Global {
                    width: globalScrollView.availableWidth
                }
            }

            // Vertical separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Theme.separator
            }

            // The layers and the LFO, a tab each, as the Synth has its own
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                StackLayout {
                    currentIndex: tabBar.currentIndex
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    // Every tab scrolls, so none of them sets the height: a short dialog shortens the
                    // tabs instead of pushing the tab bar and the keyboard out of it
                    Layout.preferredHeight: 0

                    KickSynthEdmDialog_Layer {
                        layerIndex: 0
                    }
                    KickSynthEdmDialog_Layer {
                        layerIndex: 1
                    }
                    ScrollView {
                        id: lfoScrollView
                        clip: true
                        ScrollBar.vertical.policy: ScrollBar.AsNeeded
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        KickSynthEdmDialog_Lfo {
                            width: lfoScrollView.availableWidth
                        }
                    }
                }

                AppTabBar {
                    id: tabBar
                    Layout.fillWidth: true
                    // The LFO tab leaves the envelope on the layer last shown
                    onCurrentIndexChanged: {
                        if (currentIndex < 2) {
                            kickSynthEdmController.selectedLayer = currentIndex;
                        }
                    }
                    AppTabButton {
                        text: qsTr("Layer A")
                    }
                    AppTabButton {
                        text: qsTr("Layer B")
                    }
                    AppTabButton {
                        text: qsTr("LFO")
                    }
                }
            }
        }

        VirtualKeyboard {
            controller: kickSynthEdmController
            Layout.fillWidth: true
            Layout.topMargin: 8
            onNoteOnRequested: note => kickSynthEdmController.playNote(note, UiService._activeVelocity / 127.0)
            onNoteOffRequested: note => kickSynthEdmController.stopNote(note)
        }
    }
}
