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
import ".."

ListView {
    id: effectListView
    required property var hostDialog
    property int meterPoll: 0
    property bool showSendChain: false
    property int hoveredIndex: -1

    model: effectRackController.effectCount
    clip: true
    spacing: 10
    ScrollBar.vertical: ScrollBar {}

    delegate: Rectangle {
        width: effectListView.width
        height: 60
        color: (effectListView.hoveredIndex === index && effectListView.hostDialog.activeFocus) ? themeService.accentColor : Theme.surfacePanel
        radius: 5
        border.color: Theme.borderStrong
        readonly property string effectType: {
            effectRackController.revision;
            return effectRackController.effectType(index);
        }
        // Only a send bus has a chain: an insert rack is already a chain of its own.
        readonly property bool hasChain: effectListView.showSendChain && effectType !== ""
        readonly property int chainedCount: {
            effectRackController.revision;
            return hasChain ? effectRackController.sendChainEffectCount(index) : 0;
        }

        Menu {
            id: manageMenu
            delegate: MenuItemDelegate {}
            MenuItem {
                text: qsTr("Move Up")
                enabled: index > 0
                onClicked: effectRackController.moveEffectUp(index)
            }
            MenuItem {
                text: qsTr("Move Down")
                enabled: index < effectRackController.effectCount - 1
                onClicked: effectRackController.moveEffectDown(index)
            }
            MenuItem {
                text: qsTr("Move to Top")
                enabled: index > 0
                onClicked: effectRackController.moveEffectToTop(index)
            }
            MenuItem {
                text: qsTr("Move to Bottom")
                enabled: index < effectRackController.effectCount - 1
                onClicked: effectRackController.moveEffectToBottom(index)
            }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Export Settings...")
                onClicked: UiService.requestExportEffectSettings(index, effectType)
            }
            MenuItem {
                text: qsTr("Import Settings...")
                onClicked: UiService.requestImportEffectSettings(index)
            }
        }
        MouseArea {
            id: mouseArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            // The buttons on the row take the left button themselves, but they do not want
            // the right one, so it falls through to here wherever it is pressed on the row
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onEntered: effectListView.hoveredIndex = index
            onExited: effectListView.hoveredIndex = -1
            onClicked: mouse => {
                if (mouse.button === Qt.RightButton) {
                    if (effectType !== "") {
                        manageMenu.popup();
                    }
                    return;
                }
                effectListView.hoveredIndex = -1;
                effectDialogLauncher.open(effectType, index);
            }
        }
        RowLayout {
            anchors.fill: parent
            anchors.margins: 15
            Text {
                text: {
                    effectRackController.revision;
                    effectListView.meterPoll;
                    if (effectType === "")
                        return "";
                    const name = effectRackController.effectDisplayName(effectType);
                    const summary = effectRackController.effectParametersSummary(index);
                    const row = qsTr("Slot %1: %2 %3").arg(index + 1).arg(name).arg(summary);
                    // Not translated: an arrow and a count, the way the parameter summaries
                    // beside it carry their units.
                    return chainedCount > 0 ? row + "  → " + chainedCount : row;
                }
                color: "white"
                font.pointSize: 13
                font.bold: effectListView.hoveredIndex === index && effectListView.hostDialog.activeFocus
                // The controls on the row have fixed widths, so the summary is what gives
                // way on a narrow rack instead of running over them
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                elide: Text.ElideRight
                visible: effectType !== ""
            }
            Image {
                source: "../Graphics/add_box.png"
                sourceSize.width: 32
                sourceSize.height: 32
                Layout.alignment: Qt.AlignCenter
                visible: effectType === ""
                opacity: (effectListView.hoveredIndex === index && effectListView.hostDialog.activeFocus) ? 1.0 : 0.5
            }
            EffectEnabledCheckBox {
                effectIndex: index
                visible: effectType !== ""
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
            }
            AppButton {
                text: qsTr("Chain")
                Layout.preferredWidth: 80
                visible: hasChain
                onClicked: UiService.requestSendChainEffectsDialog(index, effectRackController.effectDisplayName(effectType))
                ToolTip.visible: hovered
                ToolTip.delay: Constants.toolTipDelay
                ToolTip.timeout: Constants.toolTipTimeout
                ToolTip.text: qsTr("Add effects after this send, to shape what it returns. The send itself stays the one that keeps the dry signal out of the return.")
            }
            AppButton {
                id: manageButton
                text: qsTr("Manage")
                Layout.preferredWidth: 80
                visible: effectType !== ""
                onClicked: manageMenu.popup(manageButton, 0, manageButton.height)
            }
            AppButton {
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                visible: effectType !== ""
                flat: true
                padding: 0
                Image {
                    source: "../Graphics/delete.png"
                    anchors.fill: parent
                    anchors.margins: 4
                    sourceSize.width: 24
                    sourceSize.height: 24
                    fillMode: Image.PreserveAspectFit
                    opacity: parent.hovered ? 1.0 : 0.6
                }
                onClicked: effectRackController.clearEffect(index)
            }
        }
    }
}
