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

#include "synth_5_device.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "synth_5_keys.hpp"
#include "synth_5_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

//! Brings Init to about -24 dBFS with safe headroom for five-voice chords
constexpr double OutputGain { 0.22 };

//! Alternating left/right pan positions stepping inward toward the center (matching Noteahead's
//! voice-spread convention), with the fifth voice centered so every prefix and full stack stays
//! balanced left to right.
constexpr std::array<double, Synth5Device::MaxVoices> VoiceSpreadPositions {
    -1.0, 1.0, -0.6, 0.6, 0.0
};

//! Non-uniform symmetric detune factors aligned with VoiceSpreadPositions so the center voice sits
//! at concert pitch in the center of the stereo field and adjacent voices do not share a beat rate.
constexpr std::array<double, Synth5Device::MaxVoices> UnisonDetuneSpreads {
    -1.0, 1.0, -0.41, 0.41, 0.0
};

//! Starting phases for the five unison voices (fractions of a cycle). Each table is a Singer
//! perfect difference set modulo 21, so every harmonic 1..20 sums to 4/5 of incoherent power
//! instead of spiking in phase or cancelling at note-on. The two tables also offset Osc B from
//! Osc A differently on every voice so dual-oscillator beating averages out across the stack.
constexpr std::array<double, Synth5Device::MaxVoices> UnisonStartPhasesA {
    8.0 / 21.0, 7.0 / 21.0, 11.0 / 21.0, 0.0 / 21.0, 2.0 / 21.0
};
constexpr std::array<double, Synth5Device::MaxVoices> UnisonStartPhasesB {
    6.0 / 21.0, 19.0 / 21.0, 20.0 / 21.0, 4.0 / 21.0, 16.0 / 21.0
};

struct KnobSpec
{
    QString key;
    float defaultValue;
    bool bipolar { false };
};

const std::vector<KnobSpec> & knobSpecs()
{
    static const std::vector<KnobSpec> specs {
        { Xml::xmlKeyPulseWidth(), 0.5f },
        { Xml::xmlKeyVco2FineTune(), 0.5f, true },
        { Xml::xmlKeyVco2PulseWidth(), 0.5f },
        { Xml::xmlKeyVco1Level(), 1.0f },
        { Xml::xmlKeyVco2Level(), 0.0f },
        { Xml::xmlKeyNoiseLevel(), 0.0f },
        { Xml::xmlKeyPolyModFilterEnv(), 0.5f, true },
        { Xml::xmlKeyPolyModOscB(), 0.5f, true },
        { Xml::xmlKeyCutoff(), 0.65f },
        { Xml::xmlKeyResonance(), 0.0f },
        { Xml::xmlKeyEnvMod(), 0.3f },
        { Xml::xmlKeyKeyTrack(), 0.5f },
        { Xml::xmlKeyEnv1Attack(), 0.0f },
        { Xml::xmlKeyEnv1Decay(), 0.35f },
        { Xml::xmlKeyEnv1Sustain(), 0.5f },
        { Xml::xmlKeyEnv1Release(), 0.15f },
        { Xml::xmlKeyEnv2Attack(), 0.0f },
        { Xml::xmlKeyEnv2Decay(), 0.3f },
        { Xml::xmlKeyEnv2Sustain(), 1.0f },
        { Xml::xmlKeyEnv2Release(), 0.15f },
        { Xml::xmlKeyLfoRate(), 0.5f },
        { Xml::xmlKeyModMix(), 0.0f },
        { Xml::xmlKeyModDepth(), 0.0f },
        { Xml::xmlKeyUnisonDetune(), 0.25f },
        { Xml::xmlKeyGlide(), 0.0f },
        { Xml::xmlKeyVintage(), 0.25f },
        { Xml::xmlKeyPanSpread(), 0.0f },
        { Xml::xmlKeyVelocitySensitivity(), 0.0f },
        { Xml::xmlKeyLpfCutoff(), 1.0f },
        { Xml::xmlKeyHpfCutoff(), 0.0f },
    };
    return specs;
}

struct ChoiceSpec
{
    QString key;
    int defaultValue;
    int minValue;
    int maxValue;
    Parameter::Type type;
};

const std::vector<ChoiceSpec> & choiceSpecs()
{
    static const std::vector<ChoiceSpec> specs {
        { Xml::xmlKeyVco1Pitch(), 0, -24, 24, Parameter::Type::Discrete },
        { Xml::xmlKeySawEnabled(), 1, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyPulseEnabled(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyVco1Sync(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyVco2CoarseTune(), 0, -24, 24, Parameter::Type::Discrete },
        { Xml::xmlKeyVco2SawEnabled(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyVco2TriangleEnabled(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyVco2PulseEnabled(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyLowFreq(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyVco2KeyboardControl(), 1, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyPolyModFreqA(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyPolyModPwA(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyPolyModFilter(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyFilterType(), 0, 0, 1, Parameter::Type::Discrete },
        { Xml::xmlKeyLfoSawEnabled(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyLfoTriangleEnabled(), 1, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyLfoSquareEnabled(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyWheelModFreqA(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyWheelModFreqB(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyWheelModPwA(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyWheelModPwB(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyFilterModulation(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyUnison(), 0, 0, 1, Parameter::Type::Boolean },
        { Xml::xmlKeyNotePriority(), static_cast<int>(Synth5Device::NotePriority::Low), 0, 2, Parameter::Type::Discrete },
        { Xml::xmlKeyPitchBendRange(), 2, 0, 24, Parameter::Type::Discrete },
        { Xml::xmlKeyEnvLink(), 0, 0, 1, Parameter::Type::Boolean },
    };
    return specs;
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
        { .controller = static_cast<uint8_t>(Controller::PortamentoTimeMSB), .label = "Glide", .key = Xml::xmlKeyGlide().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController2), .label = "Resonance", .key = Xml::xmlKeyResonance().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController3), .label = "Amp Release", .key = Xml::xmlKeyEnv2Release().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController4), .label = "Amp Attack", .key = Xml::xmlKeyEnv2Attack().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController5), .label = "Cutoff", .key = Xml::xmlKeyCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController6), .label = "Filter Env Amount", .key = Xml::xmlKeyEnvMod().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController7), .label = "Filter Decay", .key = Xml::xmlKeyEnv1Decay().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController8), .label = "LFO Rate", .key = Xml::xmlKeyLfoRate().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController9), .label = "Poly-Mod Filter Env", .key = Xml::xmlKeyPolyModFilterEnv().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController10), .label = "Poly-Mod Osc B", .key = Xml::xmlKeyPolyModOscB().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::EffectControl1MSB), .label = "Vintage", .key = Xml::xmlKeyVintage().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::EffectControl2MSB), .label = "Unison Detune", .key = Xml::xmlKeyUnisonDetune().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose5), .label = "Wheel Mod Mix", .key = Xml::xmlKeyModMix().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose6), .label = "LPF Cutoff", .key = Xml::xmlKeyLpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose7), .label = "HPF Cutoff", .key = Xml::xmlKeyHpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose8), .label = "Velocity Sensitivity", .key = Xml::xmlKeyVelocitySensitivity().toStdString() },
    };
    return parameters;
}

} // namespace

Synth5Device::Synth5Device(std::string name)
  : m_name { std::move(name) }
{
    for (const auto & knob : knobSpecs()) {
        if (knob.bipolar) {
            const int defaultStep { static_cast<int>(std::lround((knob.defaultValue * 2.0f - 1.0f) * 10000.0f)) };
            addParameter(Parameter { knob.key.toStdString(), knob.defaultValue, -10000, 10000, defaultStep, 100 });
        } else {
            const int defaultStep { static_cast<int>(std::lround(knob.defaultValue * 10000.0f)) };
            addParameter(Parameter { knob.key.toStdString(), knob.defaultValue, 0, 10000, defaultStep, 100 });
        }
    }
    for (const auto & c : choiceSpecs()) {
        addParameter(Parameter { c.key.toStdString(), static_cast<float>(c.defaultValue), c.minValue, c.maxValue, c.defaultValue, 1, c.type });
    }

    m_lpfL.setMode(CascadedSvf::Mode::LowPass);
    m_lpfR.setMode(CascadedSvf::Mode::LowPass);
    m_hpfL.setMode(CascadedSvf::Mode::HighPass);
    m_hpfR.setMode(CascadedSvf::Mode::HighPass);

    for (auto & voice : m_voices) {
        voice.reset();
    }

    Synth5Device::syncParameters();

    using Display = ParameterDisplay;
    DeviceParameterDisplay::filters(*this);
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyPulseWidth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Osc A Pulse Width"));
    setParameterDisplay(Xml::xmlKeyVco2FineTune().toStdString(), { .mapping = Display::Mapping::Bipolar, .unit = "c", .min = -50.0, .max = 50.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Osc B Fine") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVco2PulseWidth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Osc B Pulse Width"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVco1Level(), QT_TRANSLATE_NOOP("ParameterDisplay", "Osc A Level"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVco2Level(), QT_TRANSLATE_NOOP("ParameterDisplay", "Osc B Level"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyNoiseLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Level"));
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyPolyModFilterEnv(), QT_TRANSLATE_NOOP("ParameterDisplay", "Poly-Mod Filter Env"));
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyPolyModOscB(), QT_TRANSLATE_NOOP("ParameterDisplay", "Poly-Mod Osc B"));
    setParameterDisplay(Xml::xmlKeyCutoff().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = Synth5Voice::LowestCutoffHz, .max = Synth5Voice::HighestCutoffHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Cutoff") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyResonance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Resonance"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnvMod(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Env Amount"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyKeyTrack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Keyboard Tracking"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv1Attack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Attack"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv1Decay(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Decay"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv1Sustain(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Sustain"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv1Release(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Release"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv2Attack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Attack"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv2Decay(), QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Decay"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv2Sustain(), QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Sustain"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyEnv2Release(), QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Release"));
    setParameterDisplay(Xml::xmlKeyLfoRate().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = 0.05, .max = 30.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LFO Rate") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyModMix(), QT_TRANSLATE_NOOP("ParameterDisplay", "Wheel Mod Mix"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyModDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Wheel Mod Depth"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyUnisonDetune(), QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Detune"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyGlide(), QT_TRANSLATE_NOOP("ParameterDisplay", "Glide"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVintage(), QT_TRANSLATE_NOOP("ParameterDisplay", "Vintage"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyPanSpread(), QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Spread"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity"));
}

Synth5Device::~Synth5Device() = default;

std::string Synth5Device::name() const
{
    return m_name;
}

std::string Synth5Device::category() const
{
    return Xml::xmlValueSynths().toStdString();
}

std::string Synth5Device::typeName() const
{
    return Constants::synth5DeviceName().toStdString();
}

std::string Synth5Device::typeIdString()
{
    return "5e4a8c19-7b2f-4d3a-9c61-8f02e5b41a75";
}

std::string Synth5Device::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> Synth5Device::deviceMidiCcControllers() const
{
    std::vector<MidiCcController> controllers;
    for (const auto & parameter : ccParameters()) {
        controllers.push_back({ parameter.controller, parameter.label });
    }
    return controllers;
}

std::vector<std::string> Synth5Device::modulationPriority() const
{
    return {
        Xml::xmlKeyCutoff().toStdString(),
        Xml::xmlKeyResonance().toStdString(),
        Xml::xmlKeyEnvMod().toStdString(),
        Xml::xmlKeyPolyModFilterEnv().toStdString(),
        Xml::xmlKeyPolyModOscB().toStdString(),
        Xml::xmlKeyModDepth().toStdString(),
        Xml::xmlKeyModMix().toStdString(),
        Xml::xmlKeyLfoRate().toStdString(),
        Xml::xmlKeyPulseWidth().toStdString(),
        Xml::xmlKeyVco2PulseWidth().toStdString(),
        Xml::xmlKeyGlide().toStdString(),
        Xml::xmlKeyVintage().toStdString(),
        Xml::xmlKeyUnisonDetune().toStdString(),
        Xml::xmlKeyEnv1Decay().toStdString(),
        Xml::xmlKeyEnv2Release().toStdString(),
        Xml::xmlKeyPanSpread().toStdString(),
    };
}

std::vector<std::string> Synth5Device::modulationWheelTargets() const
{
    return { Xml::xmlKeyModDepth().toStdString() };
}

std::vector<float> Synth5Device::oscillatorPreview(size_t oscillator, size_t points) const
{
    Synth5Voice::Settings settings;
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        settings = m_voiceSettings;
    }
    return Synth5Voice::oscillatorPreview(settings, oscillator, points);
}

size_t Synth5Device::allocateVoice(uint8_t note)
{
    for (size_t i { 0 }; i < MaxVoices; i++) {
        if (m_voices[i].isActive() && m_voices[i].note() == note) {
            return i;
        }
    }
    for (size_t i { 0 }; i < MaxVoices; i++) {
        if (const size_t index = (m_nextVoice + i) % MaxVoices; !m_voices[index].isActive()) {
            m_nextVoice = (index + 1) % MaxVoices;
            return index;
        }
    }

    std::optional<size_t> oldestReleasing;
    for (size_t i { 0 }; i < MaxVoices; i++) {
        if (!m_voices[i].isGated()) {
            if (!oldestReleasing || m_voices[i].startedAt() < m_voices[*oldestReleasing].startedAt()) {
                oldestReleasing = i;
            }
        }
    }
    if (oldestReleasing) {
        return *oldestReleasing;
    }

    size_t oldestActive { 0 };
    for (size_t i { 1 }; i < MaxVoices; i++) {
        if (m_voices[i].startedAt() < m_voices[oldestActive].startedAt()) {
            oldestActive = i;
        }
    }
    return oldestActive;
}

std::optional<std::pair<uint8_t, double>> Synth5Device::priorityHeldNote() const
{
    if (m_heldKeys.empty()) {
        return {};
    }
    switch (m_notePriority) {
    case NotePriority::Low:
        return *std::ranges::min_element(m_heldKeys, {}, [](const auto & entry) { return entry.first; });
    case NotePriority::High:
        return *std::ranges::max_element(m_heldKeys, {}, [](const auto & entry) { return entry.first; });
    case NotePriority::Last:
        break;
    }
    return m_heldKeys.back();
}

void Synth5Device::handleNoteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0) {
        handleNoteOff(note);
        return;
    }

    const double rawVel { static_cast<double>(velocity) / 127.0 };
    const double scaledVel { 1.0 - m_velocitySensitivity * (1.0 - rawVel) };
    const double targetHz { 440.0 * std::exp2((static_cast<double>(note) - 69.0) / 12.0) };

    if (m_unison) {
        std::erase_if(m_heldKeys, [note](const auto & entry) { return entry.first == note; });
        m_heldKeys.emplace_back(note, scaledVel);

        const auto chosen { priorityHeldNote() };
        if (!chosen) {
            return;
        }
        const double maxDetuneCents { m_unisonDetune * 50.0 };
        const double sr { static_cast<double>(sampleRate() > 0 ? sampleRate() : 48000) };

        for (size_t i { 0 }; i < MaxVoices; i++) {
            auto & voice = m_voices[i];
            const bool alreadyGated { voice.isGated() };
            const double startNote { voice.isActive() ? voice.currentNote() : m_lastPlayedNote.value_or(static_cast<double>(chosen->first)) };
            if (!voice.isActive()) {
                voice.reset();
                voice.setPhases(UnisonStartPhasesA[i], UnisonStartPhasesB[i]);
            }
            voice.setSampleRate(sr);
            voice.setSettings(m_voiceSettings);
            voice.setDetuneCents(UnisonDetuneSpreads[i] * maxDetuneCents);
            voice.setPanPosition(VoiceSpreadPositions[i] * m_panSpread);
            voice.setStartedAt(++m_noteOrder);
            voice.trigger(chosen->first, targetHz, chosen->second, startNote, !alreadyGated || chosen->first == note);
        }
        m_lastPlayedNote = static_cast<double>(chosen->first);
        return;
    }

    // Polyphonic 5-voice allocation
    const size_t slot { allocateVoice(note) };
    auto & voice = m_voices[slot];
    const double startNote { m_lastPlayedNote.value_or(static_cast<double>(note)) };
    if (!voice.isActive()) {
        voice.reset();
    }
    const double sr { static_cast<double>(sampleRate() > 0 ? sampleRate() : 48000) };
    voice.setSampleRate(sr);
    voice.setSettings(m_voiceSettings);
    voice.setDetuneCents(0.0);
    voice.setPanPosition(VoiceSpreadPositions[slot] * m_panSpread);
    voice.setStartedAt(++m_noteOrder);
    voice.trigger(note, targetHz, scaledVel, startNote, true);
    m_lastPlayedNote = static_cast<double>(note);
}

void Synth5Device::handleNoteOff(uint8_t note)
{
    if (m_unison) {
        std::erase_if(m_heldKeys, [note](const auto & entry) { return entry.first == note; });
        if (const auto fallback = priorityHeldNote(); fallback) {
            const double targetHz { 440.0 * std::exp2((static_cast<double>(fallback->first) - 69.0) / 12.0) };
            for (auto & voice : m_voices) {
                voice.trigger(fallback->first, targetHz, fallback->second, voice.currentNote(), false);
            }
            m_lastPlayedNote = static_cast<double>(fallback->first);
        } else {
            for (auto & voice : m_voices) {
                if (voice.isGated()) {
                    voice.release();
                }
            }
        }
        return;
    }

    for (auto & voice : m_voices) {
        if (voice.isGated() && voice.note() == note) {
            voice.release();
        }
    }
}

void Synth5Device::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOn(note, velocity);
}

void Synth5Device::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOff(note);
}

void Synth5Device::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float val { static_cast<float>(value) / 127.0f };
            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            } else {
                const auto & parameters = ccParameters();
                if (const auto it = std::ranges::find(parameters, controller, &CcParameter::controller); it != parameters.end()) {
                    if (const auto p = parameter(it->key); p) {
                        p->get().setAutomationValue(val);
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

void Synth5Device::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_voiceSettings.pitchBendSemitones = static_cast<double>(m_pitchBendRange) * (static_cast<double>(value) - 8192.0) / 8192.0;
    for (auto & voice : m_voices) {
        voice.setSettings(m_voiceSettings);
    }
}

void Synth5Device::processMidiProgramChange(uint8_t program, uint8_t)
{
    applyPreset(static_cast<int>(program), false);
}

void Synth5Device::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_heldKeys.clear();
    for (auto & voice : m_voices) {
        voice.release();
    }
}

double Synth5Device::lfoHz(double knobValue) const
{
    const double clamped { std::clamp(knobValue, 0.0, 1.0) };
    return 0.05 * std::pow(30.0 / 0.05, clamped);
}

void Synth5Device::advanceSharedLfo(uint32_t frames)
{
    const double sr { static_cast<double>(sampleRate() > 0 ? sampleRate() : 48000) };
    const double freq { lfoHz(m_lfoRateKnob) };
    m_lfoPhase += static_cast<double>(frames) * freq / sr;
    m_lfoPhase -= std::floor(m_lfoPhase);

    double sum { 0.0 };
    int active { 0 };
    if (m_lfoSaw) {
        sum += 2.0 * m_lfoPhase - 1.0;
        active++;
    }
    if (m_lfoTriangle) {
        sum += 1.0 - 4.0 * std::abs(m_lfoPhase - 0.5);
        active++;
    }
    if (m_lfoSquare) {
        sum += m_lfoPhase < 0.5 ? 1.0 : -1.0;
        active++;
    }
    m_lfoValue = active > 1 ? sum / std::sqrt(static_cast<double>(active)) : sum;
}

void Synth5Device::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const bool anyActive { hasActiveAudio() };
    if (!anyActive) {
        advanceSharedLfo(context.frameCount);
        publishLfoLed(LfoLed, m_lfoValue);
        return;
    }

    const double sr { static_cast<double>(context.sampleRate) };
    m_wheelNoise.setSampleRate(sr);
    for (auto & voice : m_voices) {
        voice.setSampleRate(sr);
        voice.setOversampleFactor(context.oversampleFactor);
    }

    m_lpfL.setSampleRate(context.sampleRate);
    m_lpfR.setSampleRate(context.sampleRate);
    m_hpfL.setSampleRate(context.sampleRate);
    m_hpfR.setSampleRate(context.sampleRate);
    m_lpfL.setCutoff(m_lpfCutoff);
    m_lpfR.setCutoff(m_lpfCutoff);
    m_hpfL.setCutoff(m_hpfCutoff);
    m_hpfR.setCutoff(m_hpfCutoff);
    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);
    m_panner.setPan(static_cast<double>(panInternal()));

    const double unisonCompensation { m_unison ? 1.0 / std::sqrt(static_cast<double>(MaxVoices)) : 1.0 };
    const double gain { OutputGain * unisonCompensation * linearGainInternal() };

    for (uint32_t i { 0 }; i < context.frameCount; i++) {
        advanceSharedLfo(1);
        const Synth5Voice::SharedModulation sharedMod { m_lfoValue, m_wheelNoise.nextSample() };

        double left { 0.0 };
        double right { 0.0 };
        for (auto & voice : m_voices) {
            if (!voice.isActive()) {
                continue;
            }
            const double sample { voice.process(sharedMod) };
            const double pos { std::clamp(voice.panPosition(), -1.0, 1.0) };
            const double angle { (pos + 1.0) * 0.25 * std::numbers::pi };
            const double leftGain { std::cos(angle) * std::numbers::sqrt2 };
            const double rightGain { std::sin(angle) * std::numbers::sqrt2 };
            left += sample * leftGain;
            right += sample * rightGain;
        }

        left *= gain;
        right *= gain;
        m_panner.process(left, right);
        left = m_hpfL.process(m_lpfL.process(left));
        right = m_hpfR.process(m_lpfR.process(right));
        context.buffer[i * 2] += m_dcBlockerL.process(left);
        context.buffer[i * 2 + 1] += m_dcBlockerR.process(right);
    }

    publishLfoLed(LfoLed, m_lfoValue);
}

void Synth5Device::advanceIdle(const AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    advanceSharedLfo(context.frameCount);
    publishLfoLed(LfoLed, m_lfoValue);
}

bool Synth5Device::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return std::ranges::any_of(m_voices, [](const auto & voice) { return voice.isActive(); });
}

void Synth5Device::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void Synth5Device::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_heldKeys.clear();
    m_lastPlayedNote.reset();
    m_noteOrder = 0;
    m_nextVoice = 0;
    m_lfoPhase = 0.0;
    m_lfoValue = 0.0;
    m_wheelNoise.reset();
    m_voiceSettings.pitchBendSemitones = 0.0;
    for (auto & voice : m_voices) {
        voice.reset();
        voice.setSettings(m_voiceSettings);
    }
    m_lpfL.reset();
    m_lpfR.reset();
    m_hpfL.reset();
    m_hpfR.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
}

void Synth5Device::loadPreset(int index)
{
    applyPreset(index, true);
}

void Synth5Device::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = Synth5Presets::presets();
        if (index < 0 || index >= static_cast<int>(presets.size())) {
            return;
        }

        if (authored) {
            reset();
        } else {
            for (auto & [name, p] : parameters()) {
                p.setAutomationValue(p.defaultValue());
            }
        }

        for (const auto & [name, val] : presets[static_cast<size_t>(index)].parameters) {
            if (const auto p = parameter(name); p) {
                if (authored) {
                    p->get().setValue(val);
                } else {
                    p->get().setAutomationValue(val);
                }
            }
        }

        syncParameters();
    }

    if (authored) {
        emit dataChanged();
    } else {
        emit parametersChanged();
    }
}

float Synth5Device::value(const QString & key) const
{
    if (const auto p = parameter(key.toStdString()); p) {
        return p->get().value();
    }
    return 0.0f;
}

int Synth5Device::intValue(const QString & key) const
{
    return static_cast<int>(std::lround(value(key)));
}

float Synth5Device::knob(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return shownParameterValue(key, value(key));
}

void Synth5Device::setKnob(const QString & key, float value)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(key.toStdString()) }; p) {
            p->get().setValue(value);
            if (envLink()) {
                QString pairedKey {};
                if (key == Xml::xmlKeyEnv2Attack()) {
                    pairedKey = Xml::xmlKeyEnv1Attack();
                } else if (key == Xml::xmlKeyEnv2Decay()) {
                    pairedKey = Xml::xmlKeyEnv1Decay();
                } else if (key == Xml::xmlKeyEnv2Sustain()) {
                    pairedKey = Xml::xmlKeyEnv1Sustain();
                } else if (key == Xml::xmlKeyEnv2Release()) {
                    pairedKey = Xml::xmlKeyEnv1Release();
                }
                if (!pairedKey.isEmpty()) {
                    if (const auto paired { parameter(pairedKey.toStdString()) }; paired) {
                        paired->get().setValue(value);
                    }
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

int Synth5Device::choice(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return static_cast<int>(std::lround(shownParameterValue(key, value(key))));
}

void Synth5Device::setChoice(const QString & key, int value)
{
    if (key == Xml::xmlKeyEnvLink()) {
        setEnvLink(value != 0);
        return;
    }
    setDiscreteParameterValue(key.toStdString(), value);
}

bool Synth5Device::envLink() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return intValue(Xml::xmlKeyEnvLink()) != 0;
}

void Synth5Device::setEnvLink(bool linked)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Xml::xmlKeyEnvLink().toStdString()) }; p) {
            const bool wasLinked { p->get().xmlValue() != 0 };
            p->get().setFromXml(linked ? 1 : 0);
            if (!wasLinked && linked) {
                const std::array<std::pair<QString, QString>, 4> pairs {
                    std::pair { Xml::xmlKeyEnv2Attack(), Xml::xmlKeyEnv1Attack() },
                    std::pair { Xml::xmlKeyEnv2Decay(), Xml::xmlKeyEnv1Decay() },
                    std::pair { Xml::xmlKeyEnv2Sustain(), Xml::xmlKeyEnv1Sustain() },
                    std::pair { Xml::xmlKeyEnv2Release(), Xml::xmlKeyEnv1Release() },
                };
                for (const auto & [srcKey, dstKey] : pairs) {
                    const auto src { parameter(srcKey.toStdString()) };
                    const auto dst { parameter(dstKey.toStdString()) };
                    if (src && dst) {
                        dst->get().setValue(src->get().value());
                    }
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

size_t Synth5Device::activeVoiceCount() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return static_cast<size_t>(std::ranges::count_if(m_voices, [](const auto & v) { return v.isActive(); }));
}

std::vector<uint8_t> Synth5Device::soundingNotes() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    std::vector<uint8_t> notes;
    for (const auto & v : m_voices) {
        if (v.isActive()) {
            notes.push_back(v.note());
        }
    }
    return notes;
}

void Synth5Device::syncParameters()
{
    Device::syncParameters();

    const auto read = [this](const QString & key) {
        return static_cast<double>(value(key));
    };
    const auto flag = [this](const QString & key) {
        return intValue(key) != 0;
    };
    const auto bipolar = [&](const QString & key, double range) {
        return (read(key) * 2.0 - 1.0) * range;
    };

    auto & s = m_voiceSettings;
    s.oscACoarseSemitones = static_cast<double>(std::clamp(intValue(Xml::xmlKeyVco1Pitch()), -24, 24));
    s.oscASaw = flag(Xml::xmlKeySawEnabled());
    s.oscAPulse = flag(Xml::xmlKeyPulseEnabled());
    s.oscAPulseWidth = read(Xml::xmlKeyPulseWidth());
    s.oscASync = flag(Xml::xmlKeyVco1Sync());

    s.oscBCoarseSemitones = static_cast<double>(std::clamp(intValue(Xml::xmlKeyVco2CoarseTune()), -24, 24));
    s.oscBFineSemitones = bipolar(Xml::xmlKeyVco2FineTune(), 0.5);
    s.oscBSaw = flag(Xml::xmlKeyVco2SawEnabled());
    s.oscBTriangle = flag(Xml::xmlKeyVco2TriangleEnabled());
    s.oscBPulse = flag(Xml::xmlKeyVco2PulseEnabled());
    s.oscBPulseWidth = read(Xml::xmlKeyVco2PulseWidth());
    s.oscBLowFreq = flag(Xml::xmlKeyLowFreq());
    s.oscBKeyboardControl = flag(Xml::xmlKeyVco2KeyboardControl());

    s.oscALevel = read(Xml::xmlKeyVco1Level());
    s.oscBLevel = read(Xml::xmlKeyVco2Level());
    s.noiseLevel = read(Xml::xmlKeyNoiseLevel());

    s.polyModFilterEnv = bipolar(Xml::xmlKeyPolyModFilterEnv(), 1.0);
    s.polyModOscB = bipolar(Xml::xmlKeyPolyModOscB(), 1.0);
    s.polyModFreqA = flag(Xml::xmlKeyPolyModFreqA());
    s.polyModPwA = flag(Xml::xmlKeyPolyModPwA());
    s.polyModFilter = flag(Xml::xmlKeyPolyModFilter());

    s.filterRevision = std::clamp(intValue(Xml::xmlKeyFilterType()), 0, 1) == 1
      ? Synth5Voice::FilterRevision::Rev2
      : Synth5Voice::FilterRevision::Rev3;
    s.cutoff = read(Xml::xmlKeyCutoff());
    s.resonance = read(Xml::xmlKeyResonance());
    s.envAmount = read(Xml::xmlKeyEnvMod());
    s.keyTrack = read(Xml::xmlKeyKeyTrack());

    s.ampEnv = {
        .attack = read(Xml::xmlKeyEnv2Attack()),
        .decay = read(Xml::xmlKeyEnv2Decay()),
        .sustain = read(Xml::xmlKeyEnv2Sustain()),
        .release = read(Xml::xmlKeyEnv2Release()),
    };
    if (flag(Xml::xmlKeyEnvLink())) {
        s.filterEnv = s.ampEnv;
    } else {
        s.filterEnv = {
            .attack = read(Xml::xmlKeyEnv1Attack()),
            .decay = read(Xml::xmlKeyEnv1Decay()),
            .sustain = read(Xml::xmlKeyEnv1Sustain()),
            .release = read(Xml::xmlKeyEnv1Release()),
        };
    }

    m_lfoSaw = flag(Xml::xmlKeyLfoSawEnabled());
    m_lfoTriangle = flag(Xml::xmlKeyLfoTriangleEnabled());
    m_lfoSquare = flag(Xml::xmlKeyLfoSquareEnabled());
    m_lfoRateKnob = read(Xml::xmlKeyLfoRate());

    s.wheelModMix = read(Xml::xmlKeyModMix());
    s.wheelModDepth = read(Xml::xmlKeyModDepth());
    s.wheelModFreqA = flag(Xml::xmlKeyWheelModFreqA());
    s.wheelModFreqB = flag(Xml::xmlKeyWheelModFreqB());
    s.wheelModPwA = flag(Xml::xmlKeyWheelModPwA());
    s.wheelModPwB = flag(Xml::xmlKeyWheelModPwB());
    s.wheelModFilter = flag(Xml::xmlKeyFilterModulation());

    m_unison = flag(Xml::xmlKeyUnison());
    m_unisonDetune = read(Xml::xmlKeyUnisonDetune());
    m_notePriority = static_cast<NotePriority>(std::clamp(intValue(Xml::xmlKeyNotePriority()), 0, 2));
    s.glide = read(Xml::xmlKeyGlide());
    s.vintage = read(Xml::xmlKeyVintage());
    m_panSpread = read(Xml::xmlKeyPanSpread());
    m_velocitySensitivity = read(Xml::xmlKeyVelocitySensitivity());
    m_pitchBendRange = std::clamp(intValue(Xml::xmlKeyPitchBendRange()), 0, 24);
    m_lpfCutoff = read(Xml::xmlKeyLpfCutoff());
    m_hpfCutoff = read(Xml::xmlKeyHpfCutoff());

    for (size_t i { 0 }; i < MaxVoices; i++) {
        m_voices[i].setSettings(m_voiceSettings);
        m_voices[i].setDetuneCents(m_unison ? UnisonDetuneSpreads[i] * m_unisonDetune * 50.0 : 0.0);
        m_voices[i].setPanPosition(VoiceSpreadPositions[i] * m_panSpread);
    }
}

} // namespace noteahead
