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

#include "kick_synth_edm_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "kick_synth_edm_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Display = ParameterDisplay;
using Section = KickSynthEdmDevice::Section;

//! Puts Init's peak at -5 dBFS, where the other kicks put their own
constexpr double OutputGain = 0.78;

//! How often the LFO moves the knobs, in samples: fast enough for a wobble at its top rate
constexpr uint32_t LfoControlPeriod = 32;

//! The output drive at the top of its travel, for each curve
constexpr double MaxSoftDriveGain { 30.0 };
constexpr double MaxHardDriveGain { 16.0 };
constexpr double MaxFoldDriveGain { 6.0 };
//! Asymmetric slope ratio for Tube positive half-cycles (matched slope at 0, C2 smooth): gentler
//! positive knee preserves positive kick attack headroom while negative cycles saturate earlier.
constexpr double TubePositiveShare { 0.60 };
constexpr double MinDriveGain { 1.0e-3 };
constexpr double ButterworthResonance { 1.0 - 1.0 / std::numbers::sqrt2 };

//! Layer pitch/filter mapping bounds shared between layerParameters() and zero-alloc applyLfo()
constexpr double MinTuneHz { 20.0 };
constexpr double MaxTuneHz { 200.0 };
constexpr double MaxPitchDepthSemitones { 60.0 };
constexpr double MinDecayMs { 20.0 };
constexpr double MaxDecayMs { 4000.0 };
constexpr double MinBeaterTuneHz { 80.0 };
constexpr double MaxBeaterTuneHz { 2000.0 };
constexpr double MinClickLengthMs { 0.5 };
constexpr double MaxClickLengthMs { 100.0 };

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
    bool isSwitch = false;
};

const std::vector<CcParameter> & ccParameters()
{
    using namespace MidiCcMapping;
    using Device = KickSynthEdmDevice;
    static const std::vector<CcParameter> parameters {
        { .controller = static_cast<uint8_t>(Controller::SoundController1), .label = "A Tune", .key = Device::layerKey(0, Xml::xmlKeyTune()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController2), .label = "A Pitch Depth", .key = Device::layerKey(0, Xml::xmlKeyPitchDepth()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController3), .label = "A Decay", .key = Device::layerKey(0, Xml::xmlKeyDecay()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController4), .label = "A Shape", .key = Device::layerKey(0, Xml::xmlKeyShape()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController5), .label = "LPF", .key = Xml::xmlKeyLpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::SoundController6), .label = "A Beater Level", .key = Device::layerKey(0, Xml::xmlKeyBeaterLevel()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController7), .label = "A Beater Tune", .key = Device::layerKey(0, Xml::xmlKeyBeaterTune()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController8), .label = "A Click Level", .key = Device::layerKey(0, Xml::xmlKeyClickLevel()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController9), .label = "B Tune", .key = Device::layerKey(1, Xml::xmlKeyTune()) },
        { .controller = static_cast<uint8_t>(Controller::SoundController10), .label = "B Decay", .key = Device::layerKey(1, Xml::xmlKeyDecay()) },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose1MSB), .label = "B Level", .key = Device::layerKey(1, Xml::xmlKeyLevel()) },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose2MSB), .label = "Drive", .key = Xml::xmlKeyDrive().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose3MSB), .label = "LFO Intensity", .key = Xml::xmlKeyLfoIntensity().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose4MSB), .label = "LFO Rate", .key = Xml::xmlKeyLfoRate().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::GeneralPurpose5), .label = "HPF", .key = Xml::xmlKeyHpfCutoff().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::EffectControl1MSB), .label = "Velocity Sensitivity", .key = Xml::xmlKeyVelocitySensitivity().toStdString() },
        { .controller = static_cast<uint8_t>(Controller::EffectControl2MSB), .label = "Chromatic", .key = Xml::xmlKeyChromaticMode().toStdString(), .isSwitch = true }
    };
    return parameters;
}

//! The layer a full key belongs to, or nothing for one of the device's own
std::optional<size_t> layerOf(const std::string & key)
{
    for (size_t layer = 0; layer < KickSynthEdmDevice::LayerCount; layer++) {
        if (key.starts_with(Xml::xmlKeyLayerPrefix(layer).toStdString())) {
            return layer;
        }
    }
    return {};
}

} // namespace

const std::vector<KickSynthEdmDevice::LayerParameter> & KickSynthEdmDevice::layerParameters()
{
    // The defaults are a plain electronic kick: a sine at 50 Hz swept down two octaves in 80 ms,
    // under a short hold and a medium decay. The beater and the click are there to be turned up.
    const auto percent = [](const char * label) {
        return Display { .unit = "%", .max = 100.0, .label = label };
    };
    const auto milliseconds = [](Display::Mapping mapping, double min, double max, const char * label) {
        return Display { .mapping = mapping, .unit = "ms", .min = min, .max = max, .label = label };
    };
    static const std::vector<LayerParameter> parameters {
        { Xml::xmlKeyTune(), Section::Body, { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = MinTuneHz, .max = MaxTuneHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tune") }, 50.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Tune") },
        { Xml::xmlKeyShape(), Section::Body, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Shape")), 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Shape"), QT_TRANSLATE_NOOP("KickSynthEdm", "From a sine to almost a square: more overtones in the body, and a harder, louder kick.") },
        { Xml::xmlKeyPhase(), Section::Body, { .unit = "°", .max = 180.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Phase") }, 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Phase"), QT_TRANSLATE_NOOP("KickSynthEdm", "Where the body's wave starts. At 90° it starts at its peak, and that step is a click of its own.") },
        { Xml::xmlKeyPitchDepth(), Section::Body, { .unit = "st", .max = MaxPitchDepthSemitones, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Depth") }, 24.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Pitch Depth"), QT_TRANSLATE_NOOP("KickSynthEdm", "How far above Tune the body starts, in semitones.") },
        { Xml::xmlKeyPitchDecay(), Section::Body, milliseconds(Display::Mapping::Exponential, 2.0, 500.0, QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Time")), 80.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Pitch Time"), QT_TRANSLATE_NOOP("KickSynthEdm", "How long the body takes to fall from Pitch Depth to Tune.") },
        { Xml::xmlKeyPitchCurve(), Section::Body, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch Curve")), 60.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Pitch Curve"), QT_TRANSLATE_NOOP("KickSynthEdm", "How the fall bends: low is a straight glide, high drops most of the way at once, which punches.") },
        { Xml::xmlKeyBodyLevel(), Section::Body, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Body Level")), 100.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Level") },

        { Xml::xmlKeyAttack(), Section::Amp, milliseconds(Display::Mapping::Cubic, 0.0, 50.0, QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Attack")), 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Attack") },
        { Xml::xmlKeyHold(), Section::Amp, milliseconds(Display::Mapping::Cubic, 0.0, 1000.0, QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Hold")), 20.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Hold") },
        { Xml::xmlKeyDecay(), Section::Amp, milliseconds(Display::Mapping::Exponential, MinDecayMs, MaxDecayMs, QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Decay")), 450.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Decay") },
        { Xml::xmlKeyCurve(), Section::Amp, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Amp Curve")), 50.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Curve") },

        { Xml::xmlKeyBeaterLevel(), Section::Beater, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Beater Level")), 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Level") },
        { Xml::xmlKeyBeaterTune(), Section::Beater, { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = MinBeaterTuneHz, .max = MaxBeaterTuneHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Beater Tune") }, 300.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Tune"), QT_TRANSLATE_NOOP("KickSynthEdm", "The pitch of the knock: low knocks, high taps.") },
        { Xml::xmlKeyBeaterDecay(), Section::Beater, milliseconds(Display::Mapping::Exponential, 5.0, 300.0, QT_TRANSLATE_NOOP("ParameterDisplay", "Beater Decay")), 40.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Decay") },
        { Xml::xmlKeyBeaterSpread(), Section::Beater, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Beater Spread")), 30.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Spread"), QT_TRANSLATE_NOOP("KickSynthEdm", "A second mode up to two octaves above the first: from a pure knock to a wooden one.") },
        { Xml::xmlKeyBeaterDrop(), Section::Beater, { .unit = "st", .max = 24.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Beater Drop") }, 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Drop"), QT_TRANSLATE_NOOP("KickSynthEdm", "How far above its pitch the knock starts, in semitones.") },

        { Xml::xmlKeyClickLevel(), Section::Click, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Click Level")), 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Level") },
        { Xml::xmlKeyClickNoise(), Section::Click, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Click Noise")), 30.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Noise"), QT_TRANSLATE_NOOP("KickSynthEdm", "From a tick to a noise burst.") },
        { Xml::xmlKeyClickTone(), Section::Click, { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = 500.0, .max = 16000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Click Tone") }, 4000.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Tone"), QT_TRANSLATE_NOOP("KickSynthEdm", "The pitch of the tick, and the centre of the noise.") },
        { Xml::xmlKeyClickLength(), Section::Click, milliseconds(Display::Mapping::Exponential, MinClickLengthMs, MaxClickLengthMs, QT_TRANSLATE_NOOP("ParameterDisplay", "Click Length")), 6.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Length") },

        { Xml::xmlKeyDrive(), Section::Output, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Drive")), 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Drive") },
        { Xml::xmlKeyLpfCutoff(), Section::Output, { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Cutoff") }, 20000.0, QT_TRANSLATE_NOOP("KickSynthEdm", "LPF") },
        { Xml::xmlKeyHpfCutoff(), Section::Output, { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "HPF Cutoff") }, 20.0, QT_TRANSLATE_NOOP("KickSynthEdm", "HPF") },
        { Xml::xmlKeyLevel(), Section::Output, percent(QT_TRANSLATE_NOOP("ParameterDisplay", "Level")), 100.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Level") },
        { Xml::xmlKeyOffset(), Section::Output, { .unit = "ms", .max = KickEdmLayer::MaxOffsetSeconds * 1000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Offset") }, 0.0, QT_TRANSLATE_NOOP("KickSynthEdm", "Offset"), QT_TRANSLATE_NOOP("KickSynthEdm", "Delays this layer behind the hit, to line the layers up or to flam them.") },
    };
    return parameters;
}

std::string KickSynthEdmDevice::layerKey(size_t layer, const QString & key)
{
    return (Xml::xmlKeyLayerPrefix(layer) + key).toStdString();
}

KickSynthEdmDevice::KickSynthEdmDevice(std::string name)
  : m_name { std::move(name) }
{
    const auto addKnob = [this](const std::string & key, double position) {
        const auto defaultStep = static_cast<int>(std::lround(position * 10000.0));
        addParameter(Parameter(key, static_cast<float>(position), 0, 10000, defaultStep, 100));
    };
    const auto addSwitch = [this](const std::string & key, bool on) {
        addParameter(Parameter { key, on ? 1.0f : 0.0f, 0, 1, on ? 1 : 0, 1, Parameter::Type::Boolean });
    };

    for (size_t layer = 0; layer < LayerCount; layer++) {
        for (auto && parameter : layerParameters()) {
            const auto key = layerKey(layer, parameter.key);
            addKnob(key, parameter.display.toPosition(parameter.defaultUnits));
            setParameterDisplay(key, parameter.display);
        }
        // Layer B is there to be switched on: Init is one layer, and so are the simplest presets
        addSwitch(layerKey(layer, Xml::xmlKeyEnabled()), layer == 0);
        addSwitch(layerKey(layer, Xml::xmlKeyBodyEnabled()), true);
        addSwitch(layerKey(layer, Xml::xmlKeyBeaterEnabled()), true);
        addSwitch(layerKey(layer, Xml::xmlKeyClickEnabled()), true);
        addSwitch(layerKey(layer, Xml::xmlKeyPolarity()), false);
    }

    addKnob(Xml::xmlKeyDrive().toStdString(), 0.0);
    addParameter(Parameter { Xml::xmlKeyDriveMode().toStdString(), 0.0f, 0, static_cast<int>(DriveMode::Count) - 1, 0, 1, Parameter::Type::Discrete });
    addKnob(Xml::xmlKeyLpfCutoff().toStdString(), 1.0);
    addKnob(Xml::xmlKeyHpfCutoff().toStdString(), 0.0);
    addKnob(Xml::xmlKeyVelocitySensitivity().toStdString(), 0.7);
    addSwitch(Xml::xmlKeyChromaticMode().toStdString(), false);

    addParameter(Parameter { Xml::xmlKeyLfoWaveform().toStdString(), static_cast<float>(Lfo::Waveform::Sine), 0, 4, static_cast<int>(Lfo::Waveform::Sine), 1, Parameter::Type::Discrete });
    addParameter(Parameter { Xml::xmlKeyLfoMode().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    addKnob(Xml::xmlKeyLfoRate().toStdString(), 0.5);
    addParameter(Parameter { Xml::xmlKeyLfoIntensity().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Parameter { Xml::xmlKeyLfoTarget().toStdString(), 0.0f, 0, static_cast<int>(LfoTarget::Count) - 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Xml::xmlKeyLfoRateDivider().toStdString(), 1.0f, 1, Lfo::MaxRateDivider, 1, 1, Parameter::Type::Discrete });
    addSwitch(Xml::xmlKeyLfoFreeRun().toStdString(), false);

    // Before the first sync, which reads the drive through its display
    DeviceParameterDisplay::filters(*this);
    DeviceParameterDisplay::lfos(*this);
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyDrive(), QT_TRANSLATE_NOOP("ParameterDisplay", "Drive"));
    DeviceParameterDisplay::percent(*this, Xml::xmlKeyVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity"));

    m_lpf.setMode(CascadedSvf::Mode::LowPass);
    m_lpf.setOrder(2);
    m_lpf.setResonance(ButterworthResonance);
    m_hpf.setMode(CascadedSvf::Mode::HighPass);
    m_hpf.setOrder(2);
    m_hpf.setResonance(ButterworthResonance);

    KickSynthEdmDevice::syncParameters();
}

KickSynthEdmDevice::~KickSynthEdmDevice() = default;

std::string KickSynthEdmDevice::name() const
{
    return m_name;
}

std::string KickSynthEdmDevice::category() const
{
    return Xml::xmlValueDrums().toStdString();
}

std::string KickSynthEdmDevice::typeName() const
{
    return Constants::kickSynthEdmDeviceName().toStdString();
}

std::string KickSynthEdmDevice::typeIdString()
{
    return "8e3b1f62-4c7a-4d95-b0e1-6a2f9d47c381";
}

std::string KickSynthEdmDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> KickSynthEdmDevice::deviceMidiCcControllers() const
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

Device::AutomatableParameterList KickSynthEdmDevice::automatableParameters() const
{
    // A layer's parameters are a target of their own, as a drum kit's pads are: both layers have the
    // same names, and the group is what tells them apart
    auto list = Device::automatableParameters();
    for (auto && entry : list) {
        if (const auto layer = layerOf(entry.key); layer) {
            entry.groupName = std::string { "Layer " } + static_cast<char>('A' + *layer);
        }
    }
    // The device's own first, then layer A's and layer B's
    std::ranges::stable_sort(list, {}, [](auto && entry) {
        const auto layer = layerOf(entry.key);
        return layer ? static_cast<int>(*layer) + 1 : 0;
    });
    return list;
}

bool KickSynthEdmDevice::supportsOctave() const
{
    return false;
}

void KickSynthEdmDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_transposeSemitones = m_chromatic ? std::clamp(static_cast<double>(static_cast<int>(note) - RootNote), -MaxChromaticSemitones, MaxChromaticSemitones) : 0.0;
    const double raw { static_cast<double>(velocity) / 127.0 };
    const double sensitivity { static_cast<double>(m_velocitySensitivity) };
    const double level { (1.0 - sensitivity) + sensitivity * raw };
    const double stageRate { static_cast<double>(sampleRate()) * m_oversampleFactor };
    for (auto && layer : m_layers) {
        // Struck before the first block, a layer keeps the rate it was made with
        if (stageRate > 0.0) {
            layer.setSampleRate(stageRate);
        }
        layer.trigger(level, m_transposeSemitones);
    }
    if (!m_lfoFreeRun) {
        m_lfo.trigger();
        if (m_lfoWaveform == Lfo::Waveform::Random) {
            m_lfo.stepRandom();
        }
        // Read at once, so that the hit starts where the LFO starts rather than where it was
        m_lfoCountdown = 0;
    }
    m_elapsedFrames = 0;
    m_struck = true;
}

void KickSynthEdmDevice::processDeviceMidiNoteOff(uint8_t)
{
    // A kick is struck rather than held: the layers' envelopes run to their end
}

void KickSynthEdmDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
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

void KickSynthEdmDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && layer : m_layers) {
        layer.reset();
    }
}

void KickSynthEdmDevice::updateDriveCache()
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

double KickSynthEdmDevice::outputDrive(double input) const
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

void KickSynthEdmDevice::configureLfo(double bpm)
{
    m_lfo.setWaveform(m_lfoWaveform);
    m_lfo.setMode(m_lfoMode);
    // 1/1 (whole note) at the top of the travel (1.0) and 1/4 at 0.25 when synced to tempo
    m_lfo.setFrequency(m_lfoMode == Lfo::Mode::BPM
                         ? (bpm / 60.0) * (0.25 / std::max(0.0001, static_cast<double>(m_lfoRate)))
                         : ParameterMapper::mapLfoFrequency(m_lfoRate, 0.05, 20.0));
    m_lfo.setRateDivider(m_lfoRateDivider);
}

void KickSynthEdmDevice::applyLfo(double lfoValue)
{
    const float offset { static_cast<float>(lfoValue * m_lfoIntensity) };
    const auto moved = [offset](float basePos) {
        return std::clamp(basePos + offset, 0.0f, 1.0f);
    };

    m_drive = static_cast<double>(m_baseDrivePos);
    m_lpfCutoff = m_baseLpfCutoffPos;

    bool touchA { false };
    bool touchB { false };
    KickEdmLayer::Settings settingsA { m_layerSettings.at(0) };
    KickEdmLayer::Settings settingsB { m_layerSettings.at(1) };

    switch (m_lfoTarget) {
    case LfoTarget::Tune:
        settingsA.tuneHz = ParameterMapper::mapExponential(moved(m_baseTunePos.at(0)), MinTuneHz, MaxTuneHz);
        settingsB.tuneHz = ParameterMapper::mapExponential(moved(m_baseTunePos.at(1)), MinTuneHz, MaxTuneHz);
        touchA = true;
        touchB = true;
        break;
    case LfoTarget::TuneA:
        settingsA.tuneHz = ParameterMapper::mapExponential(moved(m_baseTunePos.at(0)), MinTuneHz, MaxTuneHz);
        touchA = true;
        break;
    case LfoTarget::TuneB:
        settingsB.tuneHz = ParameterMapper::mapExponential(moved(m_baseTunePos.at(1)), MinTuneHz, MaxTuneHz);
        touchB = true;
        break;
    case LfoTarget::PitchDepthA:
        settingsA.pitchDepthSemitones = static_cast<double>(moved(m_basePitchDepthPos.at(0))) * MaxPitchDepthSemitones;
        touchA = true;
        break;
    case LfoTarget::PitchDepthB:
        settingsB.pitchDepthSemitones = static_cast<double>(moved(m_basePitchDepthPos.at(1))) * MaxPitchDepthSemitones;
        touchB = true;
        break;
    case LfoTarget::ShapeA:
        settingsA.shape = static_cast<double>(moved(m_baseShapePos.at(0)));
        touchA = true;
        break;
    case LfoTarget::ShapeB:
        settingsB.shape = static_cast<double>(moved(m_baseShapePos.at(1)));
        touchB = true;
        break;
    case LfoTarget::DecayA:
        settingsA.decaySeconds = ParameterMapper::mapExponential(moved(m_baseDecayPos.at(0)), MinDecayMs, MaxDecayMs) / 1000.0;
        touchA = true;
        break;
    case LfoTarget::DecayB:
        settingsB.decaySeconds = ParameterMapper::mapExponential(moved(m_baseDecayPos.at(1)), MinDecayMs, MaxDecayMs) / 1000.0;
        touchB = true;
        break;
    case LfoTarget::BeaterTuneA:
        settingsA.beaterTuneHz = ParameterMapper::mapExponential(moved(m_baseBeaterTunePos.at(0)), MinBeaterTuneHz, MaxBeaterTuneHz);
        touchA = true;
        break;
    case LfoTarget::BeaterTuneB:
        settingsB.beaterTuneHz = ParameterMapper::mapExponential(moved(m_baseBeaterTunePos.at(1)), MinBeaterTuneHz, MaxBeaterTuneHz);
        touchB = true;
        break;
    case LfoTarget::LevelA:
        settingsA.level = static_cast<double>(moved(m_baseLevelPos.at(0)));
        touchA = true;
        break;
    case LfoTarget::LevelB:
        settingsB.level = static_cast<double>(moved(m_baseLevelPos.at(1)));
        touchB = true;
        break;
    case LfoTarget::Drive:
        m_drive = static_cast<double>(moved(m_baseDrivePos));
        break;
    case LfoTarget::LpfCutoff:
        m_lpfCutoff = moved(m_baseLpfCutoffPos);
        break;
    case LfoTarget::Count:
        break;
    }

    if (touchA) {
        m_layers.at(0).setSettings(settingsA);
    }
    if (touchB) {
        m_layers.at(1).setSettings(settingsB);
    }
    updateDriveCache();
    m_lpf.setCutoff(static_cast<double>(m_lpfCutoff));
}

void KickSynthEdmDevice::publishLfoLeds()
{
    // Without Free Run every hit restarts the LFO, and with nothing sounding there is none to show
    publishLfoLed(0, m_lfoFreeRun || hasActiveAudio() ? m_lfo.shapeValue() : LfoLedDark);
}

void KickSynthEdmDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const uint8_t factor { clampOversampleFactor(context.oversampleFactor) };
    m_oversampleFactor = factor;

    const double baseRate { static_cast<double>(context.sampleRate) };
    const double stageRate { baseRate * factor };
    for (auto && layer : m_layers) {
        layer.setSampleRate(stageRate);
    }
    m_lfo.setSampleRate(baseRate);
    configureLfo(context.bpm);
    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);
    m_lpf.setSampleRate(baseRate);
    m_hpf.setSampleRate(baseRate);
    m_lpf.setCutoff(static_cast<double>(m_lpfCutoff));
    m_hpf.setCutoff(static_cast<double>(m_hpfCutoff));
    m_panner.setPan(static_cast<double>(panInternal()));

    const double gain { linearGainInternal() * OutputGain };
    const bool modulated { std::abs(m_lfoIntensity) > 0.0 };

    for (uint32_t i = 0; i < context.frameCount; i++) {
        if (modulated && m_lfoCountdown-- == 0) {
            m_lfoCountdown = LfoControlPeriod - 1;
            applyLfo(m_lfo.nextSample());
            m_lfo.advance(LfoControlPeriod - 1);
        }

        double sample { 0.0 };
        if (factor == 1) {
            for (auto && layer : m_layers) {
                sample += layer.nextSample();
            }
            sample = outputDrive(sample);
        } else {
            std::array<float, 4> high {};
            for (uint8_t k = 0; k < factor; k++) {
                double s { 0.0 };
                for (auto && layer : m_layers) {
                    s += layer.nextSample();
                }
                high[k] = static_cast<float>(outputDrive(s));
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
    if (!modulated && m_lfoFreeRun) {
        // Nothing to move, but the LFO keeps its place for when there is
        m_lfo.advance(context.frameCount);
    }
    m_elapsedFrames += context.frameCount;
    publishLfoLeds();
}

std::optional<double> KickSynthEdmDevice::elapsedSeconds() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (!m_struck || !hasActiveAudio() || sampleRate() <= 0.0) {
        return {};
    }
    return static_cast<double>(m_elapsedFrames) / sampleRate();
}

bool KickSynthEdmDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return std::ranges::any_of(m_layers, &KickEdmLayer::isActive);
}

void KickSynthEdmDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void KickSynthEdmDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && layer : m_layers) {
        layer.reset();
    }
    m_lfo.reset();
    m_lfoCountdown = 0;
    m_lpf.reset();
    m_hpf.reset();
    m_decimator.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
    m_struck = false;
}

void KickSynthEdmDevice::serializeToXml(ProjectWriter & writer) const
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

void KickSynthEdmDevice::deserializeFromXml(ProjectReader & reader)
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

void KickSynthEdmDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void KickSynthEdmDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = KickSynthEdmPresets::presets();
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

        for (auto && [name, presetValue] : presets.at(static_cast<size_t>(index)).parameters) {
            if (const auto p = parameter(name); p) {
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

void KickSynthEdmDevice::copyLayer(size_t sourceLayer, size_t targetLayer)
{
    if (sourceLayer >= LayerCount || targetLayer >= LayerCount || sourceLayer == targetLayer) {
        return;
    }

    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        const auto copyParam { [this, sourceLayer, targetLayer](const QString & key) {
            const auto src { parameter(layerKey(sourceLayer, key)) };
            const auto dst { parameter(layerKey(targetLayer, key)) };
            if (src && dst) {
                dst->get().setValue(src->get().value());
            }
        } };
        for (const auto & param : layerParameters()) {
            copyParam(param.key);
        }
        copyParam(Xml::xmlKeyEnabled());
        copyParam(Xml::xmlKeyBodyEnabled());
        copyParam(Xml::xmlKeyBeaterEnabled());
        copyParam(Xml::xmlKeyClickEnabled());
        copyParam(Xml::xmlKeyPolarity());
        syncParameters();
    }

    emit dataChanged();
}

float KickSynthEdmDevice::value(const std::string & key) const
{
    if (const auto p = parameter(key); p) {
        return p->get().value();
    }
    return 0.0f;
}

double KickSynthEdmDevice::unitsOf(const std::string & key, std::optional<float> position) const
{
    if (const auto p = parameter(key); p && p->get().display()) {
        return p->get().display()->toUnits(static_cast<double>(position.value_or(p->get().value())));
    }
    return static_cast<double>(position.value_or(value(key)));
}

float KickSynthEdmDevice::knob(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return shownParameterValue(key, value(key.toStdString()));
}

void KickSynthEdmDevice::setKnob(const QString & key, float knobValue)
{
    setContinuousParameterValue(key.toStdString(), knobValue);
}

int KickSynthEdmDevice::discrete(const QString & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (const auto p = parameter(key.toStdString()); p) {
        return p->get().xmlValue();
    }
    return 0;
}

void KickSynthEdmDevice::setDiscrete(const QString & key, int discreteValue)
{
    setDiscreteParameterValue(key.toStdString(), discreteValue);
}

KickEdmLayer::Settings KickSynthEdmDevice::layerSettings(size_t layer, const std::optional<std::pair<QString, float>> & modulation) const
{
    const auto position = [&](const QString & key) -> std::optional<float> {
        if (modulation && modulation->first == key) {
            return modulation->second;
        }
        return {};
    };
    const auto units = [&](const QString & key) {
        return unitsOf(layerKey(layer, key), position(key));
    };
    const auto knobOf = [&](const QString & key) {
        return static_cast<double>(position(key).value_or(value(layerKey(layer, key))));
    };

    KickEdmLayer::Settings settings;
    settings.enabled = value(layerKey(layer, Xml::xmlKeyEnabled())) >= 0.5f;
    settings.bodyEnabled = value(layerKey(layer, Xml::xmlKeyBodyEnabled())) >= 0.5f;
    settings.beaterEnabled = value(layerKey(layer, Xml::xmlKeyBeaterEnabled())) >= 0.5f;
    settings.clickEnabled = value(layerKey(layer, Xml::xmlKeyClickEnabled())) >= 0.5f;

    settings.tuneHz = units(Xml::xmlKeyTune());
    settings.shape = percentOf(units(Xml::xmlKeyShape()));
    settings.startPhaseDegrees = units(Xml::xmlKeyPhase());
    settings.pitchDepthSemitones = units(Xml::xmlKeyPitchDepth());
    settings.pitchTimeSeconds = secondsOf(units(Xml::xmlKeyPitchDecay()));
    settings.pitchCurve = percentOf(units(Xml::xmlKeyPitchCurve()));
    settings.bodyLevel = percentOf(units(Xml::xmlKeyBodyLevel()));

    settings.attackSeconds = secondsOf(units(Xml::xmlKeyAttack()));
    settings.holdSeconds = secondsOf(units(Xml::xmlKeyHold()));
    settings.decaySeconds = secondsOf(units(Xml::xmlKeyDecay()));
    settings.decayCurve = percentOf(units(Xml::xmlKeyCurve()));

    settings.beaterLevel = percentOf(units(Xml::xmlKeyBeaterLevel()));
    settings.beaterTuneHz = units(Xml::xmlKeyBeaterTune());
    settings.beaterDecaySeconds = secondsOf(units(Xml::xmlKeyBeaterDecay()));
    settings.beaterSpread = percentOf(units(Xml::xmlKeyBeaterSpread()));
    settings.beaterDropSemitones = units(Xml::xmlKeyBeaterDrop());

    settings.clickLevel = percentOf(units(Xml::xmlKeyClickLevel()));
    settings.clickNoise = percentOf(units(Xml::xmlKeyClickNoise()));
    settings.clickToneHz = units(Xml::xmlKeyClickTone());
    settings.clickLengthSeconds = secondsOf(units(Xml::xmlKeyClickLength()));

    settings.drive = percentOf(units(Xml::xmlKeyDrive()));
    // The filters take their knob position, which is what CascadedSvf sweeps over
    settings.lpfCutoff = knobOf(Xml::xmlKeyLpfCutoff());
    settings.hpfCutoff = knobOf(Xml::xmlKeyHpfCutoff());
    settings.level = percentOf(units(Xml::xmlKeyLevel()));
    settings.offsetSeconds = secondsOf(units(Xml::xmlKeyOffset()));
    settings.polarityInverted = value(layerKey(layer, Xml::xmlKeyPolarity())) >= 0.5f;
    return settings;
}

void KickSynthEdmDevice::syncParameters()
{
    Device::syncParameters();
    for (size_t layer = 0; layer < LayerCount; layer++) {
        m_layerSettings.at(layer) = layerSettings(layer, {});
        m_layers.at(layer).setSettings(m_layerSettings.at(layer));
        m_baseTunePos.at(layer) = value(layerKey(layer, Xml::xmlKeyTune()));
        m_basePitchDepthPos.at(layer) = value(layerKey(layer, Xml::xmlKeyPitchDepth()));
        m_baseShapePos.at(layer) = value(layerKey(layer, Xml::xmlKeyShape()));
        m_baseDecayPos.at(layer) = value(layerKey(layer, Xml::xmlKeyDecay()));
        m_baseBeaterTunePos.at(layer) = value(layerKey(layer, Xml::xmlKeyBeaterTune()));
        m_baseLevelPos.at(layer) = value(layerKey(layer, Xml::xmlKeyLevel()));
    }
    m_baseDrivePos = value(Xml::xmlKeyDrive().toStdString());
    m_baseLpfCutoffPos = value(Xml::xmlKeyLpfCutoff().toStdString());
    m_drive = percentOf(unitsOf(Xml::xmlKeyDrive().toStdString()));
    m_driveMode = static_cast<DriveMode>(std::clamp(discrete(Xml::xmlKeyDriveMode()), 0, static_cast<int>(DriveMode::Count) - 1));
    updateDriveCache();
    m_lpfCutoff = m_baseLpfCutoffPos;
    m_hpfCutoff = value(Xml::xmlKeyHpfCutoff().toStdString());
    m_chromatic = value(Xml::xmlKeyChromaticMode().toStdString()) >= 0.5f;
    m_velocitySensitivity = value(Xml::xmlKeyVelocitySensitivity().toStdString());
    m_lfoWaveform = static_cast<Lfo::Waveform>(discrete(Xml::xmlKeyLfoWaveform()));
    m_lfoMode = static_cast<Lfo::Mode>(discrete(Xml::xmlKeyLfoMode()));
    m_lfoRate = value(Xml::xmlKeyLfoRate().toStdString());
    m_lfoRateDivider = std::clamp(discrete(Xml::xmlKeyLfoRateDivider()), 1, Lfo::MaxRateDivider);
    m_lfoTarget = static_cast<LfoTarget>(std::clamp(discrete(Xml::xmlKeyLfoTarget()), 0, static_cast<int>(LfoTarget::Count) - 1));
    m_lfoIntensity = ParameterMapper::mapCubicCentered((static_cast<double>(value(Xml::xmlKeyLfoIntensity().toStdString())) - 0.5) * 2.0, -1.0, 1.0);
    m_lfoFreeRun = value(Xml::xmlKeyLfoFreeRun().toStdString()) >= 0.5f;
}

double KickSynthEdmDevice::ampAttackSeconds(size_t layer) const
{
    return m_layerSettings.at(layer).attackSeconds;
}

double KickSynthEdmDevice::ampHoldSeconds(size_t layer) const
{
    return m_layerSettings.at(layer).holdSeconds;
}

double KickSynthEdmDevice::ampDecaySeconds(size_t layer) const
{
    return m_layerSettings.at(layer).decaySeconds;
}

double KickSynthEdmDevice::ampCurve(size_t layer) const
{
    return m_layerSettings.at(layer).decayCurve;
}

std::vector<std::string> KickSynthEdmDevice::modulationPriority() const
{
    return {
        layerKey(0, Xml::xmlKeyDecay()),
        layerKey(0, Xml::xmlKeyTune()),
        layerKey(0, Xml::xmlKeyPitchDepth()),
        layerKey(0, Xml::xmlKeyBeaterLevel()),
        layerKey(0, Xml::xmlKeyClickLevel()),
        layerKey(1, Xml::xmlKeyLevel()),
        Xml::xmlKeyDrive().toStdString(),
        Xml::xmlKeyLpfCutoff().toStdString(),
        Xml::xmlKeyHpfCutoff().toStdString()
    };
}

std::vector<std::string> KickSynthEdmDevice::modulationWheelTargets() const
{
    return { layerKey(0, Xml::xmlKeyDecay()) };
}

} // namespace noteahead
