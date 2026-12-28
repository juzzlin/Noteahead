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

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "synth_saw_keys.hpp"
#include "synth_saw_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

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
        { Xml::xmlKeyModelMorph(), 0.0f },
        { Xml::xmlKeyCharacter(), 0.0f },
        { Xml::xmlKeySpectralTilt(), 0.5f },
        { Xml::xmlKeyHarmonicLimit(), 1.0f },
        { Xml::xmlKeyCurve(), 0.5f },
        { Xml::xmlKeyOddEven(), 0.5f },
        { Xml::xmlKeySubLevel(), 0.0f },
        { Xml::xmlKeyPhaseRandomness(), 0.35f },
        { Xml::xmlKeyUnisonDetune(), 0.25f },
        { Xml::xmlKeyUnisonWidth(), 0.75f },
        { Xml::xmlKeyUnisonBlend(), 0.85f },
        { Xml::xmlKeyOscillatorDrift(), 0.15f },
        { Xml::xmlKeyCutoff(), 0.75f },
        { Xml::xmlKeyResonance(), 0.15f },
        { Xml::xmlKeyFilterDrive(), 0.10f },
        { Xml::xmlKeyFilterWidth(), 0.0f },
        { Xml::xmlKeyKeyTrack(), 0.50f },
        { Xml::xmlKeyFilterEnvAmount(), 0.675f }, // 0.5 center -> +0.35
        { Xml::xmlKeyVelocityToFilter(), 0.25f },
        { Xml::xmlKeyAmpAttack(), 0.0f },
        { Xml::xmlKeyAmpDecay(), 0.35f },
        { Xml::xmlKeyAmpSustain(), 0.85f },
        { Xml::xmlKeyAmpRelease(), 0.25f },
        { Xml::xmlKeyAmpCurve(), 0.50f },
        { Xml::xmlKeyFilterAttack(), 0.0f },
        { Xml::xmlKeyFilterDecay(), 0.35f },
        { Xml::xmlKeyFilterSustain(), 0.30f },
        { Xml::xmlKeyFilterRelease(), 0.25f },
        { Xml::xmlKeyFilterCurve(), 0.55f },
        { Xml::xmlKeyMod1Rate(), 0.5f },
        { Xml::xmlKeyMod1Amount(), 0.50f },
        { Xml::xmlKeyMod1Delay(), 0.0f },
        { Xml::xmlKeyMod1Fade(), 0.0f },
        { Xml::xmlKeyMod2Rate(), 0.5f },
        { Xml::xmlKeyMod2Amount(), 0.50f },
        { Xml::xmlKeyMod2Delay(), 0.0f },
        { Xml::xmlKeyMod2Fade(), 0.0f },
        { Xml::xmlKeyTune(), 0.50f },
        { Xml::xmlKeyGlide(), 0.0f },
        { Xml::xmlKeyPanSpread(), 0.0f },
        { Xml::xmlKeyVelocitySensitivity(), 0.50f },
        { Xml::xmlKeyLpfCutoff(), 1.0f },
        { Xml::xmlKeyHpfCutoff(), 0.0f },
    };
    return defs;
}

const std::vector<ChoiceDef> & choiceDefs()
{
    static const std::vector<ChoiceDef> defs {
        { Xml::xmlKeySubWaveform(), 0, 0, 2 },
        { Xml::xmlKeyPhaseMode(), 1, 0, 1 },
        { Xml::xmlKeyUnisonVoices(), 4, 1, 8 },
        { Xml::xmlKeyFilterModel(), 0, 0, 2 },
        { Xml::xmlKeyMod1Source(), 0, 0, 3 },
        { Xml::xmlKeyMod1Waveform(), static_cast<int>(Lfo::Waveform::Triangle), 0, 5 },
        { Xml::xmlKeyMod1Dest(), 0, 0, 10 },
        { Xml::xmlKeyMod2Source(), 0, 0, 3 },
        { Xml::xmlKeyMod2Waveform(), static_cast<int>(Lfo::Waveform::Triangle), 0, 5 },
        { Xml::xmlKeyMod2Dest(), 0, 0, 10 },
        { Xml::xmlKeyVoiceMode(), 0, 0, 2 },
        { Xml::xmlKeyOscOctave(), 2, 0, 4 }, // Stored 0..4 -> -2..+2
        { Xml::xmlKeyPitchBendRange(), 2, 0, 24 },
        { Xml::xmlKeyEnvLink(), 0, 0, 1 },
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
        { static_cast<uint8_t>(C::ModulationWheelMSB), "Model Morph", Xml::xmlKeyModelMorph().toStdString() },
        { static_cast<uint8_t>(C::SoundController1), "Character", Xml::xmlKeyCharacter().toStdString() },
        { static_cast<uint8_t>(C::SoundController2), "Cutoff", Xml::xmlKeyCutoff().toStdString() },
        { static_cast<uint8_t>(C::SoundController3), "Resonance", Xml::xmlKeyResonance().toStdString() },
        { static_cast<uint8_t>(C::SoundController4), "Filter Env Amount", Xml::xmlKeyFilterEnvAmount().toStdString() },
        { static_cast<uint8_t>(C::SoundController5), "Filter Decay", Xml::xmlKeyFilterDecay().toStdString() },
        { static_cast<uint8_t>(C::SoundController6), "Amp Release", Xml::xmlKeyAmpRelease().toStdString() },
        { static_cast<uint8_t>(C::SoundController7), "Unison Detune", Xml::xmlKeyUnisonDetune().toStdString() },
        { static_cast<uint8_t>(C::SoundController8), "Unison Width", Xml::xmlKeyUnisonWidth().toStdString() },
        { static_cast<uint8_t>(C::SoundController9), "Curve", Xml::xmlKeyCurve().toStdString() },
        { static_cast<uint8_t>(C::SoundController10), "Odd / Even", Xml::xmlKeyOddEven().toStdString() },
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
    setParameterDisplay(Xml::xmlKeyTune().toStdString(), { .mapping = Display::Mapping::Bipolar, .unit = "semitones", .min = -2.0, .max = 2.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tune") });
    setParameterDisplay(Xml::xmlKeyModelMorph().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "", .min = 0.0, .max = 3.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Model Morph") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyCharacter(), QT_TRANSLATE_NOOP("ParameterDisplay", "Character"));
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeySpectralTilt(), QT_TRANSLATE_NOOP("ParameterDisplay", "Spectral Tilt"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyHarmonicLimit(), QT_TRANSLATE_NOOP("ParameterDisplay", "Harmonic Limit"));
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyCurve(), QT_TRANSLATE_NOOP("ParameterDisplay", "Curve"));
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyOddEven(), QT_TRANSLATE_NOOP("ParameterDisplay", "Odd / Even"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeySubLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Sub Level"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyPhaseRandomness(), QT_TRANSLATE_NOOP("ParameterDisplay", "Phase Random"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyUnisonDetune(), QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Detune"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyUnisonWidth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Width"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyUnisonBlend(), QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Blend"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyOscillatorDrift(), QT_TRANSLATE_NOOP("ParameterDisplay", "Analog Drift"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyResonance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Resonance"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyFilterDrive(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Drive"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyFilterWidth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Width"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyKeyTrack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Key Tracking"));
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyFilterEnvAmount(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Env Amount"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVelocityToFilter(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity -> Filter"));
    setParameterDisplay(Xml::xmlKeyAmpAttack().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = SynthSawVoice::MinAttackMs, .max = SynthSawVoice::MaxAttackMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Attack") });
    setParameterDisplay(Xml::xmlKeyAmpDecay().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = SynthSawVoice::MinDecayReleaseMs, .max = SynthSawVoice::MaxDecayReleaseMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Decay") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyAmpSustain(), QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Sustain"));
    setParameterDisplay(Xml::xmlKeyAmpRelease().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = SynthSawVoice::MinDecayReleaseMs, .max = SynthSawVoice::MaxDecayReleaseMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Release") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyAmpCurve(), QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Curve"));
    setParameterDisplay(Xml::xmlKeyFilterAttack().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = SynthSawVoice::MinAttackMs, .max = SynthSawVoice::MaxAttackMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Attack") });
    setParameterDisplay(Xml::xmlKeyFilterDecay().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = SynthSawVoice::MinDecayReleaseMs, .max = SynthSawVoice::MaxDecayReleaseMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Decay") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyFilterSustain(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Sustain"));
    setParameterDisplay(Xml::xmlKeyFilterRelease().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = SynthSawVoice::MinDecayReleaseMs, .max = SynthSawVoice::MaxDecayReleaseMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Release") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyFilterCurve(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Curve"));
    setParameterDisplay(Xml::xmlKeyMod1Rate().toStdString(), { .mapping = Display::Mapping::LfoFrequency, .unit = "Hz", .min = 0.05, .max = 20.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 1 Rate") });
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyMod1Amount(), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 1 Amount"));
    setParameterDisplay(Xml::xmlKeyMod1Delay().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = 0.0, .max = Constants::maxLfoEnvelopeTimeSeconds() * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 1 Delay") });
    setParameterDisplay(Xml::xmlKeyMod1Fade().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = 0.0, .max = Constants::maxLfoEnvelopeTimeSeconds() * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 1 Fade") });
    setParameterDisplay(Xml::xmlKeyMod2Rate().toStdString(), { .mapping = Display::Mapping::LfoFrequency, .unit = "Hz", .min = 0.05, .max = 20.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 2 Rate") });
    DeviceParameterDisplay::bipolar(*this, Xml::xmlKeyMod2Amount(), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 2 Amount"));
    setParameterDisplay(Xml::xmlKeyMod2Delay().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = 0.0, .max = Constants::maxLfoEnvelopeTimeSeconds() * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 2 Delay") });
    setParameterDisplay(Xml::xmlKeyMod2Fade().toStdString(), { .mapping = Display::Mapping::Cubic, .unit = "ms", .min = 0.0, .max = Constants::maxLfoEnvelopeTimeSeconds() * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod 2 Fade") });
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyGlide(), QT_TRANSLATE_NOOP("ParameterDisplay", "Glide"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyPanSpread(), QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Spread"));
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

double SynthSawDevice::voiceSpreadPan(size_t slot) const
{
    // Voice-alternating distribution inspired by Behringer DeepMind: consecutive slots swap sides and
    // step in towards the centre, so any prefix of the sequence is still balanced left to right.
    const double side { (slot % 2 == 0) ? -1.0 : 1.0 };
    const double depth { 1.0 - static_cast<double>(slot / 2) * (2.0 / static_cast<double>(MaxVoices)) };
    return 0.5 + (side * depth * static_cast<double>(m_panSpread) * 0.5);
}

size_t SynthSawDevice::allocateVoice(uint8_t note)
{
    for (size_t i = 0; i < MaxVoices; i++) {
        if (m_voices[i].isActive() && !m_voices[i].isReleased() && m_voices[i].note() == note) {
            return i;
        }
    }
    for (size_t i = 0; i < MaxVoices; i++) {
        const size_t vi { (m_polyNextVoice + i) % MaxVoices };
        if (!m_voices[vi].isActive()) {
            m_polyNextVoice = (vi + 1) % MaxVoices;
            return vi;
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
    m_polyNextVoice = (candidate + 1) % MaxVoices;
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
        const double startNote { m_lastPlayedNote.value_or(static_cast<double>(note)) };
        m_voices[vi].setSampleRate(static_cast<double>(std::max<uint32_t>(1, sampleRate())));
        m_voices[vi].setSettings(m_voiceSettings);
        m_voices[vi].trigger(note, vel, ++m_ageCounter, startNote);
        m_lastPlayedNote = static_cast<double>(note);
        return;
    }

    std::erase(m_heldKeys, note);
    m_heldKeys.push_back(note);
    m_monoVelocity = vel;
    if (!m_voices[0].isActive() || m_voices[0].isReleased()) {
        m_monoPanSlot = m_monoPanSlot ? (*m_monoPanSlot + 1) % MaxVoices : 0;
    }
    const bool hadHeldSounding { m_monoSoundingNote.has_value() && m_voices[0].isActive() };
    const double startNote { m_voices[0].isActive() ? m_voices[0].currentNote() : m_lastPlayedNote.value_or(static_cast<double>(note)) };
    m_monoSoundingNote = note;
    m_lastPlayedNote = static_cast<double>(note);
    m_voices[0].setSampleRate(static_cast<double>(std::max<uint32_t>(1, sampleRate())));
    m_voices[0].setSettings(m_voiceSettings);
    if (m_voiceMode == VoiceMode::Legato && hadHeldSounding) {
        m_voices[0].glideToNote(note, vel, ++m_ageCounter);
    } else {
        m_voices[0].trigger(note, vel, ++m_ageCounter, startNote);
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
    const double startNote { m_voices[0].isActive() ? m_voices[0].currentNote() : m_lastPlayedNote.value_or(static_cast<double>(*nextKey)) };
    m_monoSoundingNote = *nextKey;
    m_lastPlayedNote = static_cast<double>(*nextKey);
    if (m_voiceMode == VoiceMode::Legato && m_voices[0].isActive()) {
        m_voices[0].glideToNote(*nextKey, m_monoVelocity, ++m_ageCounter);
    } else {
        m_voices[0].trigger(*nextKey, m_monoVelocity, ++m_ageCounter, startNote);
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
    m_lastPlayedNote.reset();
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

    const bool applySpread { m_panSpread > 1e-4f };

    struct VoicePan
    {
        double width { 1.0 };
        double panL { 1.0 };
        double panR { 1.0 };
    };

    std::array<VoicePan, MaxVoices> voicePans {};
    if (applySpread) {
        for (size_t vi = 0; vi < MaxVoices; vi++) {
            if (m_voices[vi].isActive()) {
                const size_t panSlot { (m_voiceMode == VoiceMode::Poly) ? vi : m_monoPanSlot.value_or(0) };
                const double spreadPan { voiceSpreadPan(panSlot) };
                const double angle { spreadPan * std::numbers::pi * 0.5 };
                voicePans[vi] = {
                    .width = 1.0 - std::abs(2.0 * spreadPan - 1.0),
                    .panL = std::cos(angle) * std::numbers::sqrt2,
                    .panR = std::sin(angle) * std::numbers::sqrt2
                };
            }
        }
    }

    const double gain { OutputGain * linearGainInternal() };
    for (uint32_t i = 0; i < context.frameCount; i++) {
        double left { 0.0 };
        double right { 0.0 };
        if (applySpread) {
            for (size_t vi = 0; vi < MaxVoices; vi++) {
                if (m_voices[vi].isActive()) {
                    double vL { 0.0 };
                    double vR { 0.0 };
                    m_voices[vi].process(m_tableBank, vL, vR);
                    const double mid { (vL + vR) * 0.5 };
                    const double side { (vL - vR) * 0.5 };
                    const auto & vp { voicePans[vi] };
                    vL = mid + side * vp.width;
                    vR = mid - side * vp.width;
                    left += vL * vp.panL;
                    right += vR * vp.panR;
                }
            }
        } else {
            for (auto & voice : m_voices) {
                if (voice.isActive()) {
                    voice.process(m_tableBank, left, right);
                }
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
    m_lastPlayedNote.reset();
    m_ageCounter = 0;
    m_monoVelocity = 0.0;
    m_polyNextVoice = 0;
    m_monoPanSlot.reset();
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
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(key.toStdString()) }; p) {
            p->get().setValue(value);
            if (envLink()) {
                QString pairedKey {};
                if (key == Xml::xmlKeyAmpAttack()) {
                    pairedKey = Xml::xmlKeyFilterAttack();
                } else if (key == Xml::xmlKeyAmpDecay()) {
                    pairedKey = Xml::xmlKeyFilterDecay();
                } else if (key == Xml::xmlKeyAmpSustain()) {
                    pairedKey = Xml::xmlKeyFilterSustain();
                } else if (key == Xml::xmlKeyAmpRelease()) {
                    pairedKey = Xml::xmlKeyFilterRelease();
                } else if (key == Xml::xmlKeyAmpCurve()) {
                    pairedKey = Xml::xmlKeyFilterCurve();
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

int SynthSawDevice::choice(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return static_cast<int>(std::lround(value(key)));
}

void SynthSawDevice::setChoice(const QString & key, int value)
{
    if (key == Xml::xmlKeyEnvLink()) {
        setEnvLink(value != 0);
        return;
    }
    setDiscreteParameterValue(key.toStdString(), value);
}

bool SynthSawDevice::envLink() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return static_cast<int>(std::lround(value(Xml::xmlKeyEnvLink()))) != 0;
}

void SynthSawDevice::setEnvLink(bool linked)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Xml::xmlKeyEnvLink().toStdString()) }; p) {
            const bool wasLinked { p->get().xmlValue() != 0 };
            p->get().setFromXml(linked ? 1 : 0);
            if (!wasLinked && linked) {
                const std::array<std::pair<QString, QString>, 5> pairs {
                    std::pair { Xml::xmlKeyAmpAttack(), Xml::xmlKeyFilterAttack() },
                    std::pair { Xml::xmlKeyAmpDecay(), Xml::xmlKeyFilterDecay() },
                    std::pair { Xml::xmlKeyAmpSustain(), Xml::xmlKeyFilterSustain() },
                    std::pair { Xml::xmlKeyAmpRelease(), Xml::xmlKeyFilterRelease() },
                    std::pair { Xml::xmlKeyAmpCurve(), Xml::xmlKeyFilterCurve() },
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
    s.modelMorph = knobValue(Xml::xmlKeyModelMorph()) * 3.0;
    s.character = knobValue(Xml::xmlKeyCharacter());
    s.spectralTilt = knobValue(Xml::xmlKeySpectralTilt());
    s.harmonicLimit = knobValue(Xml::xmlKeyHarmonicLimit());
    s.curve = knobValue(Xml::xmlKeyCurve());
    s.oddEven = knobValue(Xml::xmlKeyOddEven());
    s.subLevel = knobValue(Xml::xmlKeySubLevel());
    s.subWaveform = static_cast<SynthSawVoice::SubWaveform>(choiceValue(Xml::xmlKeySubWaveform(), 0, 2));
    s.phaseMode = static_cast<SynthSawVoice::PhaseMode>(choiceValue(Xml::xmlKeyPhaseMode(), 0, 1));
    s.phaseRandom = knobValue(Xml::xmlKeyPhaseRandomness());

    s.unisonVoices = choiceValue(Xml::xmlKeyUnisonVoices(), 1, 8);
    s.unisonDetune = knobValue(Xml::xmlKeyUnisonDetune());
    s.unisonWidth = knobValue(Xml::xmlKeyUnisonWidth());
    s.unisonBlend = knobValue(Xml::xmlKeyUnisonBlend());
    s.analogDrift = knobValue(Xml::xmlKeyOscillatorDrift());

    s.filterModel = static_cast<SynthSawVoice::FilterModel>(choiceValue(Xml::xmlKeyFilterModel(), 0, 2));
    s.cutoff = knobValue(Xml::xmlKeyCutoff());
    s.resonance = knobValue(Xml::xmlKeyResonance());
    s.filterDrive = knobValue(Xml::xmlKeyFilterDrive());
    s.filterWidth = knobValue(Xml::xmlKeyFilterWidth());
    s.keyTracking = knobValue(Xml::xmlKeyKeyTrack());
    s.filterEnvAmount = bipolarValue(Xml::xmlKeyFilterEnvAmount(), 1.0);
    s.velocityToFilter = knobValue(Xml::xmlKeyVelocityToFilter());

    s.ampAttack = knobValue(Xml::xmlKeyAmpAttack());
    s.ampDecay = knobValue(Xml::xmlKeyAmpDecay());
    s.ampSustain = knobValue(Xml::xmlKeyAmpSustain());
    s.ampRelease = knobValue(Xml::xmlKeyAmpRelease());
    s.ampCurve = knobValue(Xml::xmlKeyAmpCurve());

    if (choiceValue(Xml::xmlKeyEnvLink(), 0, 1) != 0) {
        s.filterAttack = s.ampAttack;
        s.filterDecay = s.ampDecay;
        s.filterSustain = s.ampSustain;
        s.filterRelease = s.ampRelease;
        s.filterCurve = s.ampCurve;
    } else {
        s.filterAttack = knobValue(Xml::xmlKeyFilterAttack());
        s.filterDecay = knobValue(Xml::xmlKeyFilterDecay());
        s.filterSustain = knobValue(Xml::xmlKeyFilterSustain());
        s.filterRelease = knobValue(Xml::xmlKeyFilterRelease());
        s.filterCurve = knobValue(Xml::xmlKeyFilterCurve());
    }

    s.modSlots[0] = {
        .source = static_cast<SynthSawVoice::ModSource>(choiceValue(Xml::xmlKeyMod1Source(), 0, 3)),
        .lfoWaveform = static_cast<Lfo::Waveform>(choiceValue(Xml::xmlKeyMod1Waveform(), 0, 5)),
        .rate = knobValue(Xml::xmlKeyMod1Rate()),
        .dest = static_cast<SynthSawVoice::ModDest>(choiceValue(Xml::xmlKeyMod1Dest(), 0, 10)),
        .amount = bipolarValue(Xml::xmlKeyMod1Amount(), 1.0),
        .delay = knobValue(Xml::xmlKeyMod1Delay()),
        .fade = knobValue(Xml::xmlKeyMod1Fade()),
    };
    s.modSlots[1] = {
        .source = static_cast<SynthSawVoice::ModSource>(choiceValue(Xml::xmlKeyMod2Source(), 0, 3)),
        .lfoWaveform = static_cast<Lfo::Waveform>(choiceValue(Xml::xmlKeyMod2Waveform(), 0, 5)),
        .rate = knobValue(Xml::xmlKeyMod2Rate()),
        .dest = static_cast<SynthSawVoice::ModDest>(choiceValue(Xml::xmlKeyMod2Dest(), 0, 10)),
        .amount = bipolarValue(Xml::xmlKeyMod2Amount(), 1.0),
        .delay = knobValue(Xml::xmlKeyMod2Delay()),
        .fade = knobValue(Xml::xmlKeyMod2Fade()),
    };

    s.tuneSemitones = bipolarValue(Xml::xmlKeyTune(), 2.0);
    s.octave = choiceValue(Xml::xmlKeyOscOctave(), 0, 4) - 2;
    s.glide = knobValue(Xml::xmlKeyGlide());
    s.velocitySensitivity = knobValue(Xml::xmlKeyVelocitySensitivity());

    m_voiceMode = static_cast<VoiceMode>(choiceValue(Xml::xmlKeyVoiceMode(), 0, 2));
    if (m_voiceMode != VoiceMode::Poly) {
        for (size_t i = 1; i < MaxVoices; i++) {
            m_voices[i].release();
        }
    }

    m_pitchBendRange = choiceValue(Xml::xmlKeyPitchBendRange(), 0, 24);
    m_lpfCutoff = value(Xml::xmlKeyLpfCutoff());
    m_hpfCutoff = value(Xml::xmlKeyHpfCutoff());
    m_panSpread = value(Xml::xmlKeyPanSpread());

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
        Xml::xmlKeyModelMorph().toStdString(),
        Xml::xmlKeyCharacter().toStdString(),
        Xml::xmlKeyCurve().toStdString(),
        Xml::xmlKeyOddEven().toStdString(),
        Xml::xmlKeySpectralTilt().toStdString(),
        Xml::xmlKeyHarmonicLimit().toStdString(),
        Xml::xmlKeyUnisonDetune().toStdString(),
        Xml::xmlKeyUnisonWidth().toStdString(),
        Xml::xmlKeyFilterEnvAmount().toStdString(),
        Xml::xmlKeyFilterDrive().toStdString(),
        Xml::xmlKeyAmpDecay().toStdString(),
        Xml::xmlKeyFilterDecay().toStdString(),
        Xml::xmlKeyPanSpread().toStdString(),
        Xml::xmlKeyLpfCutoff().toStdString(),
        Xml::xmlKeyHpfCutoff().toStdString()
    };
}

} // namespace noteahead
