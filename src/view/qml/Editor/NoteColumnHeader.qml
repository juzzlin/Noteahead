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
import ".."
import "../ToolBar"

Rectangle {
    id: rootItem
    height: Constants.trackHeaderHeight
    width: parent.width
    color: themeService.trackHeaderBackgroundColor
    border.color: themeService.trackHeaderBorderColor
    border.width: Constants.trackBorderWidth
    signal columnSettingsDialogRequested
    signal invertedMuteRequested
    signal invertedSoloRequested
    signal muteRequested
    signal nameChanged(string name)
    signal soloRequested
    signal unmuteRequested
    signal unsoloRequested
    signal velocityScaleRequested
    property bool _focused: false
    property int _index: 0
    //! Armed for recording audio clips
    property bool armed: false
    signal disarmRequested
    function setFocused(focused: bool): void {
        _focused = focused;
    }
    function setIndex(index: int): void {
        _index = index;
    }
    function setName(name: string): void {
        nameField.text = name;
    }
    function setMuted(mute: bool): void {
        muteSoloButtons.setMuted(mute);
    }
    function setSoloed(solo: bool): void {
        muteSoloButtons.setSoloed(solo);
    }
    function setVelocityScale(value: int): void {
        velocityScaleWidget.value = value;
    }
    Row {
        anchors.fill: parent
        anchors.leftMargin: 2
        anchors.topMargin: 2
        anchors.bottomMargin: 2
        VelocityScale {
            id: velocityScaleWidget
            height: parent.height
            width: parent.height
            onClicked: rootItem.velocityScaleRequested()
            toolTipText: qsTr("Set velocity scale for this COLUMN, 0-100 %. All note velocities will be scaled according to this setting, taking into account the track-level scale.")
        }
        ToolBarButtonBase {
            id: columnSettingsButton
            height: parent.height
            width: height
            enabled: !UiService.isPlaying()
            onClicked: {
                rootItem.columnSettingsDialogRequested();
                focus = false;
            }
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Space) {
                    event.accepted = true;
                }
            }
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.timeout: Constants.toolTipTimeout
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Open column settings")
            Component.onCompleted: {
                setScale(0.8);
                setImageSource("../Graphics/settings.png");
            }
        }
        Item {
            id: armedIndicator
            visible: rootItem.armed
            height: parent.height
            width: height / 2
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.7
                height: width
                radius: width / 2
                color: "#ff0000"
            }
            MouseArea {
                id: armedMouseArea
                anchors.fill: parent
                hoverEnabled: true
                onClicked: if (!UiService.isPlaying()) {
                    rootItem.disarmRequested();
                }
            }
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.timeout: Constants.toolTipTimeout
            ToolTip.visible: armedMouseArea.containsMouse
            ToolTip.text: qsTr("Armed for recording: playing the song records onto this column. Click to disarm.")
        }
        TextField {
            id: nameField
            color: _focused ? "black" : themeService.trackHeaderTextColors[_index % themeService.trackHeaderTextColors.length]
            background: Rectangle {
                color: _focused ? themeService.trackHeaderTextColors[_index % themeService.trackHeaderTextColors.length] : "transparent"
                radius: 12
            }
            font.bold: _focused
            font.pixelSize: settingsService.trackHeaderFontSize
            font.family: "sans"
            height: parent.height
            width: Math.max(0, parent.width - muteSoloButtons.width - velocityScaleWidget.width - columnSettingsButton.width - (armedIndicator.visible ? armedIndicator.width : 0))
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            padding: 0  // Remove default padding
            onTextChanged: rootItem.nameChanged(text)
            Keys.onReturnPressed: {
                focus = false;
                UiService.requestFocusOnEditorView();
            }
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.timeout: Constants.toolTipTimeout
            ToolTip.visible: hovered
            ToolTip.text: text || qsTr("Set column name")
        }
        MuteSoloButtons {
            id: muteSoloButtons
            height: parent.height
            width: height / 2 + 10
        }
    }
    Component.onCompleted: {
        muteSoloButtons.invertedMuteRequested.connect(rootItem.invertedMuteRequested);
        muteSoloButtons.invertedSoloRequested.connect(rootItem.invertedSoloRequested);
        muteSoloButtons.muteRequested.connect(rootItem.muteRequested);
        muteSoloButtons.soloRequested.connect(rootItem.soloRequested);
        muteSoloButtons.unmuteRequested.connect(rootItem.unmuteRequested);
        muteSoloButtons.unsoloRequested.connect(rootItem.unsoloRequested);
    }
}
