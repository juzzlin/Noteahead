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

#include "audio_overview_service_test.hpp"

#include "../../application/service/audio_overview_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/effects/effect_factory.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_device.hpp"
#include "../../plugins/devices/lfo/lfo_device.hpp"
#include "../../plugins/devices/sampler/sampler_device.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/devices/xy_pad/xy_pad_device.hpp"
#include "../../plugins/effects/all_pass_filter/all_pass_filter.hpp"
#include "../../plugins/effects/auto_ducker/auto_ducker.hpp"
#include "../../plugins/effects/gain/gain.hpp"
#include "../../plugins/effects/reverb/reverb.hpp"
#include "../../view/controllers/audio_overview_controller.hpp"
#include "../../view/controllers/effect_rack_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace noteahead {

namespace {

class MockDevice : public Device
{
public:
    explicit MockDevice(std::string name)
      : m_name { std::move(name) }
    {
    }

    std::string name() const override
    {
        return m_name;
    }

    std::string category() const override
    {
        return "Mock";
    }

    std::string typeName() const override
    {
        return "MockDevice";
    }

    std::string typeId() const override
    {
        return "mock-device-id";
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
    }

    void processAudio(AudioContext &) override
    {
    }

    bool hasActiveAudio() const override
    {
        return true;
    }

private:
    std::string m_name;
};

struct Fixture
{
    Fixture()
      : engine { std::make_shared<AudioEngine>() }
      , deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) }
      , editorService { std::make_shared<EditorService>() }
      , service { std::make_shared<AudioOverviewService>(deviceService, editorService) }
    {
        EffectFactory::init();
    }

    std::shared_ptr<MockDevice> addDevice(int slot, const std::string & name)
    {
        auto device = std::make_shared<MockDevice>(name);
        deviceService->setDevice(static_cast<size_t>(slot), device);
        return device;
    }

    //! A send rack slot has to hold something for a send edge to have anywhere to go.
    void addSendEffect(size_t index)
    {
        deviceService->sendEffectRack().setEffect(index, std::make_shared<Reverb>());
    }

    std::shared_ptr<AudioEngine> engine;
    std::shared_ptr<DeviceService> deviceService;
    std::shared_ptr<EditorService> editorService;
    std::shared_ptr<AudioOverviewService> service;
};

using Kind = AudioOverviewService::CellKind;

std::vector<Kind> kindsOf(const AudioOverviewService::Node & node)
{
    std::vector<Kind> kinds;
    for (const auto & cell : node.chain) {
        kinds.push_back(cell.kind);
    }
    return kinds;
}

const AudioOverviewService::Node & nodeForSlot(const AudioOverviewService::Graph & graph, int slot)
{
    const auto it = std::ranges::find_if(graph.nodes, [slot](const auto & node) {
        return node.slot == slot && node.kind != AudioOverviewService::NodeKind::SendEffect;
    });
    Q_ASSERT(it != graph.nodes.end());
    return *it;
}

int indexOfSlot(const AudioOverviewService::Graph & graph, int slot)
{
    const auto it = std::ranges::find_if(graph.nodes, [slot](const auto & node) {
        return node.slot == slot && node.kind != AudioOverviewService::NodeKind::SendEffect;
    });
    return it == graph.nodes.end() ? -1 : static_cast<int>(std::distance(graph.nodes.begin(), it));
}

} // namespace

void AudioOverviewServiceTest::test_chain_preInserts_shouldPutTheFaderBeforeTheInserts()
{
    Fixture fixture;
    const auto device = fixture.addDevice(0, "Device 1");
    device->setFaderPosition(Device::FaderPosition::PreInserts);
    device->insertEffectRack().setEffect(0, std::make_shared<Gain>());

    const auto graph = fixture.service->build();
    const std::vector<Kind> expected { Kind::Source, Kind::Meter, Kind::Fader, Kind::Insert, Kind::Clip };
    QCOMPARE(kindsOf(nodeForSlot(graph, 0)), expected);
}

void AudioOverviewServiceTest::test_chain_postInserts_shouldPutTheFaderAfterTheInserts()
{
    Fixture fixture;
    const auto device = fixture.addDevice(0, "Device 1");
    device->setFaderPosition(Device::FaderPosition::PostInserts);
    device->insertEffectRack().setEffect(0, std::make_shared<Gain>());

    const auto graph = fixture.service->build();
    const std::vector<Kind> expected { Kind::Source, Kind::Meter, Kind::Insert, Kind::Fader, Kind::Clip };
    QCOMPARE(kindsOf(nodeForSlot(graph, 0)), expected);
}

void AudioOverviewServiceTest::test_sendTap_postFader_shouldLeaveFromTheEndOfTheChain()
{
    Fixture fixture;
    fixture.addSendEffect(0);
    const auto device = fixture.addDevice(0, "Device 1");
    device->setSendTap(Device::SendTap::PostFader);
    device->setReverbSend(0, 0.4f);

    const auto graph = fixture.service->build();
    const auto & node = nodeForSlot(graph, 0);
    const auto send = std::ranges::find_if(graph.edges, [](const auto & edge) {
        return edge.kind == AudioOverviewService::EdgeKind::Send;
    });
    QVERIFY(send != graph.edges.end());
    QVERIFY(!send->preFader);
    QCOMPARE(send->tapCellIndex, static_cast<int>(node.chain.size()));
}

void AudioOverviewServiceTest::test_sendTap_preFader_shouldLeaveAfterTheInsertsWhateverTheFaderPosition()
{
    // A pre-fader send takes the inserts' output, so the fader is drawn after them even where it was
    // chosen to sit before them, and the send leaves from just before it.
    const auto tapAndFaderFor = [](Device::FaderPosition position) {
        Fixture fixture;
        fixture.addSendEffect(0);
        const auto device = fixture.addDevice(0, "Device 1");
        device->setFaderPosition(position);
        device->setSendTap(Device::SendTap::PreFader);
        device->setReverbSend(0, 0.4f);
        device->insertEffectRack().setEffect(0, std::make_shared<Gain>());

        const auto graph = fixture.service->build();
        const auto & node = nodeForSlot(graph, 0);
        const auto send = std::ranges::find_if(graph.edges, [](const auto & edge) {
            return edge.kind == AudioOverviewService::EdgeKind::Send;
        });
        Q_ASSERT(send != graph.edges.end());
        const auto fader = std::ranges::find_if(node.chain, [](const auto & cell) { return cell.kind == Kind::Fader; });
        return std::pair { send->tapCellIndex, static_cast<int>(std::distance(node.chain.begin(), fader)) };
    };

    for (const auto position : { Device::FaderPosition::PreInserts, Device::FaderPosition::PostInserts }) {
        const auto [tap, fader] = tapAndFaderFor(position);
        QCOMPARE(tap, fader);
        QCOMPARE(fader, 3); // Source, Meter, Insert, Fader
    }
}

void AudioOverviewServiceTest::test_subMixerMember_shouldRouteThroughTheGroupAndKeepItsSends()
{
    Fixture fixture;
    fixture.addSendEffect(0);
    const auto member = fixture.addDevice(0, "Device 1");
    member->setReverbSend(0, 0.3f);
    fixture.deviceService->setDevice(1, std::make_shared<SubMixerDevice>("Group"));
    QVERIFY(fixture.deviceService->addSubMixerMember(1, 0));

    const auto graph = fixture.service->build();
    const auto memberIndex = indexOfSlot(graph, 0);
    const auto groupIndex = indexOfSlot(graph, 1);

    // Its own path to the master is taken over by the group.
    const auto out = std::ranges::find_if(graph.edges, [&](const auto & edge) {
        return edge.fromNode == memberIndex && edge.kind != AudioOverviewService::EdgeKind::Send;
    });
    QVERIFY(out != graph.edges.end());
    QCOMPARE(out->kind, AudioOverviewService::EdgeKind::SubMixerMember);
    QCOMPARE(out->toNode, groupIndex);

    // But its sends survive: a send bus is a parallel tap, so nothing is heard twice.
    const auto send = std::ranges::find_if(graph.edges, [&](const auto & edge) {
        return edge.fromNode == memberIndex && edge.kind == AudioOverviewService::EdgeKind::Send;
    });
    QVERIFY2(send != graph.edges.end(), "A claimed device lost its sends");
    QVERIFY(std::abs(send->amount - 0.3f) < 0.001f);
}

void AudioOverviewServiceTest::test_ranking_shouldPlaceGroupsRightOfMembersAndMasterLast()
{
    Fixture fixture;
    fixture.addDevice(0, "Device 1");
    fixture.deviceService->setDevice(1, std::make_shared<SubMixerDevice>("Group"));
    QVERIFY(fixture.deviceService->addSubMixerMember(1, 0));
    fixture.addSendEffect(0);

    const auto graph = fixture.service->build();
    const auto & member = nodeForSlot(graph, 0);
    const auto & group = nodeForSlot(graph, 1);
    QVERIFY2(group.column > member.column,
             qPrintable(QString { "Group at column %1, member at %2" }.arg(group.column).arg(member.column)));

    const auto send = std::ranges::find_if(graph.nodes, [](const auto & node) {
        return node.kind == AudioOverviewService::NodeKind::SendEffect;
    });
    QVERIFY(send != graph.nodes.end());
    QCOMPARE(send->column, group.column);
    QVERIFY(send->row > group.row);

    const auto master = std::ranges::find_if(graph.nodes, [](const auto & node) {
        return node.kind == AudioOverviewService::NodeKind::Master;
    });
    QVERIFY(master != graph.nodes.end());
    for (const auto & node : graph.nodes) {
        if (node.kind != AudioOverviewService::NodeKind::Master) {
            QVERIFY2(master->column > node.column,
                     qPrintable(QString { "Master at column %1 is not right of %2" }.arg(master->column).arg(node.name)));
        }
    }
}

void AudioOverviewServiceTest::test_emptyProject_shouldStillHaveAMaster()
{
    Fixture fixture;
    const auto graph = fixture.service->build();

    QCOMPARE(graph.nodes.size(), size_t { 1 });
    QCOMPARE(graph.nodes.at(0).kind, AudioOverviewService::NodeKind::Master);
    QVERIFY(graph.edges.empty());
    // And no empty columns held open for devices and sends that are not there.
    QCOMPARE(graph.columnCount, 1);
    QCOMPARE(graph.rowCount, 1);
}

void AudioOverviewServiceTest::test_rows_movedSlots_shouldFollowTheRackOrder()
{
    Fixture fixture;
    fixture.addDevice(0, "Internal 1");
    fixture.addDevice(1, "Internal 2");
    fixture.addDevice(4, "Internal 5");
    fixture.deviceService->moveSlot(4, 0);

    const auto graph = fixture.service->build();

    QCOMPARE(nodeForSlot(graph, 4).row, 0);
    QCOMPARE(nodeForSlot(graph, 0).row, 1);
    QCOMPARE(nodeForSlot(graph, 1).row, 2);
}

void AudioOverviewServiceTest::test_controller_shouldResolveEffectNamesRegisteredByEitherKey()
{
    Fixture fixture;
    const auto device = fixture.addDevice(0, "Device 1");
    // Gain is listed in the gallery by its type string, All-Pass Filter by its id. Matching on one
    // alone would leave half the effects on the map showing a raw type like "allPassFilter".
    device->insertEffectRack().setEffect(0, EffectFactory::createEffect(Gain::typeIdString()));
    device->insertEffectRack().setEffect(1, EffectFactory::createEffect(AllPassFilter::typeIdString()));

    const auto effectRackController = std::make_shared<EffectRackController>(fixture.deviceService, fixture.editorService);
    AudioOverviewController controller { fixture.service, effectRackController };
    controller.refresh();

    QStringList labels;
    for (const auto & nodeVariant : controller.nodes()) {
        for (const auto & cellVariant : nodeVariant.toMap()["chain"].toList()) {
            if (const auto cell = cellVariant.toMap(); !cell["label"].toString().isEmpty()) {
                labels << cell["label"].toString();
            }
        }
    }

    QVERIFY2(labels.contains("Gain"), qPrintable("Labels: " + labels.join(", ")));
    QVERIFY2(labels.contains("All-Pass Filter"), qPrintable("Labels: " + labels.join(", ")));
}

void AudioOverviewServiceTest::test_trackIndices_shouldCollectSingleAndMultiTrackAssignments()
{
    Fixture fixture;
    const auto single { fixture.addDevice(0, "Synth 1") };
    const auto shared { fixture.addDevice(1, "Shared Drums") };

    const auto song { fixture.editorService->song() };
    song->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(single->name())));
    song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(shared->name())));
    song->setInstrument(2, std::make_shared<Instrument>(QString::fromStdString(shared->name())));

    const auto graph { fixture.service->build() };
    QCOMPARE(nodeForSlot(graph, 0).trackIndices, (std::vector<int> { 0 }));
    QCOMPARE(nodeForSlot(graph, 1).trackIndices, (std::vector<int> { 1, 2 }));
}

void AudioOverviewServiceTest::test_subMixer_emptyAndMemberTrackIndices_shouldClassifyAsSubMixer()
{
    Fixture fixture;
    const auto dev { fixture.addDevice(0, "Bass") };
    fixture.editorService->song()->setInstrument(2, std::make_shared<Instrument>(QString::fromStdString(dev->name())));
    fixture.deviceService->setDevice(1, std::make_shared<SubMixerDevice>("Bus A"));
    fixture.deviceService->setDevice(2, std::make_shared<SubMixerDevice>("Empty Bus"));
    QVERIFY(fixture.deviceService->addSubMixerMember(1, 0));

    const auto graph { fixture.service->build() };
    QCOMPARE(nodeForSlot(graph, 1).kind, AudioOverviewService::NodeKind::SubMixer);
    QCOMPARE(nodeForSlot(graph, 1).memberTrackIndices, (std::vector<int> { 2 }));
    QCOMPARE(nodeForSlot(graph, 2).kind, AudioOverviewService::NodeKind::SubMixer);
    QVERIFY(nodeForSlot(graph, 2).memberTrackIndices.empty());
}

void AudioOverviewServiceTest::test_sendChainRack_shouldAppendFollowUpEffectsToSendNode()
{
    Fixture fixture;
    fixture.addSendEffect(0);
    fixture.deviceService->sendChainRack(0).setEffect(0, std::make_shared<Gain>());
    fixture.deviceService->sendChainRack(0).setEffect(1, std::make_shared<AllPassFilter>());

    const auto graph { fixture.service->build() };
    const auto sendIt { std::ranges::find_if(graph.nodes, [](const auto & node) {
        return node.kind == AudioOverviewService::NodeKind::SendEffect && node.slot == 0;
    }) };
    QVERIFY(sendIt != graph.nodes.end());
    QCOMPARE(sendIt->chain.size(), size_t { 3 });
    QCOMPARE(sendIt->chain[0].effectType, QString { "reverb" });
    QCOMPARE(sendIt->chain[1].effectType, QString { "gain" });
    QCOMPARE(sendIt->chain[2].effectType, QString { "allpassfilter" });
}

void AudioOverviewServiceTest::test_perPadSends_shouldEmitConcisePadSendEdges()
{
    Fixture fixture;
    fixture.addSendEffect(0);
    fixture.addSendEffect(1);
    fixture.addSendEffect(2);

    const auto drums { std::make_shared<DrumSynthDevice>("Drums") };
    fixture.deviceService->setDevice(0, drums);
    drums->setSendSourceLevel(1, 0, 0.35f); // 1 pad on bus 0 (Snare)
    drums->setSendSourceLevel(0, 1, 0.25f); // 2 pads on bus 1
    drums->setSendSourceLevel(1, 1, 0.50f);
    drums->setSendSourceLevel(0, 2, 0.10f); // 3 pads on bus 2
    drums->setSendSourceLevel(1, 2, 0.40f);
    drums->setSendSourceLevel(2, 2, 0.20f);

    const auto sampler { std::make_shared<SamplerDevice>("Sampler") };
    fixture.deviceService->setDevice(1, sampler);
    QCOMPARE(QString::fromStdString(sampler->sendSourceName(0)), QString { "Pad 1" });

    const auto graph { fixture.service->build() };
    std::vector<AudioOverviewService::Edge> padEdges;
    for (const auto & e : graph.edges) {
        if (e.kind == AudioOverviewService::EdgeKind::Send && e.isPadSend) {
            padEdges.push_back(e);
        }
    }
    QCOMPARE(padEdges.size(), size_t { 3 });
    QVERIFY(padEdges[0].label.contains("35%"));
    QVERIFY(padEdges[1].label.contains("25%") && padEdges[1].label.contains("50%"));
    QCOMPARE(padEdges[2].label, QString { "3 pads (40%)" });
}

void AudioOverviewServiceTest::test_sidechains_shouldConnectAcrossDevicePadSubMixerSendAndMaster()
{
    Fixture fixture;
    const auto makeDucker = [](int sourceSlot, bool enabled = true) {
        auto ducker { std::make_shared<AutoDucker>() };
        if (auto p { ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()) }; p) {
            p->get().setValue(static_cast<float>(sourceSlot));
        }
        ducker->sync();
        ducker->setEnabled(enabled);
        return ducker;
    };

    const auto kick { fixture.addDevice(0, "Kick") };
    const auto drums { std::make_shared<DrumSynthDevice>("Drums") };
    fixture.deviceService->setDevice(1, drums);
    drums->insertEffectRack().setEffect(0, makeDucker(0, true));
    drums->voiceEffectRack(0).setEffect(0, makeDucker(0, true));
    drums->insertEffectRack().setEffect(1, makeDucker(0, false)); // disabled -> ignored

    const auto group { std::make_shared<SubMixerDevice>("Group") };
    fixture.deviceService->setDevice(2, group);
    group->insertEffectRack().setEffect(0, makeDucker(0, true));

    fixture.deviceService->sendEffectRack().setEffect(0, makeDucker(0, true));
    fixture.deviceService->sendChainRack(0).setEffect(0, makeDucker(0, true));
    fixture.deviceService->insertEffectRack().setEffect(0, makeDucker(0, true));

    const auto graph { fixture.service->build() };
    int scCount { 0 };
    for (const auto & e : graph.edges) {
        if (e.kind == AudioOverviewService::EdgeKind::Sidechain) {
            QCOMPARE(e.fromNode, indexOfSlot(graph, 0));
            scCount++;
        }
    }
    // device insert + per-pad insert + submixer insert + primary send + send chain + master = 6
    QCOMPARE(scCount, 6);
    QCOMPARE(nodeForSlot(graph, 1).padEffectCount, 1);
    (void)kick;
}

void AudioOverviewServiceTest::test_modulation_shouldClassifyAsModulationAndConnectToTargets()
{
    Fixture fixture;
    const auto synth { fixture.addDevice(0, "Lead") };
    const auto gain { std::make_shared<Gain>() };
    synth->insertEffectRack().setEffect(0, gain);

    const auto lfo { std::make_shared<LfoDevice>("LFO 1") };
    lfo->setTarget(0, { ParameterAutomation::Target::Owner::Device, synth->uuid(), Constants::NahdXml::xmlKeyPan().toStdString(), {} });
    lfo->setTarget(1, { ParameterAutomation::Target::Owner::Effect, gain->id(), Constants::NahdXml::xmlKeyGain().toStdString(), {} });
    fixture.deviceService->setDevice(1, lfo);

    const auto xy { std::make_shared<XyPadDevice>("XY 1") };
    xy->setTarget(0, XyPadDevice::Axis::X, { ParameterAutomation::Target::Owner::Device, synth->uuid(), Constants::NahdXml::xmlKeyVolume().toStdString(), {} });
    fixture.deviceService->setDevice(2, xy);

    const auto graph { fixture.service->build() };
    const auto & lfoNode { nodeForSlot(graph, 1) };
    const auto & xyNode { nodeForSlot(graph, 2) };
    QCOMPARE(lfoNode.kind, AudioOverviewService::NodeKind::Modulation);
    QCOMPARE(xyNode.kind, AudioOverviewService::NodeKind::Modulation);
    QCOMPARE(lfoNode.column, 0);
    QCOMPARE(xyNode.column, 0);
    QCOMPARE(nodeForSlot(graph, 0).column, 1);

    int modEdgesFromLfo { 0 };
    int audioEdgesFromLfo { 0 };
    for (const auto & e : graph.edges) {
        if (e.fromNode == indexOfSlot(graph, 1)) {
            if (e.kind == AudioOverviewService::EdgeKind::Modulation) {
                modEdgesFromLfo++;
            } else {
                audioEdgesFromLfo++;
            }
        }
    }
    QCOMPARE(audioEdgesFromLfo, 0);
    QCOMPARE(modEdgesFromLfo, 2);
}

void AudioOverviewServiceTest::test_liveTelemetry_andAudioEngineSendMasterMeters_shouldTrackAndDecay()
{
    Fixture fixture;
    fixture.addSendEffect(0);
    const auto dev { fixture.addDevice(0, "Hot Synth") };
    dev->setReverbSend(0, 0.5f);
    const auto lfo { std::make_shared<LfoDevice>("LFO") };
    lfo->setTarget(0, { ParameterAutomation::Target::Owner::Device, dev->uuid(), Constants::NahdXml::xmlKeyPan().toStdString(), {} });
    fixture.deviceService->setDevice(1, lfo);

    fixture.service->setLiveMetersActive(true);
    QVERIFY(dev->outputMeter().active());
    QVERIFY(dev->meter().active());
    QVERIFY(dev->loadMeter().active());
    QVERIFY(fixture.engine->masterOutputMeter().active());
    QVERIFY(fixture.engine->sendOutputMeter(0) && fixture.engine->sendOutputMeter(0)->active());

    // Push a hot stereo block through AudioEngine so master + send output meters record live activity
    constexpr uint32_t frames { 512 };
    std::vector<double> stereo(frames * 2, 0.0);
    AudioContext ctx { std::span<double>(stereo), frames, 48000, 120.0 };
    dev->outputMeter().write(nullptr, frames, 48000);
    fixture.engine->process(ctx);

    // Explicitly feed master & send wet meters via engine process by injecting signal on device buffer:
    // Verify meter decays safely on silent blocks and detects clipping when full-scale hits master.
    std::vector<double> loud(frames * 2, 1.25);
    fixture.engine->masterOutputMeter().write(loud.data(), frames, 48000);
    fixture.engine->masterClipDetector().write(loud.data(), frames);
    fixture.engine->sendOutputMeter(0)->write(loud.data(), frames, 48000);

    const auto graph { fixture.service->build() };
    const auto tel { fixture.service->sampleTelemetry(graph) };
    QCOMPARE(tel.nodes.size(), graph.nodes.size());
    QCOMPARE(tel.edgeLevels.size(), graph.edges.size());

    const auto masterIdx { static_cast<size_t>(std::distance(graph.nodes.begin(), std::ranges::find_if(graph.nodes, [](const auto & n) {
                                                                 return n.kind == AudioOverviewService::NodeKind::Master;
                                                             }))) };
    QVERIFY(tel.nodes[masterIdx].clipping);
    QVERIFY(tel.nodes[masterIdx].peakDb > -3.0f);

    // Verify send meter decays smoothly toward silence when passed nullptr
    const float prevSendDb { fixture.engine->sendOutputMeter(0)->peakDb() };
    for (int b = 0; b < 30; b++) {
        fixture.engine->sendOutputMeter(0)->write(nullptr, frames, 48000);
    }
    QVERIFY(fixture.engine->sendOutputMeter(0)->peakDb() < prevSendDb);

    fixture.service->setLiveMetersActive(false);
    QVERIFY(!dev->outputMeter().active());
    QVERIFY(!fixture.engine->masterOutputMeter().active());
    QVERIFY(!fixture.engine->sendOutputMeter(0)->active());
}

void AudioOverviewServiceTest::test_openNode_shouldTargetClickedEffectOrRack()
{
    Fixture fixture;
    const auto dev { fixture.addDevice(0, "Synth") };
    dev->insertEffectRack().setEffect(2, std::make_shared<Reverb>());

    fixture.deviceService->insertEffectRack().setEffect(1, std::make_shared<Gain>());
    fixture.addSendEffect(1);
    fixture.deviceService->sendChainRack(1).setEffect(3, std::make_shared<Gain>());

    const auto rackController { std::make_shared<EffectRackController>(fixture.deviceService, fixture.editorService) };
    AudioOverviewController controller { fixture.service, rackController };
    controller.refresh();

    const auto graph { fixture.service->build() };
    const auto findNode = [&graph](AudioOverviewService::NodeKind kind) -> int {
        for (size_t i = 0; i < graph.nodes.size(); i++) {
            if (graph.nodes[i].kind == kind) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };

    const int devNode { findNode(AudioOverviewService::NodeKind::Device) };
    const int sendNode { findNode(AudioOverviewService::NodeKind::SendEffect) };
    const int masterNode { findNode(AudioOverviewService::NodeKind::Master) };
    QVERIFY(devNode >= 0);
    QVERIFY(sendNode >= 0);
    QVERIFY(masterNode >= 0);

    QSignalSpy deviceSpy { &controller, &AudioOverviewController::deviceOpenRequested };
    QSignalSpy masterSpy { &controller, &AudioOverviewController::masterEffectsOpenRequested };
    QSignalSpy effectSpy { &controller, &AudioOverviewController::effectOpenRequested };

    // Clicking the device insert cell (cellIndex 2: after Source, Meter; PreInserts has Fader before/after -- find Insert cell index dynamically)
    int devInsertCell { -1 };
    for (size_t ci = 0; ci < graph.nodes[static_cast<size_t>(devNode)].chain.size(); ci++) {
        if (graph.nodes[static_cast<size_t>(devNode)].chain[ci].kind == AudioOverviewService::CellKind::Insert) {
            devInsertCell = static_cast<int>(ci);
            break;
        }
    }
    QVERIFY(devInsertCell >= 0);
    controller.openNode(devNode, devInsertCell);
    QCOMPARE(effectSpy.count(), 1);
    QCOMPARE(effectSpy.takeFirst().at(1).toInt(), 2);
    QCOMPARE(rackController->targetDeviceName(), QStringLiteral("Synth"));
    QCOMPARE(rackController->isInsertRack(), true);
    QCOMPARE(rackController->targetSubIndex(), -1);

    // Clicking device header/body opens the device dialog
    controller.openNode(devNode, -1);
    QCOMPARE(deviceSpy.count(), 1);
    QCOMPARE(deviceSpy.takeFirst().at(0).toInt(), 0);

    // Clicking a SendEffect box or its first cell opens that send bus effect directly
    controller.openNode(sendNode, -1);
    QCOMPARE(effectSpy.count(), 1);
    QCOMPARE(effectSpy.takeFirst().at(1).toInt(), 1);
    QCOMPARE(rackController->targetDeviceName(), QString {});
    QCOMPARE(rackController->isInsertRack(), false);
    QCOMPARE(rackController->targetSubIndex(), -1);

    // Clicking a follow-up send-chain cell opens that chained effect on the send bus chain
    controller.openNode(sendNode, 1);
    QCOMPARE(effectSpy.count(), 1);
    QCOMPARE(effectSpy.takeFirst().at(1).toInt(), 3);
    QCOMPARE(rackController->targetDeviceName(), QString {});
    QCOMPARE(rackController->isInsertRack(), false);
    QCOMPARE(rackController->targetSubIndex(), 1);

    // Clicking a Master insert cell opens that exact master insert effect slot
    controller.openNode(masterNode, 0);
    QCOMPARE(effectSpy.count(), 1);
    QCOMPARE(effectSpy.takeFirst().at(1).toInt(), 1);
    QCOMPARE(rackController->targetDeviceName(), QString {});
    QCOMPARE(rackController->isInsertRack(), true);
    QCOMPARE(rackController->targetSubIndex(), -1);

    // Clicking Master outside its cells opens the Master Effects dialog
    controller.openNode(masterNode, -1);
    QCOMPARE(masterSpy.count(), 1);
}

void AudioOverviewServiceTest::test_lastPlayedNote_andEffectSummaries_shouldPopulateTelemetryAndNodes()
{
    Fixture fixture;
    const auto dev { fixture.addDevice(0, "Synth") };
    dev->insertEffectRack().setEffect(0, std::make_shared<Gain>());
    fixture.deviceService->insertEffectRack().setEffect(0, std::make_shared<Gain>());
    fixture.addSendEffect(0);
    fixture.deviceService->sendChainRack(0).setEffect(0, std::make_shared<Gain>());

    const auto rackController { std::make_shared<EffectRackController>(fixture.deviceService, fixture.editorService) };
    AudioOverviewController controller { fixture.service, rackController };
    controller.refresh();

    const auto graph { fixture.service->build() };
    const auto devPos = std::distance(graph.nodes.begin(), std::ranges::find_if(graph.nodes, [](const auto & n) {
                                          return n.kind == AudioOverviewService::NodeKind::Device;
                                      }));
    const auto sendPos = std::distance(graph.nodes.begin(), std::ranges::find_if(graph.nodes, [](const auto & n) {
                                           return n.kind == AudioOverviewService::NodeKind::SendEffect;
                                       }));
    const auto masterPos = std::distance(graph.nodes.begin(), std::ranges::find_if(graph.nodes, [](const auto & n) {
                                             return n.kind == AudioOverviewService::NodeKind::Master;
                                         }));

    const auto nodes = controller.nodes();
    const auto devMap { nodes.at(devPos).toMap() };
    const auto devChain = devMap["chain"].toList();
    const auto insertIt = std::ranges::find_if(devChain, [](const QVariant & v) {
        return v.toMap()["kind"].toInt() == static_cast<int>(AudioOverviewService::CellKind::Insert);
    });
    QVERIFY(insertIt != devChain.end());
    QVERIFY(insertIt->toMap()["summary"].toString().isEmpty());

    const auto masterChain = nodes.at(masterPos).toMap()["chain"].toList();
    const auto masterInsertIt = std::ranges::find_if(masterChain, [](const QVariant & v) {
        return v.toMap()["kind"].toInt() == static_cast<int>(AudioOverviewService::CellKind::Insert);
    });
    QVERIFY(masterInsertIt != masterChain.end());
    QVERIFY(masterInsertIt->toMap()["summary"].toString().isEmpty());

    const auto sendMap { nodes.at(sendPos).toMap() };
    QVERIFY(!sendMap["summary"].toString().isEmpty());
    const auto sendChain = sendMap["chain"].toList();
    QCOMPARE(sendChain.size(), 2);
    QVERIFY(!sendChain.at(0).toMap()["summary"].toString().isEmpty());
    QVERIFY(!sendChain.at(1).toMap()["summary"].toString().isEmpty());

    // Initially no played note
    controller.pollTelemetry();
    const auto tel0 = controller.nodeTelemetry();
    QVERIFY(tel0.at(devPos).toMap()["lastNote"].toString().isEmpty());
    QCOMPARE(tel0.at(devPos).toMap()["lastNoteSerial"].toULongLong(), quint64 { 0 });

    // Playing C-4 (MIDI 48) sets lastNote and bumps serial even on repeat hits
    dev->processMidiNoteOn(48, 100);
    controller.pollTelemetry();
    const auto tel1 = controller.nodeTelemetry();
    const auto map1 { tel1.at(devPos).toMap() };
    QVERIFY(!map1["lastNote"].toString().isEmpty());
    const quint64 serial1 { map1["lastNoteSerial"].toULongLong() };
    QVERIFY(serial1 >= 1);

    dev->processMidiNoteOn(48, 100);
    controller.pollTelemetry();
    const auto tel2 = controller.nodeTelemetry();
    const auto map2 { tel2.at(devPos).toMap() };
    QCOMPARE(map2["lastNote"].toString(), map1["lastNote"].toString());
    QVERIFY(map2["lastNoteSerial"].toULongLong() > serial1);
}

void AudioOverviewServiceTest::test_layoutOptimizer_shouldUntangleCrossedSubMixerAndSendConnections()
{
    Fixture fixture;
    const auto d0 { fixture.addDevice(0, "D0") };
    const auto d1 { fixture.addDevice(1, "D1") };
    const auto d2 { fixture.addDevice(2, "D2") };
    const auto d3 { fixture.addDevice(3, "D3") };

    fixture.deviceService->setDevice(4, std::make_shared<SubMixerDevice>("Group A"));
    fixture.deviceService->setDevice(5, std::make_shared<SubMixerDevice>("Group B"));
    QVERIFY(fixture.deviceService->addSubMixerMember(4, 1));
    QVERIFY(fixture.deviceService->addSubMixerMember(4, 3));
    QVERIFY(fixture.deviceService->addSubMixerMember(5, 0));
    QVERIFY(fixture.deviceService->addSubMixerMember(5, 2));

    fixture.addSendEffect(0);
    fixture.addSendEffect(1);
    d0->setReverbSend(1, 0.5f);
    d2->setReverbSend(1, 0.5f);
    d1->setReverbSend(0, 0.5f);
    d3->setReverbSend(0, 0.5f);

    const auto graph { fixture.service->build() };
    const auto rowOf = [&graph](int slot) { return nodeForSlot(graph, slot).row; };

    // Members of each group should become adjacent rather than interleaved (0, 1, 2, 3)
    QCOMPARE(std::abs(rowOf(1) - rowOf(3)), 1);
    QCOMPARE(std::abs(rowOf(0) - rowOf(2)), 1);

    // SubMixers remain strictly above SendEffects in the shared middle column
    const int maxSubMixerRow { std::max(rowOf(4), rowOf(5)) };
    int minSendRow { std::numeric_limits<int>::max() };
    for (const auto & node : graph.nodes) {
        if (node.kind == AudioOverviewService::NodeKind::SendEffect) {
            minSendRow = std::min(minSendRow, node.row);
        }
    }
    QVERIFY(maxSubMixerRow < minSendRow);

    // Determinism: rebuilding produces identical row assignments
    const auto graph2 { fixture.service->build() };
    QCOMPARE(graph2.nodes.size(), graph.nodes.size());
    for (size_t i = 0; i < graph.nodes.size(); i++) {
        QCOMPARE(graph2.nodes[i].row, graph.nodes[i].row);
    }
}

void AudioOverviewServiceTest::test_layoutOptimizer_shouldPullSidechainPairAdjacent()
{
    Fixture fixture;
    fixture.addDevice(0, "Kick");
    fixture.addDevice(1, "Pad");
    fixture.addDevice(2, "Lead");
    const auto bass { fixture.addDevice(3, "Bass") };

    auto ducker { std::make_shared<AutoDucker>() };
    if (auto p { ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()) }; p) {
        p->get().setValue(0.0f);
    }
    ducker->sync();
    ducker->setEnabled(true);
    bass->insertEffectRack().setEffect(0, ducker);

    const auto graph { fixture.service->build() };
    QCOMPARE(std::abs(nodeForSlot(graph, 0).row - nodeForSlot(graph, 3).row), 1);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_overview_service_test, noteahead::AudioOverviewServiceTest)
