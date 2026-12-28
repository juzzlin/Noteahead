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

#include "ju_synth_08_device.hpp"
#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/utils.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "ju_synth_08_keys.hpp"
#include "ju_synth_08_presets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace noteahead {

namespace {

namespace C = Constants::NahdXml;

constexpr double TwoPi { 2.0 * std::numbers::pi };
constexpr double MaxPitchLfoSemitones { 2.0 };
constexpr double MaxPitchEnvSemitones { 24.0 };
constexpr double MaxFineTuneCents { 50.0 };

//! Cents a voice wanders either side of its pitch at the top of Drift, as on the Synth, and each VCO
//! at the top of Instability: half the Synth's, which is for stacks of oscillators. Two VCOs at one
//! pitch twelve cents apart at most were a flanger; a Jupiter-8 that has warmed up drifts a few.
constexpr double MaxDriftCents { 5.0 };
constexpr double MaxInstabilityCents { 3.0 };
//! At the top of Tolerance, how far off a voice's tuning sits, in cents either way, and its filter's
//! cutoff, in octaves either way. See the JU Synth.
constexpr double MaxToleranceCents { 5.0 };
constexpr double MaxToleranceCutoffOctaves { 0.3 };
//! The components AnalogDrift::tolerance() tells apart.
constexpr size_t ToleranceTune { 0 };
constexpr size_t ToleranceCutoff { 1 };

//! The filter's corner over its knob, 20 Hz to 20 kHz in equal octaves. The envelope, the LFO and the
//! key follow all move the cutoff in this knob travel, as on the JU Synth.
constexpr double FilterLowestHz { 20.0 };
constexpr double FilterHighestHz { 20000.0 };
//! How far the filter LFO moves the cutoff at the top of its control, in knob travel either way.
constexpr double MaxFilterLfoSweep { 0.5 };

//! Level into the ladder. Its OTAs fold at unity, and the two VCOs at full level peak near two: fed
//! straight in they flattened the resonance and turned every patch into a fuzz. See the JU Synth.
constexpr double FilterInputLevel { 0.1 };
//! Taken back off after the ladder, so the voice comes out at the level it always had.
constexpr double FilterMakeupGain { 0.5 / FilterInputLevel };

//! The envelopes' RC shape: most of each segment happens at its start, as on the hardware.
constexpr double EnvelopeCurve { 0.5 };
//! The attack charges toward half again its peak and stops there, so it rises nearly straight: bent
//! like the decay it was most of the way up in the first tenth of its time.
constexpr double EnvelopeAttackCurve { 0.14 };

constexpr double LfoMaxDelaySeconds { 3.0 };

constexpr double DelayMinSeconds { 0.01 };
constexpr double DelayMaxSeconds { 1.0 };

//! With key follow on, the envelope times halve every two octaves above middle C and double below.
constexpr double EnvKeyFollowOctavesPerOctave { 0.5 };

// PolyBLEP residual function for bandlimited discontinuities
double polyBlep(double t, double dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

double polyBlamp(double t, double dt)
{
    if (t < dt) {
        const double u = t / dt;
        const double m = 1.0 - u;
        return (m * m * m) / 6.0;
    }
    if (t > 1.0 - dt) {
        const double u = (t - 1.0) / dt;
        const double p = 1.0 + u;
        return (p * p * p) / 6.0;
    }
    return 0.0;
}

Lfo::Waveform lfoWaveformFromIndex(int index)
{
    switch (index) {
    case 0:
        return Lfo::Waveform::Sine;
    case 1:
        return Lfo::Waveform::Triangle;
    case 2:
        return Lfo::Waveform::Saw;
    case 3:
        return Lfo::Waveform::Square;
    case 4:
        return Lfo::Waveform::Random;
    case 5:
        return Lfo::Waveform::SmoothRandom;
    default:
        return Lfo::Waveform::Sine;
    }
}

double vco2SyncSample(JuSynth08Device::Vco2Waveform waveform, double phase, double pw)
{
    switch (waveform) {
    case JuSynth08Device::Vco2Waveform::Saw:
        return 2.0 * phase - 1.0;
    case JuSynth08Device::Vco2Waveform::Square:
        return ((phase < pw ? 1.0 : -1.0) - (2.0 * pw - 1.0)) * (0.5 / std::max(pw, 1.0 - pw));
    case JuSynth08Device::Vco2Waveform::Triangle:
        return 2.0 * std::abs(2.0 * phase - 1.0) - 1.0;
    case JuSynth08Device::Vco2Waveform::Noise:
        return 0.0;
    }
    return 0.0;
}

} // namespace

void JuSynth08Device::Voice::reset()
{
    active = false;
    gated = false;
    note = 0;
    velocity = 0.0;
    startedAt = 0;
    frequency = 440.0;
    glideFrequency = 440.0;
    targetNote = 69.0;
    glideNote = 69.0;
    detuneCents = 0.0;
    panPosition = 0.0;
    phaseVco1 = 0.0;
    phaseVco2 = 0.0;
    prevVco2 = 0.0;
    lastVco2 = 0.0;
    hasPrevVco2 = false;
    vcf.reset();
    env1.reset();
    env2.reset();
    gate.reset();
    gate.setAttackTime(0.001);
    gate.setDecayTime(0.001);
    gate.setSustainLevel(1.0);
    gate.setReleaseTime(0.005);
}

JuSynth08Device::JuSynth08Device(const std::string & name)
  : Device {}
  , m_name { name.empty() ? Constants::juSynth08DeviceName().toStdString() : name }
{
    setSampleRate(Constants::defaultSampleRate());
    m_lfo.setFreeRunning(true);
    m_soloHeldNotes.reserve(16);
    setupParameters();
    initializeDrift();
    syncParameters();
}

void JuSynth08Device::initializeDrift()
{
    // Free-running, so put back on every reset: a render that inherited where earlier playback left
    // the wander would detune its notes differently every time. The VCOs take the indices after the
    // voices', so none of them moves with a voice.
    for (size_t i = 0; i < MaxVoices; i++) {
        m_drifts[i].initialize(i);
        m_vcoDrifts[i][0].initialize(MaxVoices + i * 2);
        m_vcoDrifts[i][1].initialize(MaxVoices + i * 2 + 1);
    }
}

JuSynth08Device::~JuSynth08Device() = default;

std::string JuSynth08Device::name() const
{
    return m_name;
}

std::string JuSynth08Device::category() const
{
    return C::xmlValueSynths().toStdString();
}

std::string JuSynth08Device::typeName() const
{
    return Constants::juSynth08DeviceName().toStdString();
}

std::string JuSynth08Device::typeIdString()
{
    return "4b790d98-dc58-45e0-9e5c-cb69e5d7778b";
}

std::string JuSynth08Device::typeId() const
{
    return typeIdString();
}

void JuSynth08Device::setupParameters()
{
    addParameter(Parameter { C::xmlKeyLfoRate().toStdString(), 0.2f, 0, 10000, 2000, 100 });
    addParameter(Parameter { C::xmlKeyLfoDelay().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyWaveform().toStdString(), 0.0f, 0, 5, 0, 1, Parameter::Type::Discrete });

    addParameter(Parameter { C::xmlKeyPitchLfoDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyPitchEnvDepth().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyPitchEnvTarget().toStdString(), 2.0f, 0, 2, 2, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyPulseWidth().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { C::xmlKeyPwmSource().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyCrossMod().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyVco1Range().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVco1Waveform().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVco1Level().toStdString(), 0.8f, 0, 10000, 8000, 100 });

    addParameter(Parameter { C::xmlKeyVco2Range().toStdString(), 1.0f, 0, 4, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVco2Waveform().toStdString(), 0.0f, 0, 3, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVco2CoarseTune().toStdString(), 0.0f, -24, 24, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVco2FineTune().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyVco2Sync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyVco2Level().toStdString(), 0.8f, 0, 10000, 8000, 100 });

    addParameter(Parameter { C::xmlKeyNoiseLevel().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyVcfSlope().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyLpfCutoff().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { C::xmlKeyLpfResonance().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyEnvMod().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyEnvPolarity().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyVcfEnvSource().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyModVelocitySensitivity().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyFilterLfoDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyKeyTrack().toStdString(), 1.0f, 0, 10000, 10000, 100 });

    addParameter(Parameter { C::xmlKeyVcaMode().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyVelocitySensitivity().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyVcaLfoDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyEnv1Attack().toStdString(), 0.01f, 0, 10000, 100, 100 });
    addParameter(Parameter { C::xmlKeyEnv1Decay().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { C::xmlKeyEnv1Sustain().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { C::xmlKeyEnv1Release().toStdString(), 0.2f, 0, 10000, 2000, 100 });
    addParameter(Parameter { C::xmlKeyEnv1KeyFollow().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { C::xmlKeyEnv2Attack().toStdString(), 0.01f, 0, 10000, 100, 100 });
    addParameter(Parameter { C::xmlKeyEnv2Decay().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { C::xmlKeyEnv2Sustain().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { C::xmlKeyEnv2Release().toStdString(), 0.2f, 0, 10000, 2000, 100 });
    addParameter(Parameter { C::xmlKeyEnv2KeyFollow().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyEnvLink().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { C::xmlKeyDelayTime().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { C::xmlKeyDelayFeedback().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { C::xmlKeyDelayLevel().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { C::xmlKeyVoiceMode().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyUnisonDetune().toStdString(), 0.2f, 0, 10000, 2000, 100 });
    addParameter(Parameter { C::xmlKeyPortamento().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyPitchBendRange().toStdString(), 2.0f, 0, 24, 2, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyPanSpread().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { C::xmlKeyOscillatorDrift().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyOscillatorInstability().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { C::xmlKeyVoiceTolerance().toStdString(), 0.0f, 0, 10000, 0, 100 });

    using Display = ParameterDisplay;
    DeviceParameterDisplay::filters(*this);
    setParameterDisplay(C::xmlKeyLfoRate().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = 0.1, .max = 30.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LFO Rate") });
    setParameterDisplay(C::xmlKeyLfoDelay().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "ms", .min = 0.0, .max = 3000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LFO Delay") });
    setParameterDisplay(C::xmlKeyPitchLfoDepth().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch LFO") });
    setParameterDisplay(C::xmlKeyPitchEnvDepth().toStdString(), { .mapping = Display::Mapping::Bipolar, .unit = "st", .min = -24.0, .max = 24.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Env Depth") });
    setParameterDisplay(C::xmlKeyCrossMod().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Cross Mod") });
    setParameterDisplay(C::xmlKeyPulseWidth().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pulse Width") });
    setParameterDisplay(C::xmlKeyVco1Level().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 1 Level") });
    setParameterDisplay(C::xmlKeyVco2FineTune().toStdString(), { .mapping = Display::Mapping::Bipolar, .unit = "c", .min = -50.0, .max = 50.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 2 Fine Tune") });
    setParameterDisplay(C::xmlKeyVco2Level().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 2 Level") });
    setParameterDisplay(C::xmlKeyNoiseLevel().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Level") });
    setParameterDisplay(C::xmlKeyEnvMod().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Env Mod") });
    DeviceParameterDisplay::percent(*this, C::xmlKeyModVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity to VCF"));
    setParameterDisplay(C::xmlKeyFilterLfoDepth().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Filter LFO") });
    setParameterDisplay(C::xmlKeyKeyTrack().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Key Track") });
    setParameterDisplay(C::xmlKeyVcaLfoDepth().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tremolo") });
    setParameterDisplay(C::xmlKeyVelocitySensitivity().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity") });
    setParameterDisplay(C::xmlKeyEnv1Attack().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 1.0, .max = 3000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 1 Attack") });
    setParameterDisplay(C::xmlKeyEnv1Decay().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 2.0, .max = 12000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 1 Decay") });
    setParameterDisplay(C::xmlKeyEnv1Sustain().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 1 Sustain") });
    setParameterDisplay(C::xmlKeyEnv1Release().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 2.0, .max = 12000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 1 Release") });
    setParameterDisplay(C::xmlKeyEnv2Attack().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 1.0, .max = 3000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 2 Attack") });
    setParameterDisplay(C::xmlKeyEnv2Decay().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 2.0, .max = 12000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 2 Decay") });
    setParameterDisplay(C::xmlKeyEnv2Sustain().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 2 Sustain") });
    setParameterDisplay(C::xmlKeyEnv2Release().toStdString(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = 2.0, .max = 12000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "ENV 2 Release") });
    setParameterDisplay(C::xmlKeyDelayTime().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "ms", .min = 10.0, .max = 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Time") });
    setParameterDisplay(C::xmlKeyDelayFeedback().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Feedback") });
    setParameterDisplay(C::xmlKeyDelayLevel().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Level") });
    setParameterDisplay(C::xmlKeyUnisonDetune().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "cents", .min = 0.0, .max = 50.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Unison Detune") });
    DeviceParameterDisplay::percent(*this, C::xmlKeyPortamento(), QT_TRANSLATE_NOOP("ParameterDisplay", "Portamento"));
    setParameterDisplay(C::xmlKeyPanSpread().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Spread") });
    setParameterDisplay(C::xmlKeyOscillatorDrift().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Drift") });
    setParameterDisplay(C::xmlKeyOscillatorInstability().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Instability") });
    setParameterDisplay(C::xmlKeyVoiceTolerance().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tolerance") });
}

std::vector<MidiCcController> JuSynth08Device::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SoundController5), "Filter Cutoff" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF Cutoff" },
    };
}

void JuSynth08Device::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOn(note, velocity);
}

void JuSynth08Device::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOff(note);
}

void JuSynth08Device::handleNoteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0) {
        handleNoteOff(note);
        return;
    }

    // The note has already been moved by the device's octave in Device::processMidiNoteOn()
    const double targetFrequency = 440.0 * std::exp2((static_cast<double>(note) - 69.0) / 12.0);
    const double vel = static_cast<double>(velocity) / 127.0;

    // The LFO delay starts over when a key goes down with none held
    if (std::ranges::none_of(m_voices, [](const auto & voice) { return voice.gated; })) {
        m_lfoDelayElapsed = 0.0;
    }

    if (m_voiceMode == VoiceMode::Solo) {
        std::erase_if(m_soloHeldNotes, [note](const auto & entry) { return entry.first == note; });
        m_soloHeldNotes.emplace_back(note, vel);

        auto & voice = m_voices[0];
        const bool legato = voice.active && voice.gated;
        // Portamento glides only between overlapping notes here, by design: a detached note starts
        // on its own pitch. Unison glides from the note it was playing.
        if (!legato) {
            if (!voice.active) {
                voice.reset();
            }
            voice.glideNote = static_cast<double>(note);
            voice.frequency = targetFrequency;
            voice.glideFrequency = targetFrequency;
            voice.panPosition = spreadPosition(m_nextVoice);
            m_nextVoice = (m_nextVoice + 1) % MaxVoices;
            voice.detuneCents = 0.0;
            voice.active = true;
            voice.startedAt = ++m_noteCounter;
            voice.env1.trigger();
            voice.env2.trigger();
            voice.gate.trigger();
        } else {
            voice.glideFrequency = targetFrequency;
        }
        voice.note = note;
        voice.velocity = vel;
        voice.targetNote = static_cast<double>(note);
        voice.gated = true;
        applyVoiceEnvelopes(voice);
        return;
    }

    if (m_voiceMode == VoiceMode::Unison) {
        const double maxDetuneCents = static_cast<double>(m_unisonDetune) * 50.0;
        constexpr std::array<double, MaxVoices> UnisonSpreads {
            -1.0, 1.0, -0.65, 0.65, -0.35, 0.35, -0.15, 0.15
        };

        for (size_t i = 0; i < MaxVoices; i++) {
            auto & voice = m_voices[i];
            const bool wasActive = voice.active;
            // The stack glides from the note it was playing, as the solo voice does
            const double fromNote = wasActive ? voice.glideNote : static_cast<double>(note);
            if (!wasActive) {
                voice.reset();
                // Started in step, eight detuned copies of one wave sum to a spike that then sweeps
                // through a comb. Spread like this they start as the thick stack they settle into.
                voice.phaseVco1 = std::fmod(static_cast<double>(i) * 0.618034, 1.0);
                voice.phaseVco2 = std::fmod(static_cast<double>(i) * 0.381966 + 0.25, 1.0);
            }
            voice.detuneCents = UnisonSpreads[i] * maxDetuneCents;
            voice.panPosition = spreadPosition(i);
            voice.targetNote = static_cast<double>(note);
            voice.glideNote = m_portamento > 0.0f ? fromNote : voice.targetNote;
            voice.frequency = 440.0 * std::exp2((voice.glideNote - 69.0) / 12.0);
            voice.glideFrequency = targetFrequency;
            voice.note = note;
            voice.velocity = vel;
            voice.active = true;
            voice.gated = true;
            voice.startedAt = ++m_noteCounter;
            applyVoiceEnvelopes(voice);
            voice.env1.trigger();
            voice.env2.trigger();
            voice.gate.trigger();
        }
        return;
    }

    // Poly mode: voice allocation
    const auto latest = std::ranges::max_element(m_voices, {}, [](const auto & v) { return v.startedAt; });
    const bool hasPreviousVoice = latest->startedAt > 0;
    const double glideFromNote = hasPreviousVoice ? latest->glideNote : 0.0;

    const size_t slot = allocateVoice(note);
    auto & voice = m_voices[slot];
    if (!voice.active) {
        // The VCOs run free, as on the hardware: a note lands wherever they have got to
        const double phaseVco1 = voice.phaseVco1;
        const double phaseVco2 = voice.phaseVco2;
        voice.reset();
        voice.phaseVco1 = phaseVco1;
        voice.phaseVco2 = phaseVco2;
    }
    voice.note = note;
    voice.velocity = vel;
    voice.targetNote = static_cast<double>(note);
    voice.glideNote = hasPreviousVoice && m_portamento > 0.0f ? glideFromNote : voice.targetNote;
    voice.frequency = voice.glideNote == voice.targetNote ? targetFrequency : 440.0 * std::exp2((voice.glideNote - 69.0) / 12.0);
    voice.glideFrequency = targetFrequency;
    voice.panPosition = spreadPosition(slot);
    voice.detuneCents = 0.0;
    voice.active = true;
    voice.gated = true;
    voice.startedAt = ++m_noteCounter;
    applyVoiceEnvelopes(voice);
    voice.env1.trigger();
    voice.env2.trigger();
    voice.gate.trigger();
}

void JuSynth08Device::handleNoteOff(uint8_t note)
{
    if (m_voiceMode == VoiceMode::Solo) {
        std::erase_if(m_soloHeldNotes, [note](const auto & entry) { return entry.first == note; });
        if (!m_soloHeldNotes.empty()) {
            auto & voice = m_voices[0];
            if (voice.gated && voice.note == note) {
                const auto & [prevNote, prevVel] = m_soloHeldNotes.back();
                voice.note = prevNote;
                voice.velocity = prevVel;
                voice.targetNote = static_cast<double>(prevNote);
                voice.glideFrequency = 440.0 * std::exp2((voice.targetNote - 69.0) / 12.0);
            }
            return;
        }
    }

    for (auto && voice : m_voices) {
        if (voice.gated && voice.note == note) {
            voice.env1.release();
            voice.env2.release();
            voice.gate.release();
            voice.gated = false;
        }
    }
}

size_t JuSynth08Device::allocateVoice(uint8_t note)
{
    for (size_t i = 0; i < MaxVoices; i++) {
        if (m_voices[i].active && m_voices[i].note == note) {
            return i;
        }
    }
    for (size_t i = 0; i < MaxVoices; i++) {
        if (const size_t index = (m_nextVoice + i) % MaxVoices; !m_voices[index].active) {
            m_nextVoice = (index + 1) % MaxVoices;
            return index;
        }
    }
    std::optional<size_t> oldestReleased;
    size_t oldest = 0;
    for (size_t i = 0; i < MaxVoices; i++) {
        if (!m_voices[i].gated && (!oldestReleased || m_voices[i].startedAt < m_voices[*oldestReleased].startedAt)) {
            oldestReleased = i;
        }
        if (m_voices[i].startedAt < m_voices[oldest].startedAt) {
            oldest = i;
        }
    }
    return oldestReleased.value_or(oldest);
}

double JuSynth08Device::spreadPosition(size_t index) const
{
    // The Synth's distribution: consecutive voices swap sides and step in towards the centre, so any
    // number of them sounding at once is balanced left to right. The first and last voices sat in
    // the middle, which left a line played one note at a time there however far the knob was open.
    const size_t slot = index % MaxVoices;
    const double side = slot % 2 == 0 ? -1.0 : 1.0;
    const double depth = 1.0 - static_cast<double>(slot / 2) * (2.0 / MaxVoices);
    return side * depth;
}

double JuSynth08Device::rangeMultiplier(int range) const
{
    switch (range) {
    case 0:
        return 0.5; // 16'
    case 1:
        return 1.0; // 8'
    case 2:
        return 2.0; // 4'
    case 3:
        return 4.0; // 2'
    case 4:
        return 0.01; // Low Freq
    default:
        return 1.0;
    }
}

void JuSynth08Device::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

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

void JuSynth08Device::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pitchBend = value;
}

void JuSynth08Device::processMidiProgramChange(uint8_t program, uint8_t)
{
    applyPreset(program, false);
}

void JuSynth08Device::loadPreset(int index)
{
    applyPreset(index, true);
}

void JuSynth08Device::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        const auto & presets = JuSynth08Presets::presets();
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

        for (const auto & [key, value] : presets[static_cast<size_t>(index)].parameters) {
            if (auto p = parameter(key); p) {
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

void JuSynth08Device::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_soloHeldNotes.clear();
    for (auto && voice : m_voices) {
        if (voice.active) {
            voice.env1.release();
            voice.env2.release();
            voice.gate.release();
        }
        voice.gated = false;
    }
}

void JuSynth08Device::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (m_envelopesDirty || m_lastConfiguredSampleRate != context.sampleRate) {
        updateSampleRateDependencies();
    }

    const size_t frameCount = context.frameCount;
    if (context.buffer.size() < frameCount * 2) {
        return;
    }

    const double dt = 1.0 / context.sampleRate;
    const double lfoDelaySeconds = static_cast<double>(m_lfoDelay) * LfoMaxDelaySeconds;
    if (m_lfoBlock.size() < frameCount) {
        m_lfoBlock.resize(frameCount);
    }
    for (size_t frame = 0; frame < frameCount; frame++) {
        // The LFO runs whether or not anything is playing; the delay holds it off for half its time
        // after the first key and then fades it in over the other half.
        double lfoLevel = 1.0;
        if (lfoDelaySeconds > 0.0) {
            const double hold = lfoDelaySeconds * 0.5;
            lfoLevel = std::clamp((m_lfoDelayElapsed - hold) / (lfoDelaySeconds - hold), 0.0, 1.0);
        }
        m_lfoDelayElapsed += dt;
        m_lfoBlock[frame] = m_lfo.nextSample() * lfoLevel;
    }
    publishLfoLed(0, m_lfo.shapeValue());

    const bool anyActiveBefore = std::ranges::any_of(m_voices, [](const auto & v) { return v.active; });
    if (!anyActiveBefore && m_tailFrames == 0) {
        return;
    }

    const uint8_t oversampleFactor = clampOversampleFactor(context.oversampleFactor);
    const double oversampledRate = static_cast<double>(context.sampleRate) * oversampleFactor;
    const double dtOversampled = 1.0 / oversampledRate;

    const size_t highFrames = frameCount * oversampleFactor;
    const size_t neededBuffer = highFrames * 2;
    if (m_oversampledBuffer.size() < neededBuffer) {
        m_oversampledBuffer.resize(neededBuffer);
    }
    std::fill_n(m_oversampledBuffer.begin(), neededBuffer, 0.0f);
    float * const leftHigh = m_oversampledBuffer.data();
    float * const rightHigh = leftHigh + highFrames;

    // Pitch bend ratio
    const double pitchBendSemitones = (static_cast<double>(m_pitchBend) - 8192.0) / 8192.0 * m_pitchBendRange;
    const double pitchBendRatio = std::exp2(pitchBendSemitones / 12.0);

    const double portamentoTime = ParameterMapper::mapExponential(m_portamento, 0.01, 2.0);
    const double portamentoCoeff = m_portamento > 0.0f ? 1.0 - std::pow(0.001, 1.0 / (portamentoTime * context.sampleRate)) : 1.0;

    const double filterOctaves = std::log2(std::min(FilterHighestHz, oversampledRate * 0.45) / FilterLowestHz);
    const double invFilterRangeOctaves = 1.0 / std::log2(FilterHighestHz / FilterLowestHz);
    const double envSign = m_envPolarity ? -1.0 : 1.0;
    const auto vcfSlope = m_vcfSlope == VcfSlope::Slope12dB ? OtaLadderFilter::Slope::Slope12dB : OtaLadderFilter::Slope::Slope24dB;
    // Both are bipolar with their centre at half travel
    const double pitchEnvDepthSemitones = (static_cast<double>(m_pitchEnvDepth) * 2.0 - 1.0) * MaxPitchEnvSemitones;
    const double vco2CoarseRatio = std::exp2(static_cast<double>(m_vco2CoarseTune) / 12.0);
    const double vco2FineRatio = std::exp2((static_cast<double>(m_vco2FineTune) * 2.0 - 1.0) * MaxFineTuneCents / 1200.0);
    const double driftCents = static_cast<double>(m_oscillatorDrift) * MaxDriftCents;
    const double instabilityCents = static_cast<double>(m_oscillatorInstability) * MaxInstabilityCents;
    const double tolerance = static_cast<double>(m_voiceTolerance);
    const double pitchLfoSemitones = static_cast<double>(m_pitchLfoDepth * m_pitchLfoDepth) * MaxPitchLfoSemitones;
    const double vco1RangeMult = rangeMultiplier(static_cast<int>(m_vco1Range));
    const double vco2Mult = rangeMultiplier(static_cast<int>(m_vco2Range)) * vco2CoarseRatio * vco2FineRatio;
    const double crossModOctaves = static_cast<double>(m_crossMod * m_crossMod) * 4.0;
    const bool useNoise = m_noiseLevel > 0.0f;

    for (size_t slot = 0; slot < m_voices.size(); slot++) {
        auto & voice = m_voices[slot];
        if (!voice.active) {
            continue;
        }

        const double pan = 0.5 + 0.5 * voice.panPosition * static_cast<double>(m_panSpread);
        const double basePanL = std::cos(pan * (std::numbers::pi / 2.0));
        const double basePanR = std::sin(pan * (std::numbers::pi / 2.0));
        const double unisonDetuneRatio = voice.detuneCents != 0.0 ? std::exp2(voice.detuneCents / 1200.0) : 1.0;
        const double toleranceTuneCents = tolerance * MaxToleranceCents * AnalogDrift::tolerance(slot, ToleranceTune);
        const double toleranceCutoffOffset = tolerance * MaxToleranceCutoffOctaves * AnalogDrift::tolerance(slot, ToleranceCutoff) * invFilterRangeOctaves;
        const double filterVelOffset = static_cast<double>(m_filterVelocitySensitivity) * voice.velocity * 0.4;
        const double keyTrackOffset = static_cast<double>(m_keyTrack) * (static_cast<double>(voice.note) - 60.0) / 12.0 * invFilterRangeOctaves;
        const double velGainScale = m_velocitySensitivity > 0.0f ? (1.0 - static_cast<double>(m_velocitySensitivity) * (1.0 - voice.velocity)) : 1.0;

        voice.vcf.setSampleRate(oversampledRate);
        voice.vcf.setResonance(m_lpfResonance);
        voice.vcf.setSlope(vcfSlope);

        for (size_t frame = 0; frame < frameCount; frame++) {
            const double lfo = m_lfoBlock[frame];

            // Portamento pitch smoothing (linear in semitones = exponential in frequency)
            if (m_portamento > 0.0f && voice.glideNote != voice.targetNote) {
                voice.glideNote += (voice.targetNote - voice.glideNote) * portamentoCoeff;
                voice.frequency = 440.0 * std::exp2((voice.glideNote - 69.0) / 12.0);
            } else if (voice.glideNote != voice.targetNote) {
                voice.glideNote = voice.targetNote;
                voice.frequency = 440.0 * std::exp2((voice.glideNote - 69.0) / 12.0);
            }

            // Envelope advances
            const double env1 = voice.env1.nextSample();
            const double env2 = voice.env2.nextSample();
            const double gateVal = voice.gate.nextSample();

            if ((m_vcaMode == VcaMode::Gate && !voice.gate.isActive()) || (m_vcaMode == VcaMode::Env2 && voice.env2.isSilent())) {
                voice.active = false;
                break;
            }

            // Pitch modulation
            const double vibrato = pitchLfoSemitones > 0.0 ? std::exp2(lfo * pitchLfoSemitones / 12.0) : 1.0;
            const double driftOffsetCents = toleranceTuneCents + (driftCents > 0.0 ? driftCents * m_drifts[slot].next(context.sampleRate) : 0.0);
            const double analogRatio = driftOffsetCents != 0.0 ? std::exp2(driftOffsetCents / 1200.0) : 1.0;
            const double baseFreq = voice.frequency * pitchBendRatio * unisonDetuneRatio * analogRatio;

            double pitchModVco1 = vibrato;
            double pitchModVco2 = vibrato;
            if (instabilityCents > 0.0) {
                pitchModVco1 *= std::exp2(instabilityCents * m_vcoDrifts[slot][0].next(context.sampleRate) / 1200.0);
                pitchModVco2 *= std::exp2(instabilityCents * m_vcoDrifts[slot][1].next(context.sampleRate) / 1200.0);
            }

            if (pitchEnvDepthSemitones != 0.0) {
                const double pitchEnvSemitones = pitchEnvDepthSemitones * env1;
                const double pitchEnvRatio = std::exp2(pitchEnvSemitones / 12.0);
                if (m_pitchEnvTarget == PitchEnvTarget::Vco1 || m_pitchEnvTarget == PitchEnvTarget::Both) {
                    pitchModVco1 *= pitchEnvRatio;
                }
                if (m_pitchEnvTarget == PitchEnvTarget::Vco2 || m_pitchEnvTarget == PitchEnvTarget::Both) {
                    pitchModVco2 *= pitchEnvRatio;
                }
            }

            const double freqVco1 = std::clamp(baseFreq * vco1RangeMult * pitchModVco1, 1.0, oversampledRate * 0.45);
            const double freqVco2 = std::clamp(baseFreq * vco2Mult * pitchModVco2, 1.0, oversampledRate * 0.45);

            // PWM modulation calculation
            double currentPw = m_pulseWidth;
            if (m_pwmSource == PwmSource::Lfo) {
                currentPw += lfo * 0.45;
            } else if (m_pwmSource == PwmSource::Env1) {
                currentPw += (env1 - 0.5) * 0.9;
            }
            currentPw = std::clamp(currentPw, 0.05, 0.95);
            const double pwNorm = 0.5 / std::max(currentPw, 1.0 - currentPw);
            const double squareDc = 2.0 * currentPw - 1.0;

            // The VCF moves in knob travel: the envelope opens it from where the knob is, the LFO
            // swings it either way and full key follow tracks an octave per octave from middle C.
            const double vcfEnv = (m_vcfEnvSource == VcfEnvSource::Env2) ? env2 : env1;
            const double cutoff = std::clamp(static_cast<double>(m_lpfCutoff) + envSign * static_cast<double>(m_envMod) * vcfEnv + filterVelOffset + lfo * static_cast<double>(m_filterLfoDepth) * MaxFilterLfoSweep + keyTrackOffset + toleranceCutoffOffset, 0.0, 1.0);
            voice.vcf.setCutoff(FilterLowestHz * std::exp2(cutoff * filterOctaves));

            // VCA Stage
            double vcaGain = (m_vcaMode == VcaMode::Gate) ? gateVal : env2;
            vcaGain *= velGainScale;
            if (m_vcaLfoDepth > 0.0f) {
                const double tremolo = 1.0 + lfo * m_vcaLfoDepth * 0.5;
                vcaGain *= std::max(0.0, tremolo);
            }

            // Stereo Panning
            const double panL = basePanL * vcaGain;
            const double panR = basePanR * vcaGain;
            const double phaseIncVco2 = freqVco2 * dtOversampled;
            const size_t highBase = frame * oversampleFactor;

            // Oversampled synthesis of VCOs and VCF
            for (uint8_t os = 0; os < oversampleFactor; os++) {
                // Cross-Mod FM (Jupiter-8): VCO-2 output exponentially modulates VCO-1 frequency
                const double instFreqVco1 = m_crossMod > 0.0f
                  ? std::clamp(freqVco1 * std::exp2(voice.lastVco2 * crossModOctaves), 1.0, oversampledRate * 0.48)
                  : freqVco1;
                const double phaseIncVco1 = instFreqVco1 * dtOversampled;
                voice.phaseVco1 += phaseIncVco1;
                const bool vco1Wrapped = voice.phaseVco1 >= 1.0;
                if (vco1Wrapped) {
                    voice.phaseVco1 -= std::floor(voice.phaseVco1);
                }

                // VCO-1 synthesis
                double vco1Instant = 0.0;
                switch (m_vco1Waveform) {
                case Vco1Waveform::Saw:
                    vco1Instant = (2.0 * voice.phaseVco1 - 1.0) - polyBlep(voice.phaseVco1, phaseIncVco1);
                    break;
                case Vco1Waveform::Square: {
                    double t2 = voice.phaseVco1 + 1.0 - currentPw;
                    if (t2 >= 1.0) {
                        t2 -= 1.0;
                    }
                    vco1Instant = ((voice.phaseVco1 < currentPw ? 1.0 : -1.0)
                                   + polyBlep(voice.phaseVco1, phaseIncVco1)
                                   - polyBlep(t2, phaseIncVco1)
                                   - squareDc)
                      * pwNorm;
                    break;
                }
                case Vco1Waveform::Triangle: {
                    double tHalf = voice.phaseVco1 + 0.5;
                    if (tHalf >= 1.0) {
                        tHalf -= 1.0;
                    }
                    vco1Instant = 2.0 * std::abs(2.0 * voice.phaseVco1 - 1.0) - 1.0
                      - 8.0 * phaseIncVco1 * polyBlamp(voice.phaseVco1, phaseIncVco1)
                      + 8.0 * phaseIncVco1 * polyBlamp(tHalf, phaseIncVco1);
                    break;
                }
                case Vco1Waveform::Sine:
                    vco1Instant = std::sin(voice.phaseVco1 * TwoPi);
                    break;
                }

                bool didSyncReset = false;
                double syncBlepCurrent = 0.0;
                if (m_sync && vco1Wrapped && phaseIncVco1 > 0.0) {
                    const double frac = std::clamp(voice.phaseVco1 / phaseIncVco1, 0.0, 1.0);
                    if (m_vco2Waveform != Vco2Waveform::Noise) {
                        const double oldPhase = std::fmod(voice.phaseVco2 + (1.0 - frac) * phaseIncVco2, 1.0);
                        const double oldVal = vco2SyncSample(m_vco2Waveform, oldPhase, currentPw);
                        const double newVal = vco2SyncSample(m_vco2Waveform, 0.0, currentPw);
                        const double step = newVal - oldVal;
                        if (voice.hasPrevVco2) {
                            voice.prevVco2 += (step * 0.5) * frac * frac;
                        }
                        syncBlepCurrent = -(step * 0.5) * (1.0 - frac) * (1.0 - frac);
                        didSyncReset = true;
                    }
                    voice.phaseVco2 = frac * phaseIncVco2;
                    if (voice.phaseVco2 >= 1.0) {
                        voice.phaseVco2 -= std::floor(voice.phaseVco2);
                    }
                } else {
                    voice.phaseVco2 += phaseIncVco2;
                    if (voice.phaseVco2 >= 1.0) {
                        voice.phaseVco2 -= std::floor(voice.phaseVco2);
                    }
                }

                // VCO-2 synthesis
                double vco2Instant = 0.0;
                switch (m_vco2Waveform) {
                case Vco2Waveform::Saw:
                    vco2Instant = (2.0 * voice.phaseVco2 - 1.0) + (didSyncReset ? syncBlepCurrent : -polyBlep(voice.phaseVco2, phaseIncVco2));
                    break;
                case Vco2Waveform::Square: {
                    double t2 = voice.phaseVco2 + 1.0 - currentPw;
                    if (t2 >= 1.0) {
                        t2 -= 1.0;
                    }
                    const double rawSq = ((voice.phaseVco2 < currentPw ? 1.0 : -1.0)
                                          - polyBlep(t2, phaseIncVco2)
                                          - squareDc)
                      * pwNorm;
                    vco2Instant = rawSq + (didSyncReset ? syncBlepCurrent : polyBlep(voice.phaseVco2, phaseIncVco2) * pwNorm);
                    break;
                }
                case Vco2Waveform::Triangle: {
                    double tHalf = voice.phaseVco2 + 0.5;
                    if (tHalf >= 1.0) {
                        tHalf -= 1.0;
                    }
                    vco2Instant = 2.0 * std::abs(2.0 * voice.phaseVco2 - 1.0) - 1.0
                      + (didSyncReset ? syncBlepCurrent : -8.0 * phaseIncVco2 * polyBlamp(voice.phaseVco2, phaseIncVco2))
                      + 8.0 * phaseIncVco2 * polyBlamp(tHalf, phaseIncVco2);
                    break;
                }
                case Vco2Waveform::Noise: {
                    voice.noiseState = voice.noiseState * 1664525u + 1013904223u;
                    vco2Instant = static_cast<double>(static_cast<int32_t>(voice.noiseState)) / 2147483648.0;
                    break;
                }
                }

                double vco2Out = vco2Instant;
                if (m_sync) {
                    vco2Out = voice.hasPrevVco2 ? voice.prevVco2 : vco2Instant;
                    voice.prevVco2 = vco2Instant;
                    voice.hasPrevVco2 = true;
                } else {
                    voice.hasPrevVco2 = false;
                }
                voice.lastVco2 = vco2Out;

                // Dedicated White Noise generator
                double noise = 0.0;
                if (useNoise) {
                    voice.noiseState = voice.noiseState * 1664525u + 1013904223u;
                    noise = static_cast<double>(static_cast<int32_t>(voice.noiseState)) / 2147483648.0;
                }

                // Oscillator Mixer
                const double oscMix = vco1Instant * m_vco1Level + vco2Out * m_vco2Level + noise * m_noiseLevel;

                const double afterVcf = voice.vcf.process(oscMix * FilterInputLevel) * FilterMakeupGain;
                leftHigh[highBase + os] += static_cast<float>(afterVcf * panL);
                rightHigh[highBase + os] += static_cast<float>(afterVcf * panR);
            }
        }
    }

    // Setup delay buffer size if needed
    const size_t maxDelayFrames = std::max<size_t>(4, static_cast<size_t>(context.sampleRate * 1.2));
    if (m_delayBufferL.size() != maxDelayFrames) {
        m_delayBufferL.assign(maxDelayFrames, 0.0f);
        m_delayBufferR.assign(maxDelayFrames, 0.0f);
        m_delayWritePos = 0;
        m_delayTimeInitialized = false;
    }

    const double delaySeconds = DelayMinSeconds + static_cast<double>(m_delayTime) * (DelayMaxSeconds - DelayMinSeconds);
    const double maxSafeDelay = static_cast<double>(maxDelayFrames - 2);
    const double targetDelayFrames = std::clamp(delaySeconds * context.sampleRate, 1.0, maxSafeDelay);
    if (!m_delayTimeInitialized) {
        m_smoothedDelayFrames = targetDelayFrames;
        m_delayTimeInitialized = true;
    }
    const double delaySmoothCoeff = 1.0 - std::exp(-1.0 / (0.02 * context.sampleRate));
    for (auto && delayLpf : m_delayLpfs) {
        delayLpf.calculate(5500.0, context.sampleRate);
    }
    const float delayFb = std::clamp(m_delayFeedback, 0.0f, 0.95f);
    const float delayMix = std::clamp(m_delayLevel, 0.0f, 1.0f);
    const bool delayActive = delayMix > 0.0f;
    if (!delayActive && m_delayWasActive) {
        std::fill(m_delayBufferL.begin(), m_delayBufferL.end(), 0.0f);
        std::fill(m_delayBufferR.begin(), m_delayBufferR.end(), 0.0f);
        for (auto && delayLpf : m_delayLpfs) {
            delayLpf.reset();
        }
        m_delayWritePos = 0;
    }
    m_delayWasActive = delayActive;

    const double gain = (1.0 / MaxVoices) * static_cast<double>(linearGainInternal());
    const double masterPanAngle = static_cast<double>(panInternal()) * std::numbers::pi * 0.5;
    const double masterPanL = std::cos(masterPanAngle) * std::numbers::sqrt2;
    const double masterPanR = std::sin(masterPanAngle) * std::numbers::sqrt2;

    const double maxHpfHz = std::min(FilterHighestHz, static_cast<double>(context.sampleRate) * 0.49);
    const double hpfHz = FilterLowestHz * std::exp2(static_cast<double>(m_hpfCutoff) * std::log2(maxHpfHz / FilterLowestHz));
    const double hpfWeight = std::clamp((static_cast<double>(m_hpfCutoff) - CascadedSvf::BypassThresholdHighPass) / CascadedSvf::BypassBlendWidth, 0.0, 1.0);
    for (auto && hpf : m_hpfs) {
        hpf.calculate(hpfHz, context.sampleRate);
    }

    constexpr size_t ChunkSize { 64 };
    std::array<float, ChunkSize> decimatedL {};
    std::array<float, ChunkSize> decimatedR {};
    for (size_t chunkStart = 0; chunkStart < frameCount; chunkStart += ChunkSize) {
        const size_t chunkFrames = std::min(ChunkSize, frameCount - chunkStart);
        m_decimators[0].processBlock(leftHigh + chunkStart * oversampleFactor, decimatedL.data(), chunkFrames, oversampleFactor);
        m_decimators[1].processBlock(rightHigh + chunkStart * oversampleFactor, decimatedR.data(), chunkFrames, oversampleFactor);

        for (size_t j = 0; j < chunkFrames; j++) {
            const size_t frame = chunkStart + j;
            const double dryLeft = static_cast<double>(decimatedL[j]);
            const double dryRight = static_cast<double>(decimatedR[j]);

            // High-pass filter at output rate with FilterKnob curve and smooth bypass blend
            m_hpfs[0].process(dryLeft);
            m_hpfs[1].process(dryRight);
            const double filteredLeft = dryLeft + (m_hpfs[0].highPass() - dryLeft) * hpfWeight;
            const double filteredRight = dryRight + (m_hpfs[1].highPass() - dryRight) * hpfWeight;

            double mixedLeft = filteredLeft;
            double mixedRight = filteredRight;
            if (delayActive) {
                m_smoothedDelayFrames += (targetDelayFrames - m_smoothedDelayFrames) * delaySmoothCoeff;
                const double delayFramesL = std::clamp(m_smoothedDelayFrames, 1.0, maxSafeDelay);
                const double delayFramesR = std::clamp(m_smoothedDelayFrames * 1.15, 1.0, maxSafeDelay);

                const auto readDelay = [this, maxDelayFrames](const std::vector<float> & buf, double d) {
                    const size_t i0 = static_cast<size_t>(d);
                    const double frac = d - static_cast<double>(i0);
                    const size_t pos0 = (m_delayWritePos + maxDelayFrames - i0) % maxDelayFrames;
                    const size_t pos1 = (m_delayWritePos + maxDelayFrames - (i0 + 1)) % maxDelayFrames;
                    const double s0 = static_cast<double>(buf[pos0]);
                    const double s1 = static_cast<double>(buf[pos1]);
                    return s0 + (s1 - s0) * frac;
                };

                const double delayedSampleL = readDelay(m_delayBufferL, delayFramesL);
                const double delayedSampleR = readDelay(m_delayBufferR, delayFramesR);

                m_delayLpfs[0].process(filteredLeft + delayedSampleR * delayFb);
                m_delayLpfs[1].process(filteredRight + delayedSampleL * delayFb);
                m_delayBufferL[m_delayWritePos] = static_cast<float>(Utils::Dsp::fastTanh(m_delayLpfs[0].lowPass()));
                m_delayBufferR[m_delayWritePos] = static_cast<float>(Utils::Dsp::fastTanh(m_delayLpfs[1].lowPass()));
                m_delayWritePos = (m_delayWritePos + 1) % maxDelayFrames;

                mixedLeft = filteredLeft * (1.0 - delayMix * 0.5) + delayedSampleL * delayMix;
                mixedRight = filteredRight * (1.0 - delayMix * 0.5) + delayedSampleR * delayMix;
            } else {
                m_smoothedDelayFrames = targetDelayFrames;
            }

            // DC blocking and output
            context.buffer[frame * 2] += static_cast<double>(m_dcBlockers[0].process(mixedLeft)) * gain * masterPanL;
            context.buffer[frame * 2 + 1] += static_cast<double>(m_dcBlockers[1].process(mixedRight)) * gain * masterPanR;
        }
    }

    // Active voice tracking for idle management
    bool anyActive = false;
    for (const auto & v : m_voices) {
        if (v.active) {
            anyActive = true;
            break;
        }
    }
    // Replenish only while a voice sounds. Testing the delay level here kept the synth busy forever
    // whenever its delay was on; a longer echo tail is still rendered, since the engine keeps any
    // device running for as long as its output is audible.
    if (anyActive) {
        m_tailFrames = static_cast<size_t>(context.sampleRate * (delayActive ? 2.0 : 0.1));
    } else if (m_tailFrames > 0) {
        m_tailFrames = (m_tailFrames > frameCount) ? (m_tailFrames - frameCount) : 0;
    }
}

bool JuSynth08Device::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_tailFrames > 0 || std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; });
}

void JuSynth08Device::advanceIdle(const AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (m_envelopesDirty || m_lastConfiguredSampleRate != context.sampleRate) {
        updateSampleRateDependencies();
    }
    m_lfoDelayElapsed += static_cast<double>(context.frameCount) / context.sampleRate;
    m_lfo.advance(context.frameCount);
    publishLfoLed(0, m_lfo.shapeValue());
}

void JuSynth08Device::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void JuSynth08Device::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (size_t i = 0; i < m_voices.size(); i++) {
        m_voices[i].reset();
        m_voices[i].noiseState = static_cast<uint32_t>(0x9E3779B9u * (i + 1));
    }
    initializeDrift();
    m_soloHeldNotes.clear();
    m_noteCounter = 0;
    m_nextVoice = 0;
    m_lfo.reset();
    m_lfoDelayElapsed = 0.0;
    for (auto && dcBlocker : m_dcBlockers) {
        dcBlocker.reset();
    }
    for (auto && decimator : m_decimators) {
        decimator.reset();
    }
    for (auto && hpf : m_hpfs) {
        hpf.reset();
    }
    for (auto && delayLpf : m_delayLpfs) {
        delayLpf.reset();
    }
    std::fill(m_delayBufferL.begin(), m_delayBufferL.end(), 0.0f);
    std::fill(m_delayBufferR.begin(), m_delayBufferR.end(), 0.0f);
    m_delayWritePos = 0;
    m_smoothedDelayFrames = 0.0;
    m_delayTimeInitialized = false;
    m_delayWasActive = false;
    m_tailFrames = 0;
    m_envelopesDirty = true;
}

void JuSynth08Device::syncParameters()
{
    Device::syncParameters();
    const auto read = [this](const QString & key) {
        if (const auto p = parameter(key.toStdString()); p) {
            return p->get().value();
        }
        return 0.0f;
    };
    const auto index = [this](const QString & key) {
        const auto p = parameter(key.toStdString());
        return p ? static_cast<int>(p->get().xmlValue()) : 0;
    };

    m_lfoRate = read(C::xmlKeyLfoRate());
    m_lfoDelay = read(C::xmlKeyLfoDelay());
    m_lfoWaveform = index(C::xmlKeyWaveform());

    m_vco1Range = static_cast<Vco1Range>(std::clamp(index(C::xmlKeyVco1Range()), 0, 3));
    m_vco1Waveform = static_cast<Vco1Waveform>(std::clamp(index(C::xmlKeyVco1Waveform()), 0, 3));
    m_crossMod = read(C::xmlKeyCrossMod());
    m_vco1Level = read(C::xmlKeyVco1Level());

    m_vco2Range = static_cast<Vco2Range>(std::clamp(index(C::xmlKeyVco2Range()), 0, 4));
    m_vco2Waveform = static_cast<Vco2Waveform>(std::clamp(index(C::xmlKeyVco2Waveform()), 0, 3));
    m_vco2CoarseTune = std::clamp(index(C::xmlKeyVco2CoarseTune()), -24, 24);
    m_vco2FineTune = read(C::xmlKeyVco2FineTune());
    m_sync = read(C::xmlKeyVco2Sync()) >= 0.5f;
    m_vco2Level = read(C::xmlKeyVco2Level());

    m_pitchLfoDepth = read(C::xmlKeyPitchLfoDepth());
    m_pitchEnvDepth = read(C::xmlKeyPitchEnvDepth());
    m_pitchEnvTarget = static_cast<PitchEnvTarget>(std::clamp(index(C::xmlKeyPitchEnvTarget()), 0, 2));
    m_pulseWidth = read(C::xmlKeyPulseWidth());
    m_pwmSource = static_cast<PwmSource>(std::clamp(index(C::xmlKeyPwmSource()), 0, 2));

    m_noiseLevel = read(C::xmlKeyNoiseLevel());
    m_hpfCutoff = read(C::xmlKeyHpfCutoff());

    m_vcfSlope = static_cast<VcfSlope>(std::clamp(index(C::xmlKeyVcfSlope()), 0, 1));
    m_lpfCutoff = read(C::xmlKeyLpfCutoff());
    m_lpfResonance = read(C::xmlKeyLpfResonance());
    m_envMod = read(C::xmlKeyEnvMod());
    m_envPolarity = read(C::xmlKeyEnvPolarity()) >= 0.5f;
    m_vcfEnvSource = static_cast<VcfEnvSource>(std::clamp(index(C::xmlKeyVcfEnvSource()), 0, 1));
    m_filterVelocitySensitivity = read(C::xmlKeyModVelocitySensitivity());
    m_filterLfoDepth = read(C::xmlKeyFilterLfoDepth());
    m_keyTrack = read(C::xmlKeyKeyTrack());

    m_vcaMode = static_cast<VcaMode>(std::clamp(index(C::xmlKeyVcaMode()), 0, 1));
    m_velocitySensitivity = read(C::xmlKeyVelocitySensitivity());
    m_vcaLfoDepth = read(C::xmlKeyVcaLfoDepth());

    m_env1Attack = read(C::xmlKeyEnv1Attack());
    m_env1Decay = read(C::xmlKeyEnv1Decay());
    m_env1Sustain = read(C::xmlKeyEnv1Sustain());
    m_env1Release = read(C::xmlKeyEnv1Release());
    m_env1KeyFollow = read(C::xmlKeyEnv1KeyFollow()) >= 0.5f;

    m_env2Attack = read(C::xmlKeyEnv2Attack());
    m_env2Decay = read(C::xmlKeyEnv2Decay());
    m_env2Sustain = read(C::xmlKeyEnv2Sustain());
    m_env2Release = read(C::xmlKeyEnv2Release());
    m_env2KeyFollow = read(C::xmlKeyEnv2KeyFollow()) >= 0.5f;
    m_envLink = read(C::xmlKeyEnvLink()) >= 0.5f;

    m_delayTime = read(C::xmlKeyDelayTime());
    m_delayFeedback = read(C::xmlKeyDelayFeedback());
    m_delayLevel = read(C::xmlKeyDelayLevel());

    m_voiceMode = static_cast<VoiceMode>(std::clamp(index(C::xmlKeyVoiceMode()), 0, 2));
    m_unisonDetune = read(C::xmlKeyUnisonDetune());
    m_portamento = read(C::xmlKeyPortamento());
    m_pitchBendRange = index(C::xmlKeyPitchBendRange());
    m_panSpread = read(C::xmlKeyPanSpread());
    m_oscillatorDrift = read(C::xmlKeyOscillatorDrift());
    m_oscillatorInstability = read(C::xmlKeyOscillatorInstability());
    m_voiceTolerance = read(C::xmlKeyVoiceTolerance());
    m_envelopesDirty = true;
}

void JuSynth08Device::applyVoiceEnvelopes(Voice & voice)
{
    if (sampleRate() <= 0.0) {
        return;
    }
    // Key follow shortens the envelopes up the keyboard and stretches them down it
    const double keyScale = (m_env1KeyFollow || m_env2KeyFollow)
      ? std::exp2(-(static_cast<double>(voice.note) - 60.0) / 12.0 * EnvKeyFollowOctavesPerOctave)
      : 1.0;
    const double env2Scale = m_env2KeyFollow ? keyScale : 1.0;
    const double env1Scale = m_envLink ? env2Scale : (m_env1KeyFollow ? keyScale : 1.0);

    voice.env1.setCurve(EnvelopeCurve);
    voice.env1.setAttackCurve(EnvelopeAttackCurve);
    if (m_envLink) {
        voice.env1.setAttackTime(ParameterMapper::mapExponential(m_env2Attack, 0.001, 3.0) * env2Scale);
        voice.env1.setDecayTime(ParameterMapper::mapExponential(m_env2Decay, 0.002, 12.0) * env2Scale);
        voice.env1.setSustainLevel(m_env2Sustain);
        voice.env1.setReleaseTime(ParameterMapper::mapExponential(m_env2Release, 0.002, 12.0) * env2Scale);
    } else {
        voice.env1.setAttackTime(ParameterMapper::mapExponential(m_env1Attack, 0.001, 3.0) * env1Scale);
        voice.env1.setDecayTime(ParameterMapper::mapExponential(m_env1Decay, 0.002, 12.0) * env1Scale);
        voice.env1.setSustainLevel(m_env1Sustain);
        voice.env1.setReleaseTime(ParameterMapper::mapExponential(m_env1Release, 0.002, 12.0) * env1Scale);
    }
    voice.env1.setSampleRate(sampleRate());

    voice.env2.setCurve(EnvelopeCurve);
    voice.env2.setAttackCurve(EnvelopeAttackCurve);
    voice.env2.setAttackTime(ParameterMapper::mapExponential(m_env2Attack, 0.001, 3.0) * env2Scale);
    voice.env2.setDecayTime(ParameterMapper::mapExponential(m_env2Decay, 0.002, 12.0) * env2Scale);
    voice.env2.setSustainLevel(m_env2Sustain);
    voice.env2.setReleaseTime(ParameterMapper::mapExponential(m_env2Release, 0.002, 12.0) * env2Scale);
    voice.env2.setSampleRate(sampleRate());

    voice.gate.setSampleRate(sampleRate());
}

void JuSynth08Device::updateSampleRateDependencies()
{
    if (sampleRate() <= 0.0) {
        return;
    }
    m_lfo.setSampleRate(sampleRate());
    const double lfoFreq { 0.1 * std::pow(300.0, static_cast<double>(m_lfoRate)) };
    m_lfo.setFrequency(lfoFreq);
    m_lfo.setWaveform(lfoWaveformFromIndex(m_lfoWaveform));

    for (auto && voice : m_voices) {
        applyVoiceEnvelopes(voice);
    }
    m_lastConfiguredSampleRate = static_cast<uint32_t>(sampleRate());
    m_envelopesDirty = false;
}

// Getters & Setters
float JuSynth08Device::lfoRate() const
{
    return shownParameterValue(C::xmlKeyLfoRate(), m_lfoRate);
}

void JuSynth08Device::setLfoRate(float rate)
{
    setContinuousParameterValue(C::xmlKeyLfoRate().toStdString(), rate);
}

float JuSynth08Device::lfoDelay() const
{
    return shownParameterValue(C::xmlKeyLfoDelay(), m_lfoDelay);
}

void JuSynth08Device::setLfoDelay(float delay)
{
    setContinuousParameterValue(C::xmlKeyLfoDelay().toStdString(), delay);
}

int JuSynth08Device::lfoWaveform() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyWaveform(), static_cast<float>(m_lfoWaveform)));
}

void JuSynth08Device::setLfoWaveform(int waveform)
{
    setDiscreteParameterValue(C::xmlKeyWaveform().toStdString(), waveform);
}

float JuSynth08Device::pitchLfoDepth() const
{
    return shownParameterValue(C::xmlKeyPitchLfoDepth(), m_pitchLfoDepth);
}

void JuSynth08Device::setPitchLfoDepth(float depth)
{
    setContinuousParameterValue(C::xmlKeyPitchLfoDepth().toStdString(), depth);
}

float JuSynth08Device::pitchEnvDepth() const
{
    return shownParameterValue(C::xmlKeyPitchEnvDepth(), m_pitchEnvDepth);
}

void JuSynth08Device::setPitchEnvDepth(float depth)
{
    setContinuousParameterValue(C::xmlKeyPitchEnvDepth().toStdString(), depth);
}

int JuSynth08Device::pitchEnvTarget() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyPitchEnvTarget(), static_cast<float>(m_pitchEnvTarget)));
}

void JuSynth08Device::setPitchEnvTarget(int target)
{
    setDiscreteParameterValue(C::xmlKeyPitchEnvTarget().toStdString(), target);
}

float JuSynth08Device::pulseWidth() const
{
    return shownParameterValue(C::xmlKeyPulseWidth(), m_pulseWidth);
}

void JuSynth08Device::setPulseWidth(float width)
{
    setContinuousParameterValue(C::xmlKeyPulseWidth().toStdString(), width);
}

int JuSynth08Device::pwmSource() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyPwmSource(), static_cast<float>(m_pwmSource)));
}

void JuSynth08Device::setPwmSource(int source)
{
    setDiscreteParameterValue(C::xmlKeyPwmSource().toStdString(), source);
}

float JuSynth08Device::crossMod() const
{
    return shownParameterValue(C::xmlKeyCrossMod(), m_crossMod);
}

void JuSynth08Device::setCrossMod(float amount)
{
    setContinuousParameterValue(C::xmlKeyCrossMod().toStdString(), amount);
}

int JuSynth08Device::vco1Waveform() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVco1Waveform(), static_cast<float>(m_vco1Waveform)));
}

void JuSynth08Device::setVco1Waveform(int waveform)
{
    setDiscreteParameterValue(C::xmlKeyVco1Waveform().toStdString(), waveform);
}

int JuSynth08Device::vco1Range() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVco1Range(), static_cast<float>(m_vco1Range)));
}

void JuSynth08Device::setVco1Range(int range)
{
    setDiscreteParameterValue(C::xmlKeyVco1Range().toStdString(), range);
}

float JuSynth08Device::vco1Level() const
{
    return shownParameterValue(C::xmlKeyVco1Level(), m_vco1Level);
}

void JuSynth08Device::setVco1Level(float level)
{
    setContinuousParameterValue(C::xmlKeyVco1Level().toStdString(), level);
}

int JuSynth08Device::vco2Waveform() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVco2Waveform(), static_cast<float>(m_vco2Waveform)));
}

void JuSynth08Device::setVco2Waveform(int waveform)
{
    setDiscreteParameterValue(C::xmlKeyVco2Waveform().toStdString(), waveform);
}

int JuSynth08Device::vco2Range() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVco2Range(), static_cast<float>(m_vco2Range)));
}

void JuSynth08Device::setVco2Range(int range)
{
    setDiscreteParameterValue(C::xmlKeyVco2Range().toStdString(), range);
}

int JuSynth08Device::vco2CoarseTune() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVco2CoarseTune(), static_cast<float>(m_vco2CoarseTune)));
}

void JuSynth08Device::setVco2CoarseTune(int semitones)
{
    setDiscreteParameterValue(C::xmlKeyVco2CoarseTune().toStdString(), semitones);
}

float JuSynth08Device::vco2FineTune() const
{
    return shownParameterValue(C::xmlKeyVco2FineTune(), m_vco2FineTune);
}

void JuSynth08Device::setVco2FineTune(float tune)
{
    setContinuousParameterValue(C::xmlKeyVco2FineTune().toStdString(), tune);
}

bool JuSynth08Device::sync() const
{
    return shownParameterValue(C::xmlKeyVco2Sync(), m_sync ? 1.0f : 0.0f) >= 0.5f;
}

void JuSynth08Device::setSync(bool enable)
{
    setContinuousParameterValue(C::xmlKeyVco2Sync().toStdString(), enable ? 1.0f : 0.0f);
}

float JuSynth08Device::vco2Level() const
{
    return shownParameterValue(C::xmlKeyVco2Level(), m_vco2Level);
}

void JuSynth08Device::setVco2Level(float level)
{
    setContinuousParameterValue(C::xmlKeyVco2Level().toStdString(), level);
}

float JuSynth08Device::noiseLevel() const
{
    return shownParameterValue(C::xmlKeyNoiseLevel(), m_noiseLevel);
}

void JuSynth08Device::setNoiseLevel(float level)
{
    setContinuousParameterValue(C::xmlKeyNoiseLevel().toStdString(), level);
}

float JuSynth08Device::hpfCutoff() const
{
    return shownParameterValue(C::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void JuSynth08Device::setHpfCutoff(float cutoff)
{
    setContinuousParameterValue(C::xmlKeyHpfCutoff().toStdString(), cutoff);
}

int JuSynth08Device::vcfSlope() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVcfSlope(), static_cast<float>(m_vcfSlope)));
}

void JuSynth08Device::setVcfSlope(int slope)
{
    setDiscreteParameterValue(C::xmlKeyVcfSlope().toStdString(), slope);
}

float JuSynth08Device::lpfCutoff() const
{
    return shownParameterValue(C::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void JuSynth08Device::setLpfCutoff(float cutoff)
{
    setContinuousParameterValue(C::xmlKeyLpfCutoff().toStdString(), cutoff);
}

float JuSynth08Device::lpfResonance() const
{
    return shownParameterValue(C::xmlKeyLpfResonance(), m_lpfResonance);
}

void JuSynth08Device::setLpfResonance(float resonance)
{
    setContinuousParameterValue(C::xmlKeyLpfResonance().toStdString(), resonance);
}

float JuSynth08Device::envMod() const
{
    return shownParameterValue(C::xmlKeyEnvMod(), m_envMod);
}

void JuSynth08Device::setEnvMod(float mod)
{
    setContinuousParameterValue(C::xmlKeyEnvMod().toStdString(), mod);
}

int JuSynth08Device::vcfEnvSource() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVcfEnvSource(), static_cast<float>(m_vcfEnvSource)));
}

void JuSynth08Device::setVcfEnvSource(int source)
{
    setDiscreteParameterValue(C::xmlKeyVcfEnvSource().toStdString(), source);
}

float JuSynth08Device::filterVelocitySensitivity() const
{
    return shownParameterValue(C::xmlKeyModVelocitySensitivity(), m_filterVelocitySensitivity);
}

void JuSynth08Device::setFilterVelocitySensitivity(float sens)
{
    setContinuousParameterValue(C::xmlKeyModVelocitySensitivity().toStdString(), sens);
}

bool JuSynth08Device::envPolarity() const
{
    return shownParameterValue(C::xmlKeyEnvPolarity(), m_envPolarity ? 1.0f : 0.0f) >= 0.5f;
}

void JuSynth08Device::setEnvPolarity(bool positive)
{
    setContinuousParameterValue(C::xmlKeyEnvPolarity().toStdString(), positive ? 1.0f : 0.0f);
}

float JuSynth08Device::filterLfoDepth() const
{
    return shownParameterValue(C::xmlKeyFilterLfoDepth(), m_filterLfoDepth);
}

void JuSynth08Device::setFilterLfoDepth(float depth)
{
    setContinuousParameterValue(C::xmlKeyFilterLfoDepth().toStdString(), depth);
}

float JuSynth08Device::keyTrack() const
{
    return shownParameterValue(C::xmlKeyKeyTrack(), m_keyTrack);
}

void JuSynth08Device::setKeyTrack(float track)
{
    setContinuousParameterValue(C::xmlKeyKeyTrack().toStdString(), track);
}

int JuSynth08Device::vcaMode() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVcaMode(), static_cast<float>(m_vcaMode)));
}

void JuSynth08Device::setVcaMode(int mode)
{
    setDiscreteParameterValue(C::xmlKeyVcaMode().toStdString(), mode);
}

float JuSynth08Device::velocitySensitivity() const
{
    return shownParameterValue(C::xmlKeyVelocitySensitivity(), m_velocitySensitivity);
}

void JuSynth08Device::setVelocitySensitivity(float sens)
{
    setContinuousParameterValue(C::xmlKeyVelocitySensitivity().toStdString(), sens);
}

float JuSynth08Device::vcaLfoDepth() const
{
    return shownParameterValue(C::xmlKeyVcaLfoDepth(), m_vcaLfoDepth);
}

void JuSynth08Device::setVcaLfoDepth(float depth)
{
    setContinuousParameterValue(C::xmlKeyVcaLfoDepth().toStdString(), depth);
}

float JuSynth08Device::env1Attack() const
{
    return shownParameterValue(C::xmlKeyEnv1Attack(), m_env1Attack);
}

void JuSynth08Device::setEnv1Attack(float val)
{
    setContinuousParameterValue(C::xmlKeyEnv1Attack().toStdString(), val);
}

float JuSynth08Device::env1Decay() const
{
    return shownParameterValue(C::xmlKeyEnv1Decay(), m_env1Decay);
}

void JuSynth08Device::setEnv1Decay(float val)
{
    setContinuousParameterValue(C::xmlKeyEnv1Decay().toStdString(), val);
}

float JuSynth08Device::env1Sustain() const
{
    return shownParameterValue(C::xmlKeyEnv1Sustain(), m_env1Sustain);
}

void JuSynth08Device::setEnv1Sustain(float val)
{
    setContinuousParameterValue(C::xmlKeyEnv1Sustain().toStdString(), val);
}

float JuSynth08Device::env1Release() const
{
    return shownParameterValue(C::xmlKeyEnv1Release(), m_env1Release);
}

void JuSynth08Device::setEnv1Release(float val)
{
    setContinuousParameterValue(C::xmlKeyEnv1Release().toStdString(), val);
}

bool JuSynth08Device::env1KeyFollow() const
{
    return shownParameterValue(C::xmlKeyEnv1KeyFollow(), m_env1KeyFollow ? 1.0f : 0.0f) >= 0.5f;
}

void JuSynth08Device::setEnv1KeyFollow(bool val)
{
    setContinuousParameterValue(C::xmlKeyEnv1KeyFollow().toStdString(), val ? 1.0f : 0.0f);
}

float JuSynth08Device::env2Attack() const
{
    return shownParameterValue(C::xmlKeyEnv2Attack(), m_env2Attack);
}

void JuSynth08Device::setEnv2Attack(float val)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(C::xmlKeyEnv2Attack().toStdString()) }; p) {
            p->get().setValue(val);
            if (m_envLink) {
                if (const auto paired { parameter(C::xmlKeyEnv1Attack().toStdString()) }; paired) {
                    paired->get().setValue(val);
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

float JuSynth08Device::env2Decay() const
{
    return shownParameterValue(C::xmlKeyEnv2Decay(), m_env2Decay);
}

void JuSynth08Device::setEnv2Decay(float val)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(C::xmlKeyEnv2Decay().toStdString()) }; p) {
            p->get().setValue(val);
            if (m_envLink) {
                if (const auto paired { parameter(C::xmlKeyEnv1Decay().toStdString()) }; paired) {
                    paired->get().setValue(val);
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

float JuSynth08Device::env2Sustain() const
{
    return shownParameterValue(C::xmlKeyEnv2Sustain(), m_env2Sustain);
}

void JuSynth08Device::setEnv2Sustain(float val)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(C::xmlKeyEnv2Sustain().toStdString()) }; p) {
            p->get().setValue(val);
            if (m_envLink) {
                if (const auto paired { parameter(C::xmlKeyEnv1Sustain().toStdString()) }; paired) {
                    paired->get().setValue(val);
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

float JuSynth08Device::env2Release() const
{
    return shownParameterValue(C::xmlKeyEnv2Release(), m_env2Release);
}

void JuSynth08Device::setEnv2Release(float val)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(C::xmlKeyEnv2Release().toStdString()) }; p) {
            p->get().setValue(val);
            if (m_envLink) {
                if (const auto paired { parameter(C::xmlKeyEnv1Release().toStdString()) }; paired) {
                    paired->get().setValue(val);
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

bool JuSynth08Device::env2KeyFollow() const
{
    return shownParameterValue(C::xmlKeyEnv2KeyFollow(), m_env2KeyFollow ? 1.0f : 0.0f) >= 0.5f;
}

void JuSynth08Device::setEnv2KeyFollow(bool val)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(C::xmlKeyEnv2KeyFollow().toStdString()) }; p) {
            p->get().setValue(val ? 1.0f : 0.0f);
            if (m_envLink) {
                if (const auto paired { parameter(C::xmlKeyEnv1KeyFollow().toStdString()) }; paired) {
                    paired->get().setValue(val ? 1.0f : 0.0f);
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

bool JuSynth08Device::envLink() const
{
    return shownParameterValue(C::xmlKeyEnvLink(), m_envLink ? 1.0f : 0.0f) >= 0.5f;
}

void JuSynth08Device::setEnvLink(bool linked)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(C::xmlKeyEnvLink().toStdString()) }; p) {
            const bool wasLinked { p->get().xmlValue() != 0 };
            p->get().setFromXml(linked ? 1 : 0);
            if (!wasLinked && linked) {
                const std::array<std::pair<QString, QString>, 5> pairs {
                    std::pair { C::xmlKeyEnv2Attack(), C::xmlKeyEnv1Attack() },
                    std::pair { C::xmlKeyEnv2Decay(), C::xmlKeyEnv1Decay() },
                    std::pair { C::xmlKeyEnv2Sustain(), C::xmlKeyEnv1Sustain() },
                    std::pair { C::xmlKeyEnv2Release(), C::xmlKeyEnv1Release() },
                    std::pair { C::xmlKeyEnv2KeyFollow(), C::xmlKeyEnv1KeyFollow() },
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

float JuSynth08Device::delayTime() const
{
    return shownParameterValue(C::xmlKeyDelayTime(), m_delayTime);
}

void JuSynth08Device::setDelayTime(float val)
{
    setContinuousParameterValue(C::xmlKeyDelayTime().toStdString(), val);
}

float JuSynth08Device::delayFeedback() const
{
    return shownParameterValue(C::xmlKeyDelayFeedback(), m_delayFeedback);
}

void JuSynth08Device::setDelayFeedback(float val)
{
    setContinuousParameterValue(C::xmlKeyDelayFeedback().toStdString(), val);
}

float JuSynth08Device::delayLevel() const
{
    return shownParameterValue(C::xmlKeyDelayLevel(), m_delayLevel);
}

void JuSynth08Device::setDelayLevel(float val)
{
    setContinuousParameterValue(C::xmlKeyDelayLevel().toStdString(), val);
}

int JuSynth08Device::voiceMode() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyVoiceMode(), static_cast<float>(m_voiceMode)));
}

void JuSynth08Device::setVoiceMode(int mode)
{
    setDiscreteParameterValue(C::xmlKeyVoiceMode().toStdString(), mode);
}

float JuSynth08Device::unisonDetune() const
{
    return shownParameterValue(C::xmlKeyUnisonDetune(), m_unisonDetune);
}

void JuSynth08Device::setUnisonDetune(float detune)
{
    setContinuousParameterValue(C::xmlKeyUnisonDetune().toStdString(), detune);
}

float JuSynth08Device::portamento() const
{
    return shownParameterValue(C::xmlKeyPortamento(), m_portamento);
}

void JuSynth08Device::setPortamento(float port)
{
    setContinuousParameterValue(C::xmlKeyPortamento().toStdString(), port);
}

int JuSynth08Device::pitchBendRange() const
{
    return static_cast<int>(shownParameterValue(C::xmlKeyPitchBendRange(), static_cast<float>(m_pitchBendRange)));
}

void JuSynth08Device::setPitchBendRange(int range)
{
    setDiscreteParameterValue(C::xmlKeyPitchBendRange().toStdString(), range);
}

float JuSynth08Device::panSpread() const
{
    return shownParameterValue(C::xmlKeyPanSpread(), m_panSpread);
}

void JuSynth08Device::setPanSpread(float spread)
{
    setContinuousParameterValue(C::xmlKeyPanSpread().toStdString(), spread);
}

float JuSynth08Device::oscillatorDrift() const
{
    return shownParameterValue(C::xmlKeyOscillatorDrift(), m_oscillatorDrift);
}

void JuSynth08Device::setOscillatorDrift(float drift)
{
    setContinuousParameterValue(C::xmlKeyOscillatorDrift().toStdString(), drift);
}

float JuSynth08Device::oscillatorInstability() const
{
    return shownParameterValue(C::xmlKeyOscillatorInstability(), m_oscillatorInstability);
}

void JuSynth08Device::setOscillatorInstability(float instability)
{
    setContinuousParameterValue(C::xmlKeyOscillatorInstability().toStdString(), instability);
}

float JuSynth08Device::voiceTolerance() const
{
    return shownParameterValue(C::xmlKeyVoiceTolerance(), m_voiceTolerance);
}

void JuSynth08Device::setVoiceTolerance(float tolerance)
{
    setContinuousParameterValue(C::xmlKeyVoiceTolerance().toStdString(), tolerance);
}

std::vector<std::string> JuSynth08Device::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyLpfCutoff().toStdString(),
        NahdXml::xmlKeyLpfResonance().toStdString(),
        NahdXml::xmlKeyEnvMod().toStdString(),
        NahdXml::xmlKeyFilterLfoDepth().toStdString(),
        NahdXml::xmlKeyLfoRate().toStdString(),
        NahdXml::xmlKeyPulseWidth().toStdString(),
        NahdXml::xmlKeyCrossMod().toStdString(),
        NahdXml::xmlKeyPitchEnvDepth().toStdString(),
        NahdXml::xmlKeyDelayLevel().toStdString(),
        NahdXml::xmlKeyDelayFeedback().toStdString(),
        NahdXml::xmlKeyUnisonDetune().toStdString(),
        NahdXml::xmlKeyNoiseLevel().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString()
    };
}

std::vector<std::string> JuSynth08Device::modulationWheelTargets() const
{
    return { Constants::NahdXml::xmlKeyPitchLfoDepth().toStdString() };
}

} // namespace noteahead
