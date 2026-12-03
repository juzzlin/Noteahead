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
    title: "<strong>" + qsTr("Effects Gallery") + "</strong>"
    modal: true
    focus: true
    width: parent ? parent.width * Constants.largeDialogScale : 800
    height: parent ? parent.height * Constants.largeDialogScale : 600

    property int slotIndex: -1

    // Starts over every time, so the field never hides an entry the user is about to look for
    onAboutToShow: filterField.text = ""
    onOpened: filterField.forceActiveFocus()

    Universal.theme: Universal.Dark
    Universal.accent: themeService.accentColor

    background: Rectangle {
        color: Theme.surfaceDialog
        border.color: Theme.borderSubtle
        radius: 2
    }

    // The filter shares the row with the buttons, so the list keeps the whole height
    footer: RowLayout {
        spacing: 0
        TextField {
            id: filterField
            placeholderText: qsTr("Filter effects by name, category or keyword")
            Layout.fillWidth: true
            Layout.leftMargin: 24
            // Centred on the buttons, which the box's padding keeps off the row's centre
            Layout.topMargin: buttonBox.topPadding - buttonBox.bottomPadding
            selectByMouse: true
            ToolTip.visible: hovered
            ToolTip.delay: Constants.toolTipDelay
            ToolTip.text: qsTr("word: anywhere, also inside a word") + "\n" + qsTr("foo bar, foo+bar: both, in any order") + "\n" + qsTr("-word: not at all") + "\n" + qsTr("\"two words\": together, in this order") + "\n" + qsTr("a OR b, a | b: either")
            // Enter takes the first match, so typing a few letters of a name is enough
            onAccepted: {
                if (effectListView.count > 0) {
                    const first = effectListView.model[0];
                    effectRackController.setEffect(root.slotIndex, first.typeId);
                    root.accept();
                }
            }
        }
        DialogButtonBox {
            id: buttonBox
            leftPadding: 12
            // Import and Copy only show for a slot, so the box is as wide as the buttons it shows
            readonly property int buttonCount: root.slotIndex !== -1 ? 3 : 1
            Layout.preferredWidth: leftPadding + buttonCount * Constants.defaultButtonWidth + (buttonCount - 1) * spacing + rightPadding
            alignment: Qt.AlignRight
            background: null
            onAccepted: root.accept()
            AppButton {
                text: qsTr("Import...")
                implicitWidth: Constants.defaultButtonWidth
                visible: root.slotIndex !== -1
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: {
                    root.accept();
                    UiService.requestImportEffectSettings(root.slotIndex);
                }
            }
            AppButton {
                text: qsTr("Copy...")
                implicitWidth: Constants.defaultButtonWidth
                visible: root.slotIndex !== -1
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: {
                    root.accept();
                    UiService.requestCopyEffectDialog(root.slotIndex);
                }
            }
            AppButton {
                text: qsTr("Ok")
                implicitWidth: Constants.defaultButtonWidth
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20

        Label {
            text: qsTr("Select Effect")
            font.bold: true
            font.pixelSize: Theme.titlePixelSize
            color: Theme.headingText
            Layout.alignment: Qt.AlignHCenter
        }

        ListView {
            id: effectListView
            model: {
                // The categories are translated in C++, and the filtering is done there
                languageService.activeLanguage;
                return effectRackController.availableEffects(filterField.text);
            }
            property int hoveredIndex: -1
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 10
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                width: effectListView.width
                height: 50
                color: (effectListView.hoveredIndex === index && root.activeFocus) ? themeService.accentColor : Theme.surfacePanel
                radius: 5
                border.color: Theme.borderStrong
                MouseArea {
                    id: mouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onEntered: effectListView.hoveredIndex = index
                    onExited: effectListView.hoveredIndex = -1
                    onClicked: {
                        effectListView.hoveredIndex = -1;
                        effectRackController.setEffect(root.slotIndex, modelData.typeId);
                        root.accept();
                    }
                }
                Row {
                    id: entryRow
                    readonly property bool highlighted: effectListView.hoveredIndex === index && root.activeFocus
                    anchors.centerIn: parent
                    spacing: 6
                    Text {
                        id: nameText
                        text: modelData.name
                        color: "white"
                        font.pointSize: 12
                        font.bold: entryRow.highlighted
                    }
                    // In the accent and smaller, as a knob's label: the name is what is read first
                    Text {
                        text: modelData.category
                        // The highlighted row is filled with the accent, so the category would vanish
                        color: entryRow.highlighted ? "white" : themeService.accentColor
                        font.pixelSize: 11
                        anchors.baseline: nameText.baseline
                    }
                    // The keyword that found it, when the name and category did not: a hit for a
                    // word the row does not show would otherwise look wrong
                    Text {
                        visible: modelData.matchedKeyword !== ""
                        text: "· " + modelData.matchedKeyword
                        color: entryRow.highlighted ? "white" : Theme.textSecondary
                        font.pixelSize: 11
                        font.italic: true
                        anchors.baseline: nameText.baseline
                    }
                }
            }
        }

        AppButton {
            text: qsTr("Clear Slot")
            Layout.fillWidth: true
            visible: root.slotIndex !== -1 && effectRackController.effectType(root.slotIndex) !== ""
            onClicked: {
                effectRackController.clearEffect(root.slotIndex);
                root.accept();
            }
        }
    }
}
