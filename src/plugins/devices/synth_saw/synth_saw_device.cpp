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

#include "synth_saw_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "synth_saw_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

constexpr double OutputGain { 0.25 };

struct KnobDef
{
    QString key;
    float defaultValue;
};

struct ChoiceDef
{
    QString key;
    int defaultValue;
    int minValue;
    int maxValue;
};

const std::vector<KnobDef> & knobDefs()
{
    static const std::vector<KnobDef> defs {
        { "model_morph", 0.0f },
        { "character", 0.0f },
        { "spectral_tilt", 0.5f },
        { "harmonic_limit", 1.0f },
        { "curve", 0.5f },
        { "odd_even", 0.5f },
        { "sub_level", 0.0f },
        { "phase_random", 0.35f },
        { "unison_detune", 0.25f },
        { "unison_width", 0.75f },
        { "unison_blend", 0.85f },
        { "analog_drift", 0.15f },
        { Xml::xmlKeyCutoff(), 0.75f },
        { Xml::xmlKeyResonance(), 0.15f },
        { "filter_drive", 0.10f },
        { "filter_width", 0.0f },
        { "filter_key_track", 0.50f },
        { "filter_env_amount", 0.675f }, // 0.5 center -> +0.35
        { "velocity_to_filter", 0.25f },
        { "amp_attack", 0.0f },
        { "amp_decay", 0.35f },
        { "amp_sustain", 0.85f },
        { "amp_release", 0.25f },
        { "amp_curve", 0.50f },
        { "filter_attack", 0.0f },
        { "filter_decay", 0.35f },
        { "filter_sustain", 0.30f },
        { "filter_release", 0.25f },
        { "filter_curve", 0.55f },
        { "mod1_rate", 0.35f },
        { "mod1_amount", 0.50f },
        { "mod2_rate", 0.35f },
        { "mod2_amount", 0.50f },
        { "tune", 0.50f },
        { "glide", 0.0f },
        { Xml::xmlKeyVelocitySensitivity(), 0.50f },
        { Xml::xmlKeyLpfCutoff(), 1.0f },
        { Xml::xmlKeyHpfCutoff(), 0.0f },
    };
    return defs;
}

const std::vector<ChoiceDef> & choiceDefs()
{
    static const std::vector<ChoiceDef> defs {
        { "sub_waveform", 0, 0, 2 },
        { "phase_mode", 1, 0, 1 },
        { "unison_voices", 4, 1, 8 },
        { "filter_model", 0, 0, 2 },
        { "mod1_source", 0, 0, 2 },
        { "mod1_waveform", static_cast<int>(Lfo::Waveform::Triangle), 0, 5 },
        { "mod1_dest", 0, 0, 10 },
        { "mod2_source", 0, 0, 2 },
        { "mod2_waveform", static_cast<int>(Lfo::Waveform::Triangle), 0, 5 },
        { "mod2_dest", 0, 0, 10 },
        { "voice_mode", 0, 0, 2 },
        { "osc_octave", 2, 0, 4 }, // Stored 0..4 -> -2..+2
        { Xml::xmlKeyPitchBendRange(), 2, 0, 24 },
    };
    return defs;
}

struct CcParamDef
{
    uint8_t controller {};
    std::string label;
    std::string key;
};

const std::vector<CcParamDef> & ccParamDefs()
{
    using C = MidiCcMapping::Controller;
    static const std::vector<CcParamDef> defs {
        { static_cast<uint8_t>(C::ModulationWheelMSB), "Model Morph", "model_morph" },
        { static_cast<uint8_t>(C::SoundController1), "Character", "character" },
        { static_cast<uint8_t>(C::SoundController2), "Cutoff", Xml::xmlKeyCutoff().toStdString() },
        { static_cast<uint8_t>(C::SoundController3), "Resonance", Xml::xmlKeyResonance().toStdString() },
        { static_cast<uint8_t>(C::SoundController4), "Filter Env Amount", "filter_env_amount" },
        { static_cast<uint8_t>(C::SoundController5), "Filter Decay", "filter_decay" },
        { static_cast<uint8_t>(C::SoundController6), "Amp Release", "amp_release" },
        { static_cast<uint8_t>(C::SoundController7), "Unison Detune", "unison_detune" },
        { static_cast<uint8_t>(C::SoundController8), "Unison Width", "unison_width" },
        { static_cast<uint8_t>(C::SoundController9), "Curve", "curve" },
        { static_cast<uint8_t>(C::SoundController10), "Odd / Even", "odd_even" },
        { static_cast<uint8_t>(C::EffectControl1MSB), "Velocity Sensitivity", Xml::xmlKeyVelocitySensitivity().toStdString() },
        { static_cast<uint8_t>(C::GeneralPurpose6), "HPF", Xml::xmlKeyHpfCutoff().toStdString() },
    };
    return defs;
}

} // namespace

SynthSawDevice::SynthSawDevice(std::string name)
  : m_name { std::move(name) }
{
    for (const auto & knob : knobDefs()) {
        const auto defaultStep { static_cast<int>(std::lround(knob.defaultValue * 10000.0f)) };
        addParameter(Parameter { knob.key.toStdString(), knob.defaultValue, 0, 10000, defaultStep, 100 });
    }
    for (const auto & c : choiceDefs()) {
        const auto type { (c.minValue == 0 && c.maxValue == 1) ? Parameter::Type::Boolean : Parameter::Type::Discrete };
        addParameter(Parameter { c.key.toStdString(), static_cast<float>(c.defaultValue), c.minValue, c.maxValue, c.defaultValue, 1, type });
    }

    for (size_t i = 0; i < MaxVoices; i++) {
        m_voices[i].initialize(i);
    }
    m_lpfL.setMode(CascadedSvf::Mode::LowPass);
    m_lpfR.setMode(CascadedSvf::Mode::LowPass);
    m_hpfL.setMode(CascadedSvf::Mode::HighPass);
    m_hpfR.setMode(CascadedSvf::Mode::HighPass);

    SynthSawDevice::syncParameters();

    using Display = ParameterDisplay;
    DeviceParameterDisplay::filters(*this);
    setParameterDisplay(Xml::xmlKeyCutoff().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = SynthSawVoice::LowestCutoffHz, .max = SynthSawVoice::HighestCutoffHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Cutoff") });
    setParameterDisplay("tune", { .mapping = Display::Mapping::Bipolar, .unit = "semitones", .min = -2.0, .max = 2.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tune") });
    setParameterDisplay("model_morph", { .mapping = Display::Mapping::Linear, .unit = "", .min = 0.0, .max = 3.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Model Morph") });
    DeviceParameterDisplay::percent(*this, "character", QT_TRANSLATE_NOOP("ParameterDisplay", "Character"));
    DeviceParameterDisplay::bipolar(*this, "spectral_tilt", QT_TRANSLATE_NOOP("ParameterDisplay", "Spectral Tilt"));
    DeviceParameterDisplay::percent(*this, "harmonic_limit", QT_TRANSLATE_NOOP("ParameterDisplay", "Harmonic Limit"));
    DeviceParameterDisplay::bipolar(*this, "curve", QT_TRANSLATE_NOOP("ParameterDisplay", "Curve"));
    DeviceParameterDisplay::bipolar(*this, "odd_even", QT_TRANSLATE_NOOP("ParameterDisplay", "Odd / Even"));
    DeviceParameterDisplay::percent(*this, "sub_level", QT_TRANSLATE_NOOP("ParameterDisplay", "Sub Level"));
    DeviceParameterDisplay::percent(*this, "phase_random", QT_TRANSLATE_NOOP("ParameterDisplay", "Phase Random"));
    DeviceParameterDisplay::percent(*this, "unison_detune", QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Detune"));
    DeviceParameterDisplay::percent(*this, "unison_width", QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Width"));
    DeviceParameterDisplay::percent(*this, "unison_blend", QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Blend"));
    DeviceParameterDisplay::percent(*this, "analog_drift", QT_TRANSLATE_NOOP("ParameterDisplay", "Analog Drift"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyResonance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Resonance"));
    DeviceParameterDisplay::percent(*this, "filter_drive", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Drive"));
    DeviceParameterDisplay::percent(*this, "filter_width", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Width"));
    DeviceParameterDisplay::percent(*this, "filter_key_track", QT_TRANSLATE_NOOP("ParameterDisplay", "Key Tracking"));
    DeviceParameterDisplay::bipolar(*this, "filter_env_amount", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Env Amount"));
    DeviceParameterDisplay::percent(*this, "velocity_to_filter", QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity -> Filter"));
    DeviceParameterDisplay::percent(*this, "amp_attack", QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Attack"));
    DeviceParameterDisplay::percent(*this, "amp_decay", QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Decay"));
    DeviceParameterDisplay::percent(*this, "amp_sustain", QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Sustain"));
    DeviceParameterDisplay::percent(*this, "amp_release", QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Release"));
    DeviceParameterDisplay::percent(*this, "amp_curve", QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Curve"));
    DeviceParameterDisplay::percent(*this, "filter_attack", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Attack"));
    DeviceParameterDisplay::percent(*this, "filter_decay", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Decay"));
    DeviceParameterDisplay::percent(*this, "filter_sustain", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Sustain"));
    DeviceParameterDisplay::percent(*this, "filter_release", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Release"));
    DeviceParameterDisplay::percent(*this, "filter_curve", QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Curve"));
    DeviceParameterDisplay::percent(*this, "mod1_rate", QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 1 Rate"));
    DeviceParameterDisplay::bipolar(*this, "mod1_amount", QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 1 Amount"));
    DeviceParameterDisplay::percent(*this, "mod2_rate", QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 2 Rate"));
    DeviceParameterDisplay::bipolar(*this, "mod2_amount", QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 2 Amount"));
    DeviceParameterDisplay::percent(*this, "glide", QT_TRANSLATE_NOOP("ParameterDisplay", "Glide"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity"));
}

SynthSawDevice::~SynthSawDevice() = default;

std::string SynthSawDevice::name() const
{
    return m_name;
}

std::string SynthSawDevice::category() const
{
    return Xml::xmlValueSynths().toStdString();
}

std::string SynthSawDevice::typeName() const
{
    return Constants::synthSawDeviceName().toStdString();
}

std::string SynthSawDevice::typeIdString()
{
    return "a4c9f318-5e27-4b61-9d42-7c80e1a3f5b2";
}

std::string SynthSawDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> SynthSawDevice::deviceMidiCcControllers() const
{
    std::vector<MidiCcController> controllers;
    for (const auto & p : ccParamDefs()) {
        controllers.push_back({ p.controller, p.label });
    }
    return controllers;
}

size_t SynthSawDevice::allocateVoice(uint8_t note)
{
    for (size_t i = 0; i < MaxVoices; i++) {
        if (m_voices[i].isActive() && m_voices[i].note() == note) {
            return i;
        }
    }
    for (size_t i = 0; i < MaxVoices; i++) {
        if (!m_voices[i].isActive()) {
            return i;
        }
    }
    size_t candidate { 0 };
    bool foundReleased { false };
    for (size_t i = 0; i < MaxVoices; i++) {
        if (m_voices[i].isReleased()) {
            if (!foundReleased || m_voices[i].age() < m_voices[candidate].age()) {
                candidate = i;
                foundReleased = true;
            }
        } else if (!foundReleased && m_voices[i].age() < m_voices[candidate].age()) {
            candidate = i;
        }
    }
    return candidate;
}

std::optional<uint8_t> SynthSawDevice::topHeldKey() const
{
    if (m_heldKeys.empty()) {
        return {};
    }
    return m_heldKeys.back();
}

void SynthSawDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0) {
        processDeviceMidiNoteOff(note);
        return;
    }

    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    const double vel { static_cast<double>(velocity) / 127.0 };

    if (m_voiceMode == VoiceMode::Poly) {
        const size_t vi { allocateVoice(note) };
        m_voices[vi].setSampleRate(static_cast<double>(std::max<uint32_t>(1, sampleRate())));
        m_voices[vi].setSettings(m_voiceSettings);
        m_voices[vi].trigger(note, vel, ++m_ageCounter, false);
        return;
    }

    std::erase(m_heldKeys, note);
    m_heldKeys.push_back(note);
    m_monoVelocity = vel;
    const bool hadSounding { m_monoSoundingNote.has_value() && m_voices[0].isActive() };
    m_monoSoundingNote = note;
    m_voices[0].setSampleRate(static_cast<double>(std::max<uint32_t>(1, sampleRate())));
    m_voices[0].setSettings(m_voiceSettings);
    if (m_voiceMode == VoiceMode::Legato && hadSounding) {
        m_voices[0].glideToNote(note, vel, ++m_ageCounter);
    } else {
        m_voices[0].trigger(note, vel, ++m_ageCounter, hadSounding);
    }
}

void SynthSawDevice::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (m_voiceMode == VoiceMode::Poly) {
        for (auto & voice : m_voices) {
            if (voice.isActive() && voice.note() == note && !voice.isReleased()) {
                voice.release();
            }
        }
        return;
    }

    std::erase(m_heldKeys, note);
    if (m_monoSoundingNote != note) {
        return;
    }
    const auto nextKey { topHeldKey() };
    if (!nextKey.has_value()) {
        m_monoSoundingNote.reset();
        m_voices[0].release();
        return;
    }
    m_monoSoundingNote = *nextKey;
    if (m_voiceMode == VoiceMode::Legato && m_voices[0].isActive()) {
        m_voices[0].glideToNote(*nextKey, m_monoVelocity, ++m_ageCounter);
    } else {
        m_voices[0].trigger(*nextKey, m_monoVelocity, ++m_ageCounter, true);
    }
}

void SynthSawDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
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
                const auto & defs { ccParamDefs() };
                if (const auto it { std::ranges::find(defs, controller, &CcParamDef::controller) }; it != defs.end()) {
                    if (const auto p { parameter(it->key) }; p) {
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

void SynthSawDevice::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    const double normalized { (static_cast<double>(value) - 8192.0) / 8192.0 };
    m_voiceSettings.pitchBendSemitones = normalized * static_cast<double>(m_pitchBendRange);
    syncVoiceSettings();
}

void SynthSawDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_heldKeys.clear();
    m_monoSoundingNote.reset();
    for (auto & voice : m_voices) {
        voice.release();
    }
}

void SynthSawDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (context.bpm > 1.0 && !qFuzzyCompare(context.bpm, m_voiceSettings.bpm)) {
        m_voiceSettings.bpm = context.bpm;
        syncVoiceSettings();
    }

    if (!hasActiveAudio()) {
        return;
    }

    const double sr { static_cast<double>(std::max<uint32_t>(1, context.sampleRate)) };
    m_lpfL.setSampleRate(context.sampleRate);
    m_lpfR.setSampleRate(context.sampleRate);
    m_hpfL.setSampleRate(context.sampleRate);
    m_hpfR.setSampleRate(context.sampleRate);
    m_lpfL.setCutoff(static_cast<double>(m_lpfCutoff));
    m_lpfR.setCutoff(static_cast<double>(m_lpfCutoff));
    m_hpfL.setCutoff(static_cast<double>(m_hpfCutoff));
    m_hpfR.setCutoff(static_cast<double>(m_hpfCutoff));
    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);
    m_panner.setPan(static_cast<double>(panInternal()));

    for (auto & voice : m_voices) {
        if (voice.isActive()) {
            voice.setSampleRate(sr);
        }
    }

    const double gain { OutputGain * linearGainInternal() };
    for (uint32_t i = 0; i < context.frameCount; i++) {
        double left { 0.0 };
        double right { 0.0 };
        for (auto & voice : m_voices) {
            if (voice.isActive()) {
                voice.process(m_tableBank, left, right);
            }
        }
        left *= gain;
        right *= gain;
        m_panner.process(left, right);
        left = m_hpfL.process(m_lpfL.process(left));
        right = m_hpfR.process(m_lpfR.process(right));
        context.buffer[i * 2] += m_dcBlockerL.process(left);
        context.buffer[i * 2 + 1] += m_dcBlockerR.process(right);
    }
}

void SynthSawDevice::advanceIdle(const AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (context.bpm > 1.0 && !qFuzzyCompare(context.bpm, m_voiceSettings.bpm)) {
        m_voiceSettings.bpm = context.bpm;
        syncVoiceSettings();
    }
}

bool SynthSawDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return std::ranges::any_of(m_voices, [](const auto & voice) {
        return voice.isActive();
    });
}

void SynthSawDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void SynthSawDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_heldKeys.clear();
    m_monoSoundingNote.reset();
    m_ageCounter = 0;
    m_monoVelocity = 0.0;
    for (auto & voice : m_voices) {
        voice.reset();
    }
    m_lpfL.reset();
    m_lpfR.reset();
    m_hpfL.reset();
    m_hpfR.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
}

void SynthSawDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void SynthSawDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets { SynthSawPresets::presets() };
        if (index < 0 || index >= static_cast<int>(presets.size())) {
            return;
        }

        if (authored) {
            reset();
        } else {
            for (auto && [name, p] : parameters()) {
                p.setAutomationValue(p.defaultValue());
            }
        }

        for (auto && [name, val] : presets[static_cast<size_t>(index)].parameters) {
            if (const auto p { parameter(name) }; p) {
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

float SynthSawDevice::value(const QString & key) const
{
    if (const auto p { parameter(key.toStdString()) }; p) {
        return p->get().value();
    }
    return 0.0f;
}

float SynthSawDevice::knob(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return shownParameterValue(key, value(key));
}

void SynthSawDevice::setKnob(const QString & key, float value)
{
    setContinuousParameterValue(key.toStdString(), value);
}

int SynthSawDevice::choice(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return static_cast<int>(std::lround(value(key)));
}

void SynthSawDevice::setChoice(const QString & key, int value)
{
    setDiscreteParameterValue(key.toStdString(), value);
}

std::vector<float> SynthSawDevice::previewWaveform(size_t points) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_tableBank.previewWaveform(m_voiceSettings.modelMorph, m_voiceSettings.curve, m_voiceSettings.oddEven, m_voiceSettings.character, points);
}

void SynthSawDevice::syncVoiceSettings()
{
    for (auto & voice : m_voices) {
        voice.setSettings(m_voiceSettings);
    }
}

void SynthSawDevice::syncParameters()
{
    Device::syncParameters();

    const auto knobValue = [this](const QString & key) {
        return static_cast<double>(value(key));
    };
    const auto bipolarValue = [&](const QString & key, double range) {
        return (knobValue(key) * 2.0 - 1.0) * range;
    };
    const auto choiceValue = [this](const QString & key, int minVal, int maxVal) {
        return std::clamp(static_cast<int>(std::lround(value(key))), minVal, maxVal);
    };

    auto & s { m_voiceSettings };
    s.modelMorph = knobValue("model_morph") * 3.0;
    s.character = knobValue("character");
    s.spectralTilt = knobValue("spectral_tilt");
    s.harmonicLimit = knobValue("harmonic_limit");
    s.curve = knobValue("curve");
    s.oddEven = knobValue("odd_even");
    s.subLevel = knobValue("sub_level");
    s.subWaveform = static_cast<SynthSawVoice::SubWaveform>(choiceValue("sub_waveform", 0, 2));
    s.phaseMode = static_cast<SynthSawVoice::PhaseMode>(choiceValue("phase_mode", 0, 1));
    s.phaseRandom = knobValue("phase_random");

    s.unisonVoices = choiceValue("unison_voices", 1, 8);
    s.unisonDetune = knobValue("unison_detune");
    s.unisonWidth = knobValue("unison_width");
    s.unisonBlend = knobValue("unison_blend");
    s.analogDrift = knobValue("analog_drift");

    s.filterModel = static_cast<SynthSawVoice::FilterModel>(choiceValue("filter_model", 0, 2));
    s.cutoff = knobValue(Xml::xmlKeyCutoff());
    s.resonance = knobValue(Xml::xmlKeyResonance());
    s.filterDrive = knobValue("filter_drive");
    s.filterWidth = knobValue("filter_width");
    s.keyTracking = knobValue("filter_key_track");
    s.filterEnvAmount = bipolarValue("filter_env_amount", 1.0);
    s.velocityToFilter = knobValue("velocity_to_filter");

    s.ampAttack = knobValue("amp_attack");
    s.ampDecay = knobValue("amp_decay");
    s.ampSustain = knobValue("amp_sustain");
    s.ampRelease = knobValue("amp_release");
    s.ampCurve = knobValue("amp_curve");

    s.filterAttack = knobValue("filter_attack");
    s.filterDecay = knobValue("filter_decay");
    s.filterSustain = knobValue("filter_sustain");
    s.filterRelease = knobValue("filter_release");
    s.filterCurve = knobValue("filter_curve");

    s.modSlots[0] = {
        .source = static_cast<SynthSawVoice::ModSource>(choiceValue("mod1_source", 0, 2)),
        .lfoWaveform = static_cast<Lfo::Waveform>(choiceValue("mod1_waveform", 0, 5)),
        .rate = knobValue("mod1_rate"),
        .dest = static_cast<SynthSawVoice::ModDest>(choiceValue("mod1_dest", 0, 10)),
        .amount = bipolarValue("mod1_amount", 1.0),
    };
    s.modSlots[1] = {
        .source = static_cast<SynthSawVoice::ModSource>(choiceValue("mod2_source", 0, 2)),
        .lfoWaveform = static_cast<Lfo::Waveform>(choiceValue("mod2_waveform", 0, 5)),
        .rate = knobValue("mod2_rate"),
        .dest = static_cast<SynthSawVoice::ModDest>(choiceValue("mod2_dest", 0, 10)),
        .amount = bipolarValue("mod2_amount", 1.0),
    };

    s.tuneSemitones = bipolarValue("tune", 2.0);
    s.octave = choiceValue("osc_octave", 0, 4) - 2;
    s.glide = knobValue("glide");
    s.velocitySensitivity = knobValue(Xml::xmlKeyVelocitySensitivity());

    m_voiceMode = static_cast<VoiceMode>(choiceValue("voice_mode", 0, 2));
    if (m_voiceMode != VoiceMode::Poly) {
        for (size_t i = 1; i < MaxVoices; i++) {
            m_voices[i].release();
        }
    }

    m_pitchBendRange = choiceValue(Xml::xmlKeyPitchBendRange(), 0, 24);
    m_lpfCutoff = value(Xml::xmlKeyLpfCutoff());
    m_hpfCutoff = value(Xml::xmlKeyHpfCutoff());

    m_tableBank.rebuild({
      .character = s.character,
      .spectralTilt = s.spectralTilt,
      .harmonicLimit = s.harmonicLimit,
      .oddEven = s.oddEven,
    });
    syncVoiceSettings();
}

std::vector<std::string> SynthSawDevice::modulationPriority() const
{
    return {
        Xml::xmlKeyCutoff().toStdString(),
        Xml::xmlKeyResonance().toStdString(),
        "model_morph",
        "character",
        "curve",
        "odd_even",
        "spectral_tilt",
        "harmonic_limit",
        "unison_detune",
        "unison_width",
        "filter_env_amount",
        "filter_drive",
        "amp_decay",
        "filter_decay",
        Xml::xmlKeyLpfCutoff().toStdString(),
        Xml::xmlKeyHpfCutoff().toStdString()
    };
}

} // namespace noteahead
