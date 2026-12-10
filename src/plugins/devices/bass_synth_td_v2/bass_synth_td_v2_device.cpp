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

#include "bass_synth_td_v2_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "bass_synth_td_v2_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

inline double fastTanh(double x)
{
    if (x <= -4.2) {
        return -1.0;
    }
    if (x >= 4.2) {
        return 1.0;
    }
    const double x2 { x * x };
    const double a { x * (945.0 + x2 * (105.0 + x2)) };
    const double b { 945.0 + x2 * (420.0 + 15.0 * x2) };
    return std::clamp(a / b, -1.0, 1.0);
}

double polyBlep(double t, double dt)
{
    if (dt <= 0.0) {
        return 0.0;
    }
    if (t < dt) {
        const double normalizedT { t / dt };
        return normalizedT + normalizedT - normalizedT * normalizedT - 1.0;
    }
    if (t > 1.0 - dt) {
        const double normalizedT { (t - 1.0) / dt };
        return normalizedT * normalizedT + normalizedT + normalizedT + 1.0;
    }
    return 0.0;
}

} // namespace

void BassSynthTdV2Device::Voice::reset()
{
    active = false;
    gateHeld = false;
    vco.reset();
    sub.reset();
    squareCoupling.reset();
    squareEdge.reset();
    acCoupling.reset();
    lastSquareRate = 0.0;
    lastAcRate = 0.0;
    lpf.reset();
    hpf.reset();
    control.reset();
}

void BassSynthTdV2Device::Voice::release()
{
    control.releaseGate();
}

double BassSynthTdV2Device::Voice::nextAcidSquare(double freqHz, double sampleRate)
{
    if (std::abs(sampleRate - lastSquareRate) > 0.1) {
        squareCoupling.calculate(16.0, sampleRate);
        squareEdge.calculate(10000.0, sampleRate);
        lastSquareRate = sampleRate;
    }

    // Pitch-dependent duty curve fitted to TD-3-MO V2/Squ deconvolved recordings
    const double clampedFreq { std::clamp(freqHz, 20.0, 12000.0) };
    const double logF { std::log2(clampedFreq) };
    const double z { (logF - 6.72) / 1.02 };
    const double pw { 0.402 + 0.064 * std::exp(-0.5 * z * z) };

    const double t { vco.phase() };
    const double dt { std::min(freqHz / sampleRate, 0.5) };
    const double saw { (2.0 * t - 1.0) - polyBlep(t, dt) };
    double pulse { (t < pw ? 1.0 : -1.0) - (2.0 * pw - 1.0) };
    pulse += polyBlep(t, dt);
    double t2 { t + (1.0 - pw) };
    if (t2 >= 1.0) {
        t2 -= 1.0;
    }
    pulse -= polyBlep(t2, dt);

    const double raw { (pulse * (0.5 / std::max(pw, 1.0 - pw)) + 0.22 * saw) * 1.04 };
    squareCoupling.process(raw);
    squareEdge.process(squareCoupling.highPass());
    vco.advancePhaseOnly();
    return squareEdge.lowPass();
}

BassSynthTdV2Device::BassSynthTdV2Device(std::string name)
  : m_name { std::move(name) }
{
    addParameter(Parameter(Constants::NahdXml::xmlKeyWaveform().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete));
    addParameter(Parameter(Constants::NahdXml::xmlKeyPitch().toStdString(), 0.5f, -1200, 1200, 0));
    addParameter(Parameter(Constants::NahdXml::xmlKeySubLevel().toStdString(), 0.0f, 0, 10000, 0, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeySubOctave().toStdString(), 1.0f, 1, 2, 1, 1, Parameter::Type::Discrete));

    addParameter(Parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString(), 0.5f, 0, 10000, 5000, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyLpfResonance().toStdString(), 0.0f, 0, 10000, 0, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyEnvMod().toStdString(), 0.5f, 0, 10000, 5000, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyDecay().toStdString(), 0.5f, 0, 10000, 5000, 100));

    addParameter(Parameter(Constants::NahdXml::xmlKeyAccent().toStdString(), 0.5f, 0, 10000, 5000, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeySlide().toStdString(), 0.0f, 0, 10000, 0, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), 2.0f, 0, 24, 2, 1, Parameter::Type::Discrete));

    addParameter(Parameter(Constants::NahdXml::xmlKeyDistDrive().toStdString(), 0.0f, 0, 10000, 0, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyDistTone().toStdString(), 0.5f, 0, 10000, 5000, 100));
    addParameter(Parameter(Constants::NahdXml::xmlKeyDistLevel().toStdString(), 1.0f, 0, 10000, 10000, 100));

    m_voice.vco.setWaveform(PolyBlepOscillator::Waveform::Saw);
    m_voice.sub.setWaveform(PolyBlepOscillator::Waveform::Square);

    m_voice.hpf.setMode(CascadedSvf::Mode::HighPass);

    BassSynthTdV2Device::syncParameters();

    DeviceParameterDisplay::filters(*this);
    DeviceParameterDisplay::cents(*this, Constants::NahdXml::xmlKeyPitch(), QT_TRANSLATE_NOOP("ParameterDisplay", "Tuning"), 1200.0);
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyEnvMod(), QT_TRANSLATE_NOOP("ParameterDisplay", "Env Mod"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyDecay(), QT_TRANSLATE_NOOP("ParameterDisplay", "Decay"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyAccent(), QT_TRANSLATE_NOOP("ParameterDisplay", "Accent"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeySlide(), QT_TRANSLATE_NOOP("ParameterDisplay", "Slide"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeySubLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Sub Level"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyDistDrive(), QT_TRANSLATE_NOOP("ParameterDisplay", "Distortion Drive"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyDistTone(), QT_TRANSLATE_NOOP("ParameterDisplay", "Distortion Tone"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyDistLevel(), QT_TRANSLATE_NOOP("ParameterDisplay", "Distortion Level"));
}

BassSynthTdV2Device::~BassSynthTdV2Device() = default;

std::string BassSynthTdV2Device::name() const
{
    return m_name;
}

std::string BassSynthTdV2Device::category() const
{
    return Constants::NahdXml::xmlValueSynths().toStdString();
}

std::string BassSynthTdV2Device::typeName() const
{
    return Constants::bassSynthTdV2DeviceName().toStdString();
}

std::string BassSynthTdV2Device::typeIdString()
{
    return "d4e8b2c1-7a3f-4c9e-8b51-2f6a9e4c3d18";
}

std::string BassSynthTdV2Device::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> BassSynthTdV2Device::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SoundController5), "LPF" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF" }
    };
}

void BassSynthTdV2Device::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOn(note, velocity);
}

void BassSynthTdV2Device::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOff(note);
}

void BassSynthTdV2Device::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed { false };
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float val { static_cast<float>(value) / 127.0f };

            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) {
                m_lpfCutoff = val;
                if (auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) {
                m_hpfCutoff = val;
                if (auto p = parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void BassSynthTdV2Device::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pitchBend = value;
}

void BassSynthTdV2Device::processMidiProgramChange(uint8_t program, uint8_t)
{
    applyPreset(program, false);
}

void BassSynthTdV2Device::loadPreset(int index)
{
    applyPreset(index, true);
}

void BassSynthTdV2Device::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = BassSynthTdV2Presets::presets();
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

        for (auto && [name, value] : presets[index].parameters) {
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

void BassSynthTdV2Device::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (m_voice.active) {
        m_voice.gateHeld = false;
        m_voice.release();
    }
}

void BassSynthTdV2Device::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    // Minimum 2x internal oversampling ensures Newton-Raphson diode-ladder accuracy and anti-aliasing
    const uint8_t oversampleFactor { std::max<uint8_t>(2, clampOversampleFactor(context.oversampleFactor)) };
    const uint32_t oversampledRate { context.sampleRate * oversampleFactor };
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (!m_voice.active) {
        return;
    }

    m_voice.vco.setSampleRate(oversampledRate);
    m_voice.sub.setSampleRate(oversampledRate);
    m_voice.lpf.setSampleRate(oversampledRate);
    m_voice.hpf.setSampleRate(oversampledRate);
    m_voice.control.setSampleRate(oversampledRate);
    m_voice.control.setParameters(m_decay, m_envMod, m_accent, m_slide, m_lpfResonance);

    if (std::abs(static_cast<double>(oversampledRate) - m_voice.lastAcRate) > 0.1) {
        m_voice.acCoupling.calculate(AcCouplingHz, oversampledRate);
        m_voice.lastAcRate = oversampledRate;
    }

    m_voice.lpf.setDrive(m_distDrive * 0.5);

    if (m_distDrive > 0.0f) {
        if (std::abs(m_distTone - m_lastDistTone) > 1.0e-6f || oversampledRate != m_lastDistToneRate) {
            const double toneHz { ParameterMapper::mapLogFrequency(m_distTone, 500.0, 16000.0) };
            m_distToneFilter.calculate(toneHz, oversampledRate);
            m_lastDistTone = m_distTone;
            m_lastDistToneRate = oversampledRate;
        }
    } else {
        m_distToneFilter.reset();
    }

    const double mixNorm { 1.0 / (1.0 + 0.5 * static_cast<double>(m_subLevel)) };
    const double baseCutoff { static_cast<double>(m_lpfCutoff) };

    const double panAngle { static_cast<double>(panInternal()) * std::numbers::pi * 0.5 };
    const auto panLeft { static_cast<float>(std::cos(panAngle)) };
    const auto panRight { static_cast<float>(std::sin(panAngle)) };

    const double pbOffset { (static_cast<double>(m_pitchBend) - 8192.0) / 8192.0 * (m_pitchBendRange / 12.0) };
    const double combinedPitchRatio { m_vcoBasePitchRatio * std::exp2(pbOffset) };

    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);

    const bool useHpf { m_hpfCutoff > 0.0001f };
    if (useHpf) {
        m_voice.hpf.setCutoff(m_hpfCutoff);
    } else {
        m_voice.hpf.reset();
    }

    bool voiceSilent { false };

    for (uint32_t i { 0 }; i < context.frameCount; i++) {
        float l[4] { 0.0f, 0.0f, 0.0f, 0.0f };
        float r[4] { 0.0f, 0.0f, 0.0f, 0.0f };

        for (uint8_t os { 0 }; os < oversampleFactor; os++) {
            const auto ctrl { m_voice.control.process() };
            voiceSilent = ctrl.isSilent;

            const double vcoFreq { ctrl.pitchFreqHz * combinedPitchRatio };
            m_voice.vco.setFrequency(vcoFreq);

            double subVal { 0.0 };
            if (m_subLevel >= 0.001f) {
                m_voice.sub.setFrequency(vcoFreq * m_subBasePitchRatio);
                subVal = m_voice.sub.nextSample() * m_subLevel;
            }

            const double vcoVal { m_waveform == PolyBlepOscillator::Waveform::Square
                                    ? m_voice.nextAcidSquare(vcoFreq, oversampledRate)
                                    : m_voice.vco.nextSample() };

            const double rawMix { (vcoVal + subVal) * mixNorm };
            m_voice.acCoupling.process(rawMix);
            const double mix { m_voice.acCoupling.highPass() };

            m_voice.lpf.setResonance(std::clamp(static_cast<double>(m_lpfResonance) + ctrl.resonanceBoost, 0.0, 1.0));
            m_voice.lpf.setCutoff(std::clamp(baseCutoff + ctrl.cutoffMod, 0.0, 1.0));

            const float lpfOut { m_voice.lpf.process(static_cast<float>(mix)) };
            const double filtered { useHpf ? static_cast<double>(m_voice.hpf.process(lpfOut)) : static_cast<double>(lpfOut) };

            // BA662-style OTA VCA with gentle soft saturation on accented peaks
            const double rawVca { filtered * ctrl.ampEnv * static_cast<double>(m_voice.velocity) };
            double vcaOut { VcaSaturationHeadroom * fastTanh(rawVca / VcaSaturationHeadroom) };

            if (m_distDrive > 0.0f) {
                constexpr double AsymRail { 0.65 };
                const double drive { 1.0 + static_cast<double>(m_distDrive) * 8.0 };
                const double x { vcaOut * drive };
                const double shaped { x >= 0.0 ? fastTanh(x) : AsymRail * fastTanh(x / AsymRail) };
                m_distToneFilter.process(shaped);
                const double distOut { m_distToneFilter.lowPass() * static_cast<double>(m_distLevel) };
                const double wet { std::clamp(static_cast<double>(m_distDrive) * 10.0, 0.0, 1.0) };
                vcaOut = std::lerp(vcaOut, distOut, wet);
            }

            const auto finalSample { static_cast<float>(vcaOut * static_cast<double>(linearGainInternal())) };

            l[os] = finalSample * panLeft;
            r[os] = finalSample * panRight;
        }

        const double outL { m_downsamplerL.process(l, oversampleFactor) };
        const double outR { m_downsamplerR.process(r, oversampleFactor) };

        context.buffer[i * 2] += m_dcBlockerL.process(outL);
        context.buffer[i * 2 + 1] += m_dcBlockerR.process(outR);
    }

    if (voiceSilent) {
        m_voice.active = false;
    }
}

bool BassSynthTdV2Device::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_voice.active;
}

void BassSynthTdV2Device::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void BassSynthTdV2Device::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_voice.reset();
    m_downsamplerL.reset();
    m_downsamplerR.reset();
    m_distToneFilter.reset();
    m_lastDistTone = -1.0f;
    m_lastDistToneRate = 0;
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
}

void BassSynthTdV2Device::serializeToXml(ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeEndElement();
}

void BassSynthTdV2Device::deserializeFromXml(ProjectReader & reader)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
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
                    insertEffectRack().deserializeEffectsFromXml(reader);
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

void BassSynthTdV2Device::handleNoteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0) {
        handleNoteOff(note);
        return;
    }

    const bool hasAccent { velocity > 100 };
    const float vel { static_cast<float>(velocity) / 127.0f };
    const bool legatoSlide { m_voice.active && m_voice.gateHeld && m_slide > 0.0f };

    m_voice.note = note;
    m_voice.velocity = vel;
    m_voice.gateHeld = true;

    if (!m_voice.active) {
        m_distToneFilter.reset();
        m_downsamplerL.reset();
        m_downsamplerR.reset();
        m_voice.active = true;
    }

    // Ensure sampleRate/params are current before computing attack pulse duration
    const uint32_t effectiveRate { std::max<uint32_t>(1u, sampleRate()) * 2u };
    m_voice.control.setSampleRate(effectiveRate);
    m_voice.control.setParameters(m_decay, m_envMod, m_accent, m_slide, m_lpfResonance);
    m_voice.control.triggerNote(note, hasAccent, legatoSlide);
}

void BassSynthTdV2Device::handleNoteOff(uint8_t note)
{
    if (m_voice.active && m_voice.note == note) {
        m_voice.gateHeld = false;
        m_voice.release();
    }
}

void BassSynthTdV2Device::syncParameters()
{
    Device::syncParameters();
    if (auto p = parameter(Constants::NahdXml::xmlKeyWaveform().toStdString()); p)
        m_waveform = static_cast<PolyBlepOscillator::Waveform>(p->get().xmlValue());
    if (auto p = parameter(Constants::NahdXml::xmlKeyPitch().toStdString()); p)
        m_tuning = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeySubLevel().toStdString()); p)
        m_subLevel = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeySubOctave().toStdString()); p)
        m_subOctave = static_cast<int>(p->get().xmlValue());

    if (auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p)
        m_lpfCutoff = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyLpfResonance().toStdString()); p)
        m_lpfResonance = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p)
        m_hpfCutoff = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyEnvMod().toStdString()); p)
        m_envMod = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyDecay().toStdString()); p)
        m_decay = p->get().value();

    if (auto p = parameter(Constants::NahdXml::xmlKeyAccent().toStdString()); p)
        m_accent = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeySlide().toStdString()); p)
        m_slide = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyPitchBendRange().toStdString()); p)
        m_pitchBendRange = static_cast<int>(p->get().xmlValue());

    if (auto p = parameter(Constants::NahdXml::xmlKeyDistDrive().toStdString()); p)
        m_distDrive = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyDistTone().toStdString()); p)
        m_distTone = p->get().value();
    if (auto p = parameter(Constants::NahdXml::xmlKeyDistLevel().toStdString()); p)
        m_distLevel = p->get().value();

    const double tuningOffset { ParameterMapper::mapCubicCentered(m_tuning * 2.0 - 1.0, -1200, 1200) };
    m_vcoBasePitchRatio = std::exp2(tuningOffset / 1200.0);
    m_subBasePitchRatio = 1.0 / std::exp2(static_cast<double>(m_subOctave));

    m_voice.vco.setWaveform(m_waveform);
    m_voice.control.setParameters(m_decay, m_envMod, m_accent, m_slide, m_lpfResonance);
}

PolyBlepOscillator::Waveform BassSynthTdV2Device::waveform() const
{
    return m_waveform;
}

void BassSynthTdV2Device::setWaveform(PolyBlepOscillator::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyWaveform().toStdString(), static_cast<int>(wave));
}

float BassSynthTdV2Device::tuning() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyPitch(), m_tuning);
}

void BassSynthTdV2Device::setTuning(float tuning)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyPitch().toStdString(), tuning);
}

float BassSynthTdV2Device::subLevel() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeySubLevel(), m_subLevel);
}

void BassSynthTdV2Device::setSubLevel(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeySubLevel().toStdString(), level);
}

int BassSynthTdV2Device::subOctave() const
{
    return m_subOctave;
}

void BassSynthTdV2Device::setSubOctave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeySubOctave().toStdString(), octave);
}

float BassSynthTdV2Device::lpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void BassSynthTdV2Device::setLpfCutoff(float cutoff)
{
    bool changed { false };
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p) {
            p->get().setValue(cutoff);
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float BassSynthTdV2Device::lpfResonance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfResonance(), m_lpfResonance);
}

void BassSynthTdV2Device::setLpfResonance(float resonance)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLpfResonance().toStdString(), resonance);
}

float BassSynthTdV2Device::hpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void BassSynthTdV2Device::setHpfCutoff(float cutoff)
{
    bool changed { false };
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (auto p = parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p) {
            p->get().setValue(cutoff);
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float BassSynthTdV2Device::envMod() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyEnvMod(), m_envMod);
}

void BassSynthTdV2Device::setEnvMod(float mod)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyEnvMod().toStdString(), mod);
}

float BassSynthTdV2Device::decay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDecay(), m_decay);
}

void BassSynthTdV2Device::setDecay(float decay)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDecay().toStdString(), decay);
}

float BassSynthTdV2Device::accent() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAccent(), m_accent);
}

void BassSynthTdV2Device::setAccent(float accent)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyAccent().toStdString(), accent);
}

float BassSynthTdV2Device::slide() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeySlide(), m_slide);
}

void BassSynthTdV2Device::setSlide(float slide)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeySlide().toStdString(), slide);
}

int BassSynthTdV2Device::pitchBendRange() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_pitchBendRange;
}

void BassSynthTdV2Device::setPitchBendRange(int range)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), range);
}

float BassSynthTdV2Device::currentPitchBendOffset() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return (static_cast<float>(m_pitchBend) - 8192.0f) / 8192.0f * static_cast<float>(m_pitchBendRange);
}

float BassSynthTdV2Device::distDrive() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDistDrive(), m_distDrive);
}

void BassSynthTdV2Device::setDistDrive(float drive)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDistDrive().toStdString(), drive);
}

float BassSynthTdV2Device::distTone() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDistTone(), m_distTone);
}

void BassSynthTdV2Device::setDistTone(float tone)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDistTone().toStdString(), tone);
}

float BassSynthTdV2Device::distLevel() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDistLevel(), m_distLevel);
}

void BassSynthTdV2Device::setDistLevel(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDistLevel().toStdString(), level);
}

std::vector<std::string> BassSynthTdV2Device::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyLpfCutoff().toStdString(),
        NahdXml::xmlKeyLpfResonance().toStdString(),
        NahdXml::xmlKeyEnvMod().toStdString(),
        NahdXml::xmlKeyDecay().toStdString(),
        NahdXml::xmlKeyAccent().toStdString(),
        NahdXml::xmlKeyDistDrive().toStdString(),
        NahdXml::xmlKeySlide().toStdString(),
        NahdXml::xmlKeySubLevel().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString()
    };
}

std::vector<std::string> BassSynthTdV2Device::modulationWheelTargets() const
{
    return { Constants::NahdXml::xmlKeyLpfCutoff().toStdString() };
}

} // namespace noteahead
