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
import "../Components"

FittedMenu {
    title: qsTr("&View")
    // The sequences are registered as application shortcuts in Main.qml. See ShortcutHintAction.
    ShortcutHintAction {
        text: qsTr("Device rack...")
        shortcutHint: "Ctrl+D"
        onTriggered: applicationService.requestDeviceRackDialog()
    }
    ShortcutHintAction {
        text: qsTr("Performance panel")
        shortcutHint: "Ctrl+P"
        checkable: true
        checked: settingsService.performancePanelEnabled
        // Triggering has already flipped checked, which broke the binding Ctrl+P relies on
        onTriggered: {
            settingsService.performancePanelEnabled = checked;
            checked = Qt.binding(() => settingsService.performancePanelEnabled);
        }
    }
    MenuSeparator {}
    ShortcutHintAction {
        text: qsTr("Zoom in")
        shortcutHint: "Ctrl++"
        enabled: settingsService.visibleLines > settingsService.minVisibleLines
        onTriggered: settingsService.zoomEditor(1)
    }
    ShortcutHintAction {
        text: qsTr("Zoom out")
        shortcutHint: "Ctrl+-"
        enabled: settingsService.visibleLines < settingsService.maxVisibleLines
        onTriggered: settingsService.zoomEditor(-1)
    }
    ShortcutHintAction {
        text: qsTr("Reset zoom")
        shortcutHint: "Ctrl+0"
        onTriggered: settingsService.resetEditorZoom()
    }
    MenuSeparator {}
    ShortcutHintAction {
        text: qsTr("Master effect rack...")
        shortcutHint: "Ctrl+B"
        onTriggered: applicationService.requestMasterEffectsDialog()
    }
    ShortcutHintAction {
        text: qsTr("Mixer...")
        shortcutHint: "Ctrl+M"
        onTriggered: UiService.requestMixerDialog()
    }
    MenuSeparator {}
    ShortcutHintAction {
        text: qsTr("Song Overview...")
        shortcutHint: "Ctrl+Shift+O"
        onTriggered: UiService.requestSongOverviewDialog()
    }
    Action {
        text: qsTr("Audio Overview...")
        onTriggered: UiService.requestAudioOverviewDialog()
    }
    ShortcutHintAction {
        text: qsTr("Mixing Overview...")
        shortcutHint: "Ctrl+Shift+M"
        onTriggered: UiService.requestMixingOverviewDialog()
    }
    delegate: MenuItemDelegate {}
}
