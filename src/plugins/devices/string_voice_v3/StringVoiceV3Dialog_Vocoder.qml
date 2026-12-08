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
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15
import QtQuick.Window 2.15
import Noteahead 1.0
import "../Components"

ColumnLayout {
    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop
    spacing: 12

    SectionHeading {
        text: qsTr("Vocoder")
        Layout.alignment: Qt.AlignLeft
        Layout.topMargin: 5
    }

    CheckBox {
        text: qsTr("Enable Vocoder")
        checked: stringVoiceV3Controller.vocoderEnabled
        onToggled: stringVoiceV3Controller.vocoderEnabled = checked
        Layout.fillWidth: true
    }

    ColumnLayout {
        Layout.fillWidth: true
        enabled: stringVoiceV3Controller.vocoderEnabled
        spacing: 4

        Label {
            text: qsTr("Modulator:")
        }

        ComboBox {
            id: sideChainCombo
            model: {
                // A JS block is not a translation binding, so a language change does not re-evaluate it
                // on its own. Reading the active language makes the dependency explicit.
                languageService.activeLanguage;
                deviceRackController.revision;
                let items = [qsTr("None")];
                for (let i = 0; i < deviceRackController.deviceCount; i++) {
                    // The type and the tracks are what identify a source, the way the Device Rack names one.
                    // An empty slot has neither and stays a bare number.
                    const typeName = deviceRackController.deviceTypeName(i);
                    const trackNames = deviceRackController.trackNames(i);
                    if (typeName === "") {
                        items.push(qsTr("Device %1").arg(i + 1));
                    } else if (trackNames === "") {
                        items.push(qsTr("Device %1: %2").arg(i + 1).arg(typeName));
                    } else {
                        items.push(qsTr("Device %1: %2 — %3").arg(i + 1).arg(typeName).arg(trackNames));
                    }
                }
                return items;
            }
            // The labels name the device and the tracks it plays on, so they run long: the list
            // opens as wide as its longest entry, as far as the window allows, rather than eliding
            // them all to the box's width.
            popup.width: Math.max(width, Math.min(longestLabelWidth + 2 * edgeMargin + leftPadding + rightPadding, (Window.width > 0 ? Window.width : 1024) - 2 * edgeMargin))
            popup.leftMargin: edgeMargin
            popup.rightMargin: edgeMargin
            readonly property int edgeMargin: 10
            readonly property real longestLabelWidth: model.reduce((widest, label) => Math.max(widest, labelMetrics.advanceWidth(label)), 0)
            FontMetrics {
                id: labelMetrics
                font: sideChainCombo.font
            }
            ToolTip.visible: hovered && currentIndex > 0 && contentItem.truncated === true
            ToolTip.text: displayText
            ToolTip.delay: Constants.toolTipDelay
            currentIndex: stringVoiceV3Controller.vocoderSidechain + 1
            onActivated: index => stringVoiceV3Controller.vocoderSidechain = index - 1
            Layout.fillWidth: true
        }
    }
}
