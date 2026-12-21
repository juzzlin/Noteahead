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

#include "audio_overview_controller.hpp"

#include "effect_rack_controller.hpp"

#include <QVariantMap>

namespace noteahead {

AudioOverviewController::AudioOverviewController(AudioOverviewServiceS audioOverviewService, EffectRackControllerS effectRackController, QObject * parent)
  : QObject { parent }
  , m_audioOverviewService { std::move(audioOverviewService) }
  , m_effectRackController { std::move(effectRackController) }
{
}

AudioOverviewController::~AudioOverviewController()
{
    setLiveActive(false);
}

QString AudioOverviewController::effectDisplayName(const QString & type, const QString & typeId) const
{
    if (!m_effectRackController) {
        return type;
    }
    // The gallery registers some entries by type string and others by id, so both have to be tried:
    // matching on one alone silently leaves half the effects showing their raw type.
    for (const auto & entry : m_effectRackController->availableEffects()) {
        const auto map { entry.toMap() };
        if (const auto key { map["typeId"].toString() }; key == type || key == typeId) {
            return map["name"].toString();
        }
    }
    return type;
}

void AudioOverviewController::refresh()
{
    m_nodes.clear();
    m_edges.clear();
    m_graph = {};

    if (!m_audioOverviewService) {
        emit graphChanged();
        pollTelemetry();
        return;
    }

    m_graph = m_audioOverviewService->build();

    for (const auto & node : m_graph.nodes) {
        QVariantMap map;
        map["kind"] = static_cast<int>(node.kind);
        map["slot"] = node.slot;
        // A send node is titled by the effect standing in it, and the service can only name that by
        // its raw type -- resolving it is this layer's job, so it happens here rather than leaving
        // "earlyReflections" on the map.
        map["name"] = node.kind == AudioOverviewService::NodeKind::SendEffect && !node.chain.empty()
          ? effectDisplayName(node.chain.front().effectType, node.chain.front().effectTypeId)
          : node.name;
        map["typeName"] = node.typeName;
        map["trackNames"] = node.trackNames;

        QVariantList trackIndices;
        for (const int idx : node.trackIndices) {
            trackIndices.append(idx);
        }
        map["trackIndices"] = trackIndices;

        QVariantList memberTrackIndices;
        for (const int idx : node.memberTrackIndices) {
            memberTrackIndices.append(idx);
        }
        map["memberTrackIndices"] = memberTrackIndices;

        map["padEffectCount"] = node.padEffectCount;
        map["faderPostInserts"] = node.faderPostInserts;
        map["sendPreFader"] = node.sendPreFader;
        map["muted"] = node.muted;
        map["soloed"] = node.soloed;
        map["soloSilenced"] = node.soloSilenced;
        map["column"] = node.column;
        map["row"] = node.row;

        QVariantList chain;
        for (const auto & cell : node.chain) {
            QVariantMap cellMap;
            cellMap["kind"] = static_cast<int>(cell.kind);
            cellMap["label"] = cell.kind == AudioOverviewService::CellKind::Insert
              ? effectDisplayName(cell.effectType, cell.effectTypeId)
              : QString {};
            cellMap["enabled"] = cell.enabled;
            chain.append(cellMap);
        }
        map["chain"] = chain;
        m_nodes.append(map);
    }

    for (const auto & edge : m_graph.edges) {
        QVariantMap map;
        map["kind"] = static_cast<int>(edge.kind);
        map["fromNode"] = edge.fromNode;
        map["toNode"] = edge.toNode;
        map["suppressed"] = edge.suppressed;
        map["preFader"] = edge.preFader;
        map["isPadSend"] = edge.isPadSend;
        map["amount"] = edge.amount;
        map["tapCellIndex"] = edge.tapCellIndex;
        map["targetCellIndex"] = edge.targetCellIndex;
        map["label"] = edge.label;
        m_edges.append(map);
    }

    m_columnCount = m_graph.columnCount;
    m_rowCount = m_graph.rowCount;

    emit graphChanged();
    pollTelemetry();
}

void AudioOverviewController::setLiveActive(bool active)
{
    if (m_audioOverviewService) {
        m_audioOverviewService->setLiveMetersActive(active);
    }
    if (active) {
        pollTelemetry();
    }
}

void AudioOverviewController::pollTelemetry()
{
    m_nodeTelemetry.clear();
    m_edgeTelemetry.clear();
    if (!m_audioOverviewService) {
        emit telemetryChanged();
        return;
    }

    const auto snapshot { m_audioOverviewService->sampleTelemetry(m_graph) };
    for (const auto & nt : snapshot.nodes) {
        QVariantMap map;
        map["peakDb"] = nt.peakDb;
        map["prePeakDb"] = nt.prePeakDb;
        map["clipping"] = nt.clipping;
        map["cpuPercent"] = nt.cpuPercent;
        map["muted"] = nt.muted;
        map["soloed"] = nt.soloed;
        map["soloSilenced"] = nt.soloSilenced;
        m_nodeTelemetry.append(map);
    }
    for (const float level : snapshot.edgeLevels) {
        m_edgeTelemetry.append(level);
    }
    emit telemetryChanged();
}

QVariantList AudioOverviewController::nodes() const
{
    return m_nodes;
}

QVariantList AudioOverviewController::edges() const
{
    return m_edges;
}

int AudioOverviewController::columnCount() const
{
    return m_columnCount;
}

int AudioOverviewController::rowCount() const
{
    return m_rowCount;
}

QVariantList AudioOverviewController::nodeTelemetry() const
{
    return m_nodeTelemetry;
}

QVariantList AudioOverviewController::edgeTelemetry() const
{
    return m_edgeTelemetry;
}

void AudioOverviewController::openNode(int nodeIndex)
{
    if (nodeIndex < 0 || nodeIndex >= m_nodes.size()) {
        return;
    }
    const auto node { m_nodes.at(nodeIndex).toMap() };
    switch (static_cast<AudioOverviewService::NodeKind>(node["kind"].toInt())) {
    case AudioOverviewService::NodeKind::Device:
    case AudioOverviewService::NodeKind::SubMixer:
    case AudioOverviewService::NodeKind::Modulation:
        emit deviceOpenRequested(node["slot"].toInt());
        break;
    case AudioOverviewService::NodeKind::Master:
    case AudioOverviewService::NodeKind::SendEffect:
        // Both live in the master racks, which one dialog covers.
        emit masterEffectsOpenRequested();
        break;
    }
}

} // namespace noteahead
