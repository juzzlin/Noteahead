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

#include "bass_synth_td_v2_dialog_model.hpp"

#include "../../../common/constants/ui_keys.hpp"
#include "../../../common/utils.hpp"
#include "bass_synth_td_v2_device.hpp"
#include "bass_synth_td_v2_presets.hpp"

#include <QDebug>
#include <cmath>

namespace noteahead {

BassSynthTdV2DialogModel::BassSynthTdV2DialogModel(std::shared_ptr<BassSynthTdV2Device> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    connectDeviceSignals();
}

BassSynthTdV2DialogModel::~BassSynthTdV2DialogModel() = default;

DeviceDialogModel::DeviceS BassSynthTdV2DialogModel::device() const
{
    return m_device;
}

bool BassSynthTdV2DialogModel::setDevice(DeviceS device)
{
    if (const auto bassSynth = std::dynamic_pointer_cast<BassSynthTdV2Device>(device)) {
        setDevice(bassSynth);
        return true;
    }
    return false;
}

std::shared_ptr<BassSynthTdV2Device> BassSynthTdV2DialogModel::bassSynthTdV2Device() const
{
    return m_device;
}

// Oscillator
int BassSynthTdV2DialogModel::waveform() const
{
    return m_device ? static_cast<int>(m_device->waveform()) : 0;
}

void BassSynthTdV2DialogModel::setWaveform(int wave)
{
    if (m_device) {
        m_device->setWaveform(static_cast<PolyBlepOscillator::Waveform>(wave));
    }
}

QStringList BassSynthTdV2DialogModel::factoryPresetNames() const
{
    QStringList names;
    for (const auto & preset : BassSynthTdV2Presets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void BassSynthTdV2DialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

QStringList BassSynthTdV2DialogModel::vcoWaveformNames() const
{
    QStringList list;
    for (auto && name : PolyBlepOscillator::waveformNames()) {
        list << QString::fromStdString(name);
    }
    return list;
}

int BassSynthTdV2DialogModel::tuning() const
{
    return m_device ? static_cast<int>(std::round(m_device->tuning() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setTuning(int t)
{
    if (m_device) {
        m_device->setTuning(static_cast<float>(t) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::subLevel() const
{
    return m_device ? static_cast<int>(std::round(m_device->subLevel() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setSubLevel(int level)
{
    if (m_device) {
        m_device->setSubLevel(static_cast<float>(level) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::subOctave() const
{
    return m_device ? m_device->subOctave() : 1;
}

void BassSynthTdV2DialogModel::setSubOctave(int oct)
{
    if (m_device) {
        m_device->setSubOctave(oct);
    }
}

// Filter
int BassSynthTdV2DialogModel::lpfCutoff() const
{
    return m_device ? static_cast<int>(std::round(m_device->lpfCutoff() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setLpfCutoff(int c)
{
    if (m_device) {
        m_device->setLpfCutoff(static_cast<float>(c) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::lpfResonance() const
{
    return m_device ? static_cast<int>(std::round(m_device->lpfResonance() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setLpfResonance(int r)
{
    if (m_device) {
        m_device->setLpfResonance(static_cast<float>(r) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::hpfCutoff() const
{
    return m_device ? static_cast<int>(std::round(m_device->hpfCutoff() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setHpfCutoff(int c)
{
    if (m_device) {
        m_device->setHpfCutoff(static_cast<float>(c) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::envMod() const
{
    return m_device ? static_cast<int>(std::round(m_device->envMod() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setEnvMod(int m)
{
    if (m_device) {
        m_device->setEnvMod(static_cast<float>(m) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::decay() const
{
    return m_device ? static_cast<int>(std::round(m_device->decay() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setDecay(int d)
{
    if (m_device) {
        m_device->setDecay(static_cast<float>(d) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::ampDecay() const
{
    return m_device ? static_cast<int>(std::round(m_device->ampDecay() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setAmpDecay(int d)
{
    if (m_device) {
        m_device->setAmpDecay(static_cast<float>(d) / Constants::uiInternalScaling());
    }
}

bool BassSynthTdV2DialogModel::ampDecayLink() const
{
    return m_device ? m_device->ampDecayLink() : true;
}

void BassSynthTdV2DialogModel::setAmpDecayLink(bool linked)
{
    if (m_device) {
        m_device->setAmpDecayLink(linked);
    }
}

// Global / Modifiers
int BassSynthTdV2DialogModel::accent() const
{
    return m_device ? static_cast<int>(std::round(m_device->accent() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setAccent(int a)
{
    if (m_device) {
        m_device->setAccent(static_cast<float>(a) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::slide() const
{
    return m_device ? static_cast<int>(std::round(m_device->slide() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setSlide(int s)
{
    if (m_device) {
        m_device->setSlide(static_cast<float>(s) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::pitchBendRange() const
{
    return m_device ? m_device->pitchBendRange() : 0;
}

void BassSynthTdV2DialogModel::setPitchBendRange(int r)
{
    if (m_device) {
        m_device->setPitchBendRange(r);
    }
}

int BassSynthTdV2DialogModel::distDrive() const
{
    return m_device ? static_cast<int>(std::round(m_device->distDrive() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setDistDrive(int d)
{
    if (m_device) {
        m_device->setDistDrive(static_cast<float>(d) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::distTone() const
{
    return m_device ? static_cast<int>(std::round(m_device->distTone() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setDistTone(int t)
{
    if (m_device) {
        m_device->setDistTone(static_cast<float>(t) / Constants::uiInternalScaling());
    }
}

int BassSynthTdV2DialogModel::distLevel() const
{
    return m_device ? static_cast<int>(std::round(m_device->distLevel() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdV2DialogModel::setDistLevel(int l)
{
    if (m_device) {
        m_device->setDistLevel(static_cast<float>(l) / Constants::uiInternalScaling());
    }
}

void BassSynthTdV2DialogModel::requestSettings()
{
    emit waveformChanged();
    emit tuningChanged();
    emit subLevelChanged();
    emit subOctaveChanged();
    emit lpfCutoffChanged();
    emit lpfResonanceChanged();
    emit hpfCutoffChanged();
    emit envModChanged();
    emit decayChanged();
    emit ampDecayChanged();
    emit ampDecayLinkChanged();
    emit accentChanged();
    emit slideChanged();
    emit pitchBendRangeChanged();
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit sampleRateChanged();
    emit distDriveChanged();
    emit distToneChanged();
    emit distLevelChanged();
}

void BassSynthTdV2DialogModel::setDevice(std::shared_ptr<BassSynthTdV2Device> device)
{
    if (m_device != device) {
        if (m_device) {
            disconnect(m_device.get(), nullptr, this, nullptr);
        }
        m_device = std::move(device);
        connectDeviceSignals();
        emit deviceChanged();
        requestSettings();
    }
}

} // namespace noteahead
