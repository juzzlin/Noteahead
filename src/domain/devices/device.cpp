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

#include "device.hpp"

#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/parameter_mapper.hpp"
#include "../../common/utils.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"
#include "../../infra/midi/midi_cc_mapping.hpp"
#include "../dsp/true_stereo_panner.hpp"
#include "../midi/midi_cc_data.hpp"
#include "../midi/pitch_bend_data.hpp"
#include "../tracker/parameter_display.hpp"

#include <QUuid>
#include <QVariant>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <numbers>

namespace noteahead {

Parameter Device::faderParameter()
{
    // Stored as a 0..1 position on the throw rather than as a gain, so the taper can change without
    // the stored number changing meaning. Projects saved before the boost range existed carry a
    // "volume" that was the linear gain itself, which unmapFader() converts back to a position.
    return Parameter {
        Constants::NahdXml::xmlKeyFader().toStdString(),
        Constants::faderUnityPosition(),
        0,
        10000,
        static_cast<int>(std::lround(Constants::faderUnityPosition() * 10000.0f)),
        100,
        Parameter::Type::Continuous,
        { Constants::NahdXml::xmlKeyVolume().toStdString() },
        [](float legacyGain) { return static_cast<float>(ParameterMapper::unmapFader(static_cast<double>(legacyGain))); }
    };
}

Device::Device()
{
    renewUuid();
    addParameter(faderParameter());
    // Unity by default, so a project saved before this existed loads and sounds exactly as it did.
    addParameter(Parameter { Constants::NahdXml::xmlKeyExpression().toStdString(), 1.0f, 0, 10000, 10000, 100, Parameter::Type::Continuous });
    addParameter(Parameter { Constants::NahdXml::xmlKeyGain().toStdString(), 0.5f, -3000, 3000, 0, 100, Parameter::Type::Continuous });
    addParameter(Parameter { Constants::NahdXml::xmlKeyPan().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    // Full width by default, so a project saved before this existed loads and sounds exactly as it did
    addParameter(Parameter { Constants::NahdXml::xmlKeyStereoWidth().toStdString(), 1.0f, 0, 10000, 10000, 100, Parameter::Type::Continuous });

    // Defaults reproduce the chain as it was before the channel strip existed, so a project saved
    // back then — which carries neither key — loads and sounds exactly as it did.
    addParameter(Parameter { Constants::NahdXml::xmlKeyFaderPosition().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeySendTap().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    // Gain staging's own settings, which only matter while Gain Stage is held: no trim, Peak
    addParameter(Parameter { Constants::NahdXml::xmlKeyGainStagingTrim().toStdString(), 0.5f, -600, 600, 0, 100, Parameter::Type::Continuous });
    addParameter(Parameter { Constants::NahdXml::xmlKeyGainStagingMode().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });

    // The channel strip every device has, so that a parameter automation can ride it like any
    // other control: in the units the Global section reads out in
    using Display = ParameterDisplay;
    namespace C = Constants::NahdXml;
    setParameterDisplay(C::xmlKeyFader().toStdString(), { .mapping = Display::Mapping::Fader, .unit = "dB", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Fader") });
    setParameterDisplay(C::xmlKeyGain().toStdString(), { .mapping = Display::Mapping::Bipolar, .unit = "dB", .min = -30.0, .max = 30.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Gain") });
    setParameterDisplay(C::xmlKeyPan().toStdString(), { .mapping = Display::Mapping::Pan, .unit = "%", .min = -100.0, .max = 100.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pan") });
    setParameterDisplay(C::xmlKeyStereoWidth().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Width") });

    m_volume = Constants::faderUnityPosition();

    m_reverbSends.resize(Constants::effectRackSize(), 0.0f);
    // Enough for four LFOs stepping every millisecond through the longest block a render uses, so
    // the audio thread does not allocate to queue them
    m_scheduledModulations.reserve(1024);
}

size_t Device::id() const
{
    return m_id;
}

void Device::setId(size_t id)
{
    m_id = id;
}

const std::string & Device::uuid() const
{
    return m_uuid;
}

void Device::setUuid(std::string uuid)
{
    m_uuid = std::move(uuid);
}

Device::AutomatableParameterList Device::automatableParameters() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    AutomatableParameterList list;
    for (auto && [key, parameter] : parameters()) {
        if (parameter.type() == Parameter::Type::Continuous && parameter.display()) {
            list.push_back({ key, parameter, {}, {} });
        }
    }
    return list;
}

bool Device::hasAutomatableParameter(const std::string & key) const
{
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        const auto renamed { parameter(key) ? std::nullopt : renamedParameterName(key) };
        const auto & name { renamed.value_or(key) };
        if (const auto p { parameter(name) }; p && p->get().type() == Parameter::Type::Continuous) {
            return true;
        }
    }
    const auto list { automatableParameters() };
    return std::ranges::any_of(list, [&key](const auto & item) {
        return item.key == key;
    });
}

std::optional<std::string> Device::resolveAutomatableParameter(const std::string & key) const
{
    if (hasAutomatableParameter(key)) {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        if (!parameter(key)) {
            if (const auto renamed { renamedParameterName(key) }; renamed) {
                if (const auto p { parameter(*renamed) }; p && p->get().type() == Parameter::Type::Continuous) {
                    return *renamed;
                }
            }
        }
        return key;
    }

    namespace C = Constants::NahdXml;
    const std::array<std::pair<std::string, std::string>, 2> aliases {
        std::pair<std::string, std::string> { C::xmlKeyLpfCutoff().toStdString(), C::xmlKeyCutoff().toStdString() },
        std::pair<std::string, std::string> { C::xmlKeyLpfResonance().toStdString(), C::xmlKeyResonance().toStdString() }
    };
    for (const auto & [a, b] : aliases) {
        if (key == a && hasAutomatableParameter(b)) {
            return b;
        }
        if (key == b && hasAutomatableParameter(a)) {
            return a;
        }
    }

    return std::nullopt;
}

bool Device::applyParameterAutomation(const std::string & key, ParameterAutomation::Mode mode, double value)
{
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        // An automation saved before its parameter was renamed still names the old one. An absolute
        // value is a position in the old parameter's domain, so it is converted as a saved value is.
        const auto renamed = parameter(key) ? std::nullopt : renamedParameterName(key);
        const auto & name = renamed.value_or(key);
        const auto p = parameter(name);
        if (!p || p->get().type() != Parameter::Type::Continuous) {
            return false;
        }
        if (const auto & converter = p->get().legacyValueConverter(); renamed && converter && mode == ParameterAutomation::Mode::Absolute) {
            value = static_cast<double>(converter(static_cast<float>(std::clamp(value, 0.0, 1.0))));
        }
        if (const auto effective = ParameterAutomation::effectiveValue(mode, value, p->get()); mode == ParameterAutomation::Mode::Relative) {
            p->get().setRelativeAutomationValue(effective);
        } else {
            p->get().setAutomationValue(effective);
        }
        syncAutomatedParameter(name);
    }
    // Nothing is signalled: this runs on the audio thread, where posting an event allocates and
    // takes a lock, and every event used to re-read the whole dialog. The playback that scheduled
    // the change announces it instead. See DeviceService::notifyParameterAutomation().
    return true;
}

bool Device::applyParameterModulation(const std::string & key, ModulationSourceId sourceId, ParameterModulation::Mode mode, double source, double depth)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // A modulation is in travel either way, so a renamed parameter needs only its new name
    const auto name = parameter(key) ? key : renamedParameterName(key).value_or(key);
    const auto p = parameter(name);
    if (!p || p->get().type() != Parameter::Type::Continuous) {
        return false;
    }
    if (!p->get().setModulatedValue(sourceId, ParameterModulation::modulatedValue(mode, source, depth, p->get()))) {
        return false;
    }
    syncAutomatedParameter(name);
    // Not signalled, as automation is not: this runs on the audio thread
    return true;
}

void Device::clearParameterModulation(const std::string & key, ModulationSourceId sourceId)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    const auto name = parameter(key) ? key : renamedParameterName(key).value_or(key);
    if (const auto p = parameter(name); p && p->get().isModulated()) {
        p->get().clearModulation(sourceId);
        syncAutomatedParameter(name);
    }
}

void Device::syncAutomatedParameter(const std::string &)
{
    syncParameters();
}

void Device::clearParameterAutomation()
{
    clearAutomation();
}

void Device::renewUuid()
{
    m_uuid = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
}

std::vector<MidiCcController> Device::deviceMidiCcControllers() const
{
    return {};
}

std::vector<MidiCcController> Device::availableMidiCcControllers() const
{
    auto controllers = deviceMidiCcControllers();
    const auto wheel = static_cast<uint8_t>(MidiCcMapping::Controller::ModulationWheelMSB);
    if (!modulationWheelTargets().empty() && std::ranges::none_of(controllers, [wheel](auto && controller) { return controller.number == wheel; })) {
        controllers.push_back({ wheel, "Mod Wheel" });
    }

    // A mapped CC means what its mappings make of it, whatever the device would have done with it
    std::vector<MidiCcController> mapped;
    for (auto && mapping : midiMappings()) {
        if (mapping.kind != MidiMapping::Kind::Cc || mapping.controller > MaxMappableCc) {
            continue;
        }
        const auto number = static_cast<uint8_t>(mapping.controller);
        if (const auto it = std::ranges::find(mapped, number, &MidiCcController::number); it != mapped.end()) {
            it->name += " + " + midiMappingName(mapping);
        } else {
            mapped.push_back({ number, midiMappingName(mapping) });
        }
    }
    const auto isMapped = [&mapped](uint8_t number) { return std::ranges::find(mapped, number, &MidiCcController::number) != mapped.end(); };
    std::erase_if(controllers, [&isMapped](auto && controller) { return isMapped(controller.number); });
    std::ranges::sort(mapped, {}, &MidiCcController::number);
    controllers.insert(controllers.end(), mapped.begin(), mapped.end());

    if (const auto expression = expressionMidiCcController(); !isMapped(expression.number)) {
        controllers.push_back(expression);
    }
    return controllers;
}

std::optional<uint8_t> Device::shiftedNote(uint8_t note, int semitones)
{
    if (const int shifted = static_cast<int>(note) + semitones; shifted >= 0 && shifted <= 127) {
        return static_cast<uint8_t>(shifted);
    }
    return std::nullopt;
}

void Device::processMidiNoteOn(uint8_t note, uint8_t velocity)
{
    std::optional<uint8_t> shifted;
    const uint8_t rawNote = note & 0x7f;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        const int semitones = supportsOctave() ? m_octave.load(std::memory_order_relaxed) * 12 : 0;
        m_noteShifts.at(rawNote) = static_cast<int8_t>(semitones);
        shifted = shiftedNote(note, semitones);
    }
    // A note shifted out of MIDI is not played, and its note-off finds it so in the same way
    if (shifted) {
        const size_t word = static_cast<size_t>(rawNote >> 6);
        const uint64_t bit = uint64_t { 1 } << (rawNote & 63);
        if (velocity > 0) {
            m_heldNoteMask.at(word).fetch_or(bit, std::memory_order_relaxed);
            m_triggeredNoteMask.at(word).fetch_or(bit, std::memory_order_relaxed);
            const uint64_t nextSerial { (m_lastNoteEvent.load(std::memory_order_relaxed) >> 8) + 1 };
            m_lastNoteEvent.store((nextSerial << 8) | static_cast<uint64_t>(*shifted & 0x7f), std::memory_order_relaxed);
        } else {
            m_heldNoteMask.at(word).fetch_and(~bit, std::memory_order_relaxed);
        }
        processDeviceMidiNoteOn(*shifted, velocity);
    }
    {
        const std::lock_guard<std::recursive_mutex> lock { m_mutex };
        m_nextNoteBeats.reset();
    }
}

Device::LastNoteEvent Device::lastPlayedNote() const
{
    const uint64_t packed { m_lastNoteEvent.load(std::memory_order_relaxed) };
    const uint64_t serial { packed >> 8 };
    if (serial == 0) {
        return {};
    }
    return { static_cast<int>(packed & 0x7f), serial };
}

void Device::processMidiNoteOff(uint8_t note)
{
    std::optional<uint8_t> shifted;
    const uint8_t rawNote = note & 0x7f;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        auto & started = m_noteShifts.at(rawNote);
        // A note-off with no note-on to match, as the transport sends when it stops, is released
        // where a note-on now would have put it
        const int semitones = started ? *started : (supportsOctave() ? m_octave.load(std::memory_order_relaxed) * 12 : 0);
        started.reset();
        shifted = shiftedNote(note, semitones);
    }
    const size_t word = static_cast<size_t>(rawNote >> 6);
    const uint64_t bit = uint64_t { 1 } << (rawNote & 63);
    m_heldNoteMask.at(word).fetch_and(~bit, std::memory_order_relaxed);
    if (shifted) {
        processDeviceMidiNoteOff(*shifted);
    }
}

float Device::shownParameterValue(const QString & key, float live) const
{
    if (const auto p = parameter(key.toStdString()); p && (p->get().isRelativelyAutomated() || p->get().isModulated())) {
        return p->get().shownValue();
    }
    return live;
}

int Device::octave() const
{
    return m_octave.load(std::memory_order_relaxed);
}

void Device::setOctave(int octave)
{
    const int clamped = supportsOctave() ? std::clamp(octave, MinOctave, MaxOctave) : 0;
    if (m_octave.exchange(clamped) != clamped) {
        emit dataChanged();
    }
}

bool Device::muted() const
{
    return m_muted.load(std::memory_order_relaxed);
}

void Device::setMuted(bool muted)
{
    if (m_muted.exchange(muted) != muted) {
        emit dataChanged();
    }
}

bool Device::soloed() const
{
    return m_soloed.load(std::memory_order_relaxed);
}

void Device::setSoloed(bool soloed)
{
    if (m_soloed.exchange(soloed) != soloed) {
        emit dataChanged();
    }
}

bool Device::soloSilenced() const
{
    return m_soloSilenced.load(std::memory_order_relaxed);
}

void Device::setSoloSilenced(bool silenced)
{
    m_soloSilenced.store(silenced, std::memory_order_relaxed);
}

bool Device::effectivelyMuted() const
{
    const bool silenced { m_muted.load(std::memory_order_relaxed) || m_soloSilenced.load(std::memory_order_relaxed) };
    return silenced && !m_muteBypassed.load(std::memory_order_relaxed);
}

bool Device::computeSoloSilenced(size_t count,
                                 std::span<const uint8_t> producesAudio,
                                 std::span<const uint8_t> soloed,
                                 std::span<const std::pair<size_t, size_t>> claimedEdges,
                                 std::vector<uint8_t> & upward,
                                 std::vector<uint8_t> & downward,
                                 std::vector<uint8_t> & outSilenced)
{
    outSilenced.assign(count, 0);
    bool anySoloed { false };
    for (size_t i { 0 }; i < count; i++) {
        if (producesAudio[i] != 0 && soloed[i] != 0) {
            anySoloed = true;
            break;
        }
    }
    if (!anySoloed) {
        return false;
    }

    upward.resize(count);
    downward.resize(count);
    for (size_t i { 0 }; i < count; i++) {
        const uint8_t active { static_cast<uint8_t>((producesAudio[i] != 0 && soloed[i] != 0) ? 1 : 0) };
        upward[i] = active;
        downward[i] = active;
    }

    // Separate upward (child -> owning SubMixer) and downward (SubMixer -> member) passes keep a
    // soloed member's signal passing through its SubMixer without un-silencing sibling members.
    bool changed { true };
    while (changed) {
        changed = false;
        for (const auto & [parentIdx, childIdx] : claimedEdges) {
            if (parentIdx < count && childIdx < count && upward[childIdx] != 0 && upward[parentIdx] == 0) {
                upward[parentIdx] = 1;
                changed = true;
            }
        }
    }

    changed = true;
    while (changed) {
        changed = false;
        for (const auto & [parentIdx, childIdx] : claimedEdges) {
            if (parentIdx < count && childIdx < count && downward[parentIdx] != 0 && downward[childIdx] == 0) {
                downward[childIdx] = 1;
                changed = true;
            }
        }
    }

    for (size_t i { 0 }; i < count; i++) {
        outSilenced[i] = (producesAudio[i] != 0 && upward[i] == 0 && downward[i] == 0) ? 1 : 0;
    }
    return true;
}

void Device::setMuteBypassed(bool bypassed)
{
    m_muteBypassed.store(bypassed, std::memory_order_relaxed);
}

bool Device::MuteRamp::isUnity() const
{
    return startGain == 1.0 && targetGain == 1.0;
}

void Device::MuteRamp::apply(std::span<double> buffer, uint32_t frameCount) const
{
    if (isUnity()) {
        return;
    }
    const size_t sampleCount = std::min(buffer.size(), static_cast<size_t>(frameCount) * 2);
    if (startGain == targetGain) {
        std::fill(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(sampleCount), 0.0);
        return;
    }
    double gain = startGain;
    for (size_t i = 0; i + 1 < sampleCount; i += 2) {
        gain = step > 0.0 ? std::min(gain + step, targetGain) : std::max(gain + step, targetGain);
        buffer[i] *= gain;
        buffer[i + 1] *= gain;
    }
}

Device::MuteRamp Device::advanceMute(uint32_t frameCount, uint32_t sampleRate)
{
    const double target = effectivelyMuted() ? 0.0 : 1.0;
    MuteRamp ramp { m_muteGain, target, 0.0 };
    if (m_muteGain != target) {
        const double rampFrames = std::max(1.0, MuteRampSeconds * static_cast<double>(sampleRate));
        ramp.step = (target > m_muteGain ? 1.0 : -1.0) / rampFrames;
        const double travelled = static_cast<double>(frameCount) / rampFrames;
        m_muteGain = target > m_muteGain ? std::min(target, m_muteGain + travelled) : std::max(target, m_muteGain - travelled);
    }
    return ramp;
}

bool Device::supportsOctave() const
{
    return true;
}

std::optional<std::string> Device::noteSoundName(uint8_t /*note*/) const
{
    return {};
}

bool Device::producesAudio() const
{
    return true;
}

void Device::processMidiCc(uint8_t controller, uint8_t value, uint8_t channel)
{
    using MidiCcMapping::Controller;
    // The user's mappings come first, so that they can take a controller over from the device
    if (controller <= MaxMappableCc && applyMidiMappings(controller, value)) {
        return;
    }
    if (controller == static_cast<uint8_t>(Controller::ExpressionControllerMSB)) {
        if (updateExpressionParameter(static_cast<float>(value) / 127.0f, false)) {
            emit parametersChanged();
        }
        return;
    }
    if (controller == static_cast<uint8_t>(Controller::ModulationWheelMSB)) {
        if (const auto targets = modulationWheelTargets(); !targets.empty()) {
            applyModulationWheel(targets, value);
            return;
        }
    } else if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
        clearModulationWheel();
    }
    processDeviceMidiCc(controller, value, channel);
}

std::vector<std::string> Device::modulationWheelTargets() const
{
    return {};
}

Device::MidiMappingList Device::midiMappings() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_midiMappings;
}

void Device::setMidiMappings(MidiMappingList mappings)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_midiMappings = std::move(mappings);
}

bool Device::applyMidiMappings(uint8_t controller, uint8_t value)
{
    bool mapped = false;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        const double normalized = static_cast<double>(value) / 127.0;
        for (auto && mapping : m_midiMappings) {
            if (mapping.kind == MidiMapping::Kind::Cc && mapping.controller == controller) {
                applyParameterAutomation(mapping.target, ParameterAutomation::Mode::Absolute, mapping.targetValue(normalized));
                mapped = true;
            }
        }
    }
    if (mapped) {
        emit parametersChanged();
    }
    return mapped;
}

std::string Device::midiMappingName(const MidiMapping & mapping) const
{
    for (auto && automatable : automatableParameters()) {
        if (automatable.key == mapping.target) {
            const auto & display = automatable.parameter.display();
            auto name = display && !display->label.empty() ? display->label : automatable.key;
            return automatable.groupName.empty() ? name : std::format("{} ({})", name, automatable.groupName);
        }
    }
    return mapping.target;
}

void Device::serializeMidiMappingsToXml(ProjectWriter & writer) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (m_midiMappings.empty()) {
        return;
    }
    writer.writeStartElement(Constants::NahdXml::xmlKeyMidiMappings());
    for (auto && mapping : m_midiMappings) {
        mapping.serializeToXml(writer);
    }
    writer.writeEndElement();
}

void Device::deserializeMidiMappingsFromXml(ProjectReader & reader)
{
    MidiMappingList mappings;
    while (reader.readNextStartElement()) {
        if (reader.name() == Constants::NahdXml::xmlKeyMidiMapping()) {
            if (auto mapping = MidiMapping::deserializeFromXml(reader); mapping) {
                mappings.push_back(std::move(*mapping));
            }
        } else {
            reader.skipCurrentElement();
        }
    }
    setMidiMappings(std::move(mappings));
}

namespace {
//! The modulation wheel's own source on its device, apart from the LFO and XY pad slots
constexpr size_t ModulationWheelSlot = std::numeric_limits<size_t>::max();
} // namespace

void Device::applyModulationWheel(const std::vector<std::string> & keys, uint8_t value)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    const auto source = modulationWheelSource();
    for (auto && key : keys) {
        const auto p = parameter(key);
        if (!p || p->get().type() != Parameter::Type::Continuous) {
            continue;
        }
        if (value == 0) {
            p->get().clearModulation(source);
        } else {
            p->get().setModulatedValue(source, modulationWheelValue(p->get().unmodulatedValue(), value));
        }
        // Not signalled: CCs arrive on the audio thread, and the knob does not move anyway
        syncAutomatedParameter(key);
    }
}

void Device::clearModulationWheel()
{
    for (auto && key : modulationWheelTargets()) {
        clearParameterModulation(key, modulationWheelSource());
    }
}

ModulationSourceId Device::modulationWheelSource() const
{
    return { this, ModulationWheelSlot };
}

float Device::modulationWheelValue(float base, uint8_t value)
{
    // From the knob towards the top of the travel, so at rest the patch plays as set
    return base + static_cast<float>(value) / 127.0f * (1.0f - base);
}

void Device::serializeToXml(ProjectWriter & writer) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
    m_insertEffectRack.serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeEndElement(); // Device
}

void Device::deserializeFromXml(ProjectReader & reader)
{
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        deserializeAttributesFromXml(reader);

        while (!reader.atEnd() && !reader.hasError()) {
            const auto token = reader.readNext();
            if (token == ProjectReader::TokenType::EndElement && reader.name() == Constants::NahdXml::xmlKeyDevice()) {
                break;
            }

            if (token == ProjectReader::TokenType::StartElement) {
                if (reader.name() == Constants::NahdXml::xmlKeyParameters()) {
                    deserializeParametersFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyMidiMappings()) {
                    deserializeMidiMappingsFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects()) {
                    m_insertEffectRack.deserializeEffectsFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyParameter()) {
                    deserializeParameter(reader);
                } else {
                    reader.skipCurrentElement();
                }
            }
        }

        syncParameters();
    }
    emit dataChanged();
}

void Device::applyPresetParametersFromXml(ProjectReader & reader)
{
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        reset();
        deserializeParametersFromXml(reader);
        syncParameters();
    }
    emit dataChanged();
}

uint32_t Device::sampleRate() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_sampleRate;
}

void Device::setSampleRate(uint32_t sampleRate)
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        if (m_sampleRate != sampleRate) {
            m_sampleRate = sampleRate;
            changed = true;
        }
    }
    if (changed) {
        emit sampleRateChanged();
    }
}

std::recursive_mutex & Device::mutex() const
{
    return m_mutex;
}

float Device::volume() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // As set rather than as playing: what a knob shows and what a copy takes. Under a relative
    // automation the two differ, and the knob is the ceiling the automation scales, so it stays put.
    const auto p = parameter(Constants::NahdXml::xmlKeyFader().toStdString());
    return p ? p->get().shownValue() : m_volume;
}

void Device::setVolume(float volume)
{
    if (updateVolumeParameter(volume, true)) {
        emit dataChanged();
    }
}

float Device::faderPositionFromMidiCc(uint8_t value)
{
    return std::min(1.0f, static_cast<float>(value) / 127.0f * Constants::faderUnityPosition());
}

double Device::faderGainScaleFromMidiCc(uint8_t value)
{
    const double unityGain = ParameterMapper::mapFader(static_cast<double>(faderPositionFromMidiCc(127)));
    return std::clamp(ParameterMapper::mapFader(static_cast<double>(faderPositionFromMidiCc(value))) / unityGain, 0.0, 1.0);
}

MidiCcController Device::faderMidiCcController()
{
    // Named after the knob it drives rather than after the MIDI controller it rides on: every
    // device labels this Fader, and the automation editor takes its name from here.
    return { static_cast<uint8_t>(MidiCcMapping::Controller::ChannelVolumeMSB), "Fader", 0, Constants::faderMaxMidiCcValue() };
}

float Device::expression() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_expression;
}

void Device::setExpression(float expression)
{
    if (updateExpressionParameter(expression, true)) {
        emit dataChanged();
    }
}

MidiCcController Device::expressionMidiCcController()
{
    // Plain MIDI 1.0 range: unlike the fader, expression only ever attenuates what the fader lets
    // through, so there is nothing above 127 for it to reach.
    return { static_cast<uint8_t>(MidiCcMapping::Controller::ExpressionControllerMSB), "Expression" };
}

float Device::gain() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // As set rather than as playing: what a knob shows and what a copy takes. Under a relative
    // automation the two differ, and the knob is the ceiling the automation scales, so it stays put.
    const auto p = parameter(Constants::NahdXml::xmlKeyGain().toStdString());
    return p ? p->get().shownValue() : m_gain;
}

void Device::setGain(float gain)
{
    if (updateGainParameter(gain, true)) {
        emit dataChanged();
    }
}

float Device::pan() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // As set rather than as playing: what a knob shows and what a copy takes. Under a relative
    // automation the two differ, and the knob is the ceiling the automation scales, so it stays put.
    const auto p = parameter(Constants::NahdXml::xmlKeyPan().toStdString());
    return p ? p->get().shownValue() : m_pan;
}

void Device::setPan(float pan)
{
    if (updatePanParameter(pan, true)) {
        emit dataChanged();
    }
}

float Device::width() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // As set rather than as playing, like pan()
    const auto p = parameter(Constants::NahdXml::xmlKeyStereoWidth().toStdString());
    return p ? p->get().shownValue() : m_width;
}

void Device::setWidth(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStereoWidth().toStdString(), value);
}

float Device::reverbSend(size_t index) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (index < m_reverbSends.size()) {
        return m_reverbSends[index];
    }
    return 0.0f;
}

void Device::setReverbSend(size_t index, float send)
{
    if (updateReverbSendParameter(index, send)) {
        emit dataChanged();
    }
}

size_t Device::sendSourceCount() const
{
    return 0;
}

std::string Device::sendSourceName(size_t) const
{
    return {};
}

float Device::sendSourceLevel(size_t, size_t) const
{
    return 0.0f;
}

void Device::setSendSourceLevel(size_t, size_t, float)
{
}

bool Device::hasSendSources() const
{
    // Asked once a block, by the drum devices only, of a dozen voices and a couple of buses. Holding
    // the lock across the scan makes the per-source locks within it cheap re-entries; a cached flag
    // would have to follow every path that writes a send level, the loading of a project included.
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    const auto sources = sendSourceCount();
    const auto buses = m_reverbSends.size();
    for (size_t source = 0; source < sources; source++) {
        for (size_t bus = 0; bus < buses; bus++) {
            if (sendSourceLevel(source, bus) > 0.0f) {
                return true;
            }
        }
    }
    return false;
}

size_t Device::reverbSendCount() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_reverbSends.size();
}

uint64_t Device::reverbSendsVersion() const
{
    return m_reverbSendsVersion.load(std::memory_order_acquire);
}

void Device::copyReverbSends(double * destination, size_t count) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    const size_t copied = std::min(count, m_reverbSends.size());
    for (size_t i = 0; i < copied; i++) {
        destination[i] = static_cast<double>(m_reverbSends[i]);
    }
    for (size_t i = copied; i < count; i++) {
        destination[i] = 0.0;
    }
}

bool Device::updateVolumeParameter(float volume, bool authored)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (auto p = parameter(Constants::NahdXml::xmlKeyFader().toStdString()); p) {
        const float oldVal = p->get().value();
        if (authored) {
            p->get().setValue(volume);
        } else {
            p->get().setAutomationValue(volume);
        }
        syncParameters();
        return !qFuzzyCompare(p->get().value(), oldVal);
    }
    return false;
}

bool Device::updateExpressionParameter(float expression, bool authored)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (auto p = parameter(Constants::NahdXml::xmlKeyExpression().toStdString()); p) {
        const float oldVal = p->get().value();
        if (authored) {
            p->get().setValue(expression);
        } else {
            p->get().setAutomationValue(expression);
        }
        syncParameters();
        return !qFuzzyCompare(p->get().value(), oldVal);
    }
    return false;
}

bool Device::updateGainParameter(float gain, bool authored)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (auto p = parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        const float oldVal = p->get().value();
        if (authored) {
            p->get().setValue(gain);
        } else {
            p->get().setAutomationValue(gain);
        }
        syncParameters();
        return !qFuzzyCompare(p->get().value(), oldVal);
    }
    return false;
}

bool Device::updatePanParameter(float pan, bool authored)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (auto p = parameter(Constants::NahdXml::xmlKeyPan().toStdString()); p) {
        const float oldVal = p->get().value();
        if (authored) {
            p->get().setValue(pan);
        } else {
            p->get().setAutomationValue(pan);
        }
        syncParameters();
        return !qFuzzyCompare(p->get().value(), oldVal);
    }
    return false;
}

bool Device::updateReverbSendParameter(size_t index, float send)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };

    // Reverb sends are not parameters and nothing automates them, so there is no live layer here.
    if (index < m_reverbSends.size()) {
        const float oldVal = m_reverbSends[index];
        m_reverbSends[index] = send;
        m_reverbSendsVersion.fetch_add(1, std::memory_order_release);
        return !qFuzzyCompare(m_reverbSends[index], oldVal);
    }
    return false;
}

void Device::syncParameters()
{
    if (auto p = parameter(Constants::NahdXml::xmlKeyFader().toStdString()); p) {
        m_volume = p->get().value();
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyExpression().toStdString()); p) {
        m_expression = p->get().value();
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        m_gain = p->get().value();
        m_linearGain = static_cast<float>(ParameterMapper::mapDecibel(m_gain, 30.0));
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyPan().toStdString()); p) {
        m_pan = p->get().value();
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyStereoWidth().toStdString()); p) {
        m_width = p->get().value();
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyFaderPosition().toStdString()); p) {
        m_faderPosition = p->get().xmlValue() ? FaderPosition::PostInserts : FaderPosition::PreInserts;
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeySendTap().toStdString()); p) {
        m_sendTap = p->get().xmlValue() ? SendTap::PreFader : SendTap::PostFader;
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyGainStagingTrim().toStdString()); p) {
        m_gainStagingTrimDb = (static_cast<double>(p->get().value()) - 0.5) * 2.0 * GainStagingTrimRangeDb;
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyGainStagingMode().toStdString()); p) {
        m_gainStagingMode = p->get().xmlValue() ? GainStagingMode::Rms : GainStagingMode::Peak;
    }
}

void Device::setContinuousParameterValue(const std::string & key, float value)
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        if (const auto p = parameter(key); p) {
            p->get().setValue(value);
            syncParameters();
            changed = true;
        }
    }
    if (changed)
        emit dataChanged();
}

void Device::setDiscreteParameterValue(const std::string & key, int value)
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        if (const auto p = parameter(key); p) {
            p->get().setFromXml(value);
            syncParameters();
            changed = true;
        }
    }
    if (changed)
        emit dataChanged();
}

void Device::advanceIdle(const AudioContext &)
{
}

float Device::lfoLed(size_t index) const
{
    return index < m_lfoLeds.size() ? m_lfoLeds.at(index).load(std::memory_order_relaxed) : 0.0f;
}

void Device::publishLfoLed(size_t index, double shapeValue)
{
    if (index < m_lfoLeds.size()) {
        m_lfoLeds.at(index).store(static_cast<float>(shapeValue), std::memory_order_relaxed);
    }
}

Device::ActiveNoteMask Device::heldNoteMask() const
{
    return {
        m_heldNoteMask.at(0).load(std::memory_order_relaxed),
        m_heldNoteMask.at(1).load(std::memory_order_relaxed)
    };
}

Device::ActiveNoteMask Device::pollActiveNoteMask()
{
    ActiveNoteMask mask {};
    for (size_t word = 0; word < 2; word++) {
        const uint64_t held = m_heldNoteMask.at(word).load(std::memory_order_relaxed);
        uint64_t triggered = 0;
        if (m_triggeredNoteMask.at(word).load(std::memory_order_relaxed) != 0) {
            triggered = m_triggeredNoteMask.at(word).exchange(0, std::memory_order_relaxed);
        }
        mask.at(word) = held | triggered;
    }
    return mask;
}

void Device::clearActiveNotes()
{
    for (size_t word = 0; word < 2; word++) {
        m_heldNoteMask.at(word).store(0, std::memory_order_relaxed);
        m_triggeredNoteMask.at(word).store(0, std::memory_order_relaxed);
    }
}

void Device::clearTriggeredNoteMask()
{
    for (size_t word = 0; word < 2; word++) {
        m_triggeredNoteMask.at(word).store(0, std::memory_order_relaxed);
    }
}

void Device::clearHeldNote(uint8_t note)
{
    const uint8_t rawNote = note & 0x7f;
    const size_t word = static_cast<size_t>(rawNote >> 6);
    const uint64_t bit = uint64_t { 1 } << (rawNote & 63);
    m_heldNoteMask.at(word).fetch_and(~bit, std::memory_order_relaxed);
}

void Device::setBpm(float bpm)
{
    m_insertEffectRack.setBpm(bpm);
}

void Device::reset()
{
    clearModulationWheel();
    ParameterContainer::reset();
    syncParameters();
    m_insertEffectRack.reset();
}

void Device::resetAudio()
{
    {
        const std::lock_guard<std::recursive_mutex> lock { m_mutex };
        // A reset device has forgotten what it was sent, so the next value has to go through
        m_modulatorMidiValues.clear();
        m_nextNoteBeats.reset();
        m_audioClipPlayer.reset();
    }
    clearActiveNotes();
    m_insertEffectRack.reset();
    m_widthStage.reset();
    // A render starts where the switch is rather than ramping into it from the last playback
    m_muteGain = effectivelyMuted() ? 0.0 : 1.0;
    resetDeviceAudio();
}

void Device::resetDeviceAudio()
{
}

void Device::primeAudio(AudioContext & context)
{
    std::fill(context.buffer.begin(), context.buffer.end(), 0.0);
    renderBlock(context);
    std::fill(context.buffer.begin(), context.buffer.end(), 0.0);
    processInsertEffects(context);
}

void Device::saveState()
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_savedParameters = parameterSnapshot();
}

void Device::restoreState()
{
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        restoreParameterSnapshot(m_savedParameters);
        syncParameters();
    }
    emit dataChanged();
}

void Device::clearAutomation()
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        changed = clearAutomationInternal();
    }
    // Never emitted under the lock: the receivers read back from the audio engine, whose callback
    // holds the engine mutex and then waits for this one.
    if (changed) {
        emit parametersChanged();
    }
}

bool Device::clearAutomationInternal()
{
    if (!isAutomated()) {
        return false;
    }
    ParameterContainer::clearAutomation();
    syncParameters();
    return true;
}

bool Device::insertEffectsSettled() const
{
    return m_insertEffectRack.isSettled();
}

void Device::renderBlock(AudioContext & context)
{
    uint32_t rendered = 0;
    const uint64_t blockEnd = context.startFrame + context.frameCount;

    while (rendered < context.frameCount) {
        const uint64_t at = context.startFrame + rendered;
        applyScheduledEvents(at);
        applyScheduledModulations(at);

        // Where the next event falls, and so where this piece has to stop. Looking from the frame
        // after this one, since whatever was due at `at` has just been applied.
        const auto nextEvent = nextScheduledEventFrame(at + 1, blockEnd);
        const auto nextModulation = nextScheduledModulationFrame(at + 1, blockEnd);
        const auto next = nextEvent && nextModulation ? std::optional { std::min(*nextEvent, *nextModulation) } : (nextEvent ? nextEvent : nextModulation);
        const uint32_t until = next ? static_cast<uint32_t>(*next - context.startFrame) : context.frameCount;

        AudioContext piece = context;
        piece.buffer = context.buffer.subspan(static_cast<size_t>(rendered) * 2, static_cast<size_t>(until - rendered) * 2);
        piece.frameCount = until - rendered;
        piece.startFrame = at;
        // The send buses are not sliced with the buffer -- they belong to the whole block -- so a
        // device writing into them is told where this piece sits inside them.
        piece.sendBusOffset = context.sendBusOffset + static_cast<size_t>(rendered) * 2;
        if ((rendered > 0 || until < context.frameCount) && !context.deviceOutputBuffers.empty()) {
            const size_t offset { static_cast<size_t>(rendered) * 2 };
            const size_t len { static_cast<size_t>(piece.frameCount) * 2 };
            m_pieceDeviceOutputBuffers.resize(context.deviceOutputBuffers.size());
            for (size_t i { 0 }; i < context.deviceOutputBuffers.size(); i++) {
                const auto src { context.deviceOutputBuffers[i] };
                m_pieceDeviceOutputBuffers[i] = src.size() >= offset + len ? src.subspan(offset, len) : std::span<const double> {};
            }
            piece.deviceOutputBuffers = m_pieceDeviceOutputBuffers;
        }
        processAudio(piece);
        renderAudioClips(piece);

        rendered = until;
    }
    // Nothing is meant for a later block, but whatever is left is let go of rather than carried over
    applyScheduledModulations(blockEnd);
}

void Device::scheduleMidiEvent(const ScheduledEvent & event)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_scheduledEvents.push_back(event);
}

bool Device::wantsNoteIndexSeek() const
{
    return false;
}

void Device::seekToNoteIndex(size_t)
{
}

void Device::setNextNoteBeats(std::optional<double> beats)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_nextNoteBeats = beats;
}

std::optional<double> Device::noteBeats() const
{
    return m_nextNoteBeats;
}

void Device::applyScheduledEvents(uint64_t frame)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (m_scheduledEvents.empty()) {
        return;
    }

    // The queue is filled in time order, so everything due sits at the front and the rest keeps its
    // order. The events are applied through the immediate entry points, which is what makes this
    // work for every device without any of them having to know the frame exists.
    auto due = m_scheduledEvents.begin();
    while (due != m_scheduledEvents.end() && due->frame <= frame) {
        switch (due->type) {
        case ScheduledEvent::Type::NoteOn:
            // Carried on the queued event rather than set when it was queued: the queue is what
            // holds the ordering, and a length set at queueing time would belong to whichever note
            // happened to be scheduled last rather than to this one.
            setNextNoteBeats(due->noteBeats);
            processMidiNoteOn(due->note, due->velocity);
            break;
        case ScheduledEvent::Type::NoteOff:
            processMidiNoteOff(due->note);
            break;
        case ScheduledEvent::Type::Cc:
            processMidiCc(due->controller, due->velocity, due->channel);
            break;
        case ScheduledEvent::Type::PitchBend:
            processMidiPitchBend(due->value, due->channel);
            break;
        case ScheduledEvent::Type::ProgramChange:
            processMidiProgramChange(due->programme, due->channel);
            break;
        case ScheduledEvent::Type::AllNotesOff:
            clearActiveNotes();
            processMidiAllNotesOff();
            break;
        case ScheduledEvent::Type::AudioClipStart:
            m_audioClipPlayer.start(due->audioClip);
            break;
        }
        due++;
    }
    m_scheduledEvents.erase(m_scheduledEvents.begin(), due);
}

std::optional<uint64_t> Device::nextScheduledEventFrame(uint64_t from, uint64_t to) const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    for (auto && event : m_scheduledEvents) {
        if (event.frame >= to) {
            break; // Time order, so nothing behind this one can fall inside the block either
        }
        if (event.frame >= from) {
            return event.frame;
        }
    }
    return std::nullopt;
}

void Device::clearScheduledEvents()
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_scheduledEvents.clear();
    m_scheduledModulations.clear();
}

size_t Device::scheduledEventCount() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_scheduledEvents.size();
}

bool Device::hasScheduledEvents() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // A modulation counts: a silent device still has to take it, or its next note starts unmodulated
    return !m_scheduledEvents.empty() || !m_scheduledModulations.empty();
}

void Device::playAudioClip(const AudioClipPlayer::Start & start)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_audioClipPlayer.start(start);
}

void Device::setAudioClipMuted(const AudioClipPlayer::Column & column, bool muted)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_audioClipPlayer.setMuted(column, muted);
    for (auto && event : m_scheduledEvents) {
        if (event.type == ScheduledEvent::Type::AudioClipStart && event.audioClip.column == column) {
            event.audioClip.muted = muted;
        }
    }
}

void Device::stopAudioClips()
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_audioClipPlayer.stopAll();
}

bool Device::hasActiveAudioClips() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_audioClipPlayer.isActive();
}

void Device::renderAudioClips(AudioContext & context)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (!m_audioClipPlayer.isActive()) {
        return;
    }
    // Constant power as in the devices, but with a clip in the centre left at its own level
    const double angle = static_cast<double>(pan()) * std::numbers::pi * 0.5;
    const double gain = std::numbers::sqrt2 * static_cast<double>(linearGain());
    m_audioClipPlayer.process(context.buffer, context.frameCount, context.sampleRate, std::cos(angle) * gain, std::sin(angle) * gain);
}

void Device::scheduleModulation(const ScheduledModulation & modulation)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    m_scheduledModulations.push_back(modulation);
}

void Device::applyModulatorMidi(const ScheduledModulation::Midi & midi)
{
    // The device takes MIDI 1.0's resolution
    const auto value = midi.controller ? static_cast<uint16_t>(MidiCcData::value7(midi.value)) : PitchBendData { 0, 0, midi.value * 100.0 }.value14();
    auto last = std::ranges::find_if(m_modulatorMidiValues, [&midi](auto && entry) { return entry.channel == midi.channel && entry.controller == midi.controller; });
    if (last == m_modulatorMidiValues.end()) {
        m_modulatorMidiValues.push_back({ midi.channel, midi.controller, value });
    } else if (last->value == value) {
        return;
    } else {
        last->value = value;
    }
    if (midi.controller) {
        processMidiCc(*midi.controller, static_cast<uint8_t>(value), midi.channel);
    } else {
        processMidiPitchBend(value, midi.channel);
    }
}

void Device::applyScheduledModulations(uint64_t frame)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (m_scheduledModulations.empty()) {
        return;
    }
    // In the order queued, so that of two due at once from the same source the later one wins
    for (auto && modulation : m_scheduledModulations) {
        if (modulation.frame <= frame && modulation.midi) {
            applyModulatorMidi(*modulation.midi);
        } else if (modulation.frame <= frame && modulation.key) {
            if (modulation.mode) {
                applyParameterModulation(*modulation.key, modulation.sourceId, *modulation.mode, modulation.source, modulation.depth);
            } else {
                clearParameterModulation(*modulation.key, modulation.sourceId);
            }
        }
    }
    std::erase_if(m_scheduledModulations, [frame](auto && modulation) { return modulation.frame <= frame; });
}

std::optional<uint64_t> Device::nextScheduledModulationFrame(uint64_t from, uint64_t to) const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    std::optional<uint64_t> next;
    for (auto && modulation : m_scheduledModulations) {
        if (modulation.frame >= from && modulation.frame < to && (!next || modulation.frame < *next)) {
            next = modulation.frame;
        }
    }
    return next;
}

void Device::processInsertEffects(AudioContext & context)
{
    m_insertEffectRack.processInPlace(context);
}

double Device::faderGain() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return ParameterMapper::mapFader(static_cast<double>(m_volume));
}

void Device::applyFader(AudioContext & context) const
{
    const double volume = faderGain();

    const uint32_t sampleCount = context.frameCount * 2;
    for (uint32_t i = 0; i < sampleCount; i++) {
        context.buffer[i] *= volume;
    }
}

void Device::applyExpression(AudioContext & context) const
{
    double expression {};
    {
        const std::lock_guard<std::recursive_mutex> lock { m_mutex };
        expression = static_cast<double>(m_expression);
    }

    const uint32_t sampleCount = context.frameCount * 2;
    for (uint32_t i = 0; i < sampleCount; i++) {
        context.buffer[i] *= expression;
    }
}

void Device::applyWidth(AudioContext & context)
{
    double width {};
    double pan {};
    {
        const std::lock_guard<std::recursive_mutex> lock { m_mutex };
        width = static_cast<double>(m_width);
        pan = static_cast<double>(m_pan);
    }
    m_widthStage.process(context.buffer, context.frameCount, width, pan);
}

Device::FaderPosition Device::faderPosition() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_faderPosition;
}

void Device::setFaderPosition(FaderPosition position)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyFaderPosition().toStdString(), static_cast<int>(position));
}

Device::FaderPosition Device::effectiveFaderPosition(FaderPosition position, SendTap tap)
{
    return tap == SendTap::PreFader ? FaderPosition::PostInserts : position;
}

Device::FaderPosition Device::effectiveFaderPosition() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return effectiveFaderPosition(m_faderPosition, m_sendTap);
}

Device::SendTap Device::sendTap() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_sendTap;
}

void Device::setSendTap(SendTap tap)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeySendTap().toStdString(), static_cast<int>(tap));
}

double Device::gainStagingTrimDb() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_gainStagingTrimDb;
}

void Device::setGainStagingTrimDb(double trimDb)
{
    const double clamped = std::clamp(trimDb, -GainStagingTrimRangeDb, GainStagingTrimRangeDb);
    setContinuousParameterValue(Constants::NahdXml::xmlKeyGainStagingTrim().toStdString(), static_cast<float>(clamped / (2.0 * GainStagingTrimRangeDb) + 0.5));
}

Device::GainStagingMode Device::gainStagingMode() const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_gainStagingMode;
}

void Device::setGainStagingMode(GainStagingMode mode)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyGainStagingMode().toStdString(), static_cast<int>(mode));
}

std::vector<size_t> Device::claimedOutputSlots() const
{
    return {};
}

std::vector<size_t> Device::sidechainDependencies() const
{
    std::vector<size_t> dependencies;
    sidechainDependencies(dependencies);
    return dependencies;
}

void Device::sidechainDependencies(std::vector<size_t> & out) const
{
    m_insertEffectRack.sidechainDependencies(out);
}

EffectRack & Device::insertEffectRack()
{
    return m_insertEffectRack;
}

const EffectRack & Device::insertEffectRack() const
{
    return m_insertEffectRack;
}

Device::EffectRackOpt Device::partEffectRack(size_t)
{
    return std::nullopt;
}

Device::EffectRackList Device::effectRacks()
{
    return { m_insertEffectRack };
}

void Device::renewEffectIds()
{
    for (auto && rack : effectRacks()) {
        rack.get().renewEffectIds();
    }
}

void Device::adoptChannelStripFrom(const Device & other)
{
    if (&other == this) {
        return;
    }

    // The other device is on its way out, so its effects keep their ids here: an automation aimed
    // at one of them carries on with its copy rather than losing its target to an instrument swap.
    m_insertEffectRack.copyFrom(other.insertEffectRack(), EffectRack::IdPolicy::Keep);

    // Through the virtual setters, so that a device folding pan or gain into its voices picks the
    // values up rather than only storing them.
    setVolume(other.volume());
    setGain(other.gain());
    setPan(other.pan());
    setWidth(other.width());
    setFaderPosition(other.faderPosition());
    setSendTap(other.sendTap());
    setGainStagingTrimDb(other.gainStagingTrimDb());
    setGainStagingMode(other.gainStagingMode());
    setMuted(other.muted());
    setSoloed(other.soloed());

    // The send count is fixed by the constructor and identical for every device, but take the
    // smaller of the two anyway so this can never write past either end.
    for (size_t i = 0; i < std::min(reverbSendCount(), other.reverbSendCount()); i++) {
        setReverbSend(i, other.reverbSend(i));
    }

    emit dataChanged();
}

AudioScope & Device::scope()
{
    return m_scope;
}

LevelMeter & Device::meter()
{
    return m_meter;
}

SpectrumTaps & Device::outputSpectrum()
{
    return m_outputSpectrum;
}

RtaCore::Settings Device::outputSpectrumSettings()
{
    return { .longestFftSize = 8192, .bandCountMode = RtaCore::Bands240, .speedMode = 0, .fftRateMode = 0 };
}

const LevelMeter & Device::meter() const
{
    return m_meter;
}

LevelMeter & Device::outputMeter()
{
    return m_outputMeter;
}

const LevelMeter & Device::outputMeter() const
{
    return m_outputMeter;
}

StereoLevelMeter & Device::outputStereoMeter()
{
    return m_outputStereoMeter;
}

const StereoLevelMeter & Device::outputStereoMeter() const
{
    return m_outputStereoMeter;
}

LoudnessMeter & Device::outputLoudnessMeter()
{
    return m_outputLoudnessMeter;
}

const LoudnessMeter & Device::outputLoudnessMeter() const
{
    return m_outputLoudnessMeter;
}

LoadMeter & Device::loadMeter()
{
    return m_loadMeter;
}

ClipDetector & Device::clipDetector()
{
    return m_clipDetector;
}

const ClipDetector & Device::clipDetector() const
{
    return m_clipDetector;
}

const LoadMeter & Device::loadMeter() const
{
    return m_loadMeter;
}

float Device::volumeInternal() const
{
    return m_volume;
}

float Device::gainInternal() const
{
    return m_gain;
}

float Device::panInternal() const
{
    return m_pan;
}

float Device::linearGain() const
{
    return m_linearGain;
}

float Device::linearGainInternal() const
{
    return m_linearGain;
}

float Device::reverbSendInternal(size_t index) const
{
    if (index < m_reverbSends.size()) {
        return m_reverbSends[index];
    }
    return 0.0f;
}

void Device::serializeAttributesToXml(ProjectWriter & writer) const
{
    writer.writeAttribute(Constants::NahdXml::xmlKeySlot(), QString::number(m_id));
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), QString::fromStdString(name()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyTypeName(), QString::fromStdString(typeName()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyCategory(), QString::fromStdString(category()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyTypeId(), QString::fromStdString(typeId()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyUuid(), QString::fromStdString(m_uuid));
    // Only when moved, so a project that never uses it is written exactly as before
    if (const int octave = m_octave.load(std::memory_order_relaxed); octave != 0) {
        writer.writeAttribute(Constants::NahdXml::xmlKeyOctave(), QString::number(octave));
    }
    // Only when muted, for the same reason
    if (muted()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeyMuted(), Constants::NahdXml::xmlValueTrue());
    }
    // Only when soloed, for the same reason
    if (soloed()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeySoloed(), Constants::NahdXml::xmlValueTrue());
    }
}

void Device::deserializeAttributesFromXml(ProjectReader & reader)
{
    if (const auto slot = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeySlot(), false); slot.has_value()) {
        m_id = slot.value();
    } else if (const auto id = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyId(), false); id.has_value()) {
        m_id = id.value();
    }
    // A project saved before devices had one keeps the fresh one the device was created with, and
    // is written out with it from then on.
    if (const auto uuid = reader.attribute(Constants::NahdXml::xmlKeyUuid()).toString(); !uuid.isEmpty()) {
        m_uuid = uuid.toStdString();
    }
    // Settings read over a device replace its mappings, even with none of their own
    setMidiMappings({});
    const auto octave = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyOctave(), false);
    m_octave.store(supportsOctave() && octave ? std::clamp(*octave, MinOctave, MaxOctave) : 0, std::memory_order_relaxed);
    m_muted.store(Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeyMuted(), false).value_or(false), std::memory_order_relaxed);
    m_soloed.store(Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeySoloed(), false).value_or(false), std::memory_order_relaxed);
}

} // namespace noteahead
