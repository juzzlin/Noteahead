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
    title: audioTrackController.displayName
    modal: true
    focus: true
    width: parent ? parent.width * Constants.effectDialogScale : 600
    height: parent ? parent.height * Constants.defaultDialogScale : 440

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    onAboutToShow: () => {
        audioTrackController.requestSettings();
    }

    footer: DialogButtonBox {
        DeviceMenuButton {
            controller: audioTrackController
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
            audioTrackController.accept();
        }
        onRejected: () => {
            audioTrackController.reject();
        }
    }

    ScrollView {
        id: scrollView
        anchors.fill: parent
        anchors.margins: 15
        clip: true
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 15

            Label {
                text: qsTr("Plays the audio clips on its track. Record them with the record button in the toolbar, or import them from the Audio clips menu of a column.")
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Knob {
                label: qsTr("Gain")
                mapping: "decibel"
                mapMin: -30
                mapMax: 30
                value: audioTrackController.gain
                onMoved: v => audioTrackController.gain = v
                Layout.fillWidth: true
            }
            Knob {
                label: qsTr("Fader")
                mapping: "fader"
                value: audioTrackController.volume
                onMoved: v => audioTrackController.volume = v
                Layout.fillWidth: true
            }
            Knob {
                label: qsTr("Pan")
                mapping: "pan"
                value: audioTrackController.pan
                onMoved: v => audioTrackController.pan = v
                Layout.fillWidth: true
            }
        }
    }
}
