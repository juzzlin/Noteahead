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

#include "stereo_percussions_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Display = ParameterDisplay;
using Section = StereoPercussionsDevice::Section;

constexpr double ButterworthResonance { 1.0 - 1.0 / std::numbers::sqrt2 };

constexpr double MaxPitchRandomSemitones { 12.0 };
constexpr double MaxLevelRandomDb { 12.0 };
constexpr double MaxTimingRandomMs { 30.0 };

double percentOf(double units)
{
    return units / 100.0;
}

double secondsOf(double milliseconds)
{
    return milliseconds / 1000.0;
}

struct CcParameter
{
    uint8_t controller {};
    std::string label;
    std::string key;
};

const std::vector<CcParameter> & ccParameters()
{
    using namespace MidiCcMapping;
    static const std::vector<CcParameter> parameters {
        { .controller = static_cast<uint8_t>(Controller::SoundController1), .label = "Tune", .key = Xml::xmlKeyTune().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController2), .label = "Color", .key = Xml::xmlKeyColor().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController3), .label = "Decay", .key = Xml::xmlKeyDecay().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController4), .label = "Attack", .key = Xml::xmlKeyAttack().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController5), .label = "LPF", .key = Xml::xmlKeyLpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController6), .label = "Width", .key = Xml::xmlKeyWidth().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController7), .label = "Pan Random", .key = Xml::xmlKeyPanSpread().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController8), .label = "Pitch Random", .key = Xml::xmlKeyPitchRandom().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController9), .label = "Decay Random", .key = Xml::xmlKeyDecayRandom().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController10), .label = "Color Random", .key = Xml::xmlKeyColorRandom().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose1MSB), .label = "Level Random", .key = Xml::xmlKeyLevelRandom().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose2MSB), .label = "Timing Random", .key = Xml::xmlKeyTimingRandom().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose5), .label = "HPF", .key = Xml::xmlKeyHpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::EffectControl1MSB), .label = "Velocity Sensitivity", .key = Xml::xmlKeyVelocitySensitivity().toStdString() }
    };
    return parameters;
}

} // namespace

const std::vector<StereoPercussionsDevice::KnobParameter> & StereoPercussionsDevice::knobParameters()
{
    // The defaults are a tick a little different every time, scattered across the field: the
    // device's point, audible from the first note
    const auto percent = [](const char * label) {
        return Display { .unit = "%", .max = 100.0, .label = label };
    };
    static const std::vector<KnobParameter> parameters {
        { Xml::xmlKeyTune(), Section::Sound, { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = 50.0, .max = 16000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tune") }, 2000.0, QT_TRANSLATE_NOOP("StereoPercussions", "Tune"), QT_TRANSLATE_NOOP("StereoPercussions", "The pitch, or the centre of the noise, at C-4. Other notes play it transposed.") },
        { Xml::xmlKeyColor(), Section::Sound, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Color")), 50.0, QT_TRANSLATE_NOOP("StereoPercussions", "Color"), QT_TRANSLATE_NOOP("StereoPercussions", "Tick: click to ring. Shaker: smooth to beads. Wood: claves to block. Metal: harmonic to bell. Blip: how far the pitch falls. Foley: smooth to crackle.") },
        { Xml::xmlKeyAttack(), Section::Sound, { .mapping = Display::Mapping::Cubic, .unit = "ms", .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Attack") }, 0.0, QT_TRANSLATE_NOOP("StereoPercussions", "Attack") },
        { Xml::xmlKeyDecay(), Section::Sound, { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 5.0, .max = 2000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Decay") }, 80.0, QT_TRANSLATE_NOOP("StereoPercussions", "Decay") },

        { Xml::xmlKeyPanSpread(), Section::Random, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Random")), 80.0, QT_TRANSLATE_NOOP("StereoPercussions", "Pan"), QT_TRANSLATE_NOOP("StereoPercussions", "How far from the centre a hit may land.") },
        { Xml::xmlKeyPitchRandom(), Section::Random, { .unit = "st", .max = MaxPitchRandomSemitones, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Random") }, 0.3, QT_TRANSLATE_NOOP("StereoPercussions", "Pitch"), QT_TRANSLATE_NOOP("StereoPercussions", "How far either way of its note a hit may be tuned.") },
        { Xml::xmlKeyDecayRandom(), Section::Random, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Decay Random")), 20.0, QT_TRANSLATE_NOOP("StereoPercussions", "Decay"), QT_TRANSLATE_NOOP("StereoPercussions", "At full, a hit may be up to twice as long or as short.") },
        { Xml::xmlKeyColorRandom(), Section::Random, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Color Random")), 20.0, QT_TRANSLATE_NOOP("StereoPercussions", "Color") },
        { Xml::xmlKeyLevelRandom(), Section::Random, { .unit = "dB", .max = MaxLevelRandomDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Level Random") }, 3.0, QT_TRANSLATE_NOOP("StereoPercussions", "Level"), QT_TRANSLATE_NOOP("StereoPercussions", "How much quieter than the note a hit may be.") },
        { Xml::xmlKeyTimingRandom(), Section::Random, { .unit = "ms", .max = MaxTimingRandomMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Timing Random") }, 0.0, QT_TRANSLATE_NOOP("StereoPercussions", "Timing"), QT_TRANSLATE_NOOP("StereoPercussions", "How late after its note a hit may land.") },

        { Xml::xmlKeyWidth(), Section::Output, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Width")), 100.0, QT_TRANSLATE_NOOP("StereoPercussions", "Width"), QT_TRANSLATE_NOOP("StereoPercussions", "Scales the pan scatter and how much a hit's two sides differ. At zero every hit is in the centre.") },
        { Xml::xmlKeyHpfCutoff(), Section::Output, { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "HPF Cutoff") }, 150.0, QT_TRANSLATE_NOOP("StereoPercussions", "HPF") },
        { Xml::xmlKeyLpfCutoff(), Section::Output, { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Cutoff") }, 20000.0, QT_TRANSLATE_NOOP("StereoPercussions", "LPF") },
        { Xml::xmlKeyLevel(), Section::Output, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Level")), 100.0, QT_TRANSLATE_NOOP("StereoPercussions", "Level") },
        { Xml::xmlKeyVelocitySensitivity(), Section::Output, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity")), 70.0, QT_TRANSLATE_NOOP("StereoPercussions", "Velocity") },
    };
    return parameters;
}

StereoPercussionsDevice::StereoPercussionsDevice(std::string name)
  : m_name { std::move(name) }
{
    for (auto && knob : knobParameters()) {
        const auto key = knob.key.toStdString();
        const double position = knob.display.toPosition(knob.defaultUnits);
        addParameter(Parameter(key, static_cast<float>(position), 0, 10000, static_cast<int>(std::lround(position * 10000.0)), 100));
        setParameterDisplay(key, knob.display);
    }
    addParameter(Parameter { Xml::xmlKeyEngine().toStdString(), 0.0f, 0, static_cast<int>(Engine::Count) - 1, 0, 1, Parameter::Type::Discrete });

    for (auto && filter : { &m_lpfLeft, &m_lpfRight }) {
        filter->setMode(CascadedSvf::Mode::LowPass);
        filter->setOrder(2);
        filter->setResonance(ButterworthResonance);
    }
    for (auto && filter : { &m_hpfLeft, &m_hpfRight }) {
        filter->setMode(CascadedSvf::Mode::HighPass);
        filter->setOrder(2);
        filter->setResonance(ButterworthResonance);
    }

    StereoPercussionsDevice::syncParameters();
}

StereoPercussionsDevice::~StereoPercussionsDevice() = default;

std::string StereoPercussionsDevice::name() const
{
    return m_name;
}

std::string StereoPercussionsDevice::category() const
{
    return Xml::xmlValueDrums().toStdString();
}

std::string StereoPercussionsDevice::typeName() const
{
    return Constants::stereoPercussionsDeviceName().toStdString();
}

std::string StereoPercussionsDevice::typeIdString()
{
    return "9dde81d4-0e9e-4c1e-a932-4eecd4158ba4";
}

std::string StereoPercussionsDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> StereoPercussionsDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    std::vector<MidiCcController> controllers {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" }
    };
    for (auto && parameter : ccParameters()) {
        controllers.push_back({ parameter.controller, parameter.label });
    }
    return controllers;
}

void StereoPercussionsDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (m_pendingHitCount < m_pendingHits.size()) {
        m_pendingHits.at(m_pendingHitCount++) = hitSettings(note, velocity);
    }
}

void StereoPercussionsDevice::processDeviceMidiNoteOff(uint8_t)
{
    // A hit is struck rather than held: it runs to the end of its decay
}

void StereoPercussionsDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float normalized = static_cast<float>(value) / 127.0f;
            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(normalized, false);
            } else {
                const auto & parameters = ccParameters();
                if (const auto it = std::ranges::find(parameters, controller, &CcParameter::controller); it != parameters.end()) {
                    if (const auto p = parameter(it->key); p) {
                        p->get().setAutomationValue(normalized);
                        syncParameters();
                        changed = true;
                    }
                }
            }
        }
    }
    if (changed) {
        emit parametersChanged();
    }
}

void StereoPercussionsDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && hit : m_hits) {
        hit.reset();
    }
    m_pendingHitCount = 0;
}

double StereoPercussionsDevice::unitRandom()
{
    return m_unit(m_rng);
}

double StereoPercussionsDevice::bipolarRandom()
{
    return unitRandom() * 2.0 - 1.0;
}

StereoPercussionHit::Settings StereoPercussionsDevice::hitSettings(uint8_t note, uint8_t velocity)
{
    const auto & s = m_settings;
    StereoPercussionHit::Settings hit;
    hit.engine = s.engine;

    const double semitones = static_cast<double>(static_cast<int>(note) - RootNote) + bipolarRandom() * s.pitchRandomSemitones;
    hit.frequencyHz = s.tuneHz * std::exp2(semitones / 12.0);
    // Either way by the same ratio, so that the average hit keeps the decay that is set
    hit.decaySeconds = s.decaySeconds * std::exp2(bipolarRandom() * s.decayRandom);
    hit.attackSeconds = s.attackSeconds;
    hit.color = std::clamp(s.color + bipolarRandom() * s.colorRandom * 0.5, 0.0, 1.0);

    const double raw = static_cast<double>(velocity) / 127.0;
    const double velocityGain = (1.0 - s.velocitySensitivity) + s.velocitySensitivity * raw;
    // Only ever quieter: the note sets the loudest a hit gets, so randomness never clips
    const double randomDb = -unitRandom() * s.levelRandomDb;
    hit.level = s.level * velocityGain * std::pow(10.0, randomDb / 20.0);

    hit.pan = 0.5 + bipolarRandom() * 0.5 * s.panRandom * s.width;
    hit.decorrelation = s.width * MaxDecorrelation;
    hit.startDelaySeconds = unitRandom() * s.timingRandomSeconds;
    hit.seed = static_cast<uint32_t>(m_rng());
    return hit;
}

StereoPercussionHit & StereoPercussionsDevice::allocateHit()
{
    if (const auto it = std::ranges::find_if(m_hits, [](auto && hit) { return !hit.isActive(); }); it != m_hits.end()) {
        return *it;
    }
    return *std::ranges::min_element(m_hits, {}, &StereoPercussionHit::loudness);
}

void StereoPercussionsDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    for (auto && filter : { &m_lpfLeft, &m_lpfRight }) {
        filter->setSampleRate(context.sampleRate);
        filter->setCutoff(static_cast<double>(m_settings.lpfCutoff));
    }
    for (auto && filter : { &m_hpfLeft, &m_hpfRight }) {
        filter->setSampleRate(context.sampleRate);
        filter->setCutoff(static_cast<double>(m_settings.hpfCutoff));
    }
    m_panner.setPan(static_cast<double>(panInternal()));

    for (size_t i = 0; i < m_pendingHitCount; i++) {
        allocateHit().start(m_pendingHits.at(i), static_cast<double>(context.sampleRate));
    }
    m_pendingHitCount = 0;

    const double gain = linearGainInternal();
    for (uint32_t i = 0; i < context.frameCount; i++) {
        double left = 0.0;
        double right = 0.0;
        for (auto && hit : m_hits) {
            hit.process(left, right);
        }
        left = m_hpfLeft.process(m_lpfLeft.process(left)) * gain;
        right = m_hpfRight.process(m_lpfRight.process(right)) * gain;
        m_panner.process(left, right);
        context.buffer[i * 2] += left;
        context.buffer[i * 2 + 1] += right;
    }
}

bool StereoPercussionsDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_pendingHitCount > 0 || std::ranges::any_of(m_hits, &StereoPercussionHit::isActive);
}

void StereoPercussionsDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void StereoPercussionsDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && hit : m_hits) {
        hit.reset();
    }
    m_pendingHitCount = 0;
    // Every render draws the same hits
    m_rng.seed(RngSeed);
    for (auto && filter : { &m_lpfLeft, &m_lpfRight, &m_hpfLeft, &m_hpfRight }) {
        filter->reset();
    }
}

void StereoPercussionsDevice::serializeToXml(ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(Xml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(Xml::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Xml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeEndElement();
}

void StereoPercussionsDevice::deserializeFromXml(ProjectReader & reader)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        deserializeAttributesFromXml(reader);

        while (!reader.atEnd() && !reader.hasError()) {
            const auto token = reader.readNext();
            if (token == ProjectReader::TokenType::EndElement && reader.name() == Xml::xmlKeyDevice()) {
                break;
            }
            if (token == ProjectReader::TokenType::StartElement) {
                if (reader.name() == Xml::xmlKeyParameters()) {
                    deserializeParametersFromXml(reader);
                } else if (reader.name() == Xml::xmlKeyMidiMappings()) {
                    deserializeMidiMappingsFromXml(reader);
                } else if (reader.name() == Xml::xmlKeyInsertEffects()) {
                    insertEffectRack().deserializeEffectsFromXml(reader);
                } else if (reader.name() == Xml::xmlKeyParameter()) {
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

float StereoPercussionsDevice::value(const std::string & key) const
{
    if (const auto p = parameter(key); p) {
        return p->get().value();
    }
    return 0.0f;
}

double StereoPercussionsDevice::unitsOf(const QString & key) const
{
    const auto name = key.toStdString();
    if (const auto p = parameter(name); p && p->get().display()) {
        return p->get().display()->toUnits(static_cast<double>(p->get().value()));
    }
    return static_cast<double>(value(name));
}

float StereoPercussionsDevice::knob(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return shownParameterValue(key, value(key.toStdString()));
}

void StereoPercussionsDevice::setKnob(const QString & key, float knobValue)
{
    setContinuousParameterValue(key.toStdString(), knobValue);
}

int StereoPercussionsDevice::discrete(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (const auto p = parameter(key.toStdString()); p) {
        return p->get().xmlValue();
    }
    return 0;
}

void StereoPercussionsDevice::setDiscrete(const QString & key, int discreteValue)
{
    setDiscreteParameterValue(key.toStdString(), discreteValue);
}

StereoPercussionsDevice::Engine StereoPercussionsDevice::engine() const
{
    return static_cast<Engine>(discrete(Xml::xmlKeyEngine()));
}

void StereoPercussionsDevice::setEngine(Engine engine)
{
    setDiscrete(Xml::xmlKeyEngine(), static_cast<int>(engine));
}

void StereoPercussionsDevice::syncParameters()
{
    Device::syncParameters();
    auto & s = m_settings;
    s.engine = static_cast<Engine>(std::clamp(discrete(Xml::xmlKeyEngine()), 0, static_cast<int>(Engine::Count) - 1));
    s.tuneHz = unitsOf(Xml::xmlKeyTune());
    s.color = percentOf(unitsOf(Xml::xmlKeyColor()));
    s.attackSeconds = secondsOf(unitsOf(Xml::xmlKeyAttack()));
    s.decaySeconds = secondsOf(unitsOf(Xml::xmlKeyDecay()));
    s.panRandom = percentOf(unitsOf(Xml::xmlKeyPanSpread()));
    s.pitchRandomSemitones = unitsOf(Xml::xmlKeyPitchRandom());
    s.decayRandom = percentOf(unitsOf(Xml::xmlKeyDecayRandom()));
    s.colorRandom = percentOf(unitsOf(Xml::xmlKeyColorRandom()));
    s.levelRandomDb = unitsOf(Xml::xmlKeyLevelRandom());
    s.timingRandomSeconds = secondsOf(unitsOf(Xml::xmlKeyTimingRandom()));
    s.width = percentOf(unitsOf(Xml::xmlKeyWidth()));
    s.level = percentOf(unitsOf(Xml::xmlKeyLevel()));
    s.velocitySensitivity = percentOf(unitsOf(Xml::xmlKeyVelocitySensitivity()));
    // The filters take their knob position, which is what CascadedSvf sweeps over
    s.lpfCutoff = value(Xml::xmlKeyLpfCutoff().toStdString());
    s.hpfCutoff = value(Xml::xmlKeyHpfCutoff().toStdString());
}

std::vector<std::string> StereoPercussionsDevice::modulationPriority() const
{
    return {
        Xml::xmlKeyColor().toStdString(),
        Xml::xmlKeyDecay().toStdString(),
        Xml::xmlKeyTune().toStdString(),
        Xml::xmlKeyWidth().toStdString(),
        Xml::xmlKeyLpfCutoff().toStdString(),
        Xml::xmlKeyHpfCutoff().toStdString(),
        Xml::xmlKeyPanSpread().toStdString()
    };
}

std::vector<std::string> StereoPercussionsDevice::modulationWheelTargets() const
{
    return { Xml::xmlKeyColor().toStdString() };
}

} // namespace noteahead
