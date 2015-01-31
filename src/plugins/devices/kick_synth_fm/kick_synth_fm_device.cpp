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

#include "kick_synth_fm_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "../fm_synth/fm_synth_device.hpp"
#include "kick_synth_fm_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Display = ParameterDisplay;
using Waveform = FmOperator::Waveform;
using NoiseFilterMode = FmDrumEngine::NoiseFilterMode;

//! Puts Init's peak near -5 dBFS, where the other kicks put their own
constexpr double OutputGain { 0.80 };

//! The output drive at the top of its travel, for each curve
constexpr double MaxSoftDriveGain { 30.0 };
constexpr double MaxHardDriveGain { 16.0 };
constexpr double MaxFoldDriveGain { 6.0 };
//! Asymmetric slope ratio for Tube positive half-cycles (matched slope at 0, C2 smooth): gentler
//! positive knee preserves positive kick attack headroom while negative cycles saturate earlier.
constexpr double TubePositiveShare { 0.60 };
constexpr double MinDriveGain { 1.0e-3 };
constexpr double ButterworthResonance { 1.0 - 1.0 / std::numbers::sqrt2 };

float positionOfFrequency(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(hz, KickSynthFmDevice::MinFrequency, KickSynthFmDevice::MaxFrequency));
}

float positionOfRatio(double ratio)
{
    return static_cast<float>(ParameterMapper::unmapExponential(ratio, KickSynthFmDevice::MinRatio, KickSynthFmDevice::MaxRatio));
}

float positionOfSemitones(double semitones)
{
    return static_cast<float>((ParameterMapper::unmapCubicCentered(semitones, -KickSynthFmDevice::MaxPitchSemitones, KickSynthFmDevice::MaxPitchSemitones) + 1.0) / 2.0);
}

float positionOfPitchDecay(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, KickSynthFmDevice::MinPitchDecaySeconds, KickSynthFmDevice::MaxPitchDecaySeconds));
}

float positionOfAttack(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapCubic(seconds, 0.0, KickSynthFmDevice::MaxAttackSeconds));
}

float positionOfDecay(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, KickSynthFmDevice::MinDecaySeconds, KickSynthFmDevice::MaxDecaySeconds));
}

float positionOfNoiseCutoff(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(hz, KickSynthFmDevice::MinNoiseCutoffHz, KickSynthFmDevice::MaxNoiseCutoffHz));
}

float snapped(double position)
{
    return Parameter::xmlValueToInternal(Parameter::internalToXmlValue(static_cast<float>(position), 0, 10000), 0, 10000);
}

struct CcParameter
{
    uint8_t controller {};
    std::string label;
    std::string key;
    bool isSwitch { false };
};

const std::vector<CcParameter> & ccParameters()
{
    using namespace MidiCcMapping;
    static const std::vector<CcParameter> parameters {
        { .controller = static_cast<uint8_t>(Controller::SoundController1), .label = "Tune", .key = Xml::xmlKeyFrequency().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController2), .label = "Pitch Depth", .key = Xml::xmlKeyPitchDepth().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController3), .label = "Pitch Decay", .key = Xml::xmlKeyPitchDecay().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController4), .label = "Feedback", .key = Xml::xmlKeyFeedback().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController5), .label = "LPF", .key = Xml::xmlKeyLpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController6), .label = "Op 1 Level", .key = Xml::xmlKeyOperatorLevel(0).toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController7), .label = "Op 2 Level", .key = Xml::xmlKeyOperatorLevel(1).toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController8), .label = "Drive", .key = Xml::xmlKeyDrive().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController9), .label = "HPF", .key = Xml::xmlKeyHpfCutoff().toStdString() },
    };
    return parameters;
}

} // namespace

KickSynthFmDevice::KickSynthFmDevice(std::string name)
  : m_name { std::move(name) }
{
    const auto addKnob = [this](const std::string & key, float position) {
        const float s { snapped(std::clamp(static_cast<double>(position), 0.0, 1.0)) };
        addParameter(Parameter { key, s, 0, 10000, Parameter::internalToXmlValue(s, 0, 10000), 100 });
    };
    const auto addSwitch = [this](const std::string & key, bool on) {
        addParameter(Parameter { key, on ? 1.0f : 0.0f, 0, 1, on ? 1 : 0, 1, Parameter::Type::Boolean });
    };
    const auto addChoice = [this](const std::string & key, size_t count, int defaultVal) {
        const int clamped { std::clamp(defaultVal, 0, static_cast<int>(count) - 1) };
        addParameter(Parameter { key, static_cast<float>(clamped), 0, static_cast<int>(count) - 1, clamped, 1, Parameter::Type::Discrete });
    };

    // Voice defaults (Init: 48 Hz FM kick with 30 st pitch sweep and Op 2 transient beater)
    addChoice(Xml::xmlKeyAlgorithm().toStdString(), FmSynthDevice::AlgorithmCount, 0);
    addKnob(Xml::xmlKeyFrequency().toStdString(), positionOfFrequency(48.0));
    addKnob(Xml::xmlKeyFeedback().toStdString(), 0.0f);
    addKnob(Xml::xmlKeyPitchDepth().toStdString(), positionOfSemitones(30.0));
    addKnob(Xml::xmlKeyPitchDecay().toStdString(), positionOfPitchDecay(0.025));
    addKnob(Xml::xmlKeyVelocitySensitivity().toStdString(), 0.7f);
    addKnob(Xml::xmlKeyModVelocitySensitivity().toStdString(), 0.5f);

    // Operator defaults
    static constexpr std::array<float, OperatorCount> defaultOpLevels { { 1.0f, 0.45f, 0.0f, 0.0f } };
    static constexpr std::array<double, OperatorCount> defaultOpDecays { { 0.6, 0.04, 0.3, 0.3 } };
    static constexpr std::array<float, OperatorCount> defaultOpCurves { { 0.6f, 0.7f, 0.5f, 0.5f } };
    for (size_t op { 0 }; op < OperatorCount; op++) {
        addSwitch(Xml::xmlKeyOperatorEnabled(op).toStdString(), true);
        addChoice(Xml::xmlKeyOperatorWaveform(op).toStdString(), FmOperator::WaveformCount, 0);
        addKnob(Xml::xmlKeyOperatorRatio(op).toStdString(), positionOfRatio(1.0));
        addKnob(Xml::xmlKeyOperatorLevel(op).toStdString(), defaultOpLevels.at(op));
        addKnob(Xml::xmlKeyOperatorAttack(op).toStdString(), positionOfAttack(0.0));
        addKnob(Xml::xmlKeyOperatorDecay(op).toStdString(), positionOfDecay(defaultOpDecays.at(op)));
        addKnob(Xml::xmlKeyOperatorCurve(op).toStdString(), defaultOpCurves.at(op));
    }

    // Noise defaults
    addSwitch(Xml::xmlKeyNoiseEnabled().toStdString(), true);
    addKnob(Xml::xmlKeyNoiseLevel().toStdString(), 0.0f);
    addKnob(Xml::xmlKeyNoiseModulation().toStdString(), 0.0f);
    addChoice(Xml::xmlKeyNoiseTarget().toStdString(), OperatorCount, 0);
    addKnob(Xml::xmlKeyNoiseAttack().toStdString(), positionOfAttack(0.0));
    addKnob(Xml::xmlKeyNoiseDecay().toStdString(), positionOfDecay(0.05));
    addKnob(Xml::xmlKeyNoiseCurve().toStdString(), 0.6f);
    addChoice(Xml::xmlKeyNoiseFilterMode().toStdString(), FmDrumEngine::NoiseFilterModeCount, static_cast<int>(NoiseFilterMode::BandPass));
    addKnob(Xml::xmlKeyNoiseCutoff().toStdString(), positionOfNoiseCutoff(4000.0));
    addKnob(Xml::xmlKeyNoiseResonance().toStdString(), 0.2f);

    // Global / Output defaults
    addKnob(Xml::xmlKeyDrive().toStdString(), 0.0f);
    addChoice(Xml::xmlKeyDriveMode().toStdString(), static_cast<size_t>(DriveMode::Count), 0);
    addKnob(Xml::xmlKeyLpfCutoff().toStdString(), 1.0f);
    addKnob(Xml::xmlKeyHpfCutoff().toStdString(), 0.0f);
    addSwitch(Xml::xmlKeyChromaticMode().toStdString(), false);

    // Parameter display metadata
    const auto describe = [this](const QString & key, Display display) {
        setParameterDisplay(key.toStdString(), std::move(display));
    };
    const auto percent = [&](const QString & key, const char * label) {
        describe(key, { .unit = "%", .max = 100.0, .label = label });
    };
    const auto attack = [&](const QString & key, const char * label) {
        describe(key, { .mapping = Display::Mapping::Cubic, .unit = "s", .min = 0.0, .max = MaxAttackSeconds, .label = label });
    };
    const auto decay = [&](const QString & key, const char * label) {
        describe(key, { .mapping = Display::Mapping::Exponential, .unit = "s", .min = MinDecaySeconds, .max = MaxDecaySeconds, .label = label });
    };

    describe(Xml::xmlKeyFrequency(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = MinFrequency, .max = MaxFrequency, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tune") });
    percent(Xml::xmlKeyFeedback(), QT_TRANSLATE_NOOP("ParameterDisplay", "Feedback"));
    describe(Xml::xmlKeyPitchDepth(), { .mapping = Display::Mapping::CubicCentered, .unit = "st", .min = -MaxPitchSemitones, .max = MaxPitchSemitones, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Depth") });
    describe(Xml::xmlKeyPitchDecay(), { .mapping = Display::Mapping::Exponential, .unit = "s", .min = MinPitchDecaySeconds, .max = MaxPitchDecaySeconds, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Decay") });
    percent(Xml::xmlKeyVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity"));
    percent(Xml::xmlKeyModVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity to FM"));

    static constexpr std::array<std::array<const char *, 5>, OperatorCount> operatorLabels { {
      { QT_TRANSLATE_NOOP("ParameterDisplay", "Op 1 Ratio"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 1 Level"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 1 Attack"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 1 Decay"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 1 Curve") },
      { QT_TRANSLATE_NOOP("ParameterDisplay", "Op 2 Ratio"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 2 Level"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 2 Attack"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 2 Decay"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 2 Curve") },
      { QT_TRANSLATE_NOOP("ParameterDisplay", "Op 3 Ratio"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 3 Level"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 3 Attack"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 3 Decay"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 3 Curve") },
      { QT_TRANSLATE_NOOP("ParameterDisplay", "Op 4 Ratio"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 4 Level"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 4 Attack"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 4 Decay"), QT_TRANSLATE_NOOP("ParameterDisplay", "Op 4 Curve") },
    } };
    for (size_t op { 0 }; op < OperatorCount; op++) {
        const auto & labels { operatorLabels.at(op) };
        describe(Xml::xmlKeyOperatorRatio(op), { .mapping = Display::Mapping::Exponential, .unit = "", .min = MinRatio, .max = MaxRatio, .label = labels.at(0) });
        percent(Xml::xmlKeyOperatorLevel(op), labels.at(1));
        attack(Xml::xmlKeyOperatorAttack(op), labels.at(2));
        decay(Xml::xmlKeyOperatorDecay(op), labels.at(3));
        percent(Xml::xmlKeyOperatorCurve(op), labels.at(4));
    }

    percent(Xml::xmlKeyNoiseLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Level"));
    percent(Xml::xmlKeyNoiseModulation(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise FM"));
    attack(Xml::xmlKeyNoiseAttack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Attack"));
    decay(Xml::xmlKeyNoiseDecay(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Decay"));
    percent(Xml::xmlKeyNoiseCurve(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Curve"));
    describe(Xml::xmlKeyNoiseCutoff(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = MinNoiseCutoffHz, .max = MaxNoiseCutoffHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Cutoff") });
    percent(Xml::xmlKeyNoiseResonance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Noise Resonance"));

    DeviceParameterDisplay::filters(*this);
    percent(Xml::xmlKeyDrive(), QT_TRANSLATE_NOOP("ParameterDisplay", "Drive"));

    m_lpf.setMode(CascadedSvf::Mode::LowPass);
    m_lpf.setOrder(2);
    m_lpf.setResonance(ButterworthResonance);
    m_hpf.setMode(CascadedSvf::Mode::HighPass);
    m_hpf.setOrder(2);
    m_hpf.setResonance(ButterworthResonance);

    setSampleRate(Constants::defaultSampleRate());
    m_engine.setSampleRate(Constants::defaultSampleRate() * m_oversampleFactor);
    m_engine.setOversampleFactor(m_oversampleFactor);

    KickSynthFmDevice::syncParameters();
}

KickSynthFmDevice::~KickSynthFmDevice() = default;

std::string KickSynthFmDevice::name() const
{
    return m_name;
}

std::string KickSynthFmDevice::category() const
{
    return Xml::xmlValueDrums().toStdString();
}

std::string KickSynthFmDevice::typeName() const
{
    return Constants::kickSynthFmDeviceName().toStdString();
}

std::string KickSynthFmDevice::typeIdString()
{
    return "c4a92d17-6b3e-4f81-9e52-3d8a7f1c4b29";
}

std::string KickSynthFmDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> KickSynthFmDevice::deviceMidiCcControllers() const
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

bool KickSynthFmDevice::supportsOctave() const
{
    return false;
}

void KickSynthFmDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_transposeSemitones = m_chromatic ? std::clamp(static_cast<double>(static_cast<int>(note) - RootNote), -MaxChromaticSemitones, MaxChromaticSemitones) : 0.0;
    m_engine.setBaseFrequency(m_baseFrequencyHz * std::exp2(m_transposeSemitones / 12.0));
    const double stageRate { static_cast<double>(sampleRate()) * m_oversampleFactor };
    if (stageRate > 0.0) {
        m_engine.setSampleRate(stageRate);
        m_engine.setOversampleFactor(m_oversampleFactor);
    }
    m_engine.trigger(static_cast<float>(velocity) / 127.0f);
    m_elapsedFrames = 0;
    m_struck = true;
}

void KickSynthFmDevice::processDeviceMidiNoteOff(uint8_t)
{
    // A kick is struck rather than held: the FM operator envelopes run to their end
}

void KickSynthFmDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float normalized { static_cast<float>(value) / 127.0f };
            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(normalized, false);
            } else {
                const auto & parameters = ccParameters();
                if (const auto it = std::ranges::find(parameters, controller, &CcParameter::controller); it != parameters.end()) {
                    if (const auto p = parameter(it->key); p) {
                        p->get().setAutomationValue(it->isSwitch ? (value >= 64 ? 1.0f : 0.0f) : normalized);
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

void KickSynthFmDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_engine.reset();
    m_struck = false;
}

void KickSynthFmDevice::updateDriveCache()
{
    const double drive { m_drive };
    if (drive <= 0.0) {
        m_driveGain = 0.0;
        m_driveNorm = 1.0;
        m_tubePosGain = 0.0;
        return;
    }
    switch (m_driveMode) {
    case DriveMode::Hard:
        m_driveGain = 1.0 + (MaxHardDriveGain - 1.0) * drive * drive;
        m_driveNorm = 1.0;
        m_tubePosGain = 0.0;
        break;
    case DriveMode::Fold:
        m_driveGain = 1.0 + (MaxFoldDriveGain - 1.0) * drive * drive;
        m_driveNorm = 1.0;
        m_tubePosGain = 0.0;
        break;
    case DriveMode::Tube:
        m_driveGain = MaxSoftDriveGain * drive * drive;
        if (m_driveGain >= MinDriveGain) {
            m_tubePosGain = m_driveGain * TubePositiveShare;
            m_driveNorm = TubePositiveShare / std::tanh(m_tubePosGain);
        } else {
            m_tubePosGain = 0.0;
            m_driveNorm = 1.0;
        }
        break;
    case DriveMode::Soft:
    case DriveMode::Count:
        m_driveGain = MaxSoftDriveGain * drive * drive;
        m_driveNorm = m_driveGain >= MinDriveGain ? 1.0 / std::tanh(m_driveGain) : 1.0;
        m_tubePosGain = 0.0;
        break;
    }
}

double KickSynthFmDevice::outputDrive(double input) const
{
    if (m_drive <= 0.0) {
        return input;
    }
    switch (m_driveMode) {
    case DriveMode::Hard:
        return std::clamp(m_driveGain * input, -1.0, 1.0);
    case DriveMode::Fold:
        return 2.0 / std::numbers::pi * std::asin(std::sin(std::numbers::pi / 2.0 * m_driveGain * input));
    case DriveMode::Tube:
        if (m_driveGain < MinDriveGain) {
            return input;
        }
        return input >= 0.0
          ? (std::tanh(m_tubePosGain * input) / TubePositiveShare) * m_driveNorm
          : std::tanh(m_driveGain * input) * m_driveNorm;
    case DriveMode::Soft:
    case DriveMode::Count:
        break;
    }
    return m_driveGain < MinDriveGain ? input : std::tanh(m_driveGain * input) * m_driveNorm;
}

void KickSynthFmDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const uint8_t factor { clampOversampleFactor(context.oversampleFactor) };
    m_oversampleFactor = factor;

    const double baseRate { static_cast<double>(context.sampleRate) };
    const double stageRate { baseRate * factor };
    m_engine.setOversampleFactor(factor);
    m_engine.setSampleRate(stageRate);
    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);
    m_lpf.setSampleRate(baseRate);
    m_hpf.setSampleRate(baseRate);
    m_lpf.setCutoff(static_cast<double>(m_lpfCutoff));
    m_hpf.setCutoff(static_cast<double>(m_hpfCutoff));
    m_panner.setPan(static_cast<double>(panInternal()));

    const double gain { linearGainInternal() * OutputGain };

    for (uint32_t i { 0 }; i < context.frameCount; i++) {
        double sample { 0.0 };
        if (factor == 1) {
            sample = outputDrive(static_cast<double>(m_engine.nextSample()));
        } else {
            std::array<float, 4> high {};
            for (uint8_t k { 0 }; k < factor; k++) {
                high.at(k) = static_cast<float>(outputDrive(static_cast<double>(m_engine.nextSample())));
            }
            sample = static_cast<double>(m_decimator.process(high.data(), factor));
        }

        sample = m_hpf.process(m_lpf.process(sample)) * gain;

        double left { sample };
        double right { sample };
        m_panner.process(left, right);
        context.buffer[i * 2] += m_dcBlockerL.process(left);
        context.buffer[i * 2 + 1] += m_dcBlockerR.process(right);
    }

    m_elapsedFrames += context.frameCount;
}

std::optional<double> KickSynthFmDevice::elapsedSeconds() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (!m_struck || !hasActiveAudio() || sampleRate() <= 0.0) {
        return {};
    }
    return static_cast<double>(m_elapsedFrames) / sampleRate();
}

bool KickSynthFmDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_engine.isActive();
}

void KickSynthFmDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void KickSynthFmDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_engine.reset();
    m_lpf.reset();
    m_hpf.reset();
    m_decimator.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
    m_struck = false;
}

void KickSynthFmDevice::serializeToXml(ProjectWriter & writer) const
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

void KickSynthFmDevice::deserializeFromXml(ProjectReader & reader)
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

void KickSynthFmDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void KickSynthFmDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = KickSynthFmPresets::presets();
        if (index < 0 || index >= static_cast<int>(presets.size())) {
            return;
        }

        if (authored) {
            reset();
        } else {
            for (auto && [key, p] : parameters()) {
                p.setAutomationValue(p.defaultValue());
            }
        }

        for (auto && [key, presetValue] : presets.at(static_cast<size_t>(index)).parameters) {
            if (const auto p = parameter(key); p) {
                if (authored) {
                    p->get().setValue(presetValue);
                } else {
                    p->get().setAutomationValue(presetValue);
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

float KickSynthFmDevice::value(const std::string & key) const
{
    if (const auto p = parameter(key); p) {
        return p->get().value();
    }
    return 0.0f;
}

double KickSynthFmDevice::unitsOf(const std::string & key) const
{
    if (const auto p = parameter(key); p && p->get().display()) {
        return p->get().display()->toUnits(static_cast<double>(p->get().value()));
    }
    return static_cast<double>(value(key));
}

float KickSynthFmDevice::knob(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return shownParameterValue(key, value(key.toStdString()));
}

void KickSynthFmDevice::setKnob(const QString & key, float knobValue)
{
    setContinuousParameterValue(key.toStdString(), knobValue);
}

int KickSynthFmDevice::discrete(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (const auto p = parameter(key.toStdString()); p) {
        return p->get().xmlValue();
    }
    return 0;
}

void KickSynthFmDevice::setDiscrete(const QString & key, int discreteValue)
{
    setDiscreteParameterValue(key.toStdString(), discreteValue);
}

double KickSynthFmDevice::carrierAttackSeconds() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_carrierAttackSeconds;
}

double KickSynthFmDevice::carrierDecaySeconds() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_carrierDecaySeconds;
}

double KickSynthFmDevice::carrierCurve() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_carrierCurve;
}

void KickSynthFmDevice::syncParameters()
{
    Device::syncParameters();

    const auto & algorithms = FmSynthDevice::algorithms();
    const auto algorithmIndex { std::clamp(static_cast<size_t>(std::max(0, discrete(Xml::xmlKeyAlgorithm()))), size_t { 0 }, algorithms.size() - 1) };
    const auto & algorithm { algorithms.at(algorithmIndex) };
    m_engine.setAlgorithm(algorithm.modulators, algorithm.carriers);

    m_chromatic = value(Xml::xmlKeyChromaticMode().toStdString()) >= 0.5f;
    if (!m_chromatic) {
        m_transposeSemitones = 0.0;
    }
    m_baseFrequencyHz = ParameterMapper::mapExponential(static_cast<double>(value(Xml::xmlKeyFrequency().toStdString())), MinFrequency, MaxFrequency);
    m_engine.setBaseFrequency(m_baseFrequencyHz * std::exp2(m_transposeSemitones / 12.0));

    m_engine.setFeedback(static_cast<double>(value(Xml::xmlKeyFeedback().toStdString())));
    m_engine.setPitchEnvelopeAmount(ParameterMapper::mapCubicCentered(static_cast<double>(value(Xml::xmlKeyPitchDepth().toStdString())) * 2.0 - 1.0, -MaxPitchSemitones, MaxPitchSemitones));
    m_engine.setPitchEnvelopeDecay(ParameterMapper::mapExponential(static_cast<double>(value(Xml::xmlKeyPitchDecay().toStdString())), MinPitchDecaySeconds, MaxPitchDecaySeconds));
    m_engine.setVelocityToLevel(static_cast<double>(value(Xml::xmlKeyVelocitySensitivity().toStdString())));
    m_engine.setVelocityToModulation(static_cast<double>(value(Xml::xmlKeyModVelocitySensitivity().toStdString())));

    for (size_t op { 0 }; op < OperatorCount; op++) {
        const bool opEnabled { value(Xml::xmlKeyOperatorEnabled(op).toStdString()) >= 0.5f };
        const int wfIndex { std::clamp(discrete(Xml::xmlKeyOperatorWaveform(op)), 0, static_cast<int>(FmOperator::WaveformCount) - 1) };
        const double ratio { ParameterMapper::mapExponential(static_cast<double>(value(Xml::xmlKeyOperatorRatio(op).toStdString())), MinRatio, MaxRatio) };
        const double levelPos { static_cast<double>(value(Xml::xmlKeyOperatorLevel(op).toStdString())) };
        const double attackSeconds { ParameterMapper::mapCubic(static_cast<double>(value(Xml::xmlKeyOperatorAttack(op).toStdString())), 0.0, MaxAttackSeconds) };
        const double decaySeconds { ParameterMapper::mapExponential(static_cast<double>(value(Xml::xmlKeyOperatorDecay(op).toStdString())), MinDecaySeconds, MaxDecaySeconds) };
        const double curve { static_cast<double>(value(Xml::xmlKeyOperatorCurve(op).toStdString())) };

        m_engine.setOperatorWaveform(op, static_cast<Waveform>(wfIndex));
        m_engine.setOperatorRatio(op, ratio);
        m_engine.setOperatorLevel(op, opEnabled ? (levelPos * levelPos) : 0.0);
        m_engine.setOperatorAttack(op, attackSeconds);
        m_engine.setOperatorDecay(op, decaySeconds);
        m_engine.setOperatorCurve(op, curve);

        if (op == 0) {
            m_carrierAttackSeconds = attackSeconds;
            m_carrierDecaySeconds = decaySeconds;
            m_carrierCurve = curve;
        }
    }

    const bool noiseEnabled { value(Xml::xmlKeyNoiseEnabled().toStdString()) >= 0.5f };
    m_engine.setNoiseLevel(noiseEnabled ? static_cast<double>(value(Xml::xmlKeyNoiseLevel().toStdString())) : 0.0);
    m_engine.setNoiseModulation(noiseEnabled ? static_cast<double>(value(Xml::xmlKeyNoiseModulation().toStdString())) : 0.0);
    m_engine.setNoiseTarget(static_cast<size_t>(std::clamp(discrete(Xml::xmlKeyNoiseTarget()), 0, static_cast<int>(OperatorCount) - 1)));
    m_engine.setNoiseAttack(ParameterMapper::mapCubic(static_cast<double>(value(Xml::xmlKeyNoiseAttack().toStdString())), 0.0, MaxAttackSeconds));
    m_engine.setNoiseDecay(ParameterMapper::mapExponential(static_cast<double>(value(Xml::xmlKeyNoiseDecay().toStdString())), MinDecaySeconds, MaxDecaySeconds));
    m_engine.setNoiseCurve(static_cast<double>(value(Xml::xmlKeyNoiseCurve().toStdString())));
    m_engine.setNoiseFilterMode(static_cast<NoiseFilterMode>(std::clamp(discrete(Xml::xmlKeyNoiseFilterMode()), 0, static_cast<int>(FmDrumEngine::NoiseFilterModeCount) - 1)));
    m_engine.setNoiseCutoff(static_cast<double>(value(Xml::xmlKeyNoiseCutoff().toStdString())));
    m_engine.setNoiseResonance(static_cast<double>(value(Xml::xmlKeyNoiseResonance().toStdString())));

    m_drive = unitsOf(Xml::xmlKeyDrive().toStdString()) / 100.0;
    m_driveMode = static_cast<DriveMode>(std::clamp(discrete(Xml::xmlKeyDriveMode()), 0, static_cast<int>(DriveMode::Count) - 1));
    updateDriveCache();
    m_lpfCutoff = value(Xml::xmlKeyLpfCutoff().toStdString());
    m_hpfCutoff = value(Xml::xmlKeyHpfCutoff().toStdString());
}

std::vector<std::string> KickSynthFmDevice::modulationPriority() const
{
    return {
        Xml::xmlKeyFrequency().toStdString(),
        Xml::xmlKeyPitchDepth().toStdString(),
        Xml::xmlKeyFeedback().toStdString(),
        Xml::xmlKeyOperatorDecay(0).toStdString(),
        Xml::xmlKeyOperatorLevel(1).toStdString(),
        Xml::xmlKeyOperatorLevel(2).toStdString(),
        Xml::xmlKeyNoiseLevel().toStdString(),
        Xml::xmlKeyDrive().toStdString(),
        Xml::xmlKeyLpfCutoff().toStdString(),
        Xml::xmlKeyHpfCutoff().toStdString(),
    };
}

std::vector<std::string> KickSynthFmDevice::modulationWheelTargets() const
{
    return { Xml::xmlKeyFeedback().toStdString() };
}

} // namespace noteahead
