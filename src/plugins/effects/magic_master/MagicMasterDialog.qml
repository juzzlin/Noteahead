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

EffectDialog {
    id: root
    title: "<strong>" + qsTr("Magic Master (Slot %1)").arg(effectIndex + 1) + "</strong>"
    width: parent ? parent.width * Constants.defaultDialogScale : 880
    height: parent ? parent.height * Constants.defaultDialogScale : 640

    property real currentShortTermLufs: -70.0
    property real currentIntegratedLufs: -70.0
    property real currentTruePeakHoldDb: -70.0
    property real currentBoostDb: 4.8
    property bool currentCalibrated: false
    property string currentSummary: ""

    property real currentSubHpfHz: 28.0
    property real currentMonoBassHz: 125.0
    property list<real> currentEqBands: [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]
    property list<bool> currentEqBandLimited: [false, false, false, false, false, false, false]
    property list<string> currentEqBandTooltips: ["", "", "", "", "", "", ""]
    property bool currentHasAutoEqLimitWarning: false
    property string currentLimitWarningSummary: ""
    property string currentLimitWarningDetails: ""
    property real currentAutoEqMoveDb: 0.0
    property real currentAutoEqScaleDb: 6.0
    property real currentResCutDb: 0.0
    property real currentMbLowGrDb: 0.0
    property real currentMbMidGrDb: 0.0
    property real currentMbHighGrDb: 0.0
    property real currentStereoCorr: 1.0
    property real currentStereoWidthPct: 100.0
    property real currentClipGrDb: 0.0
    property real currentLimGrDb: 0.0
    property string calibrationStatusMessage: ""

    readonly property real ceilingDb: {
        effectRackController.revision;
        return -6.0 + effectRackController.parameterValue(root.effectIndex, NahdXml.ceiling) * 6.0;
    }

    readonly property bool subEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.subCleanEnabled) > 0.5;
    }
    readonly property bool eqEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.eqEnabled) > 0.5;
    }
    //! 0 = Default, 1 = Gentle, 2 = Wide
    readonly property int eqMode: {
        effectRackController.revision;
        return Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.eqGentle));
    }
    readonly property int tameMode: {
        effectRackController.revision;
        return Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.resonanceEnabled));
    }
    readonly property bool mbEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.multibandEnabled) > 0.5;
    }
    readonly property bool stereoEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.stereoEnabled) > 0.5;
    }
    readonly property bool clipperEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.clipperEnabled) > 0.5;
    }
    readonly property bool limiterEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.limiterEnabled) > 0.5;
    }
    readonly property bool truePeakEnabled: {
        effectRackController.revision;
        return effectRackController.parameterValue(root.effectIndex, NahdXml.truePeak) > 0.5;
    }

    function refreshTelemetry(): void {
        root.currentShortTermLufs = mmModel.shortTermLufs();
        root.currentIntegratedLufs = mmModel.integratedLufs();
        root.currentTruePeakHoldDb = mmModel.truePeakHoldDb();
        root.currentBoostDb = mmModel.limiterBoostDb();
        root.currentCalibrated = mmModel.isCalibrated();
        root.currentSummary = mmModel.songContextSummary();

        root.currentSubHpfHz = mmModel.subHpfHz();
        root.currentMonoBassHz = mmModel.monoBassHz();
        root.currentEqBands = [
            mmModel.autoEqBandDb(0),
            mmModel.autoEqBandDb(1),
            mmModel.autoEqBandDb(2),
            mmModel.autoEqBandDb(3),
            mmModel.autoEqBandDb(4),
            mmModel.autoEqBandDb(5),
            mmModel.autoEqBandDb(6)
        ];
        root.currentEqBandLimited = [
            mmModel.autoEqBandLimited(0),
            mmModel.autoEqBandLimited(1),
            mmModel.autoEqBandLimited(2),
            mmModel.autoEqBandLimited(3),
            mmModel.autoEqBandLimited(4),
            mmModel.autoEqBandLimited(5),
            mmModel.autoEqBandLimited(6)
        ];
        root.currentEqBandTooltips = [
            mmModel.autoEqBandTooltip(0),
            mmModel.autoEqBandTooltip(1),
            mmModel.autoEqBandTooltip(2),
            mmModel.autoEqBandTooltip(3),
            mmModel.autoEqBandTooltip(4),
            mmModel.autoEqBandTooltip(5),
            mmModel.autoEqBandTooltip(6)
        ];
        root.currentHasAutoEqLimitWarning = mmModel.hasAutoEqLimitWarning();
        root.currentLimitWarningSummary = mmModel.limitWarningSummary();
        root.currentLimitWarningDetails = mmModel.limitWarningDetails();
        root.currentAutoEqMoveDb = mmModel.autoEqMaxMoveDb();
        root.currentAutoEqScaleDb = mmModel.autoEqScaleDb();
        root.currentResCutDb = mmModel.resonanceCutDb();
        root.currentMbLowGrDb = mmModel.multibandReductionDb(0);
        root.currentMbMidGrDb = mmModel.multibandReductionDb(1);
        root.currentMbHighGrDb = mmModel.multibandReductionDb(2);
        root.currentStereoCorr = mmModel.stereoCorrelation();
        root.currentStereoWidthPct = mmModel.stereoWidthPercent();
        root.currentClipGrDb = mmModel.clipperReductionDb();
        root.currentLimGrDb = mmModel.limiterReductionDb();
    }

    ScrollView {
        id: scrollView
        anchors.fill: parent
        anchors.margins: 8
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AsNeeded

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 4

            // 1. Preset row
            EffectPresetRow {
                effectIndex: root.effectIndex
                showWhenEmpty: true
                Layout.fillWidth: true
            }

            LayoutSeparator {
                Layout.fillWidth: true
                Layout.preferredHeight: 9
            }

            // 2. Hero Controls & Master Readout
            SectionBox {
                title: qsTr("Master Limiter & Output")
                Layout.fillWidth: true
                bottomPadding: 4

                RowLayout {
                    anchors.fill: parent
                    spacing: 12

                    Knob {
                        id: inputTrimKnob
                        label: qsTr("Input Trim")
                        mapping: "value"
                        suffix: "dB"
                        from: -18
                        to: 18
                        stepSize: 0.1
                        isInteger: false
                        Layout.fillWidth: true
                        Layout.minimumWidth: 110
                        Layout.maximumWidth: 260
                        Layout.alignment: Qt.AlignVCenter
                        value: {
                            effectRackController.revision;
                            return -18 + effectRackController.parameterValue(root.effectIndex, NahdXml.inputGain) * 36;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.inputGain, (v + 18) / 36)
                        ToolTip.visible: inputTrimKnob.hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("Pre-stage input gain (+/-18 dB). Auto-set by Analyze Song to normalize mix input to -16 LUFS (peak-capped at -1 dBFS).")
                    }

                    Knob {
                        label: qsTr("Threshold")
                        mapping: "value"
                        suffix: "dB"
                        from: -24
                        to: 0
                        stepSize: 0.1
                        isInteger: false
                        Layout.fillWidth: true
                        Layout.minimumWidth: 110
                        Layout.maximumWidth: 260
                        Layout.alignment: Qt.AlignVCenter
                        value: {
                            effectRackController.revision;
                            return -24 + effectRackController.parameterValue(root.effectIndex, NahdXml.threshold) * 24;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.threshold, (v + 24) / 24)
                    }

                    Knob {
                        label: qsTr("Ceiling")
                        mapping: "value"
                        suffix: root.truePeakEnabled ? "dBTP" : "dBFS"
                        from: -6
                        to: 0
                        stepSize: 0.1
                        isInteger: false
                        Layout.fillWidth: true
                        Layout.minimumWidth: 110
                        Layout.maximumWidth: 260
                        Layout.alignment: Qt.AlignVCenter
                        value: {
                            effectRackController.revision;
                            return -6 + effectRackController.parameterValue(root.effectIndex, NahdXml.ceiling) * 6;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.ceiling, (v + 6) / 6)
                    }

                    Rectangle {
                        width: 1
                        Layout.fillHeight: true
                        color: Theme.separator
                    }

                    GridLayout {
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 3
                        Layout.alignment: Qt.AlignVCenter

                        Label {
                            text: qsTr("Short-Term:")
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }
                        Label {
                            text: root.currentShortTermLufs <= -69.5 ? "--- LUFS" : root.currentShortTermLufs.toFixed(1) + " LUFS"
                            color: Theme.textBright
                            font.family: "Monospace"
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Label {
                            text: qsTr("Integrated:")
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }
                        Label {
                            text: root.currentIntegratedLufs <= -69.5 ? "--- LUFS" : root.currentIntegratedLufs.toFixed(1) + " LUFS"
                            color: Theme.textBright
                            font.family: "Monospace"
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Label {
                            text: qsTr("True Peak:")
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }
                        Label {
                            text: root.currentTruePeakHoldDb <= -69.5 ? "--- dBTP" : (root.currentTruePeakHoldDb >= 0 ? "+" : "") + root.currentTruePeakHoldDb.toFixed(1) + " dBTP"
                            color: root.currentTruePeakHoldDb > root.ceilingDb + 0.1 ? Theme.danger : Theme.textBright
                            font.family: "Monospace"
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Label {
                            text: qsTr("Boost:")
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }
                        RowLayout {
                            spacing: 6
                            Label {
                                text: (root.currentBoostDb >= 0 ? "+" : "") + root.currentBoostDb.toFixed(1) + " dB"
                                font.family: "Monospace"
                                font.pixelSize: 11
                                color: themeService.accentColor
                            }
                            Rectangle {
                                radius: 2
                                color: root.currentCalibrated ? themeService.accentColor : Theme.surfaceSunken
                                border.color: Theme.borderSubtle
                                implicitWidth: modeBadgeLabel.implicitWidth + 10
                                implicitHeight: modeBadgeLabel.implicitHeight + 4
                                Label {
                                    id: modeBadgeLabel
                                    anchors.centerIn: parent
                                    text: root.currentCalibrated ? qsTr("Calibrated") : qsTr("Live")
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.currentCalibrated ? Theme.surfaceSunken : Theme.textSecondary
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        spacing: 2
                        Layout.alignment: Qt.AlignVCenter
                        Label {
                            text: qsTr("GR")
                            font.pixelSize: 10
                            font.bold: true
                            color: Theme.textSecondary
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            width: 16
                            height: 50
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            Layout.alignment: Qt.AlignHCenter
                            Rectangle {
                                anchors.top: parent.top
                                anchors.topMargin: 2
                                width: parent.width - 4
                                anchors.horizontalCenter: parent.horizontalCenter
                                readonly property real totalGr: Math.abs(root.currentClipGrDb) + Math.abs(root.currentLimGrDb)
                                height: Math.min(parent.height - 4, (totalGr / 24.0) * (parent.height - 4))
                                color: themeService.accentColor
                            }
                        }
                        Label {
                            readonly property real totalGr: -(Math.abs(root.currentClipGrDb) + Math.abs(root.currentLimGrDb))
                            text: totalGr.toFixed(1)
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: themeService.accentColor
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                }
            }

            // 3. Song Context Bar & Actions
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 28
                    color: Theme.surfaceSunken
                    border.color: Theme.borderSubtle
                    radius: 2

                    Label {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        text: root.calibrationStatusMessage !== ""
                              ? root.calibrationStatusMessage
                              : (root.currentSummary !== "" ? root.currentSummary : qsTr("EDM Default (128 BPM) · Play or click Analyze Song"))
                        color: root.currentSummary !== "" || root.calibrationStatusMessage !== "" ? Theme.textBright : Theme.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                Label {
                    text: qsTr("Profile:")
                    color: Theme.textSecondary
                    font.pixelSize: 11
                }

                ComboBox {
                    id: profileCombo
                    implicitWidth: 168
                    readonly property var builtInProfiles: [
                        qsTr("EDM"),
                        qsTr("Club Bass"),
                        qsTr("Festival"),
                        qsTr("House Warm"),
                        qsTr("Techno Punch"),
                        qsTr("Trance Air"),
                        qsTr("Synthwave"),
                        qsTr("Flat (Pink)"),
                        qsTr("Pop / Vocal"),
                        qsTr("Acoustic / Ambient"),
                        qsTr("Hip-Hop / Trap"),
                        qsTr("Lo-Fi / Vintage")
                    ]
                    readonly property bool hasEmbeddedOnlyProfile: {
                        effectRackController.revision;
                        const activeIdx = Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.eqProfile));
                        const name = mmModel.activeCustomProfileName;
                        return activeIdx === 12 && name !== "" && mmModel.learnedProfileNames.indexOf(name) < 0;
                    }
                    model: {
                        const list = builtInProfiles.slice();
                        const learned = mmModel.learnedProfileNames;
                        for (let i = 0; i < learned.length; i++) {
                            list.push("★ " + learned[i]);
                        }
                        if (hasEmbeddedOnlyProfile) {
                            list.push("★ " + mmModel.activeCustomProfileName + " (" + qsTr("Project") + ")");
                        }
                        return list;
                    }
                    currentIndex: {
                        effectRackController.revision;
                        const idx = Math.round(effectRackController.parameterValue(root.effectIndex, NahdXml.eqProfile));
                        if (idx < 12) {
                            return idx;
                        }
                        const learned = mmModel.learnedProfileNames;
                        const match = learned.indexOf(mmModel.activeCustomProfileName);
                        if (match >= 0) {
                            return 12 + match;
                        }
                        if (hasEmbeddedOnlyProfile) {
                            return 12 + learned.length;
                        }
                        return 0;
                    }
                    onActivated: index => {
                        if (index < 12) {
                            effectRackController.setParameterValue(root.effectIndex, NahdXml.eqProfile, index);
                        } else {
                            const learnedIdx = index - 12;
                            const learned = mmModel.learnedProfileNames;
                            if (learnedIdx >= 0 && learnedIdx < learned.length) {
                                mmModel.applyLearnedProfile(learned[learnedIdx]);
                            }
                        }
                        root.refreshTelemetry();
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.text: qsTr("Overall mastering voicing profile across Auto EQ, Multiband Glue, Stereo & Air, and Soft Clipper.")
                }

                AppButton {
                    text: qsTr("Learn...")
                    implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 16)
                    enabled: !renderService.isRendering
                    onClicked: learnDialog.open()
                    ToolTip.visible: hovered
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.text: qsTr("Learn a custom mastering profile from local reference audio tracks (WAV, FLAC, MP3, OGG, AIFF).")
                }

                AppButton {
                    text: renderService.isRendering ? qsTr("Analyzing %1%").arg(Math.round(renderService.progress * 100)) : qsTr("Analyze Song")
                    implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 16)
                    enabled: !renderService.isRendering
                    onClicked: {
                        root.calibrationStatusMessage = "";
                        renderService.calibrateMasterEffects();
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.text: qsTr("Scan the full song off-line to auto-set Input Trim (-16 LUFS, -1 dBFS peak cap) and lock in EDM Auto EQ balance and multiband thresholds.")
                }

                AppButton {
                    text: qsTr("Reset Meters")
                    implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 16)
                    onClicked: {
                        mmModel.resetMeters();
                        root.refreshTelemetry();
                    }
                }
            }

            // Limit Warning Banner (shown only when Auto EQ or Input Trim hits a safety cap)
            Rectangle {
                id: limitWarningBanner
                visible: root.currentLimitWarningSummary !== ""
                Layout.fillWidth: true
                implicitHeight: 26
                color: Qt.rgba(0.88, 0.63, 0.25, 0.14)
                border.color: Theme.warning
                radius: 2

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6

                    Label {
                        text: "\u26A0"
                        color: Theme.warning
                        font.pixelSize: 12
                        font.bold: true
                        verticalAlignment: Text.AlignVCenter
                    }

                    Label {
                        Layout.fillWidth: true
                        text: root.currentLimitWarningSummary
                        color: Theme.warning
                        font.pixelSize: 11
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                }

                MouseArea {
                    id: limitWarningHover
                    anchors.fill: parent
                    hoverEnabled: true
                    ToolTip.visible: containsMouse && root.currentLimitWarningDetails !== ""
                    ToolTip.delay: Constants.toolTipDelay
                    ToolTip.timeout: Constants.toolTipTimeout
                    ToolTip.text: root.currentLimitWarningDetails
                }
            }

            // 4. 6 Side-by-Side Stage Cards
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                // Stage 1: Sub & Phase
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.preferredHeight: Math.max(122, Math.round(root.height * 0.23))
                    color: Theme.surfacePanel
                    border.color: root.subEnabled ? themeService.accentColor : Theme.borderSubtle
                    opacity: root.subEnabled ? 1.0 : 0.55
                    radius: 2

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 2

                        Label {
                            text: qsTr("Sub & Phase")
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: root.subEnabled
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 0
                            bottomPadding: 0
                            onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.subCleanEnabled, checked ? 1 : 0)
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 20
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2
                            Column {
                                anchors.centerIn: parent
                                width: parent.width - 8
                                spacing: 1
                                Label {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: qsTr("24dB HPF")
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.subEnabled ? themeService.accentColor : Theme.textSecondary
                                }
                                Label {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: qsTr("Mono Low")
                                    font.pixelSize: 10
                                    color: Theme.textSecondary
                                }
                            }
                        }
                        Label {
                            text: "HPF " + Math.round(root.currentSubHpfHz) + "Hz"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Mono " + Math.round(root.currentMonoBassHz) + "Hz"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                // Stage 2: Multiband
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.preferredHeight: Math.max(122, Math.round(root.height * 0.23))
                    color: Theme.surfacePanel
                    border.color: root.mbEnabled ? themeService.accentColor : Theme.borderSubtle
                    opacity: root.mbEnabled ? 1.0 : 0.55
                    radius: 2

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 2

                        Label {
                            text: qsTr("Multiband")
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: root.mbEnabled
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 0
                            bottomPadding: 0
                            onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.multibandEnabled, checked ? 1 : 0)
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 20
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2
                            Row {
                                anchors.centerIn: parent
                                height: parent.height - 6
                                spacing: 5
                                Repeater {
                                    model: [root.currentMbLowGrDb, root.currentMbMidGrDb, root.currentMbHighGrDb]
                                    Rectangle {
                                        width: 10
                                        height: parent.height
                                        color: Theme.surfacePanel
                                        Rectangle {
                                            anchors.top: parent.top
                                            width: parent.width
                                            height: Math.min(parent.height, (Math.abs(modelData) / 12.0) * parent.height)
                                            color: themeService.accentColor
                                        }
                                    }
                                }
                            }
                        }
                        Label {
                            text: "L " + Math.abs(root.currentMbLowGrDb).toFixed(1) + " M " + Math.abs(root.currentMbMidGrDb).toFixed(1)
                            font.family: "Monospace"
                            font.pixelSize: 10
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "H " + root.currentMbHighGrDb.toFixed(1) + "dB"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                // Stage 3: Auto EQ
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.preferredHeight: Math.max(122, Math.round(root.height * 0.23))
                    color: Theme.surfacePanel
                    border.color: root.eqEnabled ? themeService.accentColor : Theme.borderSubtle
                    opacity: root.eqEnabled ? 1.0 : 0.55
                    radius: 2

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 2

                        Label {
                            text: qsTr("Auto EQ")
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Switch {
                                checked: root.eqEnabled
                                leftPadding: 0
                                rightPadding: 0
                                topPadding: 0
                                bottomPadding: 0
                                onToggled: {
                                    effectRackController.setParameterValue(root.effectIndex, NahdXml.eqEnabled, checked ? 1 : 0);
                                    root.refreshTelemetry();
                                }
                            }
                            // The correction mode: a small text button, as there is no width for a combo box
                            Rectangle {
                                enabled: root.eqEnabled
                                Layout.fillWidth: true
                                implicitHeight: eqModeLabel.implicitHeight + 4
                                radius: 2
                                color: root.eqMode > 0 ? themeService.accentColor : Theme.surfaceSunken
                                border.color: eqModeMouse.containsMouse ? Theme.textSecondary : Theme.borderSubtle
                                Label {
                                    id: eqModeLabel
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: 2
                                    anchors.rightMargin: 2
                                    anchors.verticalCenter: parent.verticalCenter
                                    horizontalAlignment: Text.AlignHCenter
                                    fontSizeMode: Text.HorizontalFit
                                    minimumPixelSize: 7
                                    elide: Text.ElideRight
                                    text: root.eqMode === 1 ? qsTr("Gentle") : (root.eqMode === 2 ? qsTr("Wide") : qsTr("Default"))
                                    font.pixelSize: 10
                                    color: root.eqMode > 0 ? Theme.surfaceSunken : Theme.textSecondary
                                }
                                MouseArea {
                                    id: eqModeMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        effectRackController.setParameterValue(root.effectIndex, NahdXml.eqGentle, (root.eqMode + 1) % 3);
                                        root.refreshTelemetry();
                                    }
                                    ToolTip.visible: containsMouse
                                    ToolTip.delay: Constants.toolTipDelay
                                    ToolTip.timeout: Constants.toolTipTimeout
                                    ToolTip.text: qsTr("Cycle the Auto EQ correction: Default, Gentle (half the correction and half the limits), or Wide (the same correction as Default with higher limits, for mixes far from the target).")
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 20
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2

                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.leftMargin: 4
                                anchors.rightMargin: 4
                                height: 1
                                color: Theme.borderSubtle
                            }

                            Row {
                                anchors.centerIn: parent
                                width: parent.width - 10
                                height: parent.height - 8
                                spacing: 3
                                Repeater {
                                    model: 7
                                    delegate: Item {
                                        required property int index
                                        readonly property real gainDb: root.currentEqBands[index]
                                        readonly property bool isLimited: root.eqEnabled && root.currentEqBandLimited[index]
                                        readonly property bool isHeldFlat: isLimited && Math.abs(gainDb) < 0.05
                                        readonly property real barHeight: Math.min((parent.height / 2) - 1, (Math.abs(gainDb) / root.currentAutoEqScaleDb) * ((parent.height / 2) - 1))
                                        width: Math.max(4, (parent.width - 18) / 7)
                                        height: parent.height

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 1
                                            color: Theme.textBright
                                            opacity: bandHover.containsMouse ? 0.08 : 0.0
                                        }

                                        Rectangle {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            width: parent.width
                                            height: isHeldFlat ? 2 : Math.max(barHeight > 0.05 ? 2 : 0, barHeight)
                                            y: isHeldFlat ? (parent.height / 2 - 1) : (gainDb >= 0 ? (parent.height / 2 - height) : (parent.height / 2))
                                            radius: 1
                                            color: isLimited ? Theme.warning : (gainDb >= 0 ? themeService.accentColor : Theme.textBright)
                                            opacity: root.eqEnabled ? (bandHover.containsMouse ? 1.0 : 0.9) : 0.3
                                        }

                                        MouseArea {
                                            id: bandHover
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            ToolTip.visible: containsMouse
                                            ToolTip.delay: 0
                                            ToolTip.timeout: Constants.toolTipTimeout
                                            ToolTip.text: root.currentEqBandTooltips[index]
                                        }
                                    }
                                }
                            }
                        }
                        AppButton {
                            text: root.tameMode === 1 ? qsTr("Tame: Full") : (root.tameMode === 2 ? qsTr("Tame: Highs") : qsTr("Tame: Off"))
                            highlighted: root.tameMode > 0
                            enabled: root.eqEnabled
                            implicitHeight: 20
                            Layout.preferredHeight: 20
                            Layout.maximumHeight: 20
                            Layout.fillWidth: true
                            topPadding: 0
                            bottomPadding: 0
                            leftPadding: 4
                            rightPadding: 4
                            font.pixelSize: 10
                            toolTipText: qsTr("Cycle resonance taming: Full (calibrated full-spectrum peak notches + live upper-mid/high taming), Highs (live upper-mid/high taming only), or Off.")
                            onClicked: {
                                effectRackController.setParameterValue(root.effectIndex, NahdXml.resonanceEnabled, (root.tameMode + 1) % 3);
                                root.refreshTelemetry();
                            }
                        }
                        Label {
                            text: "EQ " + (root.currentAutoEqMoveDb >= 0 ? "+" : "") + root.currentAutoEqMoveDb.toFixed(1) + "dB"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: root.eqEnabled && root.currentHasAutoEqLimitWarning ? Theme.warning : Theme.textBright
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Cut " + root.currentResCutDb.toFixed(1) + "dB"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: Theme.textSecondary
                            opacity: root.tameMode > 0 ? 1.0 : 0.45
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                // Stage 4: Stereo & Air
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.preferredHeight: Math.max(122, Math.round(root.height * 0.23))
                    color: Theme.surfacePanel
                    border.color: root.stereoEnabled ? themeService.accentColor : Theme.borderSubtle
                    opacity: root.stereoEnabled ? 1.0 : 0.55
                    radius: 2

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 2

                        Label {
                            text: qsTr("Stereo & Air")
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: root.stereoEnabled
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 0
                            bottomPadding: 0
                            onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.stereoEnabled, checked ? 1 : 0)
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 20
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2
                            Item {
                                anchors.fill: parent
                                anchors.margins: 6
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: parent.width
                                    height: 8
                                    color: Theme.surfacePanel
                                    border.color: Theme.borderSubtle
                                    Rectangle {
                                        width: 1
                                        height: parent.height
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        color: Theme.separatorStrong
                                    }
                                    Rectangle {
                                        y: 1
                                        height: parent.height - 2
                                        width: 6
                                        radius: 2
                                        x: Math.max(1, Math.min(parent.width - 7, ((root.currentStereoCorr + 1.0) * 0.5) * (parent.width - 6)))
                                        color: root.currentStereoCorr < 0 ? Theme.danger : themeService.accentColor
                                    }
                                }
                            }
                        }
                        Label {
                            text: "Corr " + (root.currentStereoCorr >= 0 ? "+" : "") + root.currentStereoCorr.toFixed(2)
                            font.family: "Monospace"
                            font.pixelSize: 10
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Width " + Math.round(root.currentStereoWidthPct) + "%"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                // Stage 5: Soft Clipper
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.preferredHeight: Math.max(122, Math.round(root.height * 0.23))
                    color: Theme.surfacePanel
                    border.color: root.clipperEnabled ? themeService.accentColor : Theme.borderSubtle
                    opacity: root.clipperEnabled ? 1.0 : 0.55
                    radius: 2

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 2

                        Label {
                            text: qsTr("Soft Clipper")
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: root.clipperEnabled
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 0
                            bottomPadding: 0
                            onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.clipperEnabled, checked ? 1 : 0)
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 20
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2
                            Rectangle {
                                anchors.top: parent.top
                                anchors.topMargin: 3
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 14
                                height: Math.min(parent.height - 6, (Math.abs(root.currentClipGrDb) / 12.0) * (parent.height - 6))
                                color: themeService.accentColor
                            }
                        }
                        Label {
                            text: "4x OS"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Clip " + root.currentClipGrDb.toFixed(1) + "dB"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                // Stage 6: True-Peak Limiter
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.preferredHeight: Math.max(122, Math.round(root.height * 0.23))
                    color: Theme.surfacePanel
                    border.color: root.limiterEnabled ? themeService.accentColor : Theme.borderSubtle
                    opacity: root.limiterEnabled ? 1.0 : 0.55
                    radius: 2

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 2

                        Label {
                            text: qsTr("Limiter")
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: root.limiterEnabled
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 0
                            bottomPadding: 0
                            onToggled: effectRackController.setParameterValue(root.effectIndex, NahdXml.limiterEnabled, checked ? 1 : 0)
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 20
                            color: Theme.surfaceSunken
                            border.color: Theme.borderSubtle
                            radius: 2
                            Rectangle {
                                anchors.top: parent.top
                                anchors.topMargin: 3
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 14
                                height: Math.min(parent.height - 6, (Math.abs(root.currentLimGrDb) / 18.0) * (parent.height - 6))
                                color: themeService.accentColor
                            }
                        }
                        AppButton {
                            text: root.truePeakEnabled ? qsTr("TP: On") : qsTr("TP: Off")
                            highlighted: root.truePeakEnabled
                            enabled: root.limiterEnabled
                            implicitHeight: 20
                            Layout.preferredHeight: 20
                            Layout.maximumHeight: 20
                            Layout.fillWidth: true
                            topPadding: 0
                            bottomPadding: 0
                            leftPadding: 4
                            rightPadding: 4
                            font.pixelSize: 10
                            toolTipText: qsTr("Toggle 4x True-Peak (streaming-safe) vs Sample-Peak (punchier club output, inter-sample peaks allowed).")
                            onClicked: effectRackController.setParameterValue(root.effectIndex, NahdXml.truePeak, root.truePeakEnabled ? 0 : 1)
                        }
                        Label {
                            text: "Ceil " + root.ceilingDb.toFixed(1)
                            font.family: "Monospace"
                            font.pixelSize: 10
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "GR " + root.currentLimGrDb.toFixed(1) + "dB"
                            font.family: "Monospace"
                            font.pixelSize: 10
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            // 5. Post-Multiband 3-Band Tone EQ
            SectionBox {
                title: qsTr("Tone EQ (Post-Multiband)")
                Layout.fillWidth: true
                bottomPadding: 4

                RowLayout {
                    anchors.fill: parent
                    spacing: 12

                    Knob {
                        id: lowToneKnob
                        label: qsTr("Low (75 Hz)")
                        suffix: "dB"
                        from: -6
                        to: 6
                        stepSize: 0.1
                        isInteger: false
                        Layout.fillWidth: true
                        value: {
                            effectRackController.revision;
                            return -6 + effectRackController.parameterValue(root.effectIndex, NahdXml.lowGain) * 12;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.lowGain, (v + 6) / 12)
                        ToolTip.visible: lowToneKnob.hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("Post-compressor Pultec-style low shelf at 75 Hz with subtle 220 Hz mud dip on boost (+/-6 dB). Adds tight bass weight without boxiness.")
                    }

                    Knob {
                        id: midToneKnob
                        label: qsTr("Mid (1.1 kHz)")
                        suffix: "dB"
                        from: -6
                        to: 6
                        stepSize: 0.1
                        isInteger: false
                        Layout.fillWidth: true
                        value: {
                            effectRackController.revision;
                            return -6 + effectRackController.parameterValue(root.effectIndex, NahdXml.midGain) * 12;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.midGain, (v + 6) / 12)
                        ToolTip.visible: midToneKnob.hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("Post-compressor broad bell at 1.1 kHz (+/-6 dB). Shapes midrange presence or scoop.")
                    }

                    Knob {
                        id: highToneKnob
                        label: qsTr("High (6.5 kHz)")
                        suffix: "dB"
                        from: -6
                        to: 6
                        stepSize: 0.1
                        isInteger: false
                        Layout.fillWidth: true
                        value: {
                            effectRackController.revision;
                            return -6 + effectRackController.parameterValue(root.effectIndex, NahdXml.highGain) * 12;
                        }
                        onMoved: v => effectRackController.setParameterValue(root.effectIndex, NahdXml.highGain, (v + 6) / 12)
                        ToolTip.visible: highToneKnob.hovered
                        ToolTip.delay: Constants.toolTipDelay
                        ToolTip.text: qsTr("Post-compressor high shelf at 6.5 kHz (+/-6 dB). Controls treble air and brightness.")
                    }

                    AppButton {
                        text: qsTr("Reset")
                        implicitWidth: Math.max(Constants.defaultButtonWidth, implicitContentWidth + 16)
                        Layout.alignment: Qt.AlignVCenter
                        toolTipText: qsTr("Reset Low, Mid and High Tone EQ knobs to 0.0 dB.")
                        onClicked: mmModel.resetToneEq()
                    }
                }
            }
        }
    }

    Connections {
        target: root
        function onAboutToShow() {
            root.calibrationStatusMessage = "";
            root.refreshTelemetry();
        }
    }

    Connections {
        target: renderService
        function onCalibrationFinished(success, message) {
            if (message !== "") {
                root.calibrationStatusMessage = message;
            }
            if (success) {
                uiLogger.info("MagicMaster", message);
                mmModel.notifyRackParametersChanged();
            } else {
                uiLogger.warning("MagicMaster", message);
            }
            root.refreshTelemetry();
        }
    }

    Timer {
        interval: 33
        running: root.opened
        repeat: true
        onTriggered: root.refreshTelemetry()
    }

    MagicMasterLearnDialog {
        id: learnDialog
        model: mmModel
        onProfileApplied: root.refreshTelemetry()
    }

    MagicMasterDialogModel {
        id: mmModel
        rack: effectRackController
        effectIndex: root.effectIndex
    }
}
