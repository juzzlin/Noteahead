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
#include "device_service.hpp"

#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/utils.hpp"
#include "../../common/xml/application_attributes.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/devices/device_factory.hpp"
#include "../../domain/devices/modulation_source.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/effects/loudness_meter_resettable.hpp"
#include "../../domain/midi/midi_cc_data.hpp"
#include "../../domain/tracker/audio_clip.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/parameter_data.hpp"
#include "../../infra/audio/audio_clip_library.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
#include "../../infra/midi/midi_cc_mapping.hpp"
#include "../../infra/xml/nahd_xml_reader.hpp"
#include "../../infra/xml/nahd_xml_writer.hpp"
#include "../../plugins/devices/sampler/sampler_device.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/devices/xy_pad/xy_pad_device.hpp"

#include <QDateTime>
#include <QFile>
#include <QVariant>

#include <algorithm>
#include <format>
#include <numeric>
#include <ranges>
#include <set>

namespace noteahead {

static const auto TAG = "DeviceService";

namespace {
constexpr int CountInBeatsPerBar { 4 };
constexpr double CountInLevel { 0.5 };
} // namespace

template<typename Getter, typename Setter>
bool invertDeviceFlag(const DeviceService & service, size_t slotIndex, Getter get, Setter set)
{
    const auto target = service.device(slotIndex);
    if (!target || !target->producesAudio()) {
        return false;
    }

    bool anySet { false };
    for (size_t s { 0 }; s < Constants::deviceRackSize(); s++) {
        if (const auto dev = service.device(s); dev && dev->producesAudio() && get(*dev)) {
            anySet = true;
            break;
        }
    }

    const bool soloOtherMode { get(*target) || !anySet };
    bool changed { false };
    for (size_t s { 0 }; s < Constants::deviceRackSize(); s++) {
        if (const auto dev = service.device(s); dev && dev->producesAudio()) {
            const bool desired { soloOtherMode ? (s != slotIndex) : false };
            if (get(*dev) != desired) {
                set(*dev, desired);
                changed = true;
            }
        }
    }
    return changed;
}

static std::vector<size_t> defaultSlotOrder()
{
    std::vector<size_t> order(Constants::deviceRackSize());
    std::iota(order.begin(), order.end(), size_t { 0 });
    return order;
}

DeviceService::DeviceService(AudioEngineS audioEngine, DataServiceS dataService, QObject * parent)
  : QObject { parent }
  , m_audioEngine { std::move(audioEngine) }
  , m_audioClipLibrary { std::make_unique<AudioClipLibrary>() }
  , m_dataService { std::move(dataService) }
  , m_internalDevicePortPrefix { Constants::internalDevicePortPrefix() }
{
    m_slotOrder = defaultSlotOrder();
    m_deviceCache.resize(Constants::deviceRackSize());
}

DeviceService::~DeviceService() = default;

size_t DeviceService::slotAt(size_t position) const
{
    return position < m_slotOrder.size() ? m_slotOrder.at(position) : position;
}

size_t DeviceService::positionOf(size_t slotIndex) const
{
    if (const auto it = std::ranges::find(m_slotOrder, slotIndex); it != m_slotOrder.end()) {
        return static_cast<size_t>(std::distance(m_slotOrder.begin(), it));
    }
    return slotIndex;
}

void DeviceService::moveSlot(size_t slotIndex, size_t position)
{
    const auto from = positionOf(slotIndex);
    if (slotIndex >= m_slotOrder.size() || position >= m_slotOrder.size() || from == position) {
        return;
    }
    m_slotOrder.erase(m_slotOrder.begin() + static_cast<std::ptrdiff_t>(from));
    m_slotOrder.insert(m_slotOrder.begin() + static_cast<std::ptrdiff_t>(position), slotIndex);
    emit dataChanged();
}

void DeviceService::readSlotOrder(ProjectReader & reader)
{
    // Anything that is not a slot, or a slot already listed, is dropped, and whatever slot the list
    // left out goes to the end: a damaged attribute, or one written for a smaller rack, can then
    // only put slots in an odd place, never lose one.
    m_slotOrder.clear();
    if (const auto attribute = Utils::Xml::readStringAttribute(reader, Constants::NahdXml::xmlKeySlotOrder(), false); attribute.has_value()) {
        for (auto && slotString : attribute->split(",", Qt::SkipEmptyParts)) {
            bool converted = false;
            const auto slotIndex = static_cast<size_t>(slotString.trimmed().toUInt(&converted));
            if (converted && slotIndex < Constants::deviceRackSize() && std::ranges::find(m_slotOrder, slotIndex) == m_slotOrder.end()) {
                m_slotOrder.push_back(slotIndex);
            }
        }
    }
    for (const auto slotIndex : defaultSlotOrder()) {
        if (std::ranges::find(m_slotOrder, slotIndex) == m_slotOrder.end()) {
            m_slotOrder.push_back(slotIndex);
        }
    }
}

void DeviceService::setDevice(size_t slotIndex, DeviceS device)
{
    // Whatever was being held for this slot has just been replaced by a real device
    m_unknownDevices.erase(slotIndex);
    connect(device.get(), &Device::dataChanged, this, &DeviceService::dataChanged);
    if (const auto xyPad = std::dynamic_pointer_cast<XyPadDevice>(device); xyPad) {
        connect(xyPad.get(), &XyPadDevice::padPressed, this, [this, xyPad = std::weak_ptr { xyPad }](int pad) {
            // The uuid is renewed when a device is copied, so it is read when the pad is pressed
            if (const auto device = xyPad.lock(); device) {
                emit xyPadPressed(QString::fromStdString(device->uuid()), pad);
            }
        });
    }
    device->setId(slotIndex);
    if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(device)) {
        sampler->setProjectPath(m_projectPath);
        sampler->setPathResolver([this](const QString & path) {
            return m_dataService->resolvePath(path);
        });
    }
    cacheDevice(slotIndex, device);
    m_audioEngine->setDevice(slotIndex, std::move(device));
    emit dataChanged();
}

void DeviceService::setNewDeviceDefaults(NewDeviceDefaults defaults)
{
    m_newDeviceDefaults = defaults;
}

DeviceService::NewDeviceDefaults DeviceService::newDeviceDefaults() const
{
    return m_newDeviceDefaults;
}

void DeviceService::addDevice(size_t slotIndex, DeviceS device)
{
    device->setFaderPosition(m_newDeviceDefaults.faderPosition);
    device->setSendTap(m_newDeviceDefaults.sendTap);
    setDevice(slotIndex, std::move(device));
}

void DeviceService::replaceDevice(size_t slotIndex, DeviceS device)
{
    if (const auto previous = this->device(slotIndex); previous && device) {
        device->adoptChannelStripFrom(*previous);
        setDevice(slotIndex, std::move(device));
    } else if (device) {
        addDevice(slotIndex, std::move(device));
    }
}

void DeviceService::clearDevice(size_t slotIndex)
{
    cacheDevice(slotIndex, nullptr);
    m_audioEngine->clearDevice(slotIndex);
    pruneSubMixerMembers();
    emit dataChanged();
}

bool DeviceService::wouldCreateCycle(size_t subMixerSlot, size_t memberSlot) const
{
    if (subMixerSlot == memberSlot) {
        return true;
    }

    // Walk up from the prospective SubMixer: if anything already reachable as one of memberSlot's
    // descendants is the SubMixer itself, adding the edge would close the loop.
    std::vector<size_t> pending { memberSlot };
    std::set<size_t> visited;
    while (!pending.empty()) {
        const auto current = pending.back();
        pending.pop_back();
        if (!visited.insert(current).second) {
            continue;
        }
        if (current == subMixerSlot) {
            return true;
        }
        if (const auto sub = std::dynamic_pointer_cast<SubMixerDevice>(device(current))) {
            for (const auto nested : sub->members()) {
                pending.push_back(nested);
            }
        }
    }
    return false;
}

void DeviceService::pruneSubMixerMembers()
{
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        const auto sub = std::dynamic_pointer_cast<SubMixerDevice>(device(slotIndex));
        if (!sub) {
            continue;
        }
        auto members = sub->members();
        const auto removed = std::remove_if(members.begin(), members.end(), [this](size_t memberSlot) {
            return !device(memberSlot);
        });
        if (removed != members.end()) {
            members.erase(removed, members.end());
            sub->setMembers(std::move(members));
        }
    }
}

bool DeviceService::canAddSubMixerMember(int subMixerSlot, int memberSlot) const
{
    if (subMixerSlot < 0 || memberSlot < 0) {
        return false;
    }

    const auto subSlot = static_cast<size_t>(subMixerSlot);
    const auto slot = static_cast<size_t>(memberSlot);
    return std::dynamic_pointer_cast<SubMixerDevice>(device(subSlot)) && device(slot) && !wouldCreateCycle(subSlot, slot);
}

bool DeviceService::addSubMixerMember(int subMixerSlot, int memberSlot)
{
    if (!canAddSubMixerMember(subMixerSlot, memberSlot)) {
        return false;
    }

    const auto subSlot = static_cast<size_t>(subMixerSlot);
    const auto slot = static_cast<size_t>(memberSlot);
    const auto sub = std::dynamic_pointer_cast<SubMixerDevice>(device(subSlot));

    // Exclusive membership: being summed by two SubMixers would play the device twice.
    for (size_t other = 0; other < Constants::deviceRackSize(); other++) {
        if (other == subSlot) {
            continue;
        }
        if (const auto otherSub = std::dynamic_pointer_cast<SubMixerDevice>(device(other))) {
            auto members = otherSub->members();
            const auto removed = std::remove(members.begin(), members.end(), slot);
            if (removed != members.end()) {
                members.erase(removed, members.end());
                otherSub->setMembers(std::move(members));
            }
        }
    }

    auto members = sub->members();
    if (std::ranges::find(members, slot) == members.end()) {
        members.push_back(slot);
        sub->setMembers(std::move(members));
    }

    emit dataChanged();
    return true;
}

bool DeviceService::removeSubMixerMember(int subMixerSlot, int memberSlot)
{
    if (subMixerSlot < 0 || memberSlot < 0) {
        return false;
    }

    const auto sub = std::dynamic_pointer_cast<SubMixerDevice>(device(static_cast<size_t>(subMixerSlot)));
    if (!sub) {
        return false;
    }

    auto members = sub->members();
    const auto removed = std::remove(members.begin(), members.end(), static_cast<size_t>(memberSlot));
    if (removed == members.end()) {
        return false;
    }
    members.erase(removed, members.end());
    sub->setMembers(std::move(members));

    emit dataChanged();
    return true;
}

QVariantList DeviceService::subMixerMembers(int subMixerSlot) const
{
    QVariantList result;
    if (subMixerSlot < 0) {
        return result;
    }
    if (const auto sub = std::dynamic_pointer_cast<SubMixerDevice>(device(static_cast<size_t>(subMixerSlot)))) {
        for (const auto slot : sub->members()) {
            result.append(static_cast<int>(slot));
        }
    }
    return result;
}

int DeviceService::subMixerOwningSlot(int memberSlot) const
{
    if (memberSlot < 0) {
        return -1;
    }
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto sub = std::dynamic_pointer_cast<SubMixerDevice>(device(slotIndex))) {
            const auto members = sub->members();
            if (std::ranges::find(members, static_cast<size_t>(memberSlot)) != members.end()) {
                return static_cast<int>(slotIndex);
            }
        }
    }
    return -1;
}

void DeviceService::cacheDevice(size_t slotIndex, DeviceS device)
{
    std::lock_guard<std::mutex> lock { m_deviceCacheMutex };
    if (slotIndex < m_deviceCache.size()) {
        m_deviceCache.at(slotIndex) = std::move(device);
    }
}

void DeviceService::clearDeviceCache()
{
    std::lock_guard<std::mutex> lock { m_deviceCacheMutex };
    std::ranges::fill(m_deviceCache, nullptr);
}

std::optional<size_t> DeviceService::slotFromPortName(const QString & portName) const
{
    if (!portName.startsWith(m_internalDevicePortPrefix)) {
        return std::nullopt;
    }
    // "<prefix> <n>", with the slot numbered from one on the wire and from zero in the rack.
    bool converted = false;
    const auto slot = QStringView { portName }.mid(m_internalDevicePortPrefix.length() + 1).toUInt(&converted);
    if (!converted || !slot) {
        return std::nullopt;
    }
    return static_cast<size_t>(slot - 1);
}

DeviceService::DeviceS DeviceService::deviceForPort(const QString & portName) const
{
    if (const auto slotIndex = slotFromPortName(portName); slotIndex.has_value()) {
        return device(*slotIndex);
    }
    return device(portName.toStdString());
}

size_t DeviceService::modulationSourceCount(const ParameterAutomation::Target & target) const
{
    if (target.ownerId.empty()) {
        return 0;
    }
    size_t count = 0;
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto source = std::dynamic_pointer_cast<ModulationSource>(device(slotIndex)); source) {
            // By destination: two sources over different ranges of a controller still share it
            count += static_cast<size_t>(std::ranges::count_if(source->modulationTargets(), [&target](auto && other) { return other.isSameDestination(target); }));
        }
    }
    return count;
}

DeviceService::ModulationMigrationSummary DeviceService::inspectDeviceModulationMigration(const std::string & oldDeviceUuid, const Device & newDevice) const
{
    ModulationMigrationSummary summary {};
    if (oldDeviceUuid.empty()) {
        return summary;
    }
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto source { std::dynamic_pointer_cast<ModulationSource>(device(slotIndex)) }; source) {
            for (const auto & target : source->modulationTargets()) {
                if (target.owner == ParameterAutomation::Target::Owner::Device && target.ownerId == oldDeviceUuid) {
                    if (newDevice.resolveAutomatableParameter(target.parameter).has_value()) {
                        summary.matched++;
                    } else {
                        summary.unmatched++;
                    }
                }
            }
        }
    }
    return summary;
}

size_t DeviceService::retargetDeviceModulations(const std::string & oldDeviceUuid, const Device & newDevice)
{
    if (oldDeviceUuid.empty()) {
        return 0;
    }
    size_t updatedCount { 0 };
    const auto resolver { [&newDevice](const std::string & key) {
        return newDevice.resolveAutomatableParameter(key);
    } };
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto source { std::dynamic_pointer_cast<ModulationSource>(device(slotIndex)) }; source) {
            updatedCount += source->retargetDeviceModulations(oldDeviceUuid, newDevice.uuid(), resolver);
        }
    }
    return updatedCount;
}

std::vector<std::string> DeviceService::rankModulationParameters(const std::vector<std::string> & priority, const std::vector<std::string> & candidates, size_t count, const std::function<bool(const std::string &)> & isTaken)
{
    // An entry names a parameter by its key, or a pad's or a voice's by what follows the group's
    // prefix: "cutoff" is every "Kick_cutoff", "Snare_cutoff"
    const auto matches = [](const std::string & key, const std::string & entry) {
        return key == entry || (key.size() > entry.size() && key.ends_with(entry) && key.at(key.size() - entry.size() - 1) == '_');
    };
    std::vector<std::string> ordered;
    for (auto && entry : priority) {
        for (auto && key : candidates) {
            if (matches(key, entry) && std::ranges::find(ordered, key) == ordered.end()) {
                ordered.push_back(key);
            }
        }
    }
    for (auto && key : candidates) {
        if (std::ranges::find(ordered, key) == ordered.end()) {
            ordered.push_back(key);
        }
    }

    std::vector<std::string> chosen;
    for (auto && key : ordered) {
        if (chosen.size() < count && !isTaken(key)) {
            chosen.push_back(key);
        }
    }
    for (auto && key : ordered) {
        if (chosen.size() < count && std::ranges::find(chosen, key) == chosen.end()) {
            chosen.push_back(key);
        }
    }
    return chosen;
}

std::vector<std::string> DeviceService::suggestedModulationParameters(ParameterAutomation::Target::Owner owner, const std::string & ownerId, const std::vector<std::string> & candidates, size_t count, const std::vector<ParameterAutomation::Target> & ignored) const
{
    std::vector<std::string> priority;
    auto choosable = candidates;
    if (owner == ParameterAutomation::Target::Owner::Midi) {
        std::erase_if(choosable, [&](auto && key) {
            const auto address = ParameterAutomation::Target { owner, ownerId, key }.midiAddress();
            return address && address->message == ParameterAutomation::Target::MidiMessage::PitchBend;
        });
    }
    if (owner == ParameterAutomation::Target::Owner::Device) {
        if (const auto device = findDevice(ownerId); device) {
            priority = device->modulationPriority();
        }
    } else if (owner == ParameterAutomation::Target::Owner::Midi) {
        // Cutoff and resonance, the pair a pad is classically swept over, then the mod wheel. Never
        // the pitch bend: bending a whole instrument is not something to pick for anyone
        if (!choosable.empty()) {
            if (const auto address = ParameterAutomation::Target { owner, ownerId, choosable.front() }.midiAddress(); address) {
                for (auto && controller : { MidiCcMapping::Controller::SoundController5, MidiCcMapping::Controller::SoundController2, MidiCcMapping::Controller::ModulationWheelMSB }) {
                    priority.push_back(ParameterAutomation::Target::midiCcKey(address->channel, static_cast<uint8_t>(controller)));
                }
            }
        }
    } else if (const auto effect = findEffect(ownerId); effect) {
        priority = effect->modulationPriority();
    }
    return rankModulationParameters(priority, choosable, count, [&](const std::string & key) {
        const ParameterAutomation::Target target { owner, ownerId, key };
        const auto ignoredCount = std::ranges::count_if(ignored, [&target](auto && other) { return other.isSameDestination(target); });
        return modulationSourceCount(target) > static_cast<size_t>(ignoredCount);
    });
}

DeviceService::DeviceS DeviceService::device(size_t slotIndex) const
{
    std::lock_guard<std::mutex> lock { m_deviceCacheMutex };
    return slotIndex < m_deviceCache.size() ? m_deviceCache.at(slotIndex) : nullptr;
}

DeviceService::DeviceS DeviceService::device(const std::string & name) const
{
    if (const auto slotIndex = slotFromPortName(QString::fromStdString(name)); slotIndex.has_value()) {
        return device(*slotIndex);
    }

    // A device renamed away from the slot pattern is still addressable by the name it carries.
    std::lock_guard<std::mutex> lock { m_deviceCacheMutex };
    const auto it = std::ranges::find_if(m_deviceCache, [&name](const auto & device) {
        return device && device->name() == name;
    });
    return it != m_deviceCache.end() ? *it : nullptr;
}

bool DeviceService::isInternalDevice(const QString & portName) const
{
    return portName.startsWith(m_internalDevicePortPrefix);
}

void DeviceService::processMidiNoteOn(const QString & portName, uint8_t note, uint8_t velocity, std::optional<double> noteBeats)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->setNextNoteBeats(noteBeats);
        dev->processMidiNoteOn(note, velocity);
    }
}

std::optional<uint64_t> DeviceService::frameForTime(std::chrono::steady_clock::time_point time) const
{
    if (!m_audioEngine) {
        return std::nullopt;
    }
    const auto anchor = m_audioEngine->frameAnchor();
    if (!anchor.running || !anchor.sampleRate) {
        return std::nullopt;
    }

    const auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count();
    const double seconds = static_cast<double>(nanoseconds - anchor.nanoseconds) / 1e9;
    const auto offset = static_cast<int64_t>(seconds * anchor.sampleRate);
    if (const auto frame = static_cast<int64_t>(anchor.frame) + offset; frame > 0) {
        return static_cast<uint64_t>(frame);
    }
    return std::nullopt;
}

std::set<QString> DeviceService::sampleFilePaths() const
{
    std::set<QString> filePaths;
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(device(slotIndex)); sampler) {
            for (size_t note = 0; note < SamplerDevice::maxSamples; note++) {
                if (const auto filePath = sampler->absoluteFilePath(static_cast<uint8_t>(note)); !filePath.empty()) {
                    filePaths.insert(QString::fromStdString(filePath));
                }
            }
        }
    }
    return filePaths;
}

void DeviceService::startCountInClick(std::chrono::steady_clock::time_point firstBeat, int beats)
{
    if (const auto frame = frameForTime(firstBeat); frame) {
        m_audioEngine->metronome().setBeatsPerBar(CountInBeatsPerBar);
        m_audioEngine->metronome().setLevel(CountInLevel);
        m_audioEngine->metronome().startCountInAt(*frame, beats);
    }
}

void DeviceService::stopCountInClick()
{
    if (m_audioEngine) {
        m_audioEngine->metronome().stopCountIn();
    }
}

std::optional<std::chrono::steady_clock::duration> DeviceService::scheduleLookahead() const
{
    if (!m_audioEngine) {
        return std::nullopt;
    }
    const auto anchor = m_audioEngine->frameAnchor();
    if (!anchor.running || !anchor.sampleRate || !anchor.blockFrames) {
        return std::nullopt;
    }

    // Two things have to be cleared. How far apart the engine's chances to start a note are, which
    // is the gap between blocks and is a whole burst on a backend that delivers them together; and
    // how much audio the backend is holding, which the stream is asked to keep at two blocks. The
    // larger wins, and a margin on top covers the jitter in getting here at all.
    const auto blockNanoseconds = static_cast<int64_t>(1e9 * anchor.blockFrames / anchor.sampleRate);
    const auto needed = std::max(anchor.maxBlockGapNanoseconds, blockNanoseconds * Constants::pulseLatencyBufferCount());
    const auto margin = static_cast<int64_t>(Constants::playbackScheduleMarginMs()) * 1000000;
    return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::nanoseconds { needed + margin });
}

void DeviceService::scheduleMidiNoteOn(const QString & portName, uint8_t note, uint8_t velocity, uint64_t frame, std::optional<double> noteBeats)
{
    if (const auto dev = deviceForPort(portName); dev) {
        Device::ScheduledEvent event;
        event.type = Device::ScheduledEvent::Type::NoteOn;
        event.frame = frame;
        event.note = note;
        event.velocity = velocity;
        event.noteBeats = noteBeats;
        dev->scheduleMidiEvent(event);
    }
}

void DeviceService::scheduleMidiNoteOff(const QString & portName, uint8_t note, uint64_t frame)
{
    if (const auto dev = deviceForPort(portName); dev) {
        Device::ScheduledEvent event;
        event.type = Device::ScheduledEvent::Type::NoteOff;
        event.frame = frame;
        event.note = note;
        dev->scheduleMidiEvent(event);
    }
}

void DeviceService::scheduleMidiCc(const QString & portName, uint8_t controller, uint8_t value, uint8_t channel, uint64_t frame)
{
    if (const auto dev = deviceForPort(portName); dev) {
        Device::ScheduledEvent event;
        event.type = Device::ScheduledEvent::Type::Cc;
        event.frame = frame;
        event.controller = controller;
        event.velocity = value;
        event.channel = channel;
        dev->scheduleMidiEvent(event);
    }
}

void DeviceService::scheduleMidiPitchBend(const QString & portName, uint16_t value, uint8_t channel, uint64_t frame)
{
    if (const auto dev = deviceForPort(portName); dev) {
        Device::ScheduledEvent event;
        event.type = Device::ScheduledEvent::Type::PitchBend;
        event.frame = frame;
        event.value = value;
        event.channel = channel;
        dev->scheduleMidiEvent(event);
    }
}

void DeviceService::clearScheduledEvents()
{
    const std::lock_guard<std::mutex> lock { m_deviceCacheMutex };
    for (auto && device : m_deviceCache) {
        if (device) {
            device->clearScheduledEvents();
        }
    }
}

void DeviceService::prepareAudioClips(const std::vector<std::string> & filePaths)
{
    m_audioClipLibrary->prepare(filePaths);
}

void DeviceService::playAudioClip(const QString & portName, const AudioClipEventData & data, double gain, std::optional<uint64_t> frame, bool muted)
{
    if (const auto dev = deviceForPort(portName); dev) {
        const AudioClipPlayer::Start start { { data.track, data.column }, m_audioClipLibrary->source(data.clip.filePath), data.clip.startFrame, data.clip.frameCount, gain * data.clip.gain(), data.clip.fadeInFrames, data.clip.fadeOutFrames, muted };
        if (frame) {
            Device::ScheduledEvent event;
            event.type = Device::ScheduledEvent::Type::AudioClipStart;
            event.frame = *frame;
            event.audioClip = start;
            dev->scheduleMidiEvent(event);
        } else {
            dev->playAudioClip(start);
        }
    }
}

void DeviceService::setAudioClipMuted(const QString & portName, size_t track, size_t column, bool muted)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->setAudioClipMuted({ track, column }, muted);
    }
}

void DeviceService::stopAudioClips()
{
    const std::lock_guard<std::mutex> lock { m_deviceCacheMutex };
    for (auto && device : m_deviceCache) {
        if (device) {
            device->stopAudioClips();
        }
    }
}

void DeviceService::processMidiNoteOff(const QString & portName, uint8_t note)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->processMidiNoteOff(note);
    }
}

void DeviceService::processMidiCc(const QString & portName, uint8_t controller, uint8_t value, uint8_t channel)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->processMidiCc(controller, value, channel);
    }
}

void DeviceService::processMidiPitchBend(const QString & portName, uint16_t value, uint8_t channel)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->processMidiPitchBend(value, channel);
    }
}

void DeviceService::processMidiProgramChange(const QString & portName, uint8_t program, uint8_t channel)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->processMidiProgramChange(program, channel);
    }
}

void DeviceService::processMidiAllNotesOff(const QString & portName)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->clearActiveNotes();
        dev->processMidiAllNotesOff();
    }
}

void DeviceService::processMidiAllNotesOff()
{
    for (const auto & name : internalDeviceNames()) {
        if (const auto dev = device(name)) {
            dev->clearActiveNotes();
            dev->processMidiAllNotesOff();
        }
    }
}

void DeviceService::setDeviceMutesBypassed(bool bypassed)
{
    for (size_t slotIndex { 0 }; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto dev = device(slotIndex)) {
            dev->setMuteBypassed(bypassed);
        }
    }
}

bool DeviceService::hasSoloedDevices() const
{
    for (size_t slotIndex { 0 }; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto dev = device(slotIndex); dev && dev->producesAudio() && dev->soloed()) {
            return true;
        }
    }
    return false;
}

bool DeviceService::isDeviceSoloSilenced(size_t slotIndex) const
{
    std::vector<size_t> populatedSlots;
    std::vector<DeviceS> devs;
    std::vector<uint8_t> producesAudio;
    std::vector<uint8_t> soloed;
    populatedSlots.reserve(Constants::deviceRackSize());
    devs.reserve(Constants::deviceRackSize());

    std::optional<size_t> queryIdx;
    for (size_t s { 0 }; s < Constants::deviceRackSize(); s++) {
        if (const auto dev = device(s); dev) {
            if (s == slotIndex) {
                queryIdx = populatedSlots.size();
            }
            populatedSlots.push_back(s);
            devs.push_back(dev);
            producesAudio.push_back(dev->producesAudio() ? 1 : 0);
            soloed.push_back(dev->soloed() ? 1 : 0);
        }
    }
    if (!queryIdx) {
        return false;
    }

    std::vector<std::pair<size_t, size_t>> edges;
    for (size_t p { 0 }; p < devs.size(); p++) {
        for (const size_t claimedSlot : devs[p]->claimedOutputSlots()) {
            for (size_t c { 0 }; c < populatedSlots.size(); c++) {
                if (populatedSlots[c] == claimedSlot) {
                    edges.emplace_back(p, c);
                    break;
                }
            }
        }
    }

    std::vector<uint8_t> upward;
    std::vector<uint8_t> downward;
    std::vector<uint8_t> silenced;
    Device::computeSoloSilenced(populatedSlots.size(), producesAudio, soloed, edges, upward, downward, silenced);
    return silenced[*queryIdx] != 0;
}

bool DeviceService::clearAllDeviceSolos()
{
    bool changed { false };
    for (size_t slotIndex { 0 }; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto dev = device(slotIndex); dev && dev->soloed()) {
            dev->setSoloed(false);
            changed = true;
        }
    }
    return changed;
}

bool DeviceService::invertDeviceMute(size_t slotIndex)
{
    return invertDeviceFlag(*this, slotIndex, [](const Device & d) { return d.muted(); }, [](Device & d, bool v) { d.setMuted(v); });
}

bool DeviceService::invertDeviceSolo(size_t slotIndex)
{
    return invertDeviceFlag(*this, slotIndex, [](const Device & d) { return d.soloed(); }, [](Device & d, bool v) { d.setSoloed(v); });
}

bool DeviceService::anyWantsNoteIndexSeek() const
{
    for (const auto & name : internalDeviceNames()) {
        if (const auto dev = device(name); dev && dev->wantsNoteIndexSeek()) {
            return true;
        }
    }
    return false;
}

void DeviceService::seekToNoteIndex(const QString & portName, size_t noteIndex)
{
    if (const auto dev = deviceForPort(portName); dev) {
        dev->seekToNoteIndex(noteIndex);
    }
}

void DeviceService::applyInstrumentPatch(const Instrument & instrument)
{
    const auto portName = instrument.midiAddress().portName();
    if (!isInternalDevice(portName) || !instrument.settings().patch.has_value()) {
        return;
    }
    processMidiProgramChange(portName, *instrument.settings().patch, instrument.midiAddress().channel());
}

void DeviceService::applyInstrumentMidiCcSettings(const Instrument & instrument)
{
    const auto portName = instrument.midiAddress().portName();
    if (!isInternalDevice(portName)) {
        return;
    }

    const auto channel = instrument.midiAddress().channel();
    processMidiCc(portName, static_cast<uint8_t>(MidiCcMapping::Controller::ResetAllControllers), 127, channel);
    for (auto && midiCcSetting : instrument.settings().midiCcSettings) {
        if (midiCcSetting.enabled()) {
            processMidiCc(portName, static_cast<uint8_t>(midiCcSetting.controller()), static_cast<uint8_t>(midiCcSetting.value()), channel);
        }
    }
}

void DeviceService::applyInstrumentSettings(const Instrument & instrument)
{
    applyInstrumentPatch(instrument);
    applyInstrumentMidiCcSettings(instrument);
}

void DeviceService::clearAutomation()
{
    m_audioEngine->clearParameterAutomation();
    // Every automated value is back to what was set: anything showing one has to show that again
    emit parameterAutomationScheduled(0, 0);
    for (const auto & name : internalDeviceNames()) {
        if (const auto dev = device(name)) {
            dev->clearAutomation();
            emit dev->parameterAutomationScheduled(0);
        }
    }
}

DeviceService::InternalDeviceNames DeviceService::internalDeviceNames() const
{
    return m_audioEngine->deviceNames();
}

QStringList DeviceService::internalDeviceNamesQt() const
{
    QStringList names;
    for (const auto & name : internalDeviceNames()) {
        names << QString::fromStdString(name);
    }
    return names;
}

QStringList DeviceService::categories() const
{
    std::set<QString> categories;
    for (const auto & name : internalDeviceNames()) {
        if (const auto dev = device(name)) {
            categories.insert(QString::fromStdString(dev->category()));
        }
    }
    QStringList result;
    for (const auto & c : categories) {
        result << c;
    }
    return result;
}

QStringList DeviceService::devicesByCategory(const QString & category) const
{
    QStringList devices;
    const auto names = internalDeviceNames();
    for (const auto & name : names) {
        if (const auto dev = device(name)) {
            if (QString::fromStdString(dev->category()) == category) {
                devices << QString::fromStdString(name);
            }
        }
    }
    return devices;
}

void DeviceService::setProjectPath(const std::string & projectPath)
{
    m_projectPath = projectPath;
    for (size_t i = 0; i < Constants::deviceRackSize(); i++) {
        if (const auto dev = m_audioEngine->device(i)) {
            if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(dev)) {
                sampler->setProjectPath(m_projectPath);
            }
        }
    }
}

void DeviceService::materializeEphemeralSamples()
{
    if (m_projectPath.empty()) {
        return;
    }
    // Beside the project, in the directory the sampler already writes relative paths against.
    const auto target = QDir { QString::fromStdString(m_projectPath) }.absoluteFilePath("samples");
    for (const auto & name : internalDeviceNames()) {
        if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(device(name)); sampler && !sampler->embedWaveData()) {
            sampler->materializeEphemeralSamples(target);
        }
    }
}

std::map<QString, QString> DeviceService::getFilesToEmbed() const
{
    std::map<QString, QString> allFiles;
    for (const auto & name : internalDeviceNames()) {
        if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(device(name))) {
            const auto files = sampler->getFilesToEmbed();
            allFiles.insert(files.begin(), files.end());
        }
    }
    return allFiles;
}

std::shared_ptr<SynthDevice> DeviceService::findFirstSynthDevice() const
{
    for (const auto & name : internalDeviceNames()) {
        if (auto dev = std::dynamic_pointer_cast<SynthDevice>(device(name))) {
            return dev;
        }
    }
    return {};
}

void DeviceService::serializeDevices(ProjectWriter & writer) const
{
    for (const auto & name : internalDeviceNames()) {
        if (const auto dev = device(name)) {
            dev->serializeToXml(writer);
        }
    }

    // Slots this version could not fill are written back from what was read, so saving a project
    // here never costs it a device that another build would have shown.
    for (const auto & [slotIndex, xml] : m_unknownDevices) {
        if (!device(slotIndex)) {
            writer.writeRawXml(xml);
        }
    }
}

void DeviceService::serializeReverbSends(ProjectWriter & writer) const
{
    for (int deviceSlot = 0; deviceSlot < static_cast<int>(Constants::deviceRackSize()); deviceSlot++) {
        if (const auto dev = m_audioEngine->device(deviceSlot)) {
            for (int effectSlot = 0; effectSlot < static_cast<int>(Constants::effectRackSize()); effectSlot++) {
                const float send = dev->reverbSend(effectSlot);
                if (send > 0.0001f) {
                    writer.writeStartElement(Constants::NahdXml::xmlKeySend());
                    writer.writeAttribute(Constants::NahdXml::xmlKeyDeviceSlot(), QString::number(deviceSlot));
                    writer.writeAttribute(Constants::NahdXml::xmlKeyEffectSlot(), QString::number(effectSlot));
                    writer.writeAttribute(Constants::NahdXml::xmlKeyLevel(), QString::number(Utils::Xml::normalizedToXml(send)));
                    writer.writeEndElement(); // Send
                }
            }

            // The parts of a device that route themselves: a Sampler's pads, a Drum Synth's voices.
            // Written as the same element with a sub-index on it, and only when a part actually
            // sends somewhere -- so a project with none is the file it always was.
            for (size_t sourceIndex = 0; sourceIndex < dev->sendSourceCount(); sourceIndex++) {
                for (int effectSlot = 0; effectSlot < static_cast<int>(Constants::effectRackSize()); effectSlot++) {
                    const float send = dev->sendSourceLevel(sourceIndex, static_cast<size_t>(effectSlot));
                    if (send > 0.0001f) {
                        writer.writeStartElement(Constants::NahdXml::xmlKeySend());
                        writer.writeAttribute(Constants::NahdXml::xmlKeyDeviceSlot(), QString::number(deviceSlot));
                        writer.writeAttribute(Constants::NahdXml::xmlKeySubIndex(), QString::number(sourceIndex));
                        writer.writeAttribute(Constants::NahdXml::xmlKeyEffectSlot(), QString::number(effectSlot));
                        writer.writeAttribute(Constants::NahdXml::xmlKeyLevel(), QString::number(Utils::Xml::normalizedToXml(send)));
                        writer.writeEndElement(); // Send
                    }
                }
            }
        }
    }
}

void DeviceService::serializeSendChains(ProjectWriter & writer) const
{
    const auto chainCount = m_audioEngine->sendChainRackCount();
    const auto anyChain = [&] {
        for (size_t busIndex = 0; busIndex < chainCount; busIndex++) {
            if (m_audioEngine->sendChainRack(busIndex).hasEffects()) {
                return true;
            }
        }
        return false;
    };

    // Written only when there is something to write, so that a song with no chains -- which is every
    // song saved before they existed -- serializes to exactly the file it did before.
    if (!anyChain()) {
        return;
    }

    writer.writeStartElement(Constants::NahdXml::xmlKeySendChains());
    for (size_t busIndex = 0; busIndex < chainCount; busIndex++) {
        const auto & chain = m_audioEngine->sendChainRack(busIndex);
        if (!chain.hasEffects()) {
            continue;
        }
        writer.writeStartElement(Constants::NahdXml::xmlKeySendChain());
        writer.writeAttribute(Constants::NahdXml::xmlKeyIndex(), QString::number(busIndex));
        // No enabled attribute, deliberately: no rack in the project format persists its bypass --
        // not the master racks, not a device's inserts -- and a chain that alone remembered it would
        // be the odd one out. The reader defaults to enabled either way.
        writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
        chain.serializeEffectsToXml(writer);
        writer.writeEndElement(); // InsertEffects
        writer.writeEndElement(); // SendChain
    }
    writer.writeEndElement(); // SendChains
}

void DeviceService::serializeSendEffects(ProjectWriter & writer) const
{
    writer.writeStartElement(Constants::NahdXml::xmlKeySendEffects());
    m_audioEngine->sendEffectRack().serializeEffectsToXml(writer);
    serializeReverbSends(writer);
    serializeSendChains(writer);
    writer.writeEndElement(); // SendEffects
}

void DeviceService::serializeMasterEffects(ProjectWriter & writer) const
{
    writer.writeStartElement(Constants::NahdXml::xmlKeyMasterEffects());

    writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
    m_audioEngine->insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement(); // InsertEffects

    serializeSendEffects(writer);

    writer.writeEndElement(); // MasterEffects
}

void DeviceService::serializeToXml(ProjectWriter & writer)
{
    // Before a single path is written: a pad that is no longer being embedded needs its audio put
    // somewhere real first, and this is the last moment the extracted data is still there to copy.
    materializeEphemeralSamples();

    writer.writeStartElement(Constants::NahdXml::xmlKeyDevices());
    // Absent on a rack that was never reordered, which also keeps such projects as they were
    if (m_slotOrder != defaultSlotOrder()) {
        QStringList slotStrings;
        std::ranges::transform(m_slotOrder, std::back_inserter(slotStrings), [](auto && slotIndex) { return QString::number(slotIndex); });
        writer.writeAttribute(Constants::NahdXml::xmlKeySlotOrder(), slotStrings.join(","));
    }

    serializeDevices(writer);
    serializeMasterEffects(writer);

    writer.writeEndElement(); // Devices
}

DeviceService::DeviceS DeviceService::getDevice(std::string name, std::string typeId)
{
    if (const auto dev = device(name); !dev && !typeId.empty()) {
        return DeviceFactory::createDevice(typeId, name);
    } else {
        return dev;
    }
}

void DeviceService::deserializeDevice(ProjectReader & reader)
{
    const auto name = reader.attribute(Constants::NahdXml::xmlKeyName()).toString();
    const auto typeId = reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString();
    const auto slotAttr = reader.attribute(Constants::NahdXml::xmlKeySlot());
    if (slotAttr.isNull() || slotAttr.toUInt() >= Constants::deviceRackSize()) {
        juzzlin::L(TAG).warning() << std::format("Skipping device {} ({}) with slot index {} out of bounds!", typeId.toStdString(), name.toStdString(), slotAttr.toUInt());
        reader.skipCurrentElement();
        return;
    }
    if (const auto dev = getDevice(name.toStdString(), typeId.toStdString()); dev) {
        setDevice(slotAttr.toUInt(), dev);
        dev->deserializeFromXml(reader);
    } else {
        // Nothing here can show this device, but reading past it would be what finally deletes it.
        // The element is kept exactly as it was written and put back on the next save.
        juzzlin::L(TAG).error() << std::format("Failed to create device {} ({}) with slot index {}: keeping its settings", typeId.toStdString(), name.toStdString(), slotAttr.toUInt());
        m_unknownDevices[slotAttr.toUInt()] = reader.readElementXml();
    }
}

void DeviceService::deserializeEffectSend(ProjectReader & reader)
{
    const auto deviceSlot = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyDeviceSlot(), false);
    const auto effectSlot = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyEffectSlot(), false);
    // An integer level, or in older projects a decimal value
    auto value = Utils::Xml::readNormalizedAttribute(reader, Constants::NahdXml::xmlKeyLevel());
    if (!value) {
        value = Utils::Xml::readDoubleAttribute(reader, Constants::NahdXml::xmlKeyValue(), false);
    }
    // Absent on every send written before parts could route themselves, which is what makes those
    // files read back as the device's own send.
    const auto subIndex = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeySubIndex(), false);
    if (deviceSlot.has_value() && effectSlot.has_value() && value.has_value()) {
        if (const auto dev = m_audioEngine->device(static_cast<size_t>(deviceSlot.value()))) {
            if (subIndex.has_value() && subIndex.value() >= 0) {
                dev->setSendSourceLevel(static_cast<size_t>(subIndex.value()), static_cast<size_t>(effectSlot.value()), static_cast<float>(value.value()));
            } else {
                dev->setReverbSend(static_cast<size_t>(effectSlot.value()), static_cast<float>(value.value()));
            }
        }
    }
    reader.skipCurrentElement();
}

void DeviceService::deserializeSendChains(ProjectReader & reader)
{
    while (reader.readNextStartElement()) {
        if (reader.name() == Constants::NahdXml::xmlKeySendChain()) {
            const auto index = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyIndex(), false);
            while (reader.readNextStartElement()) {
                if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects() && index.has_value() && index.value() >= 0 && static_cast<size_t>(index.value()) < m_audioEngine->sendChainRackCount()) {
                    m_audioEngine->sendChainRack(static_cast<size_t>(index.value())).deserializeEffectsFromXml(reader);
                } else {
                    reader.skipCurrentElement();
                }
            }
        } else {
            reader.skipCurrentElement();
        }
    }
}

void DeviceService::deserializeSendEffects(ProjectReader & reader)
{
    m_audioEngine->sendEffectRack().clear();
    // Every chain is emptied first, so that loading a song that has none leaves nothing behind from
    // whatever was open before it.
    for (size_t busIndex = 0; busIndex < m_audioEngine->sendChainRackCount(); busIndex++) {
        m_audioEngine->sendChainRack(busIndex).clear();
        m_audioEngine->sendChainRack(busIndex).setEnabled(true);
    }
    // Rack-level enabled flag from the <SendEffects> element (defaults to enabled for older projects).
    m_audioEngine->sendEffectRack().setEnabled(reader.attribute(Constants::NahdXml::xmlKeyEnabled()).toString() != Constants::NahdXml::xmlValueFalse());
    while (reader.readNextStartElement()) {
        if (reader.name() == Constants::NahdXml::xmlKeyEffect()) {
            m_audioEngine->sendEffectRack().deserializeEffect(reader);
        } else if (reader.name() == Constants::NahdXml::xmlKeySend()) {
            deserializeEffectSend(reader);
        } else if (reader.name() == Constants::NahdXml::xmlKeySendChains()) {
            deserializeSendChains(reader);
        } else {
            reader.skipCurrentElement();
        }
    }
}

void DeviceService::deserializeMasterEffects(ProjectReader & reader)
{
    while (reader.readNextStartElement()) {
        if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects()) {
            m_audioEngine->insertEffectRack().deserializeEffectsFromXml(reader);
        } else if (reader.name() == Constants::NahdXml::xmlKeySendEffects()) {
            deserializeSendEffects(reader);
        } else if (reader.name() == Constants::NahdXml::xmlKeyEffect()) {
            // Backward compatibility: effects directly under MasterEffects
            m_audioEngine->sendEffectRack().deserializeEffect(reader);
        } else if (reader.name() == Constants::NahdXml::xmlKeySend()) {
            // Backward compatibility: sends directly under MasterEffects
            deserializeEffectSend(reader);
        } else {
            reader.skipCurrentElement();
        }
    }
}

float DeviceService::legacyPresetParameterValue(ProjectReader & reader, const std::string & paramName, const QString & xmlValue) const
{
    const auto xmlMinAttr = reader.attribute(Constants::NahdXml::xmlKeyMin());
    const auto xmlMaxAttr = reader.attribute(Constants::NahdXml::xmlKeyMax());
    if (xmlMinAttr.isNull() || xmlMaxAttr.isNull()) {
        return xmlValue.toFloat();
    }

    const auto xmlMin = xmlMinAttr.toInt();
    const auto xmlMax = xmlMaxAttr.toInt();
    const auto intValue = xmlValue.toInt();

    const auto synth = findFirstSynthDevice();
    if (!synth) {
        return Parameter::xmlValueToInternal(intValue, xmlMin, xmlMax);
    }

    if (const auto p = synth->parameter(paramName); p && (p->get().isDiscrete() || p->get().isBoolean())) {
        return static_cast<float>(intValue);
    }
    return Parameter::xmlValueToInternal(intValue, xmlMin, xmlMax);
}

void DeviceService::deserializeFromXml(ProjectReader & reader)
{
    m_unknownDevices.clear();
    readSlotOrder(reader);

    while (reader.readNextStartElement()) {
        if (reader.name() == Constants::NahdXml::xmlKeyDevice()) {
            deserializeDevice(reader);
        } else if (reader.name() == Constants::NahdXml::xmlKeySynth()) {
            // Handled via generic Device element if present in slot
        } else if (reader.name() == Constants::NahdXml::xmlKeyMasterEffects()) {
            deserializeMasterEffects(reader);
        } else {
            reader.skipCurrentElement();
        }
    }
    emit dataChanged();

    // Reported once for the whole project rather than per device, so that a folder of samples gone
    // missing is one message instead of a dialog per pad.
    QStringList missingSamplePaths;
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(device(slotIndex)); sampler) {
            for (const auto & path : sampler->missingSamplePaths()) {
                missingSamplePaths.append(QString::fromStdString(path));
            }
        }
    }
    if (!missingSamplePaths.isEmpty()) {
        emit samplesMissing(missingSamplePaths);
    }

    QStringList unknownDeviceDescriptions;
    for (const auto & [slotIndex, xml] : m_unknownDevices) {
        NahdXmlReader unknownReader { xml };
        unknownReader.readNextStartElement();
        const auto typeName = unknownReader.attribute(Constants::NahdXml::xmlKeyTypeName()).toString();
        unknownDeviceDescriptions.append(QString { "%1: %2" }.arg(slotIndex + 1).arg(typeName.isEmpty() ? QString { "?" } : typeName));
    }
    if (!unknownDeviceDescriptions.isEmpty()) {
        emit unknownDevicesFound(unknownDeviceDescriptions);
    }
}

void DeviceService::setSamplerAudioFileReaderFactory(SamplerAudioFileReaderFactory factory)
{
    m_samplerAudioFileReaderFactory = std::move(factory);
}

bool DeviceService::exportDeviceSettings(int slotIndex, const QString & filePath) const
{
    QFile file { filePath };
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    NahdXmlWriter writer { file };
    writer.setAutoFormatting(true);
    writer.setAutoFormattingIndent(1);
    return exportDeviceSettings(slotIndex, writer);
}

bool DeviceService::exportDeviceSettings(int slotIndex, ProjectWriter & writer) const
{
    const auto dev = device(static_cast<size_t>(slotIndex));
    if (!dev) {
        return false;
    }

    writer.writeStartDocument();
    writer.writeStartElement(Constants::NahdXml::xmlKeySettings());
    writer.writeAttribute(Constants::NahdXml::xmlKeyFileFormatVersion(), Constants::fileFormatVersion());
    writeApplicationAttributes(writer);
    writer.writeAttribute(Constants::NahdXml::xmlKeyCreatedDate(), QDateTime::currentDateTime().toString(Qt::DateFormat::ISODateWithMs));

    dev->serializeToXml(writer);

    if (const auto sampler = std::dynamic_pointer_cast<SamplerDevice>(dev)) {
        const auto embedFiles = sampler->getFilesToEmbed();
        m_dataService->serializeDataToXml(writer, embedFiles);
    }

    writer.writeEndElement(); // Settings
    writer.writeEndDocument();

    return true;
}

DeviceService::DeviceTypeInfo DeviceService::peekDeviceTypeInfo(const QString & filePath) const
{
    QFile file { filePath };
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    NahdXmlReader reader { file };
    return peekDeviceTypeInfo(reader);
}

DeviceService::DeviceTypeInfo DeviceService::peekDeviceTypeInfo(ProjectReader & reader) const
{
    while (!reader.atEnd() && !reader.hasError()) {
        if (reader.readNext() == ProjectReader::TokenType::StartElement) {
            if (reader.name() == Constants::NahdXml::xmlKeyDevice()) {
                return {
                    reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString(),
                    reader.attribute(Constants::NahdXml::xmlKeyTypeName()).toString()
                };
            }
        }
    }
    return {};
}

bool DeviceService::importDeviceSettings(int slotIndex, const QString & filePath)
{
    QFile file { filePath };
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    return importDeviceSettingsFromXml(slotIndex, QString::fromUtf8(file.readAll()));
}

bool DeviceService::importDeviceSettingsFromXml(int slotIndex, const QString & xml)
{
    // Extract embedded data before deserializing the device so that a Sampler can resolve its
    // nahd:// sample paths while loading. In the file the <Device> element precedes the <Data>
    // blocks, so a single streaming pass would try to load samples before they are extracted.
    // extractData() appends to the already-extracted data (it does not clear), so any embedded
    // samples of a currently loaded project are preserved.
    NahdXmlReader dataReader { xml };
    while (!dataReader.atEnd()) {
        if (dataReader.isStartElement() && dataReader.name() == Constants::NahdXml::xmlKeyData()) {
            m_dataService->extractData(dataReader);
        }
        dataReader.readNext();
    }

    NahdXmlReader reader { xml };
    return importDeviceSettings(slotIndex, reader);
}

bool DeviceService::copyDevice(int sourceSlot, int targetSlot)
{
    if (sourceSlot == targetSlot || !device(static_cast<size_t>(sourceSlot))) {
        return false;
    }

    QString xml;
    {
        NahdXmlWriter writer { xml };
        if (!exportDeviceSettings(sourceSlot, writer)) {
            return false;
        }
    }

    return importDeviceSettingsFromXml(targetSlot, xml);
}

bool DeviceService::importDeviceSettings(int slotIndex, ProjectReader & reader)
{
    while (!reader.atEnd() && !reader.hasError()) {
        const auto token = reader.readNext();
        if (token == ProjectReader::TokenType::StartElement) {
            if (reader.name() == Constants::NahdXml::xmlKeySettings()) {
                while (reader.readNextStartElement()) {
                    if (reader.name() == Constants::NahdXml::xmlKeyDevice()) {
                        const auto typeId = reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString();

                        auto dev = device(static_cast<size_t>(slotIndex));
                        // Create a device when the slot is empty or holds a device of a different type. The slot's
                        // canonical name is used so the imported device integrates as this slot's device regardless of
                        // the name stored in the file.
                        if (!dev || dev->typeId() != typeId.toStdString()) {
                            const auto slotName = Constants::internalDevicePortPrefix().toStdString() + " " + std::to_string(slotIndex + 1);
                            if (typeId.toStdString() == SamplerDevice::typeIdString() && m_samplerAudioFileReaderFactory) {
                                dev = std::make_shared<SamplerDevice>(slotName, m_samplerAudioFileReaderFactory());
                            } else {
                                dev = DeviceFactory::createDevice(typeId.toStdString(), slotName);
                            }
                            if (dev) {
                                setDevice(static_cast<size_t>(slotIndex), dev);
                                // Re-acquire dev because setDevice moved it
                                dev = device(static_cast<size_t>(slotIndex));
                            }
                        }

                        if (dev) {
                            try {
                                dev->deserializeFromXml(reader);
                                dev->setId(static_cast<size_t>(slotIndex));
                                // Imported or copied from another slot, so its effects' ids already
                                // belong to the effects they were saved from.
                                dev->renewEffectIds();
                                dev->renewUuid();
                            } catch (const std::exception & e) {
                                // Deserialization can throw (e.g. a Sampler failing to load a sample). This is
                                // invoked from QML, so swallow the exception here to fail gracefully instead of
                                // crossing the C++/QML boundary and crashing.
                                juzzlin::L(TAG).error() << std::format("Failed to import device settings: {}", e.what());
                                return false;
                            }
                        } else {
                            reader.skipCurrentElement();
                        }
                    } else if (reader.name() == Constants::NahdXml::xmlKeyData()) {
                        m_dataService->extractData(reader);
                    } else {
                        reader.skipCurrentElement();
                    }
                }
            }
        }
    }

    if (reader.hasError()) {
        return false;
    }

    emit dataChanged();
    return true;
}

void DeviceService::reset()
{
    m_slotOrder = defaultSlotOrder();
    clearDeviceCache();
    m_audioEngine->clear();
    emit dataChanged();
}

void DeviceService::resetLoudnessMeters()
{
    const auto resetRack = [](const EffectRack & rack) {
        for (const auto & effect : rack.effects()) {
            if (const auto meter = std::dynamic_pointer_cast<LoudnessMeterResettable>(effect)) {
                meter->requestResetMeters();
            }
        }
    };

    resetRack(m_audioEngine->sendEffectRack());
    resetRack(m_audioEngine->insertEffectRack());
    for (size_t busIndex = 0; busIndex < m_audioEngine->sendChainRackCount(); busIndex++) {
        resetRack(m_audioEngine->sendChainRack(busIndex));
    }
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto device = this->device(slotIndex)) {
            resetRack(device->insertEffectRack());
        }
    }
}

EffectRack & DeviceService::sendEffectRack()
{
    return m_audioEngine->sendEffectRack();
}

DeviceService::EffectLocationList DeviceService::effectLocations() const
{
    EffectLocationList locations;

    const auto addRack = [&locations](const EffectRack & rack, EffectLocation where) {
        // By slot rather than through effects(), which leaves the empty slots out and with them the
        // numbering the rack shows.
        for (size_t slot = 0; slot < rack.effectCount(); slot++) {
            if (auto effect = rack.effect(slot); effect) {
                where.effect = std::move(effect);
                where.effectSlot = slot;
                locations.push_back(where);
            }
        }
    };

    for (size_t slot = 0; slot < Constants::deviceRackSize(); slot++) {
        if (const auto dev = device(slot); dev) {
            const auto racks = dev->effectRacks();
            for (size_t rackIndex = 0; rackIndex < racks.size(); rackIndex++) {
                // The insert rack comes first; every other one belongs to a voice or a pad
                const auto rack = rackIndex == 0 ? EffectLocation::Rack::DeviceInsert : EffectLocation::Rack::DeviceVoice;
                addRack(racks.at(rackIndex).get(), { {}, rack, slot, dev->typeName(), rackIndex == 0 ? 0 : rackIndex - 1, 0 });
            }
        }
    }

    addRack(m_audioEngine->insertEffectRack(), { {}, EffectLocation::Rack::MasterInsert, 0, {}, 0, 0 });
    for (size_t bus = 0; bus < m_audioEngine->sendChainRackCount(); bus++) {
        if (auto effect = m_audioEngine->sendEffectRack().effect(bus); effect) {
            locations.push_back({ std::move(effect), EffectLocation::Rack::Send, 0, {}, bus, bus });
        }
        addRack(m_audioEngine->sendChainRack(bus), { {}, EffectLocation::Rack::SendChain, 0, {}, bus, 0 });
    }

    return locations;
}

std::shared_ptr<Effect> DeviceService::findEffect(const std::string & id) const
{
    if (id.empty()) {
        return {};
    }
    for (auto && location : effectLocations()) {
        if (location.effect->id() == id) {
            return location.effect;
        }
    }
    return {};
}

QString DeviceService::deviceUuidForPort(const QString & portName) const
{
    if (const auto dev = deviceForPort(portName); dev) {
        return QString::fromStdString(dev->uuid());
    }
    return {};
}

std::optional<std::string> DeviceService::noteSoundName(const QString & portName, uint8_t note) const
{
    if (const auto dev = deviceForPort(portName); dev) {
        return dev->noteSoundName(note);
    }
    return {};
}

DeviceService::DeviceS DeviceService::findDevice(const std::string & uuid) const
{
    if (uuid.empty()) {
        return {};
    }
    for (size_t slot = 0; slot < Constants::deviceRackSize(); slot++) {
        if (auto dev = device(slot); dev && dev->uuid() == uuid) {
            return dev;
        }
    }
    return {};
}

void DeviceService::scheduleParameterChange(const ParameterData & data, std::optional<uint64_t> frame)
{
    m_audioEngine->scheduleParameterChange({ data.target(), data.parameter(), data.mode(), data.value(), frame });
}

bool DeviceService::scheduleSideChainCc(const QString & portName, const MidiCcData & data, std::optional<uint64_t> frame)
{
    if (!data.isSideChain() || data.controller() != static_cast<uint8_t>(MidiCcMapping::Controller::ChannelVolumeMSB)) {
        return false;
    }
    if (const auto device = deviceForPort(portName); device) {
        scheduleParameterChange({ data.track(), data.column(), device, Constants::NahdXml::xmlKeyFader().toStdString(), ParameterAutomation::Mode::Relative, Device::faderGainScaleFromMidiCc(data.value()) }, frame);
        return true;
    }
    return false;
}

void DeviceService::notifyParameterAutomation(const ParameterData & data, std::chrono::milliseconds delay)
{
    // A relative automation scales the value the knob shows rather than replacing it, so the knob
    // stays where it is and there is nothing to show
    if (data.mode() == ParameterAutomation::Mode::Relative) {
        return;
    }
    if (const auto target = data.target().lock(); target) {
        const auto delayMs = std::max<qint64>(0, delay.count());
        emit parameterAutomationScheduled(reinterpret_cast<quintptr>(target.get()), delayMs);
        // A device's dialog listens to the device itself, which spares every device controller from
        // having to know about this service
        if (const auto device = std::dynamic_pointer_cast<Device>(target); device) {
            emit device->parameterAutomationScheduled(delayMs);
        }
    }
}

EffectRack & DeviceService::sendChainRack(size_t busIndex)
{
    return m_audioEngine->sendChainRack(busIndex);
}

size_t DeviceService::sendChainRackCount() const
{
    return m_audioEngine->sendChainRackCount();
}

EffectRack & DeviceService::insertEffectRack()
{
    return m_audioEngine->insertEffectRack();
}

size_t DeviceService::masterLatencyFrames(double sampleRate)
{
    return insertEffectRack().latencyFrames(sampleRate);
}

DeviceService::AudioEngineS DeviceService::audioEngine() const
{
    return m_audioEngine;
}

} // namespace noteahead
