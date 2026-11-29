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

#include "ju_synth_device.hpp"

#include "../../../domain/devices/device_parameter_display.hpp"
#include "ju_synth_presets.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace noteahead {

namespace {

namespace C = Constants::NahdXml;

//! LFO rate range, Hz, in equal ratios. The Juno-60's runs from a slow sweep to a fast trill.
constexpr double LfoMinHz { 0.1 };
constexpr double LfoMaxHz { 20.0 };
//! Longest LFO delay, seconds. Half of it is spent silent and the other half fading in.
constexpr double LfoMaxDelaySeconds { 3.0 };
//! DCO vibrato at the top of its control, semitones either way. The control is squared, so the
//! bottom half of its travel is where vibrato lives and the top half where it becomes a siren.
constexpr double MaxPitchLfoSemitones { 12.0 };
//! Narrowest pulse the PWM reaches: the Juno's goes from square nearly to nothing.
constexpr double MaxPulseNarrowing { 0.45 };

//! Envelope times, seconds, in equal ratios: about the Juno-60's ranges.
constexpr double AttackMinSeconds { 0.001 };
constexpr double AttackMaxSeconds { 3.0 };
constexpr double DecayMinSeconds { 0.002 };
constexpr double DecayMaxSeconds { 12.0 };
constexpr double ReleaseMinSeconds { 0.002 };
constexpr double ReleaseMaxSeconds { 12.0 };
//! The Juno's envelope is an RC circuit: segments that start fast and ease in.
constexpr double EnvelopeCurve { 0.5 };
//! The attack aims past its peak and cuts off at it, so it rises almost straight.
constexpr double EnvelopeAttackCurve { 0.14 };

//! The gate mode's edges: just enough slope that a note does not click on and off.
constexpr double GateAttackSeconds { 0.002 };
constexpr double GateReleaseSeconds { 0.004 };

//! The filter's corner over its knob, 20 Hz to 20 kHz in equal octaves, the curve the Synth's runs on.
constexpr double FilterLowestHz { 20.0 };
constexpr double FilterHighestHz { 20000.0 };
//! How far the filter LFO moves the cutoff at the top of its control, in knob travel either way.
constexpr double MaxFilterLfoSweep { 0.5 };

//! Level into the ladder. Its OTAs fold at unity, and the feedback has to have room under that
//! ceiling or the fold flattens the very peak the resonance is making: at half scale the voice alone
//! took a 90% resonance down to almost nothing. A fifth leaves the peak free to sing and still lets
//! a self-oscillating filter, which grows until it folds, settle at a steady level.
constexpr double FilterInputLevel { 0.1 };
//! Taken back off after the ladder, so the voice comes out at the level it always had.
constexpr double FilterMakeupGain { 0.5 / FilterInputLevel };

//! How long the output stages keep running after the last voice has gone quiet.
constexpr double TailSeconds { 0.1 };

//! Cents a voice wanders either side of its pitch at the top of Drift, as on the Synth.
constexpr double MaxDriftCents { 5.0 };
//! At the top of Tolerance, how far off a voice's tuning sits, in cents either way, and its filter's
//! cutoff, in octaves either way: a detuning that thickens a chord and a spread in brightness that
//! makes the voices of a repeated note sound different, without either sounding broken.
constexpr double MaxToleranceCents { 5.0 };
constexpr double MaxToleranceCutoffOctaves { 0.3 };
//! The components AnalogDrift::tolerance() tells apart.
constexpr size_t ToleranceTune { 0 };
constexpr size_t ToleranceCutoff { 1 };

constexpr double PortamentoMinSeconds { 0.01 };
constexpr double PortamentoMaxSeconds { 2.0 };

double octaveRatio(int range)
{
    // 16', 8', 4'
    return std::exp2(static_cast<double>(range) - 1.0);
}

} // namespace

void JuSynthDevice::Voice::reset()
{
    saw.reset();
    pulse.reset();
    sub.reset();
    vcf.reset();
    env.reset();
    gate.reset();
    active = false;
    gated = false;
    glideFrequency = 0.0;
    targetNote = 0.0;
    glideNote = 0.0;
    startedAt = 0;
}

JuSynthDevice::JuSynthDevice(std::string name)
  : m_name { std::move(name) }
{
    addParameter(Parameter { C::xmlKeyLfoRate().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { C::xmlKeyLfoDelay().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyRange().toStdString(), 1.0f, 0, 2, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyPitchLfoDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyPulseWidth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyPwmSource().toStdString(), 1.0f, 0, 2, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeySawEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyPulseEnabled().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeySubLevel().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyNoiseLevel().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyLpfCutoff().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { C::xmlKeyLpfResonance().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyEnvPolarity().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyEnvMod().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyModVelocitySensitivity().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyFilterLfoDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyKeyTrack().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyVcaMode().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVelocitySensitivity().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyAttack().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyDecay().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { C::xmlKeySustain().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { C::xmlKeyRelease().toStdString(), 0.3f, 0, 10000, 3000, 100 });

    addParameter(Parameter { C::xmlKeyChorusMode().toStdString(), 0.0f, 0, 3, 0, 1, Parameter::Type::Discrete });

    addParameter(Parameter { C::xmlKeyPortamento().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyPitchBendRange().toStdString(), 2.0f, 0, 24, 2, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyPanSpread().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyOscillatorDrift().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyVoiceTolerance().toStdString(), 0.0f, 0, 10000, 0, 100 });

    for (size_t i = 0; i < m_voices.size(); i++) {
        m_voices[i].noiseState = static_cast<uint32_t>(0x9E3779B9u * (i + 1));
        m_drifts[i].initialize(i);
    }
    for (auto && voice : m_voices) {
        voice.saw.setWaveform(PolyBlepOscillator::Waveform::Saw);
        voice.pulse.setWaveform(PolyBlepOscillator::Waveform::Square);
        voice.sub.setWaveform(PolyBlepOscillator::Waveform::Square);
        voice.env.setCurve(EnvelopeCurve);
        voice.env.setAttackCurve(EnvelopeAttackCurve);
        voice.gate.setAttackTime(GateAttackSeconds);
        voice.gate.setDecayTime(0.0);
        voice.gate.setSustainLevel(1.0);
        voice.gate.setReleaseTime(GateReleaseSeconds);
    }
    m_lfo.setWaveform(Lfo::Waveform::Triangle);
    for (auto && hpf : m_hpfs) {
        hpf.setMode(CascadedSvf::Mode::HighPass);
        hpf.setOrder(2);
    }

    JuSynthDevice::syncParameters();

    // What a parameter automation may drive, and how it reads out.
    using Display = ParameterDisplay;
    DeviceParameterDisplay::filters(*this);
    setParameterDisplay(C::xmlKeyLfoRate().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = LfoMinHz, .max = LfoMaxHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LFO Rate") });
    setParameterDisplay(C::xmlKeyLfoDelay().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "ms", .min = 0.0, .max = LfoMaxDelaySeconds * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LFO Delay") });
    DeviceParameterDisplay::percent(*this, C::xmlKeyPitchLfoDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "DCO LFO"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyPulseWidth(), QT_TRANSLATE_NOOP("ParameterDisplay", "PWM"));
    DeviceParameterDisplay::percent(*this, C::xmlKeySubLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Sub Level"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyNoiseLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Level"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyEnvMod(), QT_TRANSLATE_NOOP("ParameterDisplay", "Env Mod"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyModVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity to VCF"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyFilterLfoDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCF LFO"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyKeyTrack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Key Track"));
    setParameterDisplay(C::xmlKeyAttack().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = AttackMinSeconds * 1000.0, .max = AttackMaxSeconds * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Attack") });
    setParameterDisplay(C::xmlKeyDecay().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = DecayMinSeconds * 1000.0, .max = DecayMaxSeconds * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Decay") });
    DeviceParameterDisplay::percent(*this, C::xmlKeySustain(), QT_TRANSLATE_NOOP("ParameterDisplay", "Sustain"));
    setParameterDisplay(C::xmlKeyRelease().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = ReleaseMinSeconds * 1000.0, .max = ReleaseMaxSeconds * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Release") });
    DeviceParameterDisplay::percent(*this, C::xmlKeyPortamento(), QT_TRANSLATE_NOOP("ParameterDisplay", "Portamento"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyPanSpread(), QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Spread"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyOscillatorDrift(), QT_TRANSLATE_NOOP("ParameterDisplay", "Drift"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVoiceTolerance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Tolerance"));
}

JuSynthDevice::~JuSynthDevice() = default;

std::string JuSynthDevice::name() const
{
    return m_name;
}

std::string JuSynthDevice::category() const
{
    return C::xmlValueSynths().toStdString();
}

std::string JuSynthDevice::typeName() const
{
    return Constants::juSynthDeviceName().toStdString();
}

std::string JuSynthDevice::typeIdString()
{
    return "ad85029e-0a1c-43c4-9969-653516e0e1f8";
}

std::string JuSynthDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> JuSynthDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SoundController5), "LPF" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF" }
    };
}

void JuSynthDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOn(note, velocity);
}

void JuSynthDevice::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOff(note);
}

void JuSynthDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float val = static_cast<float>(value) / 127.0f;
            const auto automate = [&](const QString & key) {
                if (auto p = parameter(key.toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            };

            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) {
                automate(C::xmlKeyLpfCutoff());
            } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) {
                automate(C::xmlKeyHpfCutoff());
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void JuSynthDevice::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pitchBend = value;
}

void JuSynthDevice::processMidiProgramChange(uint8_t program, uint8_t)
{
    // Transport traffic: a program change in a song may move the whole panel, but the patch the
    // user saved has to still be there when playback stops.
    applyPreset(program, false);
}

void JuSynthDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void JuSynthDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = JuSynthPresets::presets();
        if (index < 0 || index >= static_cast<int>(presets.size())) {
            return;
        }

        // A preset is the whole panel, so everything it does not name goes back to its default
        // first -- on the same layer the preset itself is about to be written to.
        if (authored) {
            reset();
        } else {
            for (auto && [name, p] : parameters()) {
                p.setAutomationValue(p.defaultValue());
            }
        }

        for (auto && [name, value] : presets[static_cast<size_t>(index)].parameters) {
            if (const auto p = parameter(name); p) {
                if (authored) {
                    p->get().setValue(value);
                } else {
                    p->get().setAutomationValue(value);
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

void JuSynthDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        if (voice.active) {
            voice.env.release();
            voice.gate.release();
        }
        voice.gated = false;
    }
}

void JuSynthDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const uint8_t oversampleFactor = clampOversampleFactor(context.oversampleFactor);
    const uint32_t oversampledRate = context.sampleRate * oversampleFactor;
    const size_t frames = context.frameCount;

    // The LFO runs whether or not anything is playing, as the Juno's does, so that a note lands on
    // wherever it has got to rather than always on the same phase.
    m_lfo.setSampleRate(context.sampleRate);
    m_lfo.setFrequency(ParameterMapper::mapExponential(m_lfoRate, LfoMinHz, LfoMaxHz));
    m_lfoBlock.resize(frames);
    const double delaySeconds = static_cast<double>(m_lfoDelay) * LfoMaxDelaySeconds;
    for (size_t i = 0; i < frames; i++) {
        double level = 1.0;
        if (delaySeconds > 0.0) {
            const double hold = delaySeconds * 0.5;
            level = std::clamp((m_lfoDelayElapsed - hold) / (delaySeconds - hold), 0.0, 1.0);
        }
        m_lfoDelayElapsed += 1.0 / context.sampleRate;
        m_lfoBlock[i] = m_lfo.nextSample() * level;
    }
    publishLfoLed(0, m_lfo.shapeValue());

    // Silent once the last voice and the few milliseconds of the chorus and filters after it are
    // done, rather than running six idle voices' worth of output stages forever.
    const bool anyActiveBefore = std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; });
    if (!anyActiveBefore && m_tailFrames == 0) {
        return;
    }

    const size_t neededBuffer = frames * oversampleFactor * 2;
    if (m_oversampledBuffer.size() < neededBuffer) {
        m_oversampledBuffer.resize(neededBuffer);
    }
    std::fill_n(m_oversampledBuffer.begin(), neededBuffer, 0.0f);

    const double portamentoTime = ParameterMapper::mapExponential(m_portamento, PortamentoMinSeconds, PortamentoMaxSeconds);
    const double portamentoCoeff = m_portamento > 0.0f ? 1.0 - std::pow(0.001, 1.0 / (portamentoTime * oversampledRate)) : 1.0;
    const double pitchBendRatio = std::exp2((static_cast<double>(m_pitchBend) - 8192.0) / 8192.0 * m_pitchBendRange / 12.0);

    size_t maxActiveFrames = 0;
    for (size_t slot = 0; slot < m_voices.size(); slot++) {
        if (m_voices[slot].active) {
            maxActiveFrames = std::max(maxActiveFrames, renderVoice(slot, frames, oversampleFactor, oversampledRate, portamentoCoeff, pitchBendRatio));
        }
    }

    const uint32_t tailDuration = static_cast<uint32_t>(TailSeconds * context.sampleRate);
    if (std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; })) {
        m_tailFrames = tailDuration;
    } else if (anyActiveBefore) {
        const uint32_t trailingSilent = static_cast<uint32_t>(frames - maxActiveFrames);
        m_tailFrames = tailDuration > trailingSilent ? (tailDuration - trailingSilent) : 0;
    } else {
        m_tailFrames -= std::min<uint32_t>(m_tailFrames, static_cast<uint32_t>(frames));
    }

    // The high pass and the chorus are on the sum of the voices, as on the Juno, at the output rate.
    // A side each, so that the pan spread survives them.
    for (auto && hpf : m_hpfs) {
        hpf.setSampleRate(context.sampleRate);
        hpf.setCutoff(static_cast<double>(m_hpfCutoff));
    }
    for (auto && dcBlocker : m_dcBlockers) {
        dcBlocker.setSampleRate(context.sampleRate);
    }
    m_chorus.setSampleRate(static_cast<double>(context.sampleRate));
    m_chorus.setMode(m_chorusMode);

    const double panAngle = static_cast<double>(panInternal()) * std::numbers::pi * 0.5;
    // Constant power, centre at unity: a mono synth panned to the middle comes out as loud as it went in.
    const double panL = std::cos(panAngle) * std::numbers::sqrt2;
    const double panR = std::sin(panAngle) * std::numbers::sqrt2;

    constexpr size_t ChunkSize { 64 };
    std::array<float, ChunkSize * 4> chunkHighL {};
    std::array<float, ChunkSize * 4> chunkHighR {};
    std::array<float, ChunkSize> chunkOutL {};
    std::array<float, ChunkSize> chunkOutR {};

    for (size_t chunkStart = 0; chunkStart < frames; chunkStart += ChunkSize) {
        const size_t chunkFrames = std::min(ChunkSize, frames - chunkStart);
        const size_t chunkOversampled = chunkFrames * oversampleFactor;
        const float * chunkSrc = m_oversampledBuffer.data() + chunkStart * oversampleFactor * 2;
        for (size_t k = 0; k < chunkOversampled; k++) {
            chunkHighL[k] = chunkSrc[k * 2];
            chunkHighR[k] = chunkSrc[k * 2 + 1];
        }
        m_decimators[0].processBlock(chunkHighL.data(), chunkOutL.data(), chunkFrames, oversampleFactor);
        m_decimators[1].processBlock(chunkHighR.data(), chunkOutR.data(), chunkFrames, oversampleFactor);
        for (size_t j = 0; j < chunkFrames; j++) {
            const size_t frame = chunkStart + j;
            const double voiceL = m_hpfs[0].process(m_dcBlockers[0].process(static_cast<double>(chunkOutL[j])));
            const double voiceR = m_hpfs[1].process(m_dcBlockers[1].process(static_cast<double>(chunkOutR[j])));
            double left = 0.0;
            double right = 0.0;
            m_chorus.process(voiceL, voiceR, left, right);
            context.buffer[frame * 2] += left * panL;
            context.buffer[frame * 2 + 1] += right * panR;
        }
    }
}

size_t JuSynthDevice::renderVoice(size_t slot, size_t frameCount, uint8_t oversampleFactor, uint32_t oversampledRate, double portamentoCoeff, double pitchBendRatio)
{
    auto & voice = m_voices[slot];
    auto & drift = m_drifts[slot];
    voice.saw.setSampleRate(oversampledRate);
    voice.pulse.setSampleRate(oversampledRate);
    voice.sub.setSampleRate(oversampledRate);
    voice.env.setSampleRate(oversampledRate);
    voice.gate.setSampleRate(oversampledRate);
    voice.vcf.setSampleRate(oversampledRate);
    voice.vcf.setResonance(static_cast<double>(m_lpfResonance));

    // The 1/MaxVoices is the headroom for a full chord, as in the Synth
    const double velocityGain = 1.0 - static_cast<double>(m_velocitySensitivity) * (1.0 - static_cast<double>(voice.velocity));
    const double gain = (1.0 / MaxVoices) * static_cast<double>(linearGainInternal()) * velocityGain;

    const double highestHz = std::min(FilterHighestHz, oversampledRate * 0.45);
    const double octavesOfTravel = std::log2(highestHz / FilterLowestHz);
    // Full key follow moves the cutoff an octave per octave played, from middle C
    const double keyTrackOffset = static_cast<double>(m_keyTrack) * (static_cast<double>(voice.note) - 60.0) / 12.0 / std::log2(FilterHighestHz / FilterLowestHz);
    const double filterVelOffset = static_cast<double>(m_filterVelocitySensitivity) * static_cast<double>(voice.velocity) * 0.4;
    const double envSign = m_envInverted ? -1.0 : 1.0;
    const double pitchLfoSemitones = static_cast<double>(m_pitchLfoDepth * m_pitchLfoDepth) * MaxPitchLfoSemitones;
    const double rangeRatio = octaveRatio(m_range);
    // The voice's own parts: tuned a little off and its filter a little brighter or darker
    const double tolerance = static_cast<double>(m_voiceTolerance);
    const double toleranceRatio = std::exp2(tolerance * MaxToleranceCents * AnalogDrift::tolerance(slot, ToleranceTune) / 1200.0);
    const double toleranceCutoffOffset = tolerance * MaxToleranceCutoffOctaves * AnalogDrift::tolerance(slot, ToleranceCutoff) / std::log2(FilterHighestHz / FilterLowestHz);
    const double driftCents = static_cast<double>(m_oscillatorDrift) * MaxDriftCents;
    const double outputRate = static_cast<double>(oversampledRate) / oversampleFactor;
    // Constant power with the middle at unity, so that with no spread both sides carry the voice as
    // the mono sum did before there were two
    const double pan = 0.5 + 0.5 * static_cast<double>(voice.panPosition) * static_cast<double>(m_panSpread);
    const double panAngle = pan * std::numbers::pi * 0.5;
    const double panL = std::cos(panAngle) * std::numbers::sqrt2;
    const double panR = std::sin(panAngle) * std::numbers::sqrt2;

    const bool needEnv = m_vcaMode == VcaMode::Envelope || m_envMod != 0.0f || (m_pulseEnabled && m_pwmSource == PwmSource::Envelope);
    const bool needGate = m_vcaMode == VcaMode::Gate;
    const bool useSub = m_subLevel > 0.0f;
    const auto & ampEnvelope = m_vcaMode == VcaMode::Gate ? voice.gate : voice.env;
    size_t activeFrames = 0;
    for (size_t i = 0; i < frameCount; i++) {
        const double lfo = m_lfoBlock[i];
        const double vibrato = pitchLfoSemitones > 0.0 ? std::exp2(lfo * pitchLfoSemitones / 12.0) : 1.0;
        const double driftRatio = driftCents > 0.0 ? std::exp2(driftCents * drift.next(outputRate) / 1200.0) : 1.0;
        const double cutoffBase = static_cast<double>(m_lpfCutoff) + filterVelOffset + lfo * static_cast<double>(m_filterLfoDepth) * MaxFilterLfoSweep + keyTrackOffset + toleranceCutoffOffset;
        if (m_envMod == 0.0f) {
            const double cutoff = std::clamp(cutoffBase, 0.0, 1.0);
            voice.vcf.setCutoff(FilterLowestHz * std::exp2(cutoff * octavesOfTravel));
        }

        for (uint8_t os = 0; os < oversampleFactor; os++) {
            if (m_portamento > 0.0f && voice.glideNote != voice.targetNote) {
                voice.glideNote += (voice.targetNote - voice.glideNote) * portamentoCoeff;
                voice.glideFrequency = 440.0 * std::exp2((voice.glideNote - 69.0) / 12.0);
            } else {
                voice.glideNote = voice.targetNote;
                voice.glideFrequency = voice.frequency;
            }
            const double frequency = voice.glideFrequency * rangeRatio * pitchBendRatio * vibrato * driftRatio * toleranceRatio;

            const double env = needEnv ? voice.env.nextSample() : 0.0;
            const double gate = needGate ? voice.gate.nextSample() : 0.0;

            // All three run whatever is switched in, so that they stay locked: the sub is the saw
            // divided by two, and switching a wave in mid-note must not put it out of phase.
            voice.saw.setFrequency(frequency);
            voice.pulse.setFrequency(frequency);
            voice.sub.setFrequency(frequency * 0.5);

            double mix = 0.0;
            if (m_sawEnabled) {
                mix += voice.saw.nextSample();
            } else {
                voice.saw.advancePhaseOnly();
            }
            if (m_pulseEnabled) {
                double pwmAmount = static_cast<double>(m_pulseWidth);
                if (m_pwmSource == PwmSource::Lfo) {
                    pwmAmount *= 0.5 * (lfo + 1.0);
                } else if (m_pwmSource == PwmSource::Envelope) {
                    pwmAmount *= env;
                }
                voice.pulse.setPulseWidth(0.5 - MaxPulseNarrowing * pwmAmount);
                mix += voice.pulse.nextSample();
            } else {
                voice.pulse.advancePhaseOnly();
            }
            if (useSub) {
                mix += voice.sub.nextSample() * static_cast<double>(m_subLevel);
            } else {
                voice.sub.advancePhaseOnly();
            }
            if (m_noiseLevel > 0.0f) {
                mix += nextNoise(voice) * static_cast<double>(m_noiseLevel);
            }

            if (m_envMod != 0.0f) {
                const double cutoff = std::clamp(cutoffBase + envSign * static_cast<double>(m_envMod) * env, 0.0, 1.0);
                voice.vcf.setCutoff(FilterLowestHz * std::exp2(cutoff * octavesOfTravel));
            }
            const double filtered = voice.vcf.process(mix * FilterInputLevel) * FilterMakeupGain;

            const double amp = needGate ? gate : env;
            const double sample = filtered * amp * gain;
            m_oversampledBuffer[(i * oversampleFactor + os) * 2] += static_cast<float>(sample * panL);
            m_oversampledBuffer[(i * oversampleFactor + os) * 2 + 1] += static_cast<float>(sample * panR);
        }
        if (!ampEnvelope.isSilent()) {
            activeFrames = i + 1;
        }
    }

    if (ampEnvelope.isSilent()) {
        voice.active = false;
    }
    return activeFrames;
}

double JuSynthDevice::nextNoise(Voice & voice) const
{
    // xorshift32: cheap, and the same sequence on every render, so a bounce is repeatable
    auto & x = voice.noiseState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return static_cast<double>(x) / 2147483648.0 - 1.0;
}

void JuSynthDevice::advanceIdle(const AudioContext & context)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_lfo.setSampleRate(context.sampleRate);
    m_lfo.setFrequency(ParameterMapper::mapExponential(m_lfoRate, LfoMinHz, LfoMaxHz));
    m_lfo.advance(context.frameCount);
    m_lfoDelayElapsed += static_cast<double>(context.frameCount) / context.sampleRate;
    publishLfoLed(0, m_lfo.shapeValue());
}

bool JuSynthDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_tailFrames > 0 || std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; });
}

void JuSynthDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void JuSynthDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (size_t i = 0; i < m_voices.size(); i++) {
        m_voices[i].reset();
        m_voices[i].noiseState = static_cast<uint32_t>(0x9E3779B9u * (i + 1));
        // Free-running, so put back here: a render that inherited where earlier playback left the
        // wander would detune its notes differently every time
        m_drifts[i].initialize(i);
    }
    m_noteCounter = 0;
    m_nextVoice = 0;
    m_lfo.reset();
    m_lfoDelayElapsed = 0.0;
    for (auto && decimator : m_decimators) {
        decimator.reset();
    }
    for (auto && dcBlocker : m_dcBlockers) {
        dcBlocker.reset();
    }
    for (auto && hpf : m_hpfs) {
        hpf.reset();
    }
    m_chorus.reset();
    m_tailFrames = 0;
}

void JuSynthDevice::serializeToXml(ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(C::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(C::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(C::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeEndElement();
}

void JuSynthDevice::deserializeFromXml(ProjectReader & reader)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        deserializeAttributesFromXml(reader);

        while (!reader.atEnd() && !reader.hasError()) {
            const auto token = reader.readNext();
            if (token == ProjectReader::TokenType::EndElement && reader.name() == C::xmlKeyDevice()) {
                break;
            }
            if (token == ProjectReader::TokenType::StartElement) {
                if (reader.name() == C::xmlKeyParameters()) {
                    deserializeParametersFromXml(reader);
                } else if (reader.name() == C::xmlKeyMidiMappings()) {
                    deserializeMidiMappingsFromXml(reader);
                } else if (reader.name() == C::xmlKeyInsertEffects()) {
                    insertEffectRack().deserializeEffectsFromXml(reader);
                } else if (reader.name() == C::xmlKeyParameter()) {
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

void JuSynthDevice::handleNoteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0) {
        handleNoteOff(note);
        return;
    }

    // The LFO delay starts over when a key goes down with none held, as on the Juno
    if (std::ranges::none_of(m_voices, [](const auto & voice) { return voice.gated; })) {
        m_lfoDelayElapsed = 0.0;
    }

    // Where the last note played has got to, mid-glide or not: the glide starts there whichever
    // voice the new note lands on. Read before the allocation, which may hand that very voice over.
    // Each voice's own last pitch is a note played up to six notes ago, which made a glide come in
    // from nowhere in particular, and not at all on a voice not used yet.
    const auto latest = std::ranges::max_element(m_voices, {}, [](const auto & voice) { return voice.startedAt; });
    const bool hasPreviousVoice = latest->startedAt > 0;
    const double glideFromNote = hasPreviousVoice ? latest->glideNote : 0.0;

    const size_t slot = allocateVoice(note);
    auto & voice = m_voices[slot];
    const double frequency = 440.0 * std::exp2((static_cast<double>(note) - 69.0) / 12.0);
    if (!voice.active) {
        // A fresh voice starts from silence, its oscillators in step and its filter empty
        voice.saw.reset();
        voice.pulse.reset();
        voice.sub.reset();
        voice.vcf.reset();
        voice.env.reset();
        voice.gate.reset();
    }
    voice.targetNote = static_cast<double>(note);
    voice.glideNote = hasPreviousVoice && m_portamento > 0.0f ? glideFromNote : voice.targetNote;
    voice.glideFrequency = voice.glideNote == voice.targetNote ? frequency : 440.0 * std::exp2((voice.glideNote - 69.0) / 12.0);
    voice.frequency = frequency;
    voice.note = note;
    voice.velocity = static_cast<float>(velocity) / 127.0f;
    voice.panPosition = voiceSpreadPosition(slot);
    voice.active = true;
    voice.gated = true;
    voice.startedAt = ++m_noteCounter;
    voice.env.trigger();
    voice.gate.trigger();
}

void JuSynthDevice::handleNoteOff(uint8_t note)
{
    for (auto && voice : m_voices) {
        if (voice.gated && voice.note == note) {
            voice.env.release();
            voice.gate.release();
            voice.gated = false;
        }
    }
}

size_t JuSynthDevice::allocateVoice(uint8_t note)
{
    // The same note again takes its own voice back, then the next silent voice round from the last
    // one taken, then the oldest released one, and only then the oldest of all.
    for (size_t i = 0; i < m_voices.size(); i++) {
        if (m_voices[i].active && m_voices[i].note == note) {
            return i;
        }
    }
    for (size_t i = 0; i < m_voices.size(); i++) {
        if (const size_t index = (m_nextVoice + i) % m_voices.size(); !m_voices[index].active) {
            m_nextVoice = (index + 1) % m_voices.size();
            return index;
        }
    }
    std::optional<size_t> oldestReleased;
    size_t oldest = 0;
    for (size_t i = 0; i < m_voices.size(); i++) {
        if (!m_voices[i].gated && (!oldestReleased || m_voices[i].startedAt < m_voices[*oldestReleased].startedAt)) {
            oldestReleased = i;
        }
        if (m_voices[i].startedAt < m_voices[oldest].startedAt) {
            oldest = i;
        }
    }
    return oldestReleased.value_or(oldest);
}

float JuSynthDevice::voiceSpreadPosition(size_t slot) const
{
    // The Synth's distribution: consecutive slots swap sides and step in towards the centre, so any
    // number of voices held at once is still balanced left to right.
    const float side = (slot % 2 == 0) ? -1.0f : 1.0f;
    const float depth = 1.0f - static_cast<float>(slot / 2) * (2.0f / static_cast<float>(MaxVoices));
    return side * depth;
}

void JuSynthDevice::syncParameters()
{
    Device::syncParameters();
    const auto value = [this](const QString & key, auto & target) {
        if (const auto p = parameter(key.toStdString()); p) {
            target = p->get().value();
        }
    };
    const auto index = [this](const QString & key) {
        const auto p = parameter(key.toStdString());
        return p ? static_cast<int>(p->get().xmlValue()) : 0;
    };
    const auto flag = [this](const QString & key) {
        const auto p = parameter(key.toStdString());
        return p && p->get().value() > 0.5f;
    };

    value(C::xmlKeyLfoRate(), m_lfoRate);
    value(C::xmlKeyLfoDelay(), m_lfoDelay);
    m_range = std::clamp(index(C::xmlKeyRange()), 0, 2);
    value(C::xmlKeyPitchLfoDepth(), m_pitchLfoDepth);
    value(C::xmlKeyPulseWidth(), m_pulseWidth);
    m_pwmSource = static_cast<PwmSource>(std::clamp(index(C::xmlKeyPwmSource()), 0, 2));
    m_sawEnabled = flag(C::xmlKeySawEnabled());
    m_pulseEnabled = flag(C::xmlKeyPulseEnabled());
    value(C::xmlKeySubLevel(), m_subLevel);
    value(C::xmlKeyNoiseLevel(), m_noiseLevel);
    value(C::xmlKeyHpfCutoff(), m_hpfCutoff);
    value(C::xmlKeyLpfCutoff(), m_lpfCutoff);
    value(C::xmlKeyLpfResonance(), m_lpfResonance);
    m_envInverted = flag(C::xmlKeyEnvPolarity());
    value(C::xmlKeyEnvMod(), m_envMod);
    value(C::xmlKeyModVelocitySensitivity(), m_filterVelocitySensitivity);
    value(C::xmlKeyFilterLfoDepth(), m_filterLfoDepth);
    value(C::xmlKeyKeyTrack(), m_keyTrack);
    m_vcaMode = static_cast<VcaMode>(std::clamp(index(C::xmlKeyVcaMode()), 0, 1));
    value(C::xmlKeyVelocitySensitivity(), m_velocitySensitivity);
    value(C::xmlKeyAttack(), m_attack);
    value(C::xmlKeyDecay(), m_decay);
    value(C::xmlKeySustain(), m_sustain);
    value(C::xmlKeyRelease(), m_release);
    m_chorusMode = static_cast<JunoChorus::Mode>(std::clamp(index(C::xmlKeyChorusMode()), 0, 3));
    value(C::xmlKeyPortamento(), m_portamento);
    m_pitchBendRange = index(C::xmlKeyPitchBendRange());
    value(C::xmlKeyPanSpread(), m_panSpread);
    value(C::xmlKeyOscillatorDrift(), m_oscillatorDrift);
    value(C::xmlKeyVoiceTolerance(), m_voiceTolerance);

    for (auto && voice : m_voices) {
        voice.env.setAttackTime(ParameterMapper::mapExponential(m_attack, AttackMinSeconds, AttackMaxSeconds));
        voice.env.setDecayTime(ParameterMapper::mapExponential(m_decay, DecayMinSeconds, DecayMaxSeconds));
        voice.env.setSustainLevel(static_cast<double>(m_sustain));
        voice.env.setReleaseTime(ParameterMapper::mapExponential(m_release, ReleaseMinSeconds, ReleaseMaxSeconds));
    }
}

float JuSynthDevice::lfoRate() const
{
    return shownParameterValue(C::xmlKeyLfoRate(), m_lfoRate);
}

void JuSynthDevice::setLfoRate(float rate)
{
    setContinuousParameterValue(C::xmlKeyLfoRate().toStdString(), rate);
}

float JuSynthDevice::lfoDelay() const
{
    return shownParameterValue(C::xmlKeyLfoDelay(), m_lfoDelay);
}

void JuSynthDevice::setLfoDelay(float delay)
{
    setContinuousParameterValue(C::xmlKeyLfoDelay().toStdString(), delay);
}

int JuSynthDevice::range() const
{
    return m_range;
}

void JuSynthDevice::setRange(int range)
{
    setDiscreteParameterValue(C::xmlKeyRange().toStdString(), range);
}

float JuSynthDevice::pitchLfoDepth() const
{
    return shownParameterValue(C::xmlKeyPitchLfoDepth(), m_pitchLfoDepth);
}

void JuSynthDevice::setPitchLfoDepth(float depth)
{
    setContinuousParameterValue(C::xmlKeyPitchLfoDepth().toStdString(), depth);
}

float JuSynthDevice::pulseWidth() const
{
    return shownParameterValue(C::xmlKeyPulseWidth(), m_pulseWidth);
}

void JuSynthDevice::setPulseWidth(float width)
{
    setContinuousParameterValue(C::xmlKeyPulseWidth().toStdString(), width);
}

JuSynthDevice::PwmSource JuSynthDevice::pwmSource() const
{
    return m_pwmSource;
}

void JuSynthDevice::setPwmSource(PwmSource source)
{
    setDiscreteParameterValue(C::xmlKeyPwmSource().toStdString(), static_cast<int>(source));
}

bool JuSynthDevice::sawEnabled() const
{
    return m_sawEnabled;
}

void JuSynthDevice::setSawEnabled(bool enabled)
{
    setContinuousParameterValue(C::xmlKeySawEnabled().toStdString(), enabled ? 1.0f : 0.0f);
}

bool JuSynthDevice::pulseEnabled() const
{
    return m_pulseEnabled;
}

void JuSynthDevice::setPulseEnabled(bool enabled)
{
    setContinuousParameterValue(C::xmlKeyPulseEnabled().toStdString(), enabled ? 1.0f : 0.0f);
}

float JuSynthDevice::subLevel() const
{
    return shownParameterValue(C::xmlKeySubLevel(), m_subLevel);
}

void JuSynthDevice::setSubLevel(float level)
{
    setContinuousParameterValue(C::xmlKeySubLevel().toStdString(), level);
}

float JuSynthDevice::noiseLevel() const
{
    return shownParameterValue(C::xmlKeyNoiseLevel(), m_noiseLevel);
}

void JuSynthDevice::setNoiseLevel(float level)
{
    setContinuousParameterValue(C::xmlKeyNoiseLevel().toStdString(), level);
}

float JuSynthDevice::hpfCutoff() const
{
    return shownParameterValue(C::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void JuSynthDevice::setHpfCutoff(float cutoff)
{
    setContinuousParameterValue(C::xmlKeyHpfCutoff().toStdString(), cutoff);
}

float JuSynthDevice::lpfCutoff() const
{
    return shownParameterValue(C::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void JuSynthDevice::setLpfCutoff(float cutoff)
{
    setContinuousParameterValue(C::xmlKeyLpfCutoff().toStdString(), cutoff);
}

float JuSynthDevice::lpfResonance() const
{
    return shownParameterValue(C::xmlKeyLpfResonance(), m_lpfResonance);
}

void JuSynthDevice::setLpfResonance(float resonance)
{
    setContinuousParameterValue(C::xmlKeyLpfResonance().toStdString(), resonance);
}

bool JuSynthDevice::envInverted() const
{
    return m_envInverted;
}

void JuSynthDevice::setEnvInverted(bool inverted)
{
    setContinuousParameterValue(C::xmlKeyEnvPolarity().toStdString(), inverted ? 1.0f : 0.0f);
}

float JuSynthDevice::envMod() const
{
    return shownParameterValue(C::xmlKeyEnvMod(), m_envMod);
}

void JuSynthDevice::setEnvMod(float amount)
{
    setContinuousParameterValue(C::xmlKeyEnvMod().toStdString(), amount);
}

float JuSynthDevice::filterVelocitySensitivity() const
{
    return shownParameterValue(C::xmlKeyModVelocitySensitivity(), m_filterVelocitySensitivity);
}

void JuSynthDevice::setFilterVelocitySensitivity(float sensitivity)
{
    setContinuousParameterValue(C::xmlKeyModVelocitySensitivity().toStdString(), sensitivity);
}

float JuSynthDevice::filterLfoDepth() const
{
    return shownParameterValue(C::xmlKeyFilterLfoDepth(), m_filterLfoDepth);
}

void JuSynthDevice::setFilterLfoDepth(float depth)
{
    setContinuousParameterValue(C::xmlKeyFilterLfoDepth().toStdString(), depth);
}

float JuSynthDevice::keyTrack() const
{
    return shownParameterValue(C::xmlKeyKeyTrack(), m_keyTrack);
}

void JuSynthDevice::setKeyTrack(float keyTrack)
{
    setContinuousParameterValue(C::xmlKeyKeyTrack().toStdString(), keyTrack);
}

JuSynthDevice::VcaMode JuSynthDevice::vcaMode() const
{
    return m_vcaMode;
}

void JuSynthDevice::setVcaMode(VcaMode mode)
{
    setDiscreteParameterValue(C::xmlKeyVcaMode().toStdString(), static_cast<int>(mode));
}

float JuSynthDevice::velocitySensitivity() const
{
    return shownParameterValue(C::xmlKeyVelocitySensitivity(), m_velocitySensitivity);
}

void JuSynthDevice::setVelocitySensitivity(float sensitivity)
{
    setContinuousParameterValue(C::xmlKeyVelocitySensitivity().toStdString(), sensitivity);
}

float JuSynthDevice::attack() const
{
    return shownParameterValue(C::xmlKeyAttack(), m_attack);
}

void JuSynthDevice::setAttack(float attack)
{
    setContinuousParameterValue(C::xmlKeyAttack().toStdString(), attack);
}

float JuSynthDevice::decay() const
{
    return shownParameterValue(C::xmlKeyDecay(), m_decay);
}

void JuSynthDevice::setDecay(float decay)
{
    setContinuousParameterValue(C::xmlKeyDecay().toStdString(), decay);
}

float JuSynthDevice::sustain() const
{
    return shownParameterValue(C::xmlKeySustain(), m_sustain);
}

void JuSynthDevice::setSustain(float sustain)
{
    setContinuousParameterValue(C::xmlKeySustain().toStdString(), sustain);
}

float JuSynthDevice::release() const
{
    return shownParameterValue(C::xmlKeyRelease(), m_release);
}

void JuSynthDevice::setRelease(float release)
{
    setContinuousParameterValue(C::xmlKeyRelease().toStdString(), release);
}

JunoChorus::Mode JuSynthDevice::chorusMode() const
{
    return m_chorusMode;
}

void JuSynthDevice::setChorusMode(JunoChorus::Mode mode)
{
    setDiscreteParameterValue(C::xmlKeyChorusMode().toStdString(), static_cast<int>(mode));
}

float JuSynthDevice::portamento() const
{
    return shownParameterValue(C::xmlKeyPortamento(), m_portamento);
}

void JuSynthDevice::setPortamento(float portamento)
{
    setContinuousParameterValue(C::xmlKeyPortamento().toStdString(), portamento);
}

int JuSynthDevice::pitchBendRange() const
{
    return m_pitchBendRange;
}

void JuSynthDevice::setPitchBendRange(int range)
{
    setDiscreteParameterValue(C::xmlKeyPitchBendRange().toStdString(), range);
}

float JuSynthDevice::panSpread() const
{
    return shownParameterValue(C::xmlKeyPanSpread(), m_panSpread);
}

void JuSynthDevice::setPanSpread(float spread)
{
    setContinuousParameterValue(C::xmlKeyPanSpread().toStdString(), spread);
}

float JuSynthDevice::oscillatorDrift() const
{
    return shownParameterValue(C::xmlKeyOscillatorDrift(), m_oscillatorDrift);
}

void JuSynthDevice::setOscillatorDrift(float drift)
{
    setContinuousParameterValue(C::xmlKeyOscillatorDrift().toStdString(), drift);
}

float JuSynthDevice::voiceTolerance() const
{
    return shownParameterValue(C::xmlKeyVoiceTolerance(), m_voiceTolerance);
}

void JuSynthDevice::setVoiceTolerance(float tolerance)
{
    setContinuousParameterValue(C::xmlKeyVoiceTolerance().toStdString(), tolerance);
}

std::vector<std::string> JuSynthDevice::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyLpfCutoff().toStdString(),
        NahdXml::xmlKeyLpfResonance().toStdString(),
        NahdXml::xmlKeyEnvMod().toStdString(),
        NahdXml::xmlKeyFilterLfoDepth().toStdString(),
        NahdXml::xmlKeyLfoRate().toStdString(),
        NahdXml::xmlKeyPulseWidth().toStdString(),
        NahdXml::xmlKeyPitchLfoDepth().toStdString(),
        NahdXml::xmlKeySubLevel().toStdString(),
        NahdXml::xmlKeyNoiseLevel().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString()
    };
}

std::vector<std::string> JuSynthDevice::modulationWheelTargets() const
{
    return { Constants::NahdXml::xmlKeyPitchLfoDepth().toStdString() };
}

} // namespace noteahead
