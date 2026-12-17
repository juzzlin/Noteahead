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
import "../Components"

SectionBox {
    title: qsTr("General")
    width: parent.width
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 10

        SectionBox {
            title: qsTr("Editor")
            Layout.fillWidth: true
            // Every section's grid is a label column and a control column of equal weight, so that the
            // controls of all sections start at the same x whatever their labels say
            GridLayout {
                columns: 2
                rows: 13
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Number of lines visible:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    id: visibleLinesSpinBox
                    from: settingsService.minVisibleLines
                    to: settingsService.maxVisibleLines
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    value: settingsService.visibleLines
                    editable: true
                    onValueChanged: settingsService.setVisibleLines(value)
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Set number of visible lines in the editor view") + " " + qsTr("Ctrl+wheel over the editor, Ctrl++ and Ctrl+- change it too.")
                }
                Label {
                    text: qsTr("Track header font size:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    id: trackHeaderFontSizeSpinBox
                    from: 8
                    to: 64
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    value: settingsService.trackHeaderFontSize
                    editable: true
                    onValueChanged: settingsService.setTrackHeaderFontSize(value)
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Set font size for track/column headers")
                }
                Label {
                    text: qsTr("Pattern Peek:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 2
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: patternPeekCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 2
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.patternPeekEnabled
                    onCheckedChanged: settingsService.setPatternPeekEnabled(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Show a dimmed glimpse of the previous/next patterns in the editor's offset areas")
                }
                Label {
                    text: qsTr("Spell notes by key:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 3
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: spellNotesByKeyCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 3
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.spellNotesByKey
                    onCheckedChanged: settingsService.setSpellNotesByKey(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Write black keys as sharps or flats by the key the song is detected to be in, e.g. Db3 in Ab major. When off, they are always sharps.")
                }
                Label {
                    text: qsTr("Automation display:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 4
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                ComboBox {
                    id: automationDisplayModeComboBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 4
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    model: [qsTr("Tint"), qsTr("Curve")]
                    currentIndex: settingsService.automationDisplayMode
                    onActivated: i => settingsService.automationDisplayMode = i
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Tint colours each automated line by its value. Curve draws every automation on the column as its own vertical trace, value running left to right.")
                }
                Label {
                    text: qsTr("Automation line thickness:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 5
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    id: automationCurveThicknessSpinBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 5
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    // Tenths of a pixel: the useful range is finer than a whole pixel
                    from: 5
                    to: 50
                    stepSize: 5
                    editable: true
                    enabled: settingsService.automationDisplayMode === 1
                    value: settingsService.automationCurveThicknessTenths
                    onValueModified: settingsService.automationCurveThicknessTenths = value
                    textFromValue: function (value, locale) {
                        return Number(value / 10).toLocaleString(locale, 'f', 1);
                    }
                    valueFromText: function (text, locale) {
                        return Number.fromLocaleString(locale, text) * 10;
                    }
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Width of a drawn automation curve, in pixels")
                }
                LayoutSeparator {
                    Layout.row: 6
                    Layout.columnSpan: 2
                }
                Label {
                    text: qsTr("Adaptive Track Count:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 7
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: autoTrackCountCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 7
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.autoTrackCount
                    onCheckedChanged: settingsService.setAutoTrackCount(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Automatically adjust the number of visible tracks/units based on window width")
                }
                Label {
                    text: qsTr("Bottom Bar Tips:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 8
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: tipsCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 8
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.tipsEnabled
                    onCheckedChanged: settingsService.setTipsEnabled(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Show keyboard tips in the left half of the bottom bar. When off, notifications use the whole bar")
                }
                LayoutSeparator {
                    Layout.row: 9
                    Layout.columnSpan: 2
                }
                Label {
                    text: qsTr("Auto-add columns (step recording):")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 10
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: autoAddColumnsStepCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 10
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.autoAddColumnsOnStepRecording
                    onToggled: settingsService.autoAddColumnsOnStepRecording = checked
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Spread simultaneous held notes in step mode across columns, auto-adding columns when needed, and advance by Step once all keys are released")
                }
                Label {
                    text: qsTr("Auto-add columns (live recording):")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 11
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: autoAddColumnsLiveCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 11
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.autoAddColumnsOnLiveRecording
                    onToggled: settingsService.autoAddColumnsOnLiveRecording = checked
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Spread simultaneous or overlapping notes while playing across free columns, auto-adding columns when needed")
                }
                Label {
                    text: qsTr("Max auto-added columns:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 12
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    id: maxAutoAddColumnsSpinBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 12
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    from: settingsService.minMaxAutoAddColumns
                    to: settingsService.maxMaxAutoAddColumns
                    editable: true
                    enabled: settingsService.autoAddColumnsOnStepRecording || settingsService.autoAddColumnsOnLiveRecording
                    value: settingsService.maxAutoAddColumns
                    onValueModified: settingsService.maxAutoAddColumns = value
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Maximum number of columns a track automatically expands to when recording simultaneous notes")
                }
            }
        }

        SectionBox {
            title: qsTr("Session Timer")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Idle timeout (min):")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                SpinBox {
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    from: 1
                    to: 60
                    stepSize: 1
                    editable: true
                    value: settingsService.idleTimeoutMinutes
                    Keys.onReturnPressed: focus = false
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Minutes without input or playback after which the session timer stops counting")
                    onValueModified: settingsService.idleTimeoutMinutes = value
                }
            }
        }

        SectionBox {
            title: qsTr("Playback")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Disable UI updates during playback:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: uiUpdatesDisabledCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.uiUpdatesDisabledDuringPlayback
                    onCheckedChanged: settingsService.setUiUpdatesDisabledDuringPlayback(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Reduces CPU usage by disabling UI updates (except time) during playback")
                }
            }
        }

        SectionBox {
            title: qsTr("Updates")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Check for new versions:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: checkForNewVersionsCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.checkForNewVersions
                    onCheckedChanged: settingsService.setCheckForNewVersions(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("At most once a day, ask GitHub for the latest release of Noteahead. Nothing but the request is sent. When off, Noteahead connects only when you choose Help > Check for New Version.")
                }
            }
        }

        SectionBox {
            title: qsTr("Version History")
            Layout.fillWidth: true
            GridLayout {
                columns: 2
                rows: 1
                anchors.left: parent.left
                anchors.right: parent.right
                Label {
                    text: qsTr("Commit on save:")
                    Layout.column: 0
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                }
                CheckBox {
                    id: commitOnSaveCheckBox
                    Layout.column: 1
                    Layout.columnSpan: 1
                    Layout.row: 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    checked: settingsService.commitOnSave
                    onCheckedChanged: settingsService.setCommitOnSave(checked)
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("When the song is in a Git repository, saving also commits it, with a message that says what changed. Only the song file is committed.")
                }
            }
        }
    }
}
