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

#ifndef MIXING_OVERVIEW_CONTROLLER_HPP
#define MIXING_OVERVIEW_CONTROLLER_HPP

#include "../../application/service/mixing_overview_service.hpp"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <memory>
#include <optional>
#include <vector>

namespace noteahead {

class RenderService;

//! QML bridge for Mixing Overview diagnostics and navigation.
class MixingOverviewController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList findings READ findings NOTIFY reportChanged)
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY reportChanged)
    Q_PROPERTY(QVariantMap masterSummary READ masterSummary NOTIFY reportChanged)
    Q_PROPERTY(QVariantMap audioSummary READ audioSummary NOTIFY reportChanged)
    Q_PROPERTY(int issueCount READ issueCount NOTIFY reportChanged)
    Q_PROPERTY(int warningCount READ warningCount NOTIFY reportChanged)
    Q_PROPERTY(int infoCount READ infoCount NOTIFY reportChanged)
    Q_PROPERTY(int categoryFilter READ categoryFilter WRITE setCategoryFilter NOTIFY filterChanged)
    Q_PROPERTY(int severityFilter READ severityFilter WRITE setSeverityFilter NOTIFY filterChanged)
    Q_PROPERTY(bool isScanning READ isScanning NOTIFY scanStateChanged)
    Q_PROPERTY(double scanProgress READ scanProgress NOTIFY scanStateChanged)
    Q_PROPERTY(QString scanStatus READ scanStatus NOTIFY scanStateChanged)
    Q_PROPERTY(bool hasAudioScan READ hasAudioScan NOTIFY reportChanged)

public:
    using MixingOverviewServiceS = std::shared_ptr<MixingOverviewService>;
    using RenderServiceS = std::shared_ptr<RenderService>;

    explicit MixingOverviewController(MixingOverviewServiceS service, QObject * parent = nullptr);

    void setRenderService(RenderServiceS renderService);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void scanAudio();
    Q_INVOKABLE void cancelScan();
    Q_INVOKABLE void clearAudioScan();
    Q_INVOKABLE void openFindingTarget(int filteredIndex);
    Q_INVOKABLE void openTrackSlot(int slotIndex);
    Q_INVOKABLE void openMasterEffects();
    Q_INVOKABLE void openRenderSettings();

    QVariantList findings() const;
    QVariantList tracks() const;
    QVariantMap masterSummary() const;
    QVariantMap audioSummary() const;
    int issueCount() const;
    int warningCount() const;
    int infoCount() const;

    int categoryFilter() const;
    void setCategoryFilter(int category);

    int severityFilter() const;
    void setSeverityFilter(int severity);

    bool isScanning() const;
    double scanProgress() const;
    QString scanStatus() const;
    bool hasAudioScan() const;

signals:
    void reportChanged();
    void filterChanged();
    void scanStateChanged();

    void deviceOpenRequested(int slotIndex);
    void masterEffectsOpenRequested();
    void sendEffectsOpenRequested();
    void renderDialogOpenRequested();
    void parameterAutomationsOpenRequested();
    void midiCcAutomationsOpenRequested();
    void pitchBendAutomationsOpenRequested();

private:
    void rebuildFilteredFindings();

    MixingOverviewServiceS m_service;
    RenderServiceS m_renderService;
    std::optional<MixAudioScanResult> m_audioScan;
    MixingOverviewService::Report m_report {};
    std::vector<MixingOverviewService::Target> m_filteredTargets;
    QVariantList m_filteredFindings;
    QVariantList m_tracks;
    QVariantMap m_masterSummary;
    QVariantMap m_audioSummary;
    int m_categoryFilter { -1 };
    int m_severityFilter { -1 };
    bool m_isScanning { false };
    double m_scanProgress { 0.0 };
    QString m_scanStatus;
};

} // namespace noteahead

#endif // MIXING_OVERVIEW_CONTROLLER_HPP
