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

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "synth_saw_device.hpp"
#include "synth_saw_keys.hpp"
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
    return knob(Xml::xmlKeyModelMorph());
}

void SynthSawDialogModel::setModelMorph(int value)
{
    setKnob(Xml::xmlKeyModelMorph(), value);
}

int SynthSawDialogModel::character() const
{
    return knob(Xml::xmlKeyCharacter());
}

void SynthSawDialogModel::setCharacter(int value)
{
    setKnob(Xml::xmlKeyCharacter(), value);
}

int SynthSawDialogModel::spectralTilt() const
{
    return knob(Xml::xmlKeySpectralTilt());
}

void SynthSawDialogModel::setSpectralTilt(int value)
{
    setKnob(Xml::xmlKeySpectralTilt(), value);
}

int SynthSawDialogModel::harmonicLimit() const
{
    return knob(Xml::xmlKeyHarmonicLimit());
}

void SynthSawDialogModel::setHarmonicLimit(int value)
{
    setKnob(Xml::xmlKeyHarmonicLimit(), value);
}

int SynthSawDialogModel::curve() const
{
    return knob(Xml::xmlKeyCurve());
}

void SynthSawDialogModel::setCurve(int value)
{
    setKnob(Xml::xmlKeyCurve(), value);
}

int SynthSawDialogModel::oddEven() const
{
    return knob(Xml::xmlKeyOddEven());
}

void SynthSawDialogModel::setOddEven(int value)
{
    setKnob(Xml::xmlKeyOddEven(), value);
}

int SynthSawDialogModel::subLevel() const
{
    return knob(Xml::xmlKeySubLevel());
}

void SynthSawDialogModel::setSubLevel(int value)
{
    setKnob(Xml::xmlKeySubLevel(), value);
}

int SynthSawDialogModel::subWaveform() const
{
    return choice(Xml::xmlKeySubWaveform());
}

void SynthSawDialogModel::setSubWaveform(int value)
{
    setChoice(Xml::xmlKeySubWaveform(), value);
}

int SynthSawDialogModel::phaseMode() const
{
    return choice(Xml::xmlKeyPhaseMode());
}

void SynthSawDialogModel::setPhaseMode(int value)
{
    setChoice(Xml::xmlKeyPhaseMode(), value);
}

int SynthSawDialogModel::phaseRandom() const
{
    return knob(Xml::xmlKeyPhaseRandomness());
}

void SynthSawDialogModel::setPhaseRandom(int value)
{
    setKnob(Xml::xmlKeyPhaseRandomness(), value);
}

int SynthSawDialogModel::unisonVoices() const
{
    return choice(Xml::xmlKeyUnisonVoices());
}

void SynthSawDialogModel::setUnisonVoices(int value)
{
    setChoice(Xml::xmlKeyUnisonVoices(), value);
}

int SynthSawDialogModel::unisonDetune() const
{
    return knob(Xml::xmlKeyUnisonDetune());
}

void SynthSawDialogModel::setUnisonDetune(int value)
{
    setKnob(Xml::xmlKeyUnisonDetune(), value);
}

int SynthSawDialogModel::unisonWidth() const
{
    return knob(Xml::xmlKeyUnisonWidth());
}

void SynthSawDialogModel::setUnisonWidth(int value)
{
    setKnob(Xml::xmlKeyUnisonWidth(), value);
}

int SynthSawDialogModel::unisonBlend() const
{
    return knob(Xml::xmlKeyUnisonBlend());
}

void SynthSawDialogModel::setUnisonBlend(int value)
{
    setKnob(Xml::xmlKeyUnisonBlend(), value);
}

int SynthSawDialogModel::analogDrift() const
{
    return knob(Xml::xmlKeyOscillatorDrift());
}

void SynthSawDialogModel::setAnalogDrift(int value)
{
    setKnob(Xml::xmlKeyOscillatorDrift(), value);
}

int SynthSawDialogModel::filterModel() const
{
    return choice(Xml::xmlKeyFilterModel());
}

void SynthSawDialogModel::setFilterModel(int value)
{
    setChoice(Xml::xmlKeyFilterModel(), value);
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
    return knob(Xml::xmlKeyFilterDrive());
}

void SynthSawDialogModel::setFilterDrive(int value)
{
    setKnob(Xml::xmlKeyFilterDrive(), value);
}

int SynthSawDialogModel::filterWidth() const
{
    return knob(Xml::xmlKeyFilterWidth());
}

void SynthSawDialogModel::setFilterWidth(int value)
{
    setKnob(Xml::xmlKeyFilterWidth(), value);
}

int SynthSawDialogModel::filterKeyTrack() const
{
    return knob(Xml::xmlKeyKeyTrack());
}

void SynthSawDialogModel::setFilterKeyTrack(int value)
{
    setKnob(Xml::xmlKeyKeyTrack(), value);
}

int SynthSawDialogModel::filterEnvAmount() const
{
    return knob(Xml::xmlKeyFilterEnvAmount());
}

void SynthSawDialogModel::setFilterEnvAmount(int value)
{
    setKnob(Xml::xmlKeyFilterEnvAmount(), value);
}

int SynthSawDialogModel::velocityToFilter() const
{
    return knob(Xml::xmlKeyVelocityToFilter());
}

void SynthSawDialogModel::setVelocityToFilter(int value)
{
    setKnob(Xml::xmlKeyVelocityToFilter(), value);
}

int SynthSawDialogModel::ampAttack() const
{
    return knob(Xml::xmlKeyAmpAttack());
}

void SynthSawDialogModel::setAmpAttack(int value)
{
    setKnob(Xml::xmlKeyAmpAttack(), value);
}

int SynthSawDialogModel::ampDecay() const
{
    return knob(Xml::xmlKeyAmpDecay());
}

void SynthSawDialogModel::setAmpDecay(int value)
{
    setKnob(Xml::xmlKeyAmpDecay(), value);
}

int SynthSawDialogModel::ampSustain() const
{
    return knob(Xml::xmlKeyAmpSustain());
}

void SynthSawDialogModel::setAmpSustain(int value)
{
    setKnob(Xml::xmlKeyAmpSustain(), value);
}

int SynthSawDialogModel::ampRelease() const
{
    return knob(Xml::xmlKeyAmpRelease());
}

void SynthSawDialogModel::setAmpRelease(int value)
{
    setKnob(Xml::xmlKeyAmpRelease(), value);
}

int SynthSawDialogModel::ampCurve() const
{
    return knob(Xml::xmlKeyAmpCurve());
}

void SynthSawDialogModel::setAmpCurve(int value)
{
    setKnob(Xml::xmlKeyAmpCurve(), value);
}

int SynthSawDialogModel::filterAttack() const
{
    return knob(Xml::xmlKeyFilterAttack());
}

void SynthSawDialogModel::setFilterAttack(int value)
{
    setKnob(Xml::xmlKeyFilterAttack(), value);
}

int SynthSawDialogModel::filterDecay() const
{
    return knob(Xml::xmlKeyFilterDecay());
}

void SynthSawDialogModel::setFilterDecay(int value)
{
    setKnob(Xml::xmlKeyFilterDecay(), value);
}

int SynthSawDialogModel::filterSustain() const
{
    return knob(Xml::xmlKeyFilterSustain());
}

void SynthSawDialogModel::setFilterSustain(int value)
{
    setKnob(Xml::xmlKeyFilterSustain(), value);
}

int SynthSawDialogModel::filterRelease() const
{
    return knob(Xml::xmlKeyFilterRelease());
}

void SynthSawDialogModel::setFilterRelease(int value)
{
    setKnob(Xml::xmlKeyFilterRelease(), value);
}

int SynthSawDialogModel::filterCurve() const
{
    return knob(Xml::xmlKeyFilterCurve());
}

void SynthSawDialogModel::setFilterCurve(int value)
{
    setKnob(Xml::xmlKeyFilterCurve(), value);
}

int SynthSawDialogModel::mod1Source() const
{
    return choice(Xml::xmlKeyMod1Source());
}

void SynthSawDialogModel::setMod1Source(int value)
{
    setChoice(Xml::xmlKeyMod1Source(), value);
}

int SynthSawDialogModel::mod1Waveform() const
{
    return choice(Xml::xmlKeyMod1Waveform());
}

void SynthSawDialogModel::setMod1Waveform(int value)
{
    setChoice(Xml::xmlKeyMod1Waveform(), value);
}

int SynthSawDialogModel::mod1Rate() const
{
    return knob(Xml::xmlKeyMod1Rate());
}

void SynthSawDialogModel::setMod1Rate(int value)
{
    setKnob(Xml::xmlKeyMod1Rate(), value);
}

int SynthSawDialogModel::mod1Dest() const
{
    return choice(Xml::xmlKeyMod1Dest());
}

void SynthSawDialogModel::setMod1Dest(int value)
{
    setChoice(Xml::xmlKeyMod1Dest(), value);
}

int SynthSawDialogModel::mod1Amount() const
{
    return knob(Xml::xmlKeyMod1Amount());
}

void SynthSawDialogModel::setMod1Amount(int value)
{
    setKnob(Xml::xmlKeyMod1Amount(), value);
}

int SynthSawDialogModel::mod1Delay() const
{
    return knob(Xml::xmlKeyMod1Delay());
}

void SynthSawDialogModel::setMod1Delay(int value)
{
    setKnob(Xml::xmlKeyMod1Delay(), value);
}

int SynthSawDialogModel::mod1Fade() const
{
    return knob(Xml::xmlKeyMod1Fade());
}

void SynthSawDialogModel::setMod1Fade(int value)
{
    setKnob(Xml::xmlKeyMod1Fade(), value);
}

int SynthSawDialogModel::mod2Source() const
{
    return choice(Xml::xmlKeyMod2Source());
}

void SynthSawDialogModel::setMod2Source(int value)
{
    setChoice(Xml::xmlKeyMod2Source(), value);
}

int SynthSawDialogModel::mod2Waveform() const
{
    return choice(Xml::xmlKeyMod2Waveform());
}

void SynthSawDialogModel::setMod2Waveform(int value)
{
    setChoice(Xml::xmlKeyMod2Waveform(), value);
}

int SynthSawDialogModel::mod2Rate() const
{
    return knob(Xml::xmlKeyMod2Rate());
}

void SynthSawDialogModel::setMod2Rate(int value)
{
    setKnob(Xml::xmlKeyMod2Rate(), value);
}

int SynthSawDialogModel::mod2Dest() const
{
    return choice(Xml::xmlKeyMod2Dest());
}

void SynthSawDialogModel::setMod2Dest(int value)
{
    setChoice(Xml::xmlKeyMod2Dest(), value);
}

int SynthSawDialogModel::mod2Amount() const
{
    return knob(Xml::xmlKeyMod2Amount());
}

void SynthSawDialogModel::setMod2Amount(int value)
{
    setKnob(Xml::xmlKeyMod2Amount(), value);
}

int SynthSawDialogModel::mod2Delay() const
{
    return knob(Xml::xmlKeyMod2Delay());
}

void SynthSawDialogModel::setMod2Delay(int value)
{
    setKnob(Xml::xmlKeyMod2Delay(), value);
}

int SynthSawDialogModel::mod2Fade() const
{
    return knob(Xml::xmlKeyMod2Fade());
}

void SynthSawDialogModel::setMod2Fade(int value)
{
    setKnob(Xml::xmlKeyMod2Fade(), value);
}

int SynthSawDialogModel::voiceMode() const
{
    return choice(Xml::xmlKeyVoiceMode());
}

void SynthSawDialogModel::setVoiceMode(int value)
{
    setChoice(Xml::xmlKeyVoiceMode(), value);
}

int SynthSawDialogModel::oscOctave() const
{
    return choice(Xml::xmlKeyOscOctave());
}

void SynthSawDialogModel::setOscOctave(int value)
{
    setChoice(Xml::xmlKeyOscOctave(), value);
}

int SynthSawDialogModel::tune() const
{
    return fineKnob(Xml::xmlKeyTune());
}

void SynthSawDialogModel::setTune(int value)
{
    setFineKnob(Xml::xmlKeyTune(), value);
}

int SynthSawDialogModel::glide() const
{
    return knob(Xml::xmlKeyGlide());
}

void SynthSawDialogModel::setGlide(int value)
{
    setKnob(Xml::xmlKeyGlide(), value);
}

int SynthSawDialogModel::panSpread() const
{
    return knob(Xml::xmlKeyPanSpread());
}

void SynthSawDialogModel::setPanSpread(int value)
{
    setKnob(Xml::xmlKeyPanSpread(), value);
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

bool SynthSawDialogModel::envLink() const
{
    return m_device ? m_device->envLink() : false;
}

void SynthSawDialogModel::setEnvLink(bool linked)
{
    if (m_device) {
        m_device->setEnvLink(linked);
    }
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
