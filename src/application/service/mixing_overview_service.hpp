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

#ifndef MIXING_OVERVIEW_SERVICE_HPP
#define MIXING_OVERVIEW_SERVICE_HPP

#include "../../domain/utility/loudness_analyzer.hpp"
#include "../../domain/utility/mix_advisor.hpp"
#include "../../domain/utility/spectrum_analyzer.hpp"
#include "../../domain/utility/stereo_analyzer.hpp"

#include <QMetaType>
#include <QObject>
#include <QString>

#include <memory>
#include <vector>

namespace noteahead {

class AutomationService;
class DeviceService;
class EditorService;
class MixerService;
class SideChainService;

//! Metrics collected by an optional 1x offline audio scan for Mixing Overview.
struct MixAudioScanResult
{
    struct DevicePeak
    {
        int slot { -1 };
        float peakDb { -120.0f };
        float rmsDb { -120.0f };
        bool clipped { false };
    };

    bool isValid { false };
    LoudnessAnalyzer::Result loudness {};
    SpectrumAnalyzer::Result spectrum {};
    StereoAnalyzer::Result stereo {};
    MixAdvisor::Summary advice {};
    std::vector<DevicePeak> devicePeaks;
    quint32 sampleRate { 48000 };
    double durationSeconds { 0.0 };
};

//! Headless static audit of the project's mixing and mastering chain.
//!
//! Inspects every populated device, SubMixer, insert rack, send routing, sidechain link,
//! Master Effects rack, and render/export configuration without rendering audio. Produces
//! structured findings (with numeric diagnostics and jump targets) alongside a per-channel summary
//! table so hot gain staging, cumulative EQ scoops, sidechain mistakes, and master-chain order
//! bugs are immediately visible.
class MixingOverviewService : public QObject
{
    Q_OBJECT

public:
    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using EditorServiceS = std::shared_ptr<EditorService>;
    using MixerServiceS = std::shared_ptr<MixerService>;
    using SideChainServiceS = std::shared_ptr<SideChainService>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;

    MixingOverviewService(DeviceServiceS deviceService,
                          EditorServiceS editorService,
                          MixerServiceS mixerService,
                          SideChainServiceS sideChainService,
                          AutomationServiceS automationService = {},
                          QObject * parent = nullptr);

    enum class Category
    {
        GainStaging,
        EqBalance,
        Dynamics,
        MasterChain,
        Routing
    };

    enum class Severity
    {
        Info,
        Warning,
        Issue
    };

    enum class TargetKind
    {
        None,
        Device,
        SubMixer,
        MasterRack,
        SendRack,
        RenderSettings,
        ParameterAutomations,
        MidiCcAutomations,
        PitchBendAutomations
    };

    struct Target
    {
        TargetKind kind { TargetKind::None };
        int deviceSlot { -1 };
        int effectSlot { -1 };
        QString label;
    };

    struct Finding
    {
        QString ruleId;
        Category category { Category::GainStaging };
        Severity severity { Severity::Info };
        Target target {};
        QString title;
        QString detail;
        QString suggestion;
        bool measured { false };
    };

    struct TrackRow
    {
        int slot { -1 };
        QString name;
        QString typeName;
        QString trackNames;
        QString routedTo;
        bool isSubMixer { false };
        bool muted { false };
        double faderDb { 0.0 };
        double gainDb { 0.0 };
        double pan { 0.5 };
        double width { 1.0 };
        double hpfHz { 0.0 };
        QString eqSummary;
        QString duckingSummary;
        int enabledInsertCount { 0 };
        int noteCount { 0 };
        int findingCount { 0 };
        Severity worstSeverity { Severity::Info };
        bool hasFindings { false };
        bool hasMeasuredPeak { false };
        double peakDb { -120.0 };
        bool clipped { false };
    };

    struct MasterSummary
    {
        bool rackEnabled { true };
        int enabledEffectCount { 0 };
        bool hasLimiter { false };
        bool hasMagicMaster { false };
        bool magicMasterCalibrated { false };
        QString magicMasterProfile;
        QString chainSummary;
        int bitDepth { 24 };
        QString bitDepthLabel { "24-bit" };
        bool ditherOffOn16Bit { false };
        double masterLatencyMs { 0.0 };
    };

    struct Report
    {
        std::vector<TrackRow> tracks;
        MasterSummary master {};
        MixAudioScanResult audioScan {};
        std::vector<Finding> findings;
        int issueCount { 0 };
        int warningCount { 0 };
        int infoCount { 0 };
    };

    Report analyze(const MixAudioScanResult * audioScan = nullptr) const;

private:
    DeviceServiceS m_deviceService;
    EditorServiceS m_editorService;
    MixerServiceS m_mixerService;
    SideChainServiceS m_sideChainService;
    AutomationServiceS m_automationService;
};

} // namespace noteahead

Q_DECLARE_METATYPE(noteahead::MixAudioScanResult)

#endif // MIXING_OVERVIEW_SERVICE_HPP
