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

#include "mixing_overview_controller.hpp"

#include "../../application/service/render_service.hpp"

#include <cmath>

namespace noteahead {

namespace {

QString categoryLabel(MixingOverviewService::Category cat)
{
    switch (cat) {
    case MixingOverviewService::Category::GainStaging:
        return QObject::tr("Gain");
    case MixingOverviewService::Category::EqBalance:
        return QObject::tr("EQ");
    case MixingOverviewService::Category::Dynamics:
        return QObject::tr("Dynamics");
    case MixingOverviewService::Category::MasterChain:
        return QObject::tr("Master");
    case MixingOverviewService::Category::Routing:
        return QObject::tr("Routing");
    }
    return {};
}

QString severityLabel(MixingOverviewService::Severity sev)
{
    switch (sev) {
    case MixingOverviewService::Severity::Issue:
        return QObject::tr("Issue");
    case MixingOverviewService::Severity::Warning:
        return QObject::tr("Warning");
    case MixingOverviewService::Severity::Info:
        return QObject::tr("Note");
    }
    return {};
}

QString formatDb(double db)
{
    if (db <= -90.0) {
        return "-inf";
    }
    return QString { "%1%2 dB" }.arg(db > 0.05 ? "+" : "").arg(db, 0, 'f', 1);
}

QString formatPan(double pan)
{
    const int pct { static_cast<int>(std::lround((pan - 0.5) * 200.0)) };
    if (std::abs(pct) < 2) {
        return "C";
    }
    return pct < 0 ? QString { "L%1" }.arg(-pct) : QString { "R%1" }.arg(pct);
}

} // namespace

MixingOverviewController::MixingOverviewController(MixingOverviewServiceS service, QObject * parent)
  : QObject { parent }
  , m_service { std::move(service) }
{
}

void MixingOverviewController::setRenderService(RenderServiceS renderService)
{
    m_renderService = std::move(renderService);
    if (!m_renderService) {
        return;
    }

    connect(m_renderService.get(), &RenderService::progressChanged, this, [this]() {
        if (m_isScanning && m_renderService) {
            m_scanProgress = m_renderService->progress();
            emit scanStateChanged();
        }
    });

    connect(m_renderService.get(), &RenderService::mixOverviewScanFinished, this, [this](bool success, const QString & message, const MixAudioScanResult & result) {
        m_isScanning = false;
        m_scanProgress = 0.0;
        m_scanStatus = message;
        if (success && result.isValid) {
            m_audioScan = result;
        }
        emit scanStateChanged();
        refresh();
    });
}

void MixingOverviewController::refresh()
{
    m_report = m_service ? m_service->analyze(m_audioScan ? &*m_audioScan : nullptr) : MixingOverviewService::Report {};

    m_tracks.clear();
    m_tracks.reserve(static_cast<qsizetype>(m_report.tracks.size()));
    for (const auto & row : m_report.tracks) {
        QVariantMap map;
        map.insert("slot", row.slot);
        map.insert("name", row.name);
        map.insert("typeName", row.typeName);
        map.insert("trackNames", row.trackNames);
        map.insert("routedTo", row.routedTo);
        map.insert("isSubMixer", row.isSubMixer);
        map.insert("muted", row.muted);
        map.insert("faderDb", row.faderDb);
        map.insert("faderText", formatDb(row.faderDb));
        map.insert("gainDb", row.gainDb);
        map.insert("gainText", formatDb(row.gainDb));
        map.insert("panText", formatPan(row.pan));
        map.insert("widthPercent", static_cast<int>(std::lround(row.width * 100.0)));
        map.insert("hpfHz", row.hpfHz);
        map.insert("hpfText", row.hpfHz > 0.0 ? QString { "%1 Hz" }.arg(std::lround(row.hpfHz)) : tr("Off"));
        map.insert("eqSummary", row.eqSummary);
        map.insert("duckingSummary", row.duckingSummary);
        map.insert("enabledInsertCount", row.enabledInsertCount);
        map.insert("noteCount", row.noteCount);
        map.insert("findingCount", row.findingCount);
        map.insert("worstSeverity", static_cast<int>(row.worstSeverity));
        map.insert("hasFindings", row.hasFindings);
        map.insert("hasMeasuredPeak", row.hasMeasuredPeak);
        map.insert("peakDb", row.peakDb);
        map.insert("peakText", row.hasMeasuredPeak ? formatDb(row.peakDb) : tr("-"));
        map.insert("clipped", row.clipped);
        m_tracks.push_back(map);
    }

    QVariantMap master;
    master.insert("rackEnabled", m_report.master.rackEnabled);
    master.insert("enabledEffectCount", m_report.master.enabledEffectCount);
    master.insert("hasLimiter", m_report.master.hasLimiter);
    master.insert("hasMagicMaster", m_report.master.hasMagicMaster);
    master.insert("magicMasterCalibrated", m_report.master.magicMasterCalibrated);
    master.insert("magicMasterProfile", m_report.master.magicMasterProfile);
    master.insert("chainSummary", m_report.master.chainSummary);
    master.insert("bitDepth", m_report.master.bitDepth);
    master.insert("bitDepthLabel", m_report.master.bitDepthLabel);
    master.insert("ditherOffOn16Bit", m_report.master.ditherOffOn16Bit);
    master.insert("masterLatencyMs", QString::number(m_report.master.masterLatencyMs, 'f', 1));
    m_masterSummary = std::move(master);

    QVariantMap audio;
    if (m_report.audioScan.isValid) {
        const auto & s { m_report.audioScan };
        audio.insert("lufsText", QString { "%1 LUFS" }.arg(static_cast<double>(s.loudness.integratedLoudness), 0, 'f', 1));
        audio.insert("truePeakText", QString { "%1 dBTP" }.arg(static_cast<double>(s.loudness.truePeak), 0, 'f', 1));
        audio.insert("truePeakHot", s.loudness.truePeak > -1.0f);
        audio.insert("lraText", QString { "%1 LU" }.arg(static_cast<double>(s.loudness.loudnessRange), 0, 'f', 1));
        audio.insert("tiltText", s.advice.hasBalance ? QString { "%1%2 dB/oct" }.arg(s.advice.tiltDbPerOctave > 0 ? "+" : "").arg(static_cast<double>(s.advice.tiltDbPerOctave), 0, 'f', 1) : tr("-"));
        audio.insert("corrAllText", s.stereo.overall.hasEnergy ? QString::number(s.stereo.overall.correlation, 'f', 2) : tr("-"));
        audio.insert("corrBassText", s.stereo.bass.hasEnergy ? QString::number(s.stereo.bass.correlation, 'f', 2) : tr("-"));
        audio.insert("bassCorrLow", s.stereo.bass.hasEnergy && s.stereo.bass.correlation < 0.85);
        audio.insert("widthText", s.stereo.overall.hasEnergy ? QString { "%1%" }.arg(std::lround(s.stereo.overall.sideToMidRatio * 100.0)) : tr("-"));
        QString lrBalanceText { tr("-") };
        if (s.stereo.overall.hasEnergy) {
            lrBalanceText = std::abs(s.stereo.overall.balanceDb) < 0.05
              ? QString { "0.0 dB" }
              : QString { "%1 dB %2" }.arg(std::abs(s.stereo.overall.balanceDb), 0, 'f', 1).arg(s.stereo.overall.balanceDb > 0.0 ? tr("L") : tr("R"));
        }
        audio.insert("lrBalanceText", lrBalanceText);
        audio.insert("lrBalanceWarn",
                     (s.stereo.overall.hasEnergy && std::abs(s.stereo.overall.balanceDb) >= 1.5)
                       || (s.stereo.hasSectionBalance && std::abs(s.stereo.worstWindowBalanceDb) >= 2.5));
        audio.insert("durationText", QString { "%1 s" }.arg(s.durationSeconds, 0, 'f', 1));
    }
    m_audioSummary = std::move(audio);

    rebuildFilteredFindings();
    emit reportChanged();
}

void MixingOverviewController::scanAudio()
{
    if (!m_renderService || m_isScanning) {
        return;
    }
    if (m_renderService->isRendering()) {
        m_scanStatus = tr("Another render or scan is already running.");
        emit scanStateChanged();
        return;
    }
    m_isScanning = true;
    m_scanProgress = 0.0;
    m_scanStatus = tr("Scanning mix at 1x...");
    emit scanStateChanged();
    m_renderService->scanMixOverview();
}

void MixingOverviewController::cancelScan()
{
    if (m_renderService && m_isScanning) {
        m_scanStatus = tr("Canceling scan...");
        emit scanStateChanged();
        m_renderService->cancelRender();
    }
}

void MixingOverviewController::clearAudioScan()
{
    if (m_audioScan || !m_scanStatus.isEmpty()) {
        m_audioScan.reset();
        m_scanStatus.clear();
        emit scanStateChanged();
        refresh();
    }
}

void MixingOverviewController::rebuildFilteredFindings()
{
    m_filteredFindings.clear();
    m_filteredTargets.clear();

    for (const auto & f : m_report.findings) {
        if (m_categoryFilter >= 0 && static_cast<int>(f.category) != m_categoryFilter) {
            continue;
        }
        if (m_severityFilter >= 0 && static_cast<int>(f.severity) != m_severityFilter) {
            continue;
        }
        QVariantMap map;
        map.insert("ruleId", f.ruleId);
        map.insert("category", static_cast<int>(f.category));
        map.insert("categoryLabel", categoryLabel(f.category));
        map.insert("severity", static_cast<int>(f.severity));
        map.insert("severityLabel", severityLabel(f.severity));
        map.insert("targetLabel", f.target.label);
        map.insert("hasTarget", f.target.kind != MixingOverviewService::TargetKind::None);
        map.insert("title", f.title);
        map.insert("detail", f.detail);
        map.insert("suggestion", f.suggestion);
        map.insert("measured", f.measured);
        m_filteredFindings.push_back(map);
        m_filteredTargets.push_back(f.target);
    }
}

void MixingOverviewController::openFindingTarget(int filteredIndex)
{
    if (filteredIndex < 0 || static_cast<size_t>(filteredIndex) >= m_filteredTargets.size()) {
        return;
    }
    const auto & target { m_filteredTargets[static_cast<size_t>(filteredIndex)] };
    switch (target.kind) {
    case MixingOverviewService::TargetKind::Device:
    case MixingOverviewService::TargetKind::SubMixer:
        if (target.deviceSlot >= 0) {
            emit deviceOpenRequested(target.deviceSlot);
        }
        break;
    case MixingOverviewService::TargetKind::MasterRack:
        emit masterEffectsOpenRequested();
        break;
    case MixingOverviewService::TargetKind::SendRack:
        emit sendEffectsOpenRequested();
        break;
    case MixingOverviewService::TargetKind::RenderSettings:
        emit renderDialogOpenRequested();
        break;
    case MixingOverviewService::TargetKind::ParameterAutomations:
        emit parameterAutomationsOpenRequested();
        break;
    case MixingOverviewService::TargetKind::MidiCcAutomations:
        emit midiCcAutomationsOpenRequested();
        break;
    case MixingOverviewService::TargetKind::PitchBendAutomations:
        emit pitchBendAutomationsOpenRequested();
        break;
    case MixingOverviewService::TargetKind::None:
        break;
    }
}

void MixingOverviewController::openTrackSlot(int slotIndex)
{
    if (slotIndex >= 0) {
        emit deviceOpenRequested(slotIndex);
    }
}

void MixingOverviewController::openMasterEffects()
{
    emit masterEffectsOpenRequested();
}

void MixingOverviewController::openRenderSettings()
{
    emit renderDialogOpenRequested();
}

QVariantList MixingOverviewController::findings() const
{
    return m_filteredFindings;
}

QVariantList MixingOverviewController::tracks() const
{
    return m_tracks;
}

QVariantMap MixingOverviewController::masterSummary() const
{
    return m_masterSummary;
}

QVariantMap MixingOverviewController::audioSummary() const
{
    return m_audioSummary;
}

bool MixingOverviewController::isScanning() const
{
    return m_isScanning;
}

double MixingOverviewController::scanProgress() const
{
    return m_scanProgress;
}

QString MixingOverviewController::scanStatus() const
{
    return m_scanStatus;
}

bool MixingOverviewController::hasAudioScan() const
{
    return m_report.audioScan.isValid;
}

int MixingOverviewController::issueCount() const
{
    return m_report.issueCount;
}

int MixingOverviewController::warningCount() const
{
    return m_report.warningCount;
}

int MixingOverviewController::infoCount() const
{
    return m_report.infoCount;
}

int MixingOverviewController::categoryFilter() const
{
    return m_categoryFilter;
}

void MixingOverviewController::setCategoryFilter(int category)
{
    if (m_categoryFilter != category) {
        m_categoryFilter = category;
        rebuildFilteredFindings();
        emit filterChanged();
        emit reportChanged();
    }
}

int MixingOverviewController::severityFilter() const
{
    return m_severityFilter;
}

void MixingOverviewController::setSeverityFilter(int severity)
{
    if (m_severityFilter != severity) {
        m_severityFilter = severity;
        rebuildFilteredFindings();
        emit filterChanged();
        emit reportChanged();
    }
}

} // namespace noteahead
