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

#include "bass_synth_td_dialog_model.hpp"

#include "../../../common/constants/ui_keys.hpp"
#include "../../../common/utils.hpp"
#include "bass_synth_td_device.hpp"
#include "bass_synth_td_presets.hpp"

#include <QDebug>
#include <cmath>

namespace noteahead {

BassSynthTdDialogModel::BassSynthTdDialogModel(std::shared_ptr<BassSynthTdDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    connectDeviceSignals();
}

BassSynthTdDialogModel::~BassSynthTdDialogModel() = default;

DeviceDialogModel::DeviceS BassSynthTdDialogModel::device() const
{
    return m_device;
}

bool BassSynthTdDialogModel::setDevice(DeviceS device)
{
    if (const auto bassSynth = std::dynamic_pointer_cast<BassSynthTdDevice>(device)) {
        setDevice(bassSynth);
        return true;
    }
    return false;
}

std::shared_ptr<BassSynthTdDevice> BassSynthTdDialogModel::bassSynthTdDevice() const
{
    return m_device;
}

// Oscillator
int BassSynthTdDialogModel::waveform() const
{
    return m_device ? static_cast<int>(m_device->waveform()) : 0;
}

void BassSynthTdDialogModel::setWaveform(int wave)
{
    if (m_device) {
        m_device->setWaveform(static_cast<PolyBlepOscillator::Waveform>(wave));
    }
}

QStringList BassSynthTdDialogModel::factoryPresetNames() const
{
    QStringList names;
    for (const auto & preset : BassSynthTdPresets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void BassSynthTdDialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

QStringList BassSynthTdDialogModel::vcoWaveformNames() const
{
    QStringList list;
    for (auto && name : PolyBlepOscillator::waveformNames()) {
        list << QString::fromStdString(name);
    }
    return list;
}

int BassSynthTdDialogModel::tuning() const
{
    return m_device ? static_cast<int>(std::round(m_device->tuning() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setTuning(int t)
{
    if (m_device) {
        m_device->setTuning(static_cast<float>(t) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::subLevel() const
{
    return m_device ? static_cast<int>(std::round(m_device->subLevel() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setSubLevel(int level)
{
    if (m_device) {
        m_device->setSubLevel(static_cast<float>(level) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::subOctave() const
{
    return m_device ? m_device->subOctave() : 1;
}

void BassSynthTdDialogModel::setSubOctave(int oct)
{
    if (m_device) {
        m_device->setSubOctave(oct);
    }
}

// Filter
int BassSynthTdDialogModel::lpfCutoff() const
{
    return m_device ? static_cast<int>(std::round(m_device->lpfCutoff() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setLpfCutoff(int c)
{
    if (m_device) {
        m_device->setLpfCutoff(static_cast<float>(c) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::lpfResonance() const
{
    return m_device ? static_cast<int>(std::round(m_device->lpfResonance() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setLpfResonance(int r)
{
    if (m_device) {
        m_device->setLpfResonance(static_cast<float>(r) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::hpfCutoff() const
{
    return m_device ? static_cast<int>(std::round(m_device->hpfCutoff() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setHpfCutoff(int c)
{
    if (m_device) {
        m_device->setHpfCutoff(static_cast<float>(c) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::envMod() const
{
    return m_device ? static_cast<int>(std::round(m_device->envMod() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setEnvMod(int m)
{
    if (m_device) {
        m_device->setEnvMod(static_cast<float>(m) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::decay() const
{
    return m_device ? static_cast<int>(std::round(m_device->decay() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setDecay(int d)
{
    if (m_device) {
        m_device->setDecay(static_cast<float>(d) / Constants::uiInternalScaling());
    }
}

// Global / Modifiers
int BassSynthTdDialogModel::accent() const
{
    return m_device ? static_cast<int>(std::round(m_device->accent() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setAccent(int a)
{
    if (m_device) {
        m_device->setAccent(static_cast<float>(a) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::slide() const
{
    return m_device ? static_cast<int>(std::round(m_device->slide() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setSlide(int s)
{
    if (m_device) {
        m_device->setSlide(static_cast<float>(s) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::pitchBendRange() const
{
    return m_device ? m_device->pitchBendRange() : 0;
}

void BassSynthTdDialogModel::setPitchBendRange(int r)
{
    if (m_device) {
        m_device->setPitchBendRange(r);
    }
}

int BassSynthTdDialogModel::distDrive() const
{
    return m_device ? static_cast<int>(std::round(m_device->distDrive() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setDistDrive(int d)
{
    if (m_device) {
        m_device->setDistDrive(static_cast<float>(d) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::distTone() const
{
    return m_device ? static_cast<int>(std::round(m_device->distTone() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setDistTone(int t)
{
    if (m_device) {
        m_device->setDistTone(static_cast<float>(t) / Constants::uiInternalScaling());
    }
}

int BassSynthTdDialogModel::distLevel() const
{
    return m_device ? static_cast<int>(std::round(m_device->distLevel() * Constants::uiInternalScaling())) : 0;
}

void BassSynthTdDialogModel::setDistLevel(int l)
{
    if (m_device) {
        m_device->setDistLevel(static_cast<float>(l) / Constants::uiInternalScaling());
    }
}

void BassSynthTdDialogModel::requestSettings()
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

void BassSynthTdDialogModel::setDevice(std::shared_ptr<BassSynthTdDevice> device)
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
