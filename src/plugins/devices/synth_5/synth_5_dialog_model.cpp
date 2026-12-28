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

#include "synth_5_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "synth_5_device.hpp"
#include "synth_5_keys.hpp"
#include "synth_5_presets.hpp"

#include <cmath>

namespace noteahead {

namespace {
namespace Xml = Constants::NahdXml;
} // namespace

Synth5DialogModel::Synth5DialogModel(std::shared_ptr<Synth5Device> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    connectDeviceSignals();
}

Synth5DialogModel::~Synth5DialogModel() = default;

DeviceDialogModel::DeviceS Synth5DialogModel::device() const
{
    return m_device;
}

bool Synth5DialogModel::setDevice(DeviceDialogModel::DeviceS device)
{
    if (const auto synth = std::dynamic_pointer_cast<Synth5Device>(device)) {
        setDevice(synth);
        return true;
    }
    return false;
}

void Synth5DialogModel::setDevice(std::shared_ptr<Synth5Device> device)
{
    if (m_device != device) {
        if (m_device) {
            disconnect(m_device.get(), nullptr, this, nullptr);
        }
        m_device = std::move(device);
        connectDeviceSignals();
        applyScopeActive();
        emit deviceChanged();
        requestSettings();
    }
}

QStringList Synth5DialogModel::factoryPresetNames() const
{
    QStringList names;
    for (const auto & preset : Synth5Presets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void Synth5DialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

int Synth5DialogModel::knob(const QString & key) const
{
    return m_device ? static_cast<int>(std::round(m_device->knob(key) * Constants::uiInternalScaling())) : 0;
}

void Synth5DialogModel::setKnob(const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(key, static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int Synth5DialogModel::fineKnob(const QString & key) const
{
    return m_device ? static_cast<int>(std::round(m_device->knob(key) * FineKnobScaling)) : 0;
}

void Synth5DialogModel::setFineKnob(const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(key, static_cast<float>(value) / FineKnobScaling);
    }
}

int Synth5DialogModel::fineKnobScaling() const
{
    return FineKnobScaling;
}

int Synth5DialogModel::choice(const QString & key) const
{
    return m_device ? m_device->choice(key) : 0;
}

void Synth5DialogModel::setChoice(const QString & key, int value)
{
    if (m_device) {
        m_device->setChoice(key, value);
    }
}

bool Synth5DialogModel::flag(const QString & key) const
{
    return choice(key) != 0;
}

void Synth5DialogModel::setFlag(const QString & key, bool value)
{
    setChoice(key, value ? 1 : 0);
}

int Synth5DialogModel::oscACoarse() const
{
    return choice(Xml::xmlKeyVco1Pitch());
}

void Synth5DialogModel::setOscACoarse(int value)
{
    setChoice(Xml::xmlKeyVco1Pitch(), value);
}

bool Synth5DialogModel::oscASaw() const
{
    return flag(Xml::xmlKeySawEnabled());
}

void Synth5DialogModel::setOscASaw(bool value)
{
    setFlag(Xml::xmlKeySawEnabled(), value);
}

bool Synth5DialogModel::oscAPulse() const
{
    return flag(Xml::xmlKeyPulseEnabled());
}

void Synth5DialogModel::setOscAPulse(bool value)
{
    setFlag(Xml::xmlKeyPulseEnabled(), value);
}

int Synth5DialogModel::oscAPulseWidth() const
{
    return knob(Xml::xmlKeyPulseWidth());
}

void Synth5DialogModel::setOscAPulseWidth(int value)
{
    setKnob(Xml::xmlKeyPulseWidth(), value);
}

bool Synth5DialogModel::oscASync() const
{
    return flag(Xml::xmlKeyVco1Sync());
}

void Synth5DialogModel::setOscASync(bool value)
{
    setFlag(Xml::xmlKeyVco1Sync(), value);
}

int Synth5DialogModel::oscBCoarse() const
{
    return choice(Xml::xmlKeyVco2CoarseTune());
}

void Synth5DialogModel::setOscBCoarse(int value)
{
    setChoice(Xml::xmlKeyVco2CoarseTune(), value);
}

int Synth5DialogModel::oscBFine() const
{
    return fineKnob(Xml::xmlKeyVco2FineTune());
}

void Synth5DialogModel::setOscBFine(int value)
{
    setFineKnob(Xml::xmlKeyVco2FineTune(), value);
}

bool Synth5DialogModel::oscBSaw() const
{
    return flag(Xml::xmlKeyVco2SawEnabled());
}

void Synth5DialogModel::setOscBSaw(bool value)
{
    setFlag(Xml::xmlKeyVco2SawEnabled(), value);
}

bool Synth5DialogModel::oscBTriangle() const
{
    return flag(Xml::xmlKeyVco2TriangleEnabled());
}

void Synth5DialogModel::setOscBTriangle(bool value)
{
    setFlag(Xml::xmlKeyVco2TriangleEnabled(), value);
}

bool Synth5DialogModel::oscBPulse() const
{
    return flag(Xml::xmlKeyVco2PulseEnabled());
}

void Synth5DialogModel::setOscBPulse(bool value)
{
    setFlag(Xml::xmlKeyVco2PulseEnabled(), value);
}

int Synth5DialogModel::oscBPulseWidth() const
{
    return knob(Xml::xmlKeyVco2PulseWidth());
}

void Synth5DialogModel::setOscBPulseWidth(int value)
{
    setKnob(Xml::xmlKeyVco2PulseWidth(), value);
}

bool Synth5DialogModel::oscBLowFreq() const
{
    return flag(Xml::xmlKeyLowFreq());
}

void Synth5DialogModel::setOscBLowFreq(bool value)
{
    setFlag(Xml::xmlKeyLowFreq(), value);
}

bool Synth5DialogModel::oscBKeyboardControl() const
{
    return flag(Xml::xmlKeyVco2KeyboardControl());
}

void Synth5DialogModel::setOscBKeyboardControl(bool value)
{
    setFlag(Xml::xmlKeyVco2KeyboardControl(), value);
}

int Synth5DialogModel::oscALevel() const
{
    return knob(Xml::xmlKeyVco1Level());
}

void Synth5DialogModel::setOscALevel(int value)
{
    setKnob(Xml::xmlKeyVco1Level(), value);
}

int Synth5DialogModel::oscBLevel() const
{
    return knob(Xml::xmlKeyVco2Level());
}

void Synth5DialogModel::setOscBLevel(int value)
{
    setKnob(Xml::xmlKeyVco2Level(), value);
}

int Synth5DialogModel::noiseLevel() const
{
    return knob(Xml::xmlKeyNoiseLevel());
}

void Synth5DialogModel::setNoiseLevel(int value)
{
    setKnob(Xml::xmlKeyNoiseLevel(), value);
}

int Synth5DialogModel::polyModFilterEnv() const
{
    return knob(Xml::xmlKeyPolyModFilterEnv());
}

void Synth5DialogModel::setPolyModFilterEnv(int value)
{
    setKnob(Xml::xmlKeyPolyModFilterEnv(), value);
}

int Synth5DialogModel::polyModOscB() const
{
    return knob(Xml::xmlKeyPolyModOscB());
}

void Synth5DialogModel::setPolyModOscB(int value)
{
    setKnob(Xml::xmlKeyPolyModOscB(), value);
}

bool Synth5DialogModel::polyModFreqA() const
{
    return flag(Xml::xmlKeyPolyModFreqA());
}

void Synth5DialogModel::setPolyModFreqA(bool value)
{
    setFlag(Xml::xmlKeyPolyModFreqA(), value);
}

bool Synth5DialogModel::polyModPwA() const
{
    return flag(Xml::xmlKeyPolyModPwA());
}

void Synth5DialogModel::setPolyModPwA(bool value)
{
    setFlag(Xml::xmlKeyPolyModPwA(), value);
}

bool Synth5DialogModel::polyModFilter() const
{
    return flag(Xml::xmlKeyPolyModFilter());
}

void Synth5DialogModel::setPolyModFilter(bool value)
{
    setFlag(Xml::xmlKeyPolyModFilter(), value);
}

int Synth5DialogModel::filterRevision() const
{
    return choice(Xml::xmlKeyFilterType());
}

void Synth5DialogModel::setFilterRevision(int value)
{
    setChoice(Xml::xmlKeyFilterType(), value);
}

int Synth5DialogModel::cutoff() const
{
    return knob(Xml::xmlKeyCutoff());
}

void Synth5DialogModel::setCutoff(int value)
{
    setKnob(Xml::xmlKeyCutoff(), value);
}

int Synth5DialogModel::resonance() const
{
    return knob(Xml::xmlKeyResonance());
}

void Synth5DialogModel::setResonance(int value)
{
    setKnob(Xml::xmlKeyResonance(), value);
}

int Synth5DialogModel::envAmount() const
{
    return knob(Xml::xmlKeyEnvMod());
}

void Synth5DialogModel::setEnvAmount(int value)
{
    setKnob(Xml::xmlKeyEnvMod(), value);
}

int Synth5DialogModel::keyTrack() const
{
    return knob(Xml::xmlKeyKeyTrack());
}

void Synth5DialogModel::setKeyTrack(int value)
{
    setKnob(Xml::xmlKeyKeyTrack(), value);
}

int Synth5DialogModel::filterAttack() const
{
    return knob(Xml::xmlKeyEnv1Attack());
}

void Synth5DialogModel::setFilterAttack(int value)
{
    setKnob(Xml::xmlKeyEnv1Attack(), value);
}

int Synth5DialogModel::filterDecay() const
{
    return knob(Xml::xmlKeyEnv1Decay());
}

void Synth5DialogModel::setFilterDecay(int value)
{
    setKnob(Xml::xmlKeyEnv1Decay(), value);
}

int Synth5DialogModel::filterSustain() const
{
    return knob(Xml::xmlKeyEnv1Sustain());
}

void Synth5DialogModel::setFilterSustain(int value)
{
    setKnob(Xml::xmlKeyEnv1Sustain(), value);
}

int Synth5DialogModel::filterRelease() const
{
    return knob(Xml::xmlKeyEnv1Release());
}

void Synth5DialogModel::setFilterRelease(int value)
{
    setKnob(Xml::xmlKeyEnv1Release(), value);
}

int Synth5DialogModel::ampAttack() const
{
    return knob(Xml::xmlKeyEnv2Attack());
}

void Synth5DialogModel::setAmpAttack(int value)
{
    setKnob(Xml::xmlKeyEnv2Attack(), value);
}

int Synth5DialogModel::ampDecay() const
{
    return knob(Xml::xmlKeyEnv2Decay());
}

void Synth5DialogModel::setAmpDecay(int value)
{
    setKnob(Xml::xmlKeyEnv2Decay(), value);
}

int Synth5DialogModel::ampSustain() const
{
    return knob(Xml::xmlKeyEnv2Sustain());
}

void Synth5DialogModel::setAmpSustain(int value)
{
    setKnob(Xml::xmlKeyEnv2Sustain(), value);
}

int Synth5DialogModel::ampRelease() const
{
    return knob(Xml::xmlKeyEnv2Release());
}

void Synth5DialogModel::setAmpRelease(int value)
{
    setKnob(Xml::xmlKeyEnv2Release(), value);
}

bool Synth5DialogModel::lfoSaw() const
{
    return flag(Xml::xmlKeyLfoSawEnabled());
}

void Synth5DialogModel::setLfoSaw(bool value)
{
    setFlag(Xml::xmlKeyLfoSawEnabled(), value);
}

bool Synth5DialogModel::lfoTriangle() const
{
    return flag(Xml::xmlKeyLfoTriangleEnabled());
}

void Synth5DialogModel::setLfoTriangle(bool value)
{
    setFlag(Xml::xmlKeyLfoTriangleEnabled(), value);
}

bool Synth5DialogModel::lfoSquare() const
{
    return flag(Xml::xmlKeyLfoSquareEnabled());
}

void Synth5DialogModel::setLfoSquare(bool value)
{
    setFlag(Xml::xmlKeyLfoSquareEnabled(), value);
}

int Synth5DialogModel::lfoRate() const
{
    return knob(Xml::xmlKeyLfoRate());
}

void Synth5DialogModel::setLfoRate(int value)
{
    setKnob(Xml::xmlKeyLfoRate(), value);
}

int Synth5DialogModel::wheelModMix() const
{
    return knob(Xml::xmlKeyModMix());
}

void Synth5DialogModel::setWheelModMix(int value)
{
    setKnob(Xml::xmlKeyModMix(), value);
}

int Synth5DialogModel::wheelModDepth() const
{
    return knob(Xml::xmlKeyModDepth());
}

void Synth5DialogModel::setWheelModDepth(int value)
{
    setKnob(Xml::xmlKeyModDepth(), value);
}

bool Synth5DialogModel::wheelModFreqA() const
{
    return flag(Xml::xmlKeyWheelModFreqA());
}

void Synth5DialogModel::setWheelModFreqA(bool value)
{
    setFlag(Xml::xmlKeyWheelModFreqA(), value);
}

bool Synth5DialogModel::wheelModFreqB() const
{
    return flag(Xml::xmlKeyWheelModFreqB());
}

void Synth5DialogModel::setWheelModFreqB(bool value)
{
    setFlag(Xml::xmlKeyWheelModFreqB(), value);
}

bool Synth5DialogModel::wheelModPwA() const
{
    return flag(Xml::xmlKeyWheelModPwA());
}

void Synth5DialogModel::setWheelModPwA(bool value)
{
    setFlag(Xml::xmlKeyWheelModPwA(), value);
}

bool Synth5DialogModel::wheelModPwB() const
{
    return flag(Xml::xmlKeyWheelModPwB());
}

void Synth5DialogModel::setWheelModPwB(bool value)
{
    setFlag(Xml::xmlKeyWheelModPwB(), value);
}

bool Synth5DialogModel::wheelModFilter() const
{
    return flag(Xml::xmlKeyFilterModulation());
}

void Synth5DialogModel::setWheelModFilter(bool value)
{
    setFlag(Xml::xmlKeyFilterModulation(), value);
}

bool Synth5DialogModel::unison() const
{
    return flag(Xml::xmlKeyUnison());
}

void Synth5DialogModel::setUnison(bool value)
{
    setFlag(Xml::xmlKeyUnison(), value);
}

int Synth5DialogModel::unisonDetune() const
{
    return knob(Xml::xmlKeyUnisonDetune());
}

void Synth5DialogModel::setUnisonDetune(int value)
{
    setKnob(Xml::xmlKeyUnisonDetune(), value);
}

int Synth5DialogModel::notePriority() const
{
    return choice(Xml::xmlKeyNotePriority());
}

void Synth5DialogModel::setNotePriority(int value)
{
    setChoice(Xml::xmlKeyNotePriority(), value);
}

int Synth5DialogModel::glide() const
{
    return knob(Xml::xmlKeyGlide());
}

void Synth5DialogModel::setGlide(int value)
{
    setKnob(Xml::xmlKeyGlide(), value);
}

int Synth5DialogModel::vintage() const
{
    return knob(Xml::xmlKeyVintage());
}

void Synth5DialogModel::setVintage(int value)
{
    setKnob(Xml::xmlKeyVintage(), value);
}

int Synth5DialogModel::panSpread() const
{
    return knob(Xml::xmlKeyPanSpread());
}

void Synth5DialogModel::setPanSpread(int value)
{
    setKnob(Xml::xmlKeyPanSpread(), value);
}

int Synth5DialogModel::velocitySensitivity() const
{
    return knob(Xml::xmlKeyVelocitySensitivity());
}

void Synth5DialogModel::setVelocitySensitivity(int value)
{
    setKnob(Xml::xmlKeyVelocitySensitivity(), value);
}

int Synth5DialogModel::pitchBendRange() const
{
    return choice(Xml::xmlKeyPitchBendRange());
}

void Synth5DialogModel::setPitchBendRange(int value)
{
    setChoice(Xml::xmlKeyPitchBendRange(), value);
}

int Synth5DialogModel::lpfCutoff() const
{
    return knob(Xml::xmlKeyLpfCutoff());
}

void Synth5DialogModel::setLpfCutoff(int value)
{
    setKnob(Xml::xmlKeyLpfCutoff(), value);
}

int Synth5DialogModel::hpfCutoff() const
{
    return knob(Xml::xmlKeyHpfCutoff());
}

void Synth5DialogModel::setHpfCutoff(int value)
{
    setKnob(Xml::xmlKeyHpfCutoff(), value);
}

bool Synth5DialogModel::envLink() const
{
    return m_device ? m_device->envLink() : false;
}

void Synth5DialogModel::setEnvLink(bool linked)
{
    if (m_device) {
        m_device->setEnvLink(linked);
    }
}

int Synth5DialogModel::oscillatorPreviewRevision() const
{
    return m_oscillatorPreviewRevision;
}

QList<qreal> Synth5DialogModel::oscillatorPreview(int oscillator, int points) const
{
    QList<qreal> preview;
    if (m_device && oscillator >= 0 && points > 0) {
        for (const float value : m_device->oscillatorPreview(static_cast<size_t>(oscillator), static_cast<size_t>(points))) {
            preview.append(static_cast<qreal>(value));
        }
    }
    return preview;
}

void Synth5DialogModel::requestSettings()
{
    m_oscillatorPreviewRevision++;
    emit oscillatorPreviewChanged();
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit octaveChanged();
    emit controlsChanged();
}

} // namespace noteahead
