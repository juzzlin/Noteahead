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

//! The gain and the fades of an audio clip.
AnimatedDialog {
    id: root
    title: "<strong>" + qsTr("Audio clip level and fades") + "</strong>"
    modal: true
    width: parent ? parent.width * Constants.defaultDialogScale : 400
    standardButtons: Dialog.Ok | Dialog.Cancel

    property int trackIndex: 0
    property int columnIndex: 0
    property int audioClipId: 0

    function openFor(trackIndex: int, columnIndex: int, audioClipId: int): void {
        const levels = audioClipService.audioClipLevels(trackIndex, columnIndex, audioClipId);
        if (levels.gainTenths === undefined) {
            return;
        }
        root.trackIndex = trackIndex;
        root.columnIndex = columnIndex;
        root.audioClipId = audioClipId;
        gainSpinBox.value = levels.gainTenths;
        fadeInSpinBox.to = levels.durationMs;
        fadeInSpinBox.value = levels.fadeInMs;
        fadeOutSpinBox.to = levels.durationMs;
        fadeOutSpinBox.value = levels.fadeOutMs;
        allClipsCheckBox.visible = levels.hasOtherClips;
        // Gains set apart are not to be evened out by a change of a fade
        allClipsCheckBox.checked = levels.hasOtherClips && levels.hasOneGain;
        root.open();
    }

    onAccepted: audioClipService.setAudioClipLevels(root.trackIndex, root.columnIndex, root.audioClipId, gainSpinBox.value, allClipsCheckBox.checked, fadeInSpinBox.value, fadeOutSpinBox.value)

    contentItem: GridLayout {
        columns: 2
        columnSpacing: 10
        rowSpacing: 10
        Label {
            text: qsTr("Gain (dB):")
        }
        SpinBox {
            id: gainSpinBox
            from: audioClipService.minGainTenths()
            to: audioClipService.maxGainTenths()
            stepSize: 5
            editable: true
            focus: true
            validator: DoubleValidator {
                bottom: gainSpinBox.from / 10
                top: gainSpinBox.to / 10
                decimals: 1
                notation: DoubleValidator.StandardNotation
            }
            textFromValue: (value, locale) => Number(value / 10).toLocaleString(locale, "f", 1)
            valueFromText: (text, locale) => Math.round(Number.fromLocaleString(locale, text) * 10)
            Layout.fillWidth: true
        }
        CheckBox {
            id: allClipsCheckBox
            text: qsTr("Same gain for every clip of this recording")
            Layout.column: 1
            Layout.row: 1
        }
        Label {
            text: qsTr("Fade in (ms):")
            Layout.column: 0
            Layout.row: 2
        }
        SpinBox {
            id: fadeInSpinBox
            stepSize: 10
            editable: true
            Layout.column: 1
            Layout.row: 2
            Layout.fillWidth: true
        }
        Label {
            text: qsTr("Fade out (ms):")
            Layout.column: 0
            Layout.row: 3
        }
        SpinBox {
            id: fadeOutSpinBox
            stepSize: 10
            editable: true
            Layout.column: 1
            Layout.row: 3
            Layout.fillWidth: true
        }
    }
}
