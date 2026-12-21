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

#include "audio_overview_service.hpp"

#include "../../common/constants.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/devices/modulation_source.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/utility/clip_detector.hpp"
#include "../../domain/utility/level_meter.hpp"
#include "../../domain/utility/load_meter.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../note_converter.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace noteahead {

namespace {

float dbToNormalized(float db)
{
    constexpr float floorDb { -60.0f };
    if (db <= floorDb) {
        return 0.0f;
    }
    const float t { std::clamp((db - floorDb) / -floorDb, 0.0f, 1.0f) };
    return std::pow(t, 1.35f);
}

QString formatPadSendSummary(const std::vector<std::pair<QString, float>> & padSends)
{
    if (padSends.empty()) {
        return {};
    }
    if (padSends.size() == 1) {
        return QString { "%1 %2%" }
          .arg(padSends.front().first)
          .arg(static_cast<int>(std::lround(padSends.front().second * 100.0f)));
    }
    if (padSends.size() == 2) {
        return QString { "%1 %2%, %3 %4%" }
          .arg(padSends[0].first)
          .arg(static_cast<int>(std::lround(padSends[0].second * 100.0f)))
          .arg(padSends[1].first)
          .arg(static_cast<int>(std::lround(padSends[1].second * 100.0f)));
    }
    float maxAmount { 0.0f };
    for (const auto & entry : padSends) {
        maxAmount = std::max(maxAmount, entry.second);
    }
    return QString { "%1 pads (%2%)" }
      .arg(padSends.size())
      .arg(static_cast<int>(std::lround(maxAmount * 100.0f)));
}

} // namespace

AudioOverviewService::AudioOverviewService(DeviceServiceS deviceService, EditorServiceS editorService, QObject * parent)
  : QObject { parent }
  , m_deviceService { std::move(deviceService) }
  , m_editorService { std::move(editorService) }
{
}

std::vector<int> AudioOverviewService::trackIndicesForDevice(int slotIndex) const
{
    std::vector<int> indices;
    if (!m_deviceService || !m_editorService) {
        return indices;
    }
    if (const auto device { m_deviceService->device(static_cast<size_t>(slotIndex)) }; device) {
        const auto deviceName { QString::fromStdString(device->name()) };
        for (const auto index : m_editorService->trackIndices()) {
            if (m_editorService->instrumentPortName(index) == deviceName) {
                indices.push_back(static_cast<int>(index));
            }
        }
    }
    return indices;
}

QString AudioOverviewService::trackNames(int slotIndex) const
{
    if (!m_deviceService || !m_editorService) {
        return {};
    }
    QStringList names;
    for (const int trackIndex : trackIndicesForDevice(slotIndex)) {
        names << m_editorService->trackName(static_cast<size_t>(trackIndex));
    }
    return names.join(", ");
}

std::vector<AudioOverviewService::Cell> AudioOverviewService::buildChain(int slotIndex) const
{
    std::vector<Cell> chain;
    const auto device { m_deviceService->device(static_cast<size_t>(slotIndex)) };
    if (!device) {
        return chain;
    }

    chain.push_back({ CellKind::Source, {}, {}, {}, -1, true });
    chain.push_back({ CellKind::Meter, {}, {}, {}, -1, true });

    const auto appendInserts = [&] {
        const auto & effects { device->insertEffectRack().effects() };
        for (size_t i = 0; i < effects.size(); i++) {
            if (const auto & effect { effects[i] }; effect) {
                chain.push_back({ CellKind::Insert,
                                  QString::fromStdString(effect->type()),
                                  QString::fromStdString(effect->typeId()),
                                  QString::fromStdString(effect->id()),
                                  static_cast<int>(i),
                                  effect->enabled() });
            }
        }
    };

    // The whole reason this is assembled rather than fixed. See processDeviceTask() in the engine.
    if (device->effectiveFaderPosition() == Device::FaderPosition::PreInserts) {
        chain.push_back({ CellKind::Fader, {}, {}, {}, -1, true });
        appendInserts();
    } else {
        appendInserts();
        chain.push_back({ CellKind::Fader, {}, {}, {}, -1, true });
    }

    chain.push_back({ CellKind::Clip, {}, {}, {}, -1, true });
    return chain;
}

AudioOverviewService::Graph AudioOverviewService::build() const
{
    Graph graph;
    if (!m_deviceService) {
        return graph;
    }

    const auto slotCount { static_cast<int>(Constants::deviceRackSize()) };

    std::map<int, int> nodeBySlot;
    std::map<std::string, int> nodeByUuid;
    std::map<std::string, int> nodeByName;
    std::map<std::string, std::pair<int, int>> effectCellById;

    const auto registerRackIds = [&effectCellById](const EffectRack & rack, int nodeIndex, int fixedCellIndex) {
        for (const auto & effect : rack.effects()) {
            if (effect) {
                effectCellById[effect->id()] = { nodeIndex, fixedCellIndex };
            }
        }
    };

    bool hasModulation { false };

    // In the Device Rack's order, which the rows below follow
    for (int position = 0; position < slotCount; position++) {
        const auto slot { static_cast<int>(m_deviceService->slotAt(static_cast<size_t>(position))) };
        const auto device { m_deviceService->device(static_cast<size_t>(slot)) };
        if (!device) {
            continue;
        }

        const bool isModulator { dynamic_cast<const ModulationSource *>(device.get()) != nullptr };
        const bool isSubMixer { !isModulator
                                && (QString::fromStdString(device->typeName()) == Constants::subMixerDeviceName()
                                    || !m_deviceService->subMixerMembers(slot).isEmpty()) };

        Node node;
        if (isModulator) {
            node.kind = NodeKind::Modulation;
            hasModulation = true;
        } else if (isSubMixer) {
            node.kind = NodeKind::SubMixer;
        } else {
            node.kind = NodeKind::Device;
        }
        node.slot = slot;
        node.name = QString::fromStdString(device->name());
        node.typeName = QString::fromStdString(device->typeName());
        node.deviceId = QString::fromStdString(device->uuid());
        node.trackIndices = trackIndicesForDevice(slot);
        node.trackNames = trackNames(slot);
        if (!isModulator) {
            node.chain = buildChain(slot);
        }
        node.faderPostInserts = device->effectiveFaderPosition() == Device::FaderPosition::PostInserts;
        node.sendPreFader = device->sendTap() == Device::SendTap::PreFader;
        node.muted = device->muted();
        node.soloed = device->soloed();
        node.soloSilenced = device->soloSilenced();

        const auto racks { device->effectRacks() };
        for (size_t r = 1; r < racks.size(); r++) {
            for (const auto & effect : racks[r].get().effects()) {
                if (effect && effect->enabled()) {
                    node.padEffectCount++;
                }
            }
        }

        const int nodeIndex { static_cast<int>(graph.nodes.size()) };
        for (size_t ci = 0; ci < node.chain.size(); ci++) {
            if (node.chain[ci].kind == CellKind::Insert && !node.chain[ci].effectId.isEmpty()) {
                effectCellById[node.chain[ci].effectId.toStdString()] = { nodeIndex, static_cast<int>(ci) };
            }
        }
        for (size_t r = 1; r < racks.size(); r++) {
            registerRackIds(racks[r].get(), nodeIndex, 0);
        }

        nodeBySlot[slot] = nodeIndex;
        if (!node.deviceId.isEmpty()) {
            nodeByUuid[node.deviceId.toStdString()] = nodeIndex;
        }
        if (!node.name.isEmpty()) {
            nodeByName[node.name.toStdString()] = nodeIndex;
        }
        graph.nodes.push_back(std::move(node));
    }

    // Populate SubMixer member track indices for subtle visual grouping cues
    for (const auto & [slot, nodeIndex] : nodeBySlot) {
        auto & node { graph.nodes.at(static_cast<size_t>(nodeIndex)) };
        if (node.kind != NodeKind::SubMixer) {
            continue;
        }
        std::set<int> seen;
        for (const auto & memberVariant : m_deviceService->subMixerMembers(slot)) {
            const int memberSlot { memberVariant.toInt() };
            if (const auto it { nodeBySlot.find(memberSlot) }; it != nodeBySlot.end()) {
                for (const int ti : graph.nodes.at(static_cast<size_t>(it->second)).trackIndices) {
                    if (seen.insert(ti).second) {
                        node.memberTrackIndices.push_back(ti);
                    }
                }
            }
        }
    }

    // One node per populated slot of the master send rack plus any chained return effects.
    std::map<int, int> nodeBySendIndex;
    const auto & sendRack { m_deviceService->sendEffectRack() };
    const size_t sendChainCount { m_deviceService->sendChainRackCount() };
    for (size_t sendIndex = 0; sendIndex < sendRack.effectCount(); sendIndex++) {
        if (const auto effect { sendRack.effect(sendIndex) }; effect) {
            Node node;
            node.kind = NodeKind::SendEffect;
            node.slot = static_cast<int>(sendIndex);
            node.name = QString::fromStdString(effect->type());
            node.chain.push_back({ CellKind::Insert,
                                   QString::fromStdString(effect->type()),
                                   QString::fromStdString(effect->typeId()),
                                   QString::fromStdString(effect->id()),
                                   static_cast<int>(sendIndex),
                                   effect->enabled() });
            if (sendIndex < sendChainCount) {
                const auto & chainedEffects { m_deviceService->sendChainRack(sendIndex).effects() };
                for (size_t ci = 0; ci < chainedEffects.size(); ci++) {
                    if (const auto & chained { chainedEffects[ci] }; chained) {
                        node.chain.push_back({ CellKind::Insert,
                                               QString::fromStdString(chained->type()),
                                               QString::fromStdString(chained->typeId()),
                                               QString::fromStdString(chained->id()),
                                               static_cast<int>(ci),
                                               chained->enabled() });
                    }
                }
            }
            const int nodeIndex { static_cast<int>(graph.nodes.size()) };
            for (size_t ci = 0; ci < node.chain.size(); ci++) {
                if (!node.chain[ci].effectId.isEmpty()) {
                    effectCellById[node.chain[ci].effectId.toStdString()] = { nodeIndex, static_cast<int>(ci) };
                }
            }
            nodeBySendIndex[static_cast<int>(sendIndex)] = nodeIndex;
            graph.nodes.push_back(std::move(node));
        }
    }

    Node master;
    master.kind = NodeKind::Master;
    master.name = tr("Master");
    const auto & masterEffects { m_deviceService->insertEffectRack().effects() };
    for (size_t i = 0; i < masterEffects.size(); i++) {
        if (const auto & effect { masterEffects[i] }; effect) {
            master.chain.push_back({ CellKind::Insert,
                                     QString::fromStdString(effect->type()),
                                     QString::fromStdString(effect->typeId()),
                                     QString::fromStdString(effect->id()),
                                     static_cast<int>(i),
                                     effect->enabled() });
        }
    }
    const int masterNode { static_cast<int>(graph.nodes.size()) };
    for (size_t ci = 0; ci < master.chain.size(); ci++) {
        if (!master.chain[ci].effectId.isEmpty()) {
            effectCellById[master.chain[ci].effectId.toStdString()] = { masterNode, static_cast<int>(ci) };
        }
    }
    graph.nodes.push_back(std::move(master));

    // --- audio & send edges --------------------------------------------------------------------
    for (const auto & [slot, nodeIndex] : nodeBySlot) {
        const auto & node { graph.nodes.at(static_cast<size_t>(nodeIndex)) };
        if (node.kind == NodeKind::Modulation) {
            continue;
        }

        const auto owningSlot { m_deviceService->subMixerOwningSlot(slot) };
        const auto claimed { owningSlot >= 0 && nodeBySlot.contains(owningSlot) };

        Edge out;
        out.fromNode = nodeIndex;
        out.tapCellIndex = static_cast<int>(node.chain.size());
        if (claimed) {
            out.kind = EdgeKind::SubMixerMember;
            out.toNode = nodeBySlot.at(owningSlot);
        } else {
            out.kind = EdgeKind::DirectOut;
            out.toNode = masterNode;
        }
        graph.edges.push_back(out);

        const auto device { m_deviceService->device(static_cast<size_t>(slot)) };
        const auto faderCell { std::ranges::find_if(node.chain, [](const Cell & cell) { return cell.kind == CellKind::Fader; }) };
        const int faderIndex { faderCell != node.chain.end()
                                 ? static_cast<int>(std::distance(node.chain.begin(), faderCell))
                                 : 0 };

        for (size_t sendIndex = 0; sendIndex < device->reverbSendCount(); sendIndex++) {
            const int sendSlot { static_cast<int>(sendIndex) };
            if (!nodeBySendIndex.contains(sendSlot)) {
                continue;
            }
            const int sendNode { nodeBySendIndex.at(sendSlot) };

            if (const float amount { device->reverbSend(sendIndex) }; amount > 0.0f) {
                Edge send;
                send.kind = EdgeKind::Send;
                send.fromNode = nodeIndex;
                send.toNode = sendNode;
                send.amount = amount;
                send.preFader = node.sendPreFader;
                send.tapCellIndex = node.sendPreFader ? faderIndex : static_cast<int>(node.chain.size());
                graph.edges.push_back(send);
            }

            if (const size_t sourceCount { device->sendSourceCount() }; sourceCount > 0) {
                std::vector<std::pair<QString, float>> padSends;
                float maxPadLevel { 0.0f };
                for (size_t source = 0; source < sourceCount; source++) {
                    if (const float level { device->sendSourceLevel(source, sendIndex) }; level > 0.0f) {
                        const auto rawName { device->sendSourceName(source) };
                        const QString name { rawName.empty() ? QString::number(source + 1) : QString::fromStdString(rawName) };
                        padSends.emplace_back(name, level);
                        maxPadLevel = std::max(maxPadLevel, level);
                    }
                }
                if (!padSends.empty()) {
                    Edge padSend;
                    padSend.kind = EdgeKind::Send;
                    padSend.fromNode = nodeIndex;
                    padSend.toNode = sendNode;
                    padSend.isPadSend = true;
                    padSend.amount = maxPadLevel;
                    padSend.preFader = false;
                    padSend.tapCellIndex = 0;
                    padSend.label = formatPadSendSummary(padSends);
                    graph.edges.push_back(std::move(padSend));
                }
            }
        }
    }

    for (const auto & [sendIndex, nodeIndex] : nodeBySendIndex) {
        Edge out;
        out.kind = EdgeKind::DirectOut;
        out.fromNode = nodeIndex;
        out.toNode = masterNode;
        out.tapCellIndex = static_cast<int>(graph.nodes.at(static_cast<size_t>(nodeIndex)).chain.size());
        graph.edges.push_back(out);
    }

    // --- sidechain edges -----------------------------------------------------------------------
    const auto addSidechainsFromRack = [&](const EffectRack & rack, int targetNode, int fixedCellIndex) {
        int cellIdx { 0 };
        for (const auto & effect : rack.effects()) {
            if (!effect) {
                continue;
            }
            if (effect->enabled()) {
                if (const auto srcSlot { effect->sidechainSourceDeviceIndex() }; srcSlot.has_value()) {
                    if (const auto it { nodeBySlot.find(static_cast<int>(*srcSlot)) }; it != nodeBySlot.end()) {
                        const int resolvedCell { fixedCellIndex >= 0
                                                   ? fixedCellIndex
                                                   : [&]() {
                                                         const auto cellIt { effectCellById.find(effect->id()) };
                                                         return cellIt != effectCellById.end() ? cellIt->second.second : -1;
                                                     }() };
                        Edge sc;
                        sc.kind = EdgeKind::Sidechain;
                        sc.fromNode = it->second;
                        sc.toNode = targetNode;
                        sc.targetCellIndex = resolvedCell;
                        sc.label = QString::fromStdString(effect->type());
                        graph.edges.push_back(std::move(sc));
                    }
                }
            }
            cellIdx++;
        }
        (void)cellIdx;
    };

    for (const auto & [slot, nodeIndex] : nodeBySlot) {
        const auto device { m_deviceService->device(static_cast<size_t>(slot)) };
        if (!device || graph.nodes.at(static_cast<size_t>(nodeIndex)).kind == NodeKind::Modulation) {
            continue;
        }
        const auto racks { device->effectRacks() };
        if (!racks.empty()) {
            addSidechainsFromRack(racks[0].get(), nodeIndex, -1);
        }
        for (size_t r = 1; r < racks.size(); r++) {
            addSidechainsFromRack(racks[r].get(), nodeIndex, 0);
        }
    }

    for (const auto & [sendIndex, nodeIndex] : nodeBySendIndex) {
        if (const auto primary { sendRack.effect(static_cast<size_t>(sendIndex)) }; primary && primary->enabled()) {
            if (const auto srcSlot { primary->sidechainSourceDeviceIndex() }; srcSlot.has_value()) {
                if (const auto it { nodeBySlot.find(static_cast<int>(*srcSlot)) }; it != nodeBySlot.end()) {
                    Edge sc;
                    sc.kind = EdgeKind::Sidechain;
                    sc.fromNode = it->second;
                    sc.toNode = nodeIndex;
                    sc.targetCellIndex = 0;
                    sc.label = QString::fromStdString(primary->type());
                    graph.edges.push_back(std::move(sc));
                }
            }
        }
        if (static_cast<size_t>(sendIndex) < sendChainCount) {
            addSidechainsFromRack(m_deviceService->sendChainRack(static_cast<size_t>(sendIndex)), nodeIndex, -1);
        }
    }

    addSidechainsFromRack(m_deviceService->insertEffectRack(), masterNode, -1);

    // --- modulation edges ----------------------------------------------------------------------
    for (const auto & [slot, nodeIndex] : nodeBySlot) {
        if (graph.nodes.at(static_cast<size_t>(nodeIndex)).kind != NodeKind::Modulation) {
            continue;
        }
        const auto device { m_deviceService->device(static_cast<size_t>(slot)) };
        const auto * modSource { dynamic_cast<const ModulationSource *>(device.get()) };
        if (!modSource) {
            continue;
        }
        std::set<std::tuple<int, int, QString>> seenTargets;
        for (const auto & target : modSource->modulationTargets()) {
            int toNode { -1 };
            int targetCell { -1 };
            if (target.owner == ParameterAutomation::Target::Owner::Device) {
                if (const auto it { nodeByUuid.find(target.ownerId) }; it != nodeByUuid.end()) {
                    toNode = it->second;
                }
            } else if (target.owner == ParameterAutomation::Target::Owner::Effect) {
                if (const auto it { effectCellById.find(target.ownerId) }; it != effectCellById.end()) {
                    toNode = it->second.first;
                    targetCell = it->second.second;
                }
            } else if (target.owner == ParameterAutomation::Target::Owner::Midi) {
                if (const auto it { nodeByName.find(target.ownerId) }; it != nodeByName.end()) {
                    toNode = it->second;
                }
            }
            if (toNode < 0) {
                continue;
            }
            const auto param { QString::fromStdString(target.parameter) };
            const auto dedupKey { std::tuple { toNode, targetCell, param } };
            if (!seenTargets.insert(dedupKey).second) {
                continue;
            }
            Edge mod;
            mod.kind = EdgeKind::Modulation;
            mod.fromNode = nodeIndex;
            mod.toNode = toNode;
            mod.targetCellIndex = targetCell;
            mod.label = param;
            mod.modOwnerKind = static_cast<int>(target.owner);
            mod.modOwnerId = QString::fromStdString(target.ownerId);
            mod.modParameter = param;
            graph.edges.push_back(std::move(mod));
        }
    }

    // --- ranking -------------------------------------------------------------------------------
    const int baseAudioColumn { hasModulation ? 1 : 0 };
    for (auto & node : graph.nodes) {
        if (node.kind == NodeKind::Modulation) {
            node.column = 0;
        } else if (node.kind == NodeKind::Device || node.kind == NodeKind::SubMixer) {
            node.column = baseAudioColumn;
        }
    }

    // Longest path from the audio sources.
    for (int pass = 0; pass < slotCount + 2; pass++) {
        bool moved { false };
        for (const auto & edge : graph.edges) {
            if (edge.kind != EdgeKind::SubMixerMember) {
                continue;
            }
            auto & to { graph.nodes.at(static_cast<size_t>(edge.toNode)) };
            const auto & from { graph.nodes.at(static_cast<size_t>(edge.fromNode)) };
            if (to.column <= from.column) {
                to.column = from.column + 1;
                moved = true;
            }
        }
        if (!moved) {
            break;
        }
    }

    int deepestDevice { baseAudioColumn };
    for (const auto & node : graph.nodes) {
        if (node.kind == NodeKind::Device || node.kind == NodeKind::SubMixer) {
            deepestDevice = std::max(deepestDevice, node.column);
        }
    }
    for (auto & node : graph.nodes) {
        if (node.kind == NodeKind::SendEffect) {
            node.column = deepestDevice + 1;
        }
    }
    int deepest { 0 };
    for (const auto & node : graph.nodes) {
        if (node.kind != NodeKind::Master) {
            deepest = std::max(deepest, node.column + 1);
        }
    }
    graph.nodes.at(static_cast<size_t>(masterNode)).column = deepest;

    // Rows: modulation & sources in rack order, then the send band.
    std::map<int, int> nextRowByColumn;
    for (auto & node : graph.nodes) {
        if (node.kind == NodeKind::SendEffect || node.kind == NodeKind::Master) {
            continue;
        }
        node.row = nextRowByColumn[node.column]++;
    }
    int sendRow { 0 };
    for (const auto & [column, row] : nextRowByColumn) {
        sendRow = std::max(sendRow, row);
    }
    for (auto & node : graph.nodes) {
        if (node.kind == NodeKind::SendEffect) {
            node.row = sendRow++;
        }
    }
    graph.nodes.at(static_cast<size_t>(masterNode)).row = 0;

    for (const auto & node : graph.nodes) {
        graph.columnCount = std::max(graph.columnCount, node.column + 1);
        graph.rowCount = std::max(graph.rowCount, node.row + 1);
    }

    return graph;
}

void AudioOverviewService::setLiveMetersActive(bool active)
{
    if (!m_deviceService || active == m_liveActive) {
        return;
    }

    const auto engine { m_deviceService->audioEngine() };
    const size_t slotCount { Constants::deviceRackSize() };

    if (active) {
        m_savedDeviceMeters.clear();
        for (size_t slot = 0; slot < slotCount; slot++) {
            if (const auto device { m_deviceService->device(slot) }; device) {
                m_savedDeviceMeters[device.get()] = {
                    device->meter().active(),
                    device->outputMeter().active(),
                    device->loadMeter().active()
                };
                device->meter().setActive(true);
                device->outputMeter().setActive(true);
                device->loadMeter().setActive(true);
            }
        }
        if (engine) {
            m_savedSendMeters.resize(engine->sendOutputMeterCount(), false);
            for (size_t i = 0; i < engine->sendOutputMeterCount(); i++) {
                if (auto * meter { engine->sendOutputMeter(i) }; meter) {
                    m_savedSendMeters[i] = meter->active();
                    meter->setActive(true);
                }
            }
            m_savedMasterMeter = engine->masterOutputMeter().active();
            engine->masterOutputMeter().setActive(true);
        }
        m_liveActive = true;
    } else {
        for (size_t slot = 0; slot < slotCount; slot++) {
            if (const auto device { m_deviceService->device(slot) }; device) {
                if (const auto it { m_savedDeviceMeters.find(device.get()) }; it != m_savedDeviceMeters.end()) {
                    device->meter().setActive(it->second.preMeter);
                    device->outputMeter().setActive(it->second.outputMeter);
                    device->loadMeter().setActive(it->second.loadMeter);
                } else {
                    device->meter().setActive(false);
                    device->outputMeter().setActive(false);
                    device->loadMeter().setActive(false);
                }
            }
        }
        m_savedDeviceMeters.clear();
        if (engine) {
            for (size_t i = 0; i < engine->sendOutputMeterCount(); i++) {
                if (auto * meter { engine->sendOutputMeter(i) }; meter) {
                    const bool prev { i < m_savedSendMeters.size() ? m_savedSendMeters[i] : false };
                    meter->setActive(prev);
                }
            }
            engine->masterOutputMeter().setActive(m_savedMasterMeter);
        }
        m_savedSendMeters.clear();
        m_savedMasterMeter = false;
        m_liveActive = false;
    }
}

AudioOverviewService::TelemetrySnapshot AudioOverviewService::sampleTelemetry(const Graph & graph) const
{
    TelemetrySnapshot snapshot;
    snapshot.nodes.resize(graph.nodes.size());
    snapshot.edgeLevels.resize(graph.edges.size(), 0.0f);

    if (!m_deviceService) {
        return snapshot;
    }

    const auto engine { m_deviceService->audioEngine() };

    using ModKey = std::tuple<int, int, QString, QString>;
    std::map<ModKey, float> modActivityMap;

    for (size_t ni = 0; ni < graph.nodes.size(); ni++) {
        const auto & node { graph.nodes[ni] };
        auto & nt { snapshot.nodes[ni] };
        switch (node.kind) {
        case NodeKind::Device:
        case NodeKind::SubMixer:
            if (const auto device { m_deviceService->device(static_cast<size_t>(node.slot)) }; device) {
                nt.peakDb = device->outputMeter().peakDb();
                nt.prePeakDb = device->meter().peakDb();
                nt.clipping = device->clipDetector().clipped();
                nt.cpuPercent = device->loadMeter().loadPercent();
                nt.muted = device->muted();
                nt.soloed = device->soloed();
                nt.soloSilenced = device->soloSilenced();
                if (const auto noteEvent { device->lastPlayedNote() }; noteEvent.serial > 0 && noteEvent.midiNote >= 0) {
                    nt.lastNote = QString::fromStdString(NoteConverter::midiToString(static_cast<uint8_t>(noteEvent.midiNote)));
                    nt.lastNoteSerial = static_cast<quint64>(noteEvent.serial);
                }
            }
            break;
        case NodeKind::Modulation:
            if (const auto device { m_deviceService->device(static_cast<size_t>(node.slot)) }; device) {
                nt.cpuPercent = device->loadMeter().loadPercent();
                if (const auto noteEvent { device->lastPlayedNote() }; noteEvent.serial > 0 && noteEvent.midiNote >= 0) {
                    nt.lastNote = QString::fromStdString(NoteConverter::midiToString(static_cast<uint8_t>(noteEvent.midiNote)));
                    nt.lastNoteSerial = static_cast<quint64>(noteEvent.serial);
                }
                if (const auto * modSource { dynamic_cast<const ModulationSource *>(device.get()) }; modSource) {
                    float maxAct { 0.0f };
                    for (const auto & r : modSource->modulationReadings()) {
                        const ModKey key { static_cast<int>(ni),
                                           static_cast<int>(r.target.owner),
                                           QString::fromStdString(r.target.ownerId),
                                           QString::fromStdString(r.target.parameter) };
                        modActivityMap[key] = std::max(modActivityMap[key], r.activity);
                        maxAct = std::max(maxAct, r.activity);
                    }
                    if (maxAct > 0.0f) {
                        nt.peakDb = -60.0f * (1.0f - maxAct);
                    }
                }
            }
            break;
        case NodeKind::SendEffect:
            if (engine && node.slot >= 0) {
                if (const auto * meter { engine->sendOutputMeter(static_cast<size_t>(node.slot)) }; meter) {
                    nt.peakDb = meter->peakDb();
                }
            }
            break;
        case NodeKind::Master:
            if (engine) {
                nt.peakDb = engine->masterOutputMeter().peakDb();
                nt.clipping = engine->masterClipDetector().clipped();
                nt.cpuPercent = engine->loadMeter().loadPercent();
            }
            break;
        }
    }

    for (size_t ei = 0; ei < graph.edges.size(); ei++) {
        const auto & edge { graph.edges[ei] };
        if (edge.fromNode < 0 || static_cast<size_t>(edge.fromNode) >= snapshot.nodes.size()) {
            continue;
        }
        const auto & fromT { snapshot.nodes[static_cast<size_t>(edge.fromNode)] };
        const auto & fromNode { graph.nodes[static_cast<size_t>(edge.fromNode)] };

        switch (edge.kind) {
        case EdgeKind::DirectOut:
        case EdgeKind::SubMixerMember:
            if (edge.suppressed || fromT.muted || fromT.soloSilenced) {
                snapshot.edgeLevels[ei] = 0.0f;
            } else {
                snapshot.edgeLevels[ei] = dbToNormalized(fromT.peakDb);
            }
            break;
        case EdgeKind::Send:
            if (fromT.muted || fromT.soloSilenced) {
                snapshot.edgeLevels[ei] = 0.0f;
            } else {
                const float tapDb { (edge.preFader || edge.isPadSend) && fromNode.kind != NodeKind::SendEffect
                                      ? fromT.prePeakDb
                                      : fromT.peakDb };
                snapshot.edgeLevels[ei] = dbToNormalized(tapDb) * std::clamp(edge.amount, 0.0f, 1.0f);
            }
            break;
        case EdgeKind::Sidechain:
            if (fromT.muted || fromT.soloSilenced) {
                snapshot.edgeLevels[ei] = 0.0f;
            } else {
                snapshot.edgeLevels[ei] = dbToNormalized(fromT.peakDb);
            }
            break;
        case EdgeKind::Modulation: {
            const ModKey key { edge.fromNode, edge.modOwnerKind, edge.modOwnerId, edge.modParameter };
            if (const auto it { modActivityMap.find(key) }; it != modActivityMap.end()) {
                snapshot.edgeLevels[ei] = it->second;
            }
            break;
        }
        }
    }

    return snapshot;
}

} // namespace noteahead
