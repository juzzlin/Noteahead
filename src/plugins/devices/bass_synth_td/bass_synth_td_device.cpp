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

#include "bass_synth_td_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "bass_synth_td_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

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

void BassSynthTdDevice::Voice::reset()
{
    active = false;
    gateHeld = false;
    accentSweep = 0.0;
    // The sub is a pulse, and the 303 square carries coupling/edge state of its own, so clear
    // every stage cleanly when the voice is explicitly reset.
    vco.reset();
    sub.reset();
    squareCoupling.reset();
    squareEdge.reset();
    lastSquareRate = 0.0;
    lpf.reset();
    hpf.reset();
    filterEg.reset();
    ampEg.reset();
    glideFrequency = 0.0;
}

void BassSynthTdDevice::Voice::release()
{
    filterEg.release();
    ampEg.release();
}

double BassSynthTdDevice::Voice::nextAcidSquare(double freqHz, double sampleRate)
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

BassSynthTdDevice::BassSynthTdDevice(std::string name)
  : m_name { std::move(name) }
{
    // Initialize Parameters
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

    m_voice.filterEg.setSustainLevel(0.0);
    m_voice.filterEg.setAttackTime(0.002);
    m_voice.filterEg.setCurve(0.65);
    m_voice.filterEg.setAttackCurve(0.25);
    m_voice.ampEg.setSustainLevel(0.0);
    m_voice.ampEg.setAttackTime(0.0025);
    m_voice.ampEg.setCurve(0.55);
    m_voice.ampEg.setAttackCurve(0.25);

    BassSynthTdDevice::syncParameters();

    // What a parameter automation may drive, and how it reads out: the controls worth riding, in
    // the units their knobs show.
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

BassSynthTdDevice::~BassSynthTdDevice() = default;

std::string BassSynthTdDevice::name() const
{
    return m_name;
}

std::string BassSynthTdDevice::category() const
{
    return Constants::NahdXml::xmlValueSynths().toStdString();
}

std::string BassSynthTdDevice::typeName() const
{
    return Constants::bassSynthTdDeviceName().toStdString();
}

std::string BassSynthTdDevice::typeIdString()
{
    return "a3c7e912-4b8d-4f6a-9e21-8c5d3b7f1a40";
}

std::string BassSynthTdDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> BassSynthTdDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SoundController5), "LPF" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF" }
    };
}

void BassSynthTdDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOn(note, velocity);
}

void BassSynthTdDevice::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOff(note);
}

void BassSynthTdDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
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
            } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) { // Cutoff
                m_lpfCutoff = val;
                if (auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) { // HPF Cutoff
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

void BassSynthTdDevice::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pitchBend = value;
}

void BassSynthTdDevice::processMidiProgramChange(uint8_t program, uint8_t)
{
    // Transport traffic: a program change in a song may move the whole panel, but the patch the
    // user saved has to still be there when playback stops.
    applyPreset(program, false);
}

void BassSynthTdDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void BassSynthTdDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = BassSynthTdPresets::presets();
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

void BassSynthTdDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (m_voice.active) {
        m_voice.gateHeld = false;
        m_voice.release();
    }
}

void BassSynthTdDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const uint8_t oversampleFactor { clampOversampleFactor(context.oversampleFactor) };
    const uint32_t oversampledRate { context.sampleRate * oversampleFactor };
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (!m_voice.active) {
        return;
    }

    m_voice.vco.setSampleRate(oversampledRate);
    m_voice.sub.setSampleRate(oversampledRate);
    m_voice.lpf.setSampleRate(oversampledRate);
    m_voice.hpf.setSampleRate(oversampledRate);
    m_voice.filterEg.setSampleRate(oversampledRate);
    m_voice.ampEg.setSampleRate(oversampledRate);

    m_voice.lpf.setResonance(m_voice.accent ? std::clamp(m_lpfResonance + m_accent * 0.15f, 0.0f, 1.0f) : m_lpfResonance);
    m_voice.lpf.setDrive(m_distDrive * 0.5f);

    // Slide constant
    if (oversampledRate != m_lastOversampledRate) {
        m_slideCoeff = m_slide > 0 ? 1.0 - std::pow(0.001, 1.0 / (ParameterMapper::mapExponential(m_slide, 0.01, 2.0) * oversampledRate)) : 1.0;
        m_lastOversampledRate = oversampledRate;
    }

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

    // Resonance-coupled 303 accent "wow" sweep capacitor
    const double accentRiseCoeff { 1.0 - std::exp(-1.0 / (0.012 * oversampledRate)) };
    const double accentFallCoeff { 1.0 - std::exp(-1.0 / (0.075 * oversampledRate)) };
    const double accentTargetGain { static_cast<double>(m_accent) * (0.28 + 0.52 * static_cast<double>(m_lpfResonance)) };
    const float accentAmp { m_voice.accent ? (1.0f + m_accent * 0.35f) : 1.0f };
    const double mixNorm { 1.0 / (1.0 + 0.5 * static_cast<double>(m_subLevel)) };
    const double topFade { 1.0 - std::clamp((static_cast<double>(m_lpfCutoff) - 0.85) / 0.15, 0.0, 1.0) };
    const double bottomFade { std::clamp((static_cast<double>(m_lpfCutoff) - 0.35) / 0.20, 0.0, 1.0) };
    const double baseCutoff { static_cast<double>(m_lpfCutoff) - static_cast<double>(m_envMod) * 0.14 * topFade * bottomFade };

    // The pan holds still for the block
    const double panAngle { static_cast<double>(panInternal()) * std::numbers::pi * 0.5 };
    const auto panLeft { static_cast<float>(std::cos(panAngle)) };
    const auto panRight { static_cast<float>(std::sin(panAngle)) };

    const double pbOffset { (static_cast<double>(m_pitchBend) - 8192.0) / 8192.0 * (m_pitchBendRange / 12.0) };
    const double combinedPitchRatio { m_vcoBasePitchRatio * std::exp2(pbOffset) };

    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);

    for (uint32_t i { 0 }; i < context.frameCount; i++) {
        float l[4] { 0.0f, 0.0f, 0.0f, 0.0f };
        float r[4] { 0.0f, 0.0f, 0.0f, 0.0f };

        for (uint8_t os { 0 }; os < oversampleFactor; os++) {
            m_voice.glideFrequency += (m_voice.frequency - m_voice.glideFrequency) * m_slideCoeff;

            const double vcoFreq { m_voice.glideFrequency * combinedPitchRatio };
            m_voice.vco.setFrequency(vcoFreq);

            double subVal { 0.0 };
            if (m_subLevel >= 0.001f) {
                m_voice.sub.setFrequency(vcoFreq * m_subBasePitchRatio);
                subVal = m_voice.sub.nextSample() * m_subLevel;
            }

            const double filterEnv { m_voice.filterEg.nextSample() };
            const double ampEnv { m_voice.ampEg.nextSample() };

            const double vcoVal { m_waveform == PolyBlepOscillator::Waveform::Square
                                    ? m_voice.nextAcidSquare(vcoFreq, oversampledRate)
                                    : m_voice.vco.nextSample() };

            const double mix { (vcoVal + subVal) * mixNorm };

            // Filter + bipolar EnvMod + resonance-coupled accent sweep
            const double accentTarget { m_voice.accent ? accentTargetGain * filterEnv : 0.0 };
            m_voice.accentSweep += (accentTarget - m_voice.accentSweep) * (accentTarget > m_voice.accentSweep ? accentRiseCoeff : accentFallCoeff);
            const double cutoffMod { filterEnv * static_cast<double>(m_envMod) * 0.85 + m_voice.accentSweep };

            m_voice.lpf.setCutoff(std::clamp(baseCutoff + cutoffMod, 0.0, 1.0));
            m_voice.hpf.setCutoff(m_hpfCutoff);

            const double filtered { m_voice.hpf.process(m_voice.lpf.process(static_cast<float>(mix))) };

            // Post-VCA asymmetric diode clipper & sample-rate-invariant tone filter
            double vcaOut { filtered * ampEnv * static_cast<double>(m_voice.velocity * accentAmp) };
            if (m_distDrive > 0.0f) {
                constexpr double AsymRail { 0.65 };
                const double drive { 1.0 + static_cast<double>(m_distDrive) * 8.0 };
                const double x { vcaOut * drive };
                const double shaped { x >= 0.0 ? std::tanh(x) : AsymRail * std::tanh(x / AsymRail) };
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

    if (m_voice.ampEg.isSilent()) {
        m_voice.active = false;
    }
}

bool BassSynthTdDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_voice.active;
}

void BassSynthTdDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void BassSynthTdDevice::resetDeviceAudio()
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

void BassSynthTdDevice::serializeToXml(ProjectWriter & writer) const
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

void BassSynthTdDevice::deserializeFromXml(ProjectReader & reader)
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

void BassSynthTdDevice::updateEnvelopeTimes()
{
    const double baseDecay { ParameterMapper::mapExponential(m_decay, 0.1, 10.0) };
    // Real 303 accent snaps filter decay toward a fixed fast sweep (~250 ms segment)
    const double filterDecay { m_voice.accent
                                 ? std::lerp(baseDecay, std::min(baseDecay, 0.25), static_cast<double>(m_accent))
                                 : baseDecay };
    // Decoupled VCA decay keeps body behind fast filter plucks
    const double ampDecay { std::min(10.0, std::max(baseDecay * 1.8, 0.55)) };

    m_voice.filterEg.setDecayTime(filterDecay);
    m_voice.filterEg.setReleaseTime(0.005);
    m_voice.ampEg.setDecayTime(ampDecay);
    m_voice.ampEg.setReleaseTime(0.005);
}

void BassSynthTdDevice::handleNoteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0) {
        handleNoteOff(note);
        return;
    }

    const double freq { midiNoteToFreq(note) };
    const bool hasAccent { velocity > 100 };
    const float vel { static_cast<float>(velocity) / 127.0f };
    const bool legatoSlide { m_voice.active && m_voice.gateHeld && m_slide > 0.0f };

    m_voice.note = note;
    m_voice.frequency = freq;
    m_voice.velocity = vel;
    m_voice.accent = hasAccent;
    m_voice.gateHeld = true;

    if (legatoSlide) {
        updateEnvelopeTimes();
    } else {
        if (m_slide == 0.0f || m_voice.glideFrequency == 0.0) {
            m_voice.glideFrequency = freq;
        }
        if (!m_voice.active) {
            m_distToneFilter.reset();
            m_downsamplerL.reset();
            m_downsamplerR.reset();
            m_voice.active = true;
        }
        updateEnvelopeTimes();
        m_voice.filterEg.trigger();
        m_voice.ampEg.trigger();
    }
}

void BassSynthTdDevice::handleNoteOff(uint8_t note)
{
    if (m_voice.active && m_voice.note == note) {
        m_voice.gateHeld = false;
        m_voice.release();
    }
}

double BassSynthTdDevice::midiNoteToFreq(uint8_t note) const
{
    return 440.0 * std::pow(2.0, (note - 69) / 12.0);
}

void BassSynthTdDevice::syncParameters()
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

    m_lastOversampledRate = 0; // Force update of slideCoeff in processAudio

    m_voice.vco.setWaveform(m_waveform);
    updateEnvelopeTimes();
}

PolyBlepOscillator::Waveform BassSynthTdDevice::waveform() const
{
    return m_waveform;
}

void BassSynthTdDevice::setWaveform(PolyBlepOscillator::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyWaveform().toStdString(), static_cast<int>(wave));
}

float BassSynthTdDevice::tuning() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyPitch(), m_tuning);
}

void BassSynthTdDevice::setTuning(float tuning)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyPitch().toStdString(), tuning);
}

float BassSynthTdDevice::subLevel() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeySubLevel(), m_subLevel);
}

void BassSynthTdDevice::setSubLevel(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeySubLevel().toStdString(), level);
}

int BassSynthTdDevice::subOctave() const
{
    return m_subOctave;
}

void BassSynthTdDevice::setSubOctave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeySubOctave().toStdString(), octave);
}

float BassSynthTdDevice::lpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void BassSynthTdDevice::setLpfCutoff(float cutoff)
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

float BassSynthTdDevice::lpfResonance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfResonance(), m_lpfResonance);
}

void BassSynthTdDevice::setLpfResonance(float resonance)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLpfResonance().toStdString(), resonance);
}

float BassSynthTdDevice::hpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void BassSynthTdDevice::setHpfCutoff(float cutoff)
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

float BassSynthTdDevice::envMod() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyEnvMod(), m_envMod);
}

void BassSynthTdDevice::setEnvMod(float mod)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyEnvMod().toStdString(), mod);
}

float BassSynthTdDevice::decay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDecay(), m_decay);
}

void BassSynthTdDevice::setDecay(float decay)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDecay().toStdString(), decay);
}

float BassSynthTdDevice::accent() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAccent(), m_accent);
}

void BassSynthTdDevice::setAccent(float accent)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyAccent().toStdString(), accent);
}

float BassSynthTdDevice::slide() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeySlide(), m_slide);
}

void BassSynthTdDevice::setSlide(float slide)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeySlide().toStdString(), slide);
}

int BassSynthTdDevice::pitchBendRange() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_pitchBendRange;
}

void BassSynthTdDevice::setPitchBendRange(int range)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), range);
}

float BassSynthTdDevice::currentPitchBendOffset() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return (static_cast<float>(m_pitchBend) - 8192.0f) / 8192.0f * static_cast<float>(m_pitchBendRange);
}

float BassSynthTdDevice::distDrive() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDistDrive(), m_distDrive);
}

void BassSynthTdDevice::setDistDrive(float drive)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDistDrive().toStdString(), drive);
}

float BassSynthTdDevice::distTone() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDistTone(), m_distTone);
}

void BassSynthTdDevice::setDistTone(float tone)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDistTone().toStdString(), tone);
}

float BassSynthTdDevice::distLevel() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDistLevel(), m_distLevel);
}

void BassSynthTdDevice::setDistLevel(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDistLevel().toStdString(), level);
}

std::vector<std::string> BassSynthTdDevice::modulationPriority() const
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

std::vector<std::string> BassSynthTdDevice::modulationWheelTargets() const
{
    return { Constants::NahdXml::xmlKeyLpfCutoff().toStdString() };
}

} // namespace noteahead
