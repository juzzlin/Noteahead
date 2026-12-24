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

#include "synth_saw_dialog_model.hpp"

#include "../../../common/constants.hpp"
#include "synth_saw_device.hpp"
#include "synth_saw_presets.hpp"

#include <cmath>

namespace noteahead {

namespace {
namespace Xml = Constants::NahdXml;
} // namespace

SynthSawDialogModel::SynthSawDialogModel(std::shared_ptr<SynthSawDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    connectDeviceSignals();
    if (m_device) {
        connect(m_device.get(), &Device::dataChanged, this, &SynthSawDialogModel::controlsChanged);
        connect(m_device.get(), &Device::parametersChanged, this, &SynthSawDialogModel::controlsChanged);
    }
}

SynthSawDialogModel::~SynthSawDialogModel() = default;

DeviceDialogModel::DeviceS SynthSawDialogModel::device() const
{
    return m_device;
}

bool SynthSawDialogModel::setDevice(DeviceDialogModel::DeviceS device)
{
    if (const auto synth { std::dynamic_pointer_cast<SynthSawDevice>(device) }; synth) {
        setDevice(synth);
        return true;
    }
    return false;
}

void SynthSawDialogModel::setDevice(std::shared_ptr<SynthSawDevice> device)
{
    if (m_device != device) {
        if (m_device) {
            disconnect(m_device.get(), nullptr, this, nullptr);
        }
        m_device = std::move(device);
        connectDeviceSignals();
        if (m_device) {
            connect(m_device.get(), &Device::dataChanged, this, &SynthSawDialogModel::controlsChanged);
            connect(m_device.get(), &Device::parametersChanged, this, &SynthSawDialogModel::controlsChanged);
        }
        applyScopeActive();
        emit deviceChanged();
        requestSettings();
    }
}

QStringList SynthSawDialogModel::factoryPresetNames() const
{
    QStringList names;
    for (const auto & preset : SynthSawPresets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void SynthSawDialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

int SynthSawDialogModel::fineKnobScaling() const
{
    return FineKnobScaling;
}

int SynthSawDialogModel::knob(const QString & key) const
{
    return m_device ? static_cast<int>(std::lround(m_device->knob(key) * Constants::uiInternalScaling())) : 0;
}

void SynthSawDialogModel::setKnob(const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(key, static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int SynthSawDialogModel::fineKnob(const QString & key) const
{
    return m_device ? static_cast<int>(std::lround(m_device->knob(key) * FineKnobScaling)) : 0;
}

void SynthSawDialogModel::setFineKnob(const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(key, static_cast<float>(value) / FineKnobScaling);
    }
}

int SynthSawDialogModel::choice(const QString & key) const
{
    return m_device ? m_device->choice(key) : 0;
}

void SynthSawDialogModel::setChoice(const QString & key, int value)
{
    if (m_device) {
        m_device->setChoice(key, value);
    }
}

int SynthSawDialogModel::modelMorph() const
{
    return knob("model_morph");
}

void SynthSawDialogModel::setModelMorph(int value)
{
    setKnob("model_morph", value);
}

int SynthSawDialogModel::character() const
{
    return knob("character");
}

void SynthSawDialogModel::setCharacter(int value)
{
    setKnob("character", value);
}

int SynthSawDialogModel::spectralTilt() const
{
    return knob("spectral_tilt");
}

void SynthSawDialogModel::setSpectralTilt(int value)
{
    setKnob("spectral_tilt", value);
}

int SynthSawDialogModel::harmonicLimit() const
{
    return knob("harmonic_limit");
}

void SynthSawDialogModel::setHarmonicLimit(int value)
{
    setKnob("harmonic_limit", value);
}

int SynthSawDialogModel::curve() const
{
    return knob("curve");
}

void SynthSawDialogModel::setCurve(int value)
{
    setKnob("curve", value);
}

int SynthSawDialogModel::oddEven() const
{
    return knob("odd_even");
}

void SynthSawDialogModel::setOddEven(int value)
{
    setKnob("odd_even", value);
}

int SynthSawDialogModel::subLevel() const
{
    return knob("sub_level");
}

void SynthSawDialogModel::setSubLevel(int value)
{
    setKnob("sub_level", value);
}

int SynthSawDialogModel::subWaveform() const
{
    return choice("sub_waveform");
}

void SynthSawDialogModel::setSubWaveform(int value)
{
    setChoice("sub_waveform", value);
}

int SynthSawDialogModel::phaseMode() const
{
    return choice("phase_mode");
}

void SynthSawDialogModel::setPhaseMode(int value)
{
    setChoice("phase_mode", value);
}

int SynthSawDialogModel::phaseRandom() const
{
    return knob("phase_random");
}

void SynthSawDialogModel::setPhaseRandom(int value)
{
    setKnob("phase_random", value);
}

int SynthSawDialogModel::unisonVoices() const
{
    return choice("unison_voices");
}

void SynthSawDialogModel::setUnisonVoices(int value)
{
    setChoice("unison_voices", value);
}

int SynthSawDialogModel::unisonDetune() const
{
    return knob("unison_detune");
}

void SynthSawDialogModel::setUnisonDetune(int value)
{
    setKnob("unison_detune", value);
}

int SynthSawDialogModel::unisonWidth() const
{
    return knob("unison_width");
}

void SynthSawDialogModel::setUnisonWidth(int value)
{
    setKnob("unison_width", value);
}

int SynthSawDialogModel::unisonBlend() const
{
    return knob("unison_blend");
}

void SynthSawDialogModel::setUnisonBlend(int value)
{
    setKnob("unison_blend", value);
}

int SynthSawDialogModel::analogDrift() const
{
    return knob("analog_drift");
}

void SynthSawDialogModel::setAnalogDrift(int value)
{
    setKnob("analog_drift", value);
}

int SynthSawDialogModel::filterModel() const
{
    return choice("filter_model");
}

void SynthSawDialogModel::setFilterModel(int value)
{
    setChoice("filter_model", value);
}

int SynthSawDialogModel::cutoff() const
{
    return knob(Xml::xmlKeyCutoff());
}

void SynthSawDialogModel::setCutoff(int value)
{
    setKnob(Xml::xmlKeyCutoff(), value);
}

int SynthSawDialogModel::resonance() const
{
    return knob(Xml::xmlKeyResonance());
}

void SynthSawDialogModel::setResonance(int value)
{
    setKnob(Xml::xmlKeyResonance(), value);
}

int SynthSawDialogModel::filterDrive() const
{
    return knob("filter_drive");
}

void SynthSawDialogModel::setFilterDrive(int value)
{
    setKnob("filter_drive", value);
}

int SynthSawDialogModel::filterWidth() const
{
    return knob("filter_width");
}

void SynthSawDialogModel::setFilterWidth(int value)
{
    setKnob("filter_width", value);
}

int SynthSawDialogModel::filterKeyTrack() const
{
    return knob("filter_key_track");
}

void SynthSawDialogModel::setFilterKeyTrack(int value)
{
    setKnob("filter_key_track", value);
}

int SynthSawDialogModel::filterEnvAmount() const
{
    return knob("filter_env_amount");
}

void SynthSawDialogModel::setFilterEnvAmount(int value)
{
    setKnob("filter_env_amount", value);
}

int SynthSawDialogModel::velocityToFilter() const
{
    return knob("velocity_to_filter");
}

void SynthSawDialogModel::setVelocityToFilter(int value)
{
    setKnob("velocity_to_filter", value);
}

int SynthSawDialogModel::ampAttack() const
{
    return knob("amp_attack");
}

void SynthSawDialogModel::setAmpAttack(int value)
{
    setKnob("amp_attack", value);
}

int SynthSawDialogModel::ampDecay() const
{
    return knob("amp_decay");
}

void SynthSawDialogModel::setAmpDecay(int value)
{
    setKnob("amp_decay", value);
}

int SynthSawDialogModel::ampSustain() const
{
    return knob("amp_sustain");
}

void SynthSawDialogModel::setAmpSustain(int value)
{
    setKnob("amp_sustain", value);
}

int SynthSawDialogModel::ampRelease() const
{
    return knob("amp_release");
}

void SynthSawDialogModel::setAmpRelease(int value)
{
    setKnob("amp_release", value);
}

int SynthSawDialogModel::ampCurve() const
{
    return knob("amp_curve");
}

void SynthSawDialogModel::setAmpCurve(int value)
{
    setKnob("amp_curve", value);
}

int SynthSawDialogModel::filterAttack() const
{
    return knob("filter_attack");
}

void SynthSawDialogModel::setFilterAttack(int value)
{
    setKnob("filter_attack", value);
}

int SynthSawDialogModel::filterDecay() const
{
    return knob("filter_decay");
}

void SynthSawDialogModel::setFilterDecay(int value)
{
    setKnob("filter_decay", value);
}

int SynthSawDialogModel::filterSustain() const
{
    return knob("filter_sustain");
}

void SynthSawDialogModel::setFilterSustain(int value)
{
    setKnob("filter_sustain", value);
}

int SynthSawDialogModel::filterRelease() const
{
    return knob("filter_release");
}

void SynthSawDialogModel::setFilterRelease(int value)
{
    setKnob("filter_release", value);
}

int SynthSawDialogModel::filterCurve() const
{
    return knob("filter_curve");
}

void SynthSawDialogModel::setFilterCurve(int value)
{
    setKnob("filter_curve", value);
}

int SynthSawDialogModel::mod1Source() const
{
    return choice("mod1_source");
}

void SynthSawDialogModel::setMod1Source(int value)
{
    setChoice("mod1_source", value);
}

int SynthSawDialogModel::mod1Waveform() const
{
    return choice("mod1_waveform");
}

void SynthSawDialogModel::setMod1Waveform(int value)
{
    setChoice("mod1_waveform", value);
}

int SynthSawDialogModel::mod1Rate() const
{
    return knob("mod1_rate");
}

void SynthSawDialogModel::setMod1Rate(int value)
{
    setKnob("mod1_rate", value);
}

int SynthSawDialogModel::mod1Dest() const
{
    return choice("mod1_dest");
}

void SynthSawDialogModel::setMod1Dest(int value)
{
    setChoice("mod1_dest", value);
}

int SynthSawDialogModel::mod1Amount() const
{
    return knob("mod1_amount");
}

void SynthSawDialogModel::setMod1Amount(int value)
{
    setKnob("mod1_amount", value);
}

int SynthSawDialogModel::mod2Source() const
{
    return choice("mod2_source");
}

void SynthSawDialogModel::setMod2Source(int value)
{
    setChoice("mod2_source", value);
}

int SynthSawDialogModel::mod2Waveform() const
{
    return choice("mod2_waveform");
}

void SynthSawDialogModel::setMod2Waveform(int value)
{
    setChoice("mod2_waveform", value);
}

int SynthSawDialogModel::mod2Rate() const
{
    return knob("mod2_rate");
}

void SynthSawDialogModel::setMod2Rate(int value)
{
    setKnob("mod2_rate", value);
}

int SynthSawDialogModel::mod2Dest() const
{
    return choice("mod2_dest");
}

void SynthSawDialogModel::setMod2Dest(int value)
{
    setChoice("mod2_dest", value);
}

int SynthSawDialogModel::mod2Amount() const
{
    return knob("mod2_amount");
}

void SynthSawDialogModel::setMod2Amount(int value)
{
    setKnob("mod2_amount", value);
}

int SynthSawDialogModel::voiceMode() const
{
    return choice("voice_mode");
}

void SynthSawDialogModel::setVoiceMode(int value)
{
    setChoice("voice_mode", value);
}

int SynthSawDialogModel::oscOctave() const
{
    return choice("osc_octave");
}

void SynthSawDialogModel::setOscOctave(int value)
{
    setChoice("osc_octave", value);
}

int SynthSawDialogModel::tune() const
{
    return fineKnob("tune");
}

void SynthSawDialogModel::setTune(int value)
{
    setFineKnob("tune", value);
}

int SynthSawDialogModel::glide() const
{
    return knob("glide");
}

void SynthSawDialogModel::setGlide(int value)
{
    setKnob("glide", value);
}

int SynthSawDialogModel::pitchBendRange() const
{
    return choice(Xml::xmlKeyPitchBendRange());
}

void SynthSawDialogModel::setPitchBendRange(int value)
{
    setChoice(Xml::xmlKeyPitchBendRange(), value);
}

int SynthSawDialogModel::velocitySensitivity() const
{
    return knob(Xml::xmlKeyVelocitySensitivity());
}

void SynthSawDialogModel::setVelocitySensitivity(int value)
{
    setKnob(Xml::xmlKeyVelocitySensitivity(), value);
}

int SynthSawDialogModel::lpfCutoff() const
{
    return knob(Xml::xmlKeyLpfCutoff());
}

void SynthSawDialogModel::setLpfCutoff(int value)
{
    setKnob(Xml::xmlKeyLpfCutoff(), value);
}

int SynthSawDialogModel::hpfCutoff() const
{
    return knob(Xml::xmlKeyHpfCutoff());
}

void SynthSawDialogModel::setHpfCutoff(int value)
{
    setKnob(Xml::xmlKeyHpfCutoff(), value);
}

QVariantList SynthSawDialogModel::oscillatorPreview() const
{
    QVariantList result;
    if (!m_device) {
        return result;
    }
    const auto samples { m_device->previewWaveform(256) };
    result.reserve(static_cast<qsizetype>(samples.size()));
    for (const float s : samples) {
        result.append(s);
    }
    return result;
}

void SynthSawDialogModel::requestSettings()
{
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit octaveChanged();
    emit sampleRateChanged();
    emit controlsChanged();
}

} // namespace noteahead
