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

#include "space_fx_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "space_fx_device.hpp"
#include "space_fx_presets.hpp"
#include "space_fx_sweep_controller.hpp"

#include <cmath>

namespace noteahead {

namespace NahdXml = Constants::NahdXml;

namespace {

int toKnob(float value)
{
    return static_cast<int>(std::round(value * Constants::uiInternalScaling()));
}

float fromKnob(int value)
{
    return static_cast<float>(value) / Constants::uiInternalScaling();
}

QString noteValue(double beats)
{
    const double wholeNotes = beats / 4.0;
    return wholeNotes >= 1.0 ? QString { "%1/1" }.arg(std::lround(wholeNotes)) : QString { "1/%1" }.arg(std::lround(1.0 / wholeNotes));
}

QStringList noteValues(const std::vector<double> & beats)
{
    QStringList names;
    for (auto && length : beats) {
        names.append(noteValue(length));
    }
    return names;
}

} // namespace

SpaceFxDialogModel::SpaceFxDialogModel(std::shared_ptr<SpaceFxDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    for (size_t sweep = 0; sweep < SpaceFxDevice::SweepCount; sweep++) {
        m_sweeps.push_back(new SpaceFxSweepController { sweep, *this });
    }
    connectDeviceSignals();
}

SpaceFxDialogModel::~SpaceFxDialogModel() = default;

DeviceDialogModel::DeviceS SpaceFxDialogModel::device() const
{
    return m_device;
}

bool SpaceFxDialogModel::setDevice(DeviceS device)
{
    if (const auto spaceFx = std::dynamic_pointer_cast<SpaceFxDevice>(device)) {
        setDevice(spaceFx);
        return true;
    }
    return false;
}

void SpaceFxDialogModel::setDevice(std::shared_ptr<SpaceFxDevice> device)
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

std::shared_ptr<SpaceFxDevice> SpaceFxDialogModel::spaceFxDevice() const
{
    return m_device;
}

QStringList SpaceFxDialogModel::factoryPresetNames() const
{
    QStringList names;
    for (auto && preset : SpaceFxPresets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void SpaceFxDialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

int SpaceFxDialogModel::engine() const
{
    return m_device ? static_cast<int>(m_device->engine()) : 0;
}

void SpaceFxDialogModel::setEngine(int value)
{
    if (m_device) {
        m_device->setEngine(static_cast<SpaceFxDevice::Engine>(value));
    }
}

int SpaceFxDialogModel::waveform() const
{
    return m_device ? static_cast<int>(m_device->waveform()) : 0;
}

void SpaceFxDialogModel::setWaveform(int value)
{
    if (m_device) {
        m_device->setWaveform(static_cast<PolyBlepOscillator::Waveform>(value));
    }
}

int SpaceFxDialogModel::pitch() const
{
    return m_device ? toKnob(m_device->pitch()) : 0;
}

void SpaceFxDialogModel::setPitch(int value)
{
    if (m_device) {
        m_device->setPitch(fromKnob(value));
    }
}

int SpaceFxDialogModel::detune() const
{
    return m_device ? toKnob(m_device->detune()) : 0;
}

void SpaceFxDialogModel::setDetune(int value)
{
    if (m_device) {
        m_device->setDetune(fromKnob(value));
    }
}

int SpaceFxDialogModel::modDepth() const
{
    return m_device ? toKnob(m_device->modDepth()) : 0;
}

void SpaceFxDialogModel::setModDepth(int value)
{
    if (m_device) {
        m_device->setModDepth(fromKnob(value));
    }
}

int SpaceFxDialogModel::airBlend() const
{
    return m_device ? toKnob(m_device->airBlend()) : 0;
}

void SpaceFxDialogModel::setAirBlend(int value)
{
    if (m_device) {
        m_device->setAirBlend(fromKnob(value));
    }
}

int SpaceFxDialogModel::airColour() const
{
    return m_device ? toKnob(m_device->airColour()) : 0;
}

void SpaceFxDialogModel::setAirColour(int value)
{
    if (m_device) {
        m_device->setAirColour(fromKnob(value));
    }
}

int SpaceFxDialogModel::filterType() const
{
    return m_device ? static_cast<int>(m_device->filterType()) : 0;
}

void SpaceFxDialogModel::setFilterType(int value)
{
    if (m_device) {
        m_device->setFilterType(static_cast<SpaceFxDevice::FilterType>(value));
    }
}

int SpaceFxDialogModel::cutoff() const
{
    return m_device ? toKnob(m_device->cutoff()) : 0;
}

void SpaceFxDialogModel::setCutoff(int value)
{
    if (m_device) {
        m_device->setCutoff(fromKnob(value));
    }
}

int SpaceFxDialogModel::resonance() const
{
    return m_device ? toKnob(m_device->resonance()) : 0;
}

void SpaceFxDialogModel::setResonance(int value)
{
    if (m_device) {
        m_device->setResonance(fromKnob(value));
    }
}

int SpaceFxDialogModel::stereoOffset() const
{
    return m_device ? toKnob(m_device->stereoOffset()) : 0;
}

void SpaceFxDialogModel::setStereoOffset(int value)
{
    if (m_device) {
        m_device->setStereoOffset(fromKnob(value));
    }
}

int SpaceFxDialogModel::drive() const
{
    return m_device ? toKnob(m_device->drive()) : 0;
}

void SpaceFxDialogModel::setDrive(int value)
{
    if (m_device) {
        m_device->setDrive(fromKnob(value));
    }
}

int SpaceFxDialogModel::lpfCutoff() const
{
    return m_device ? toKnob(m_device->lpfCutoff()) : 0;
}

void SpaceFxDialogModel::setLpfCutoff(int value)
{
    if (m_device) {
        m_device->setLpfCutoff(fromKnob(value));
    }
}

int SpaceFxDialogModel::hpfCutoff() const
{
    return m_device ? toKnob(m_device->hpfCutoff()) : 0;
}

void SpaceFxDialogModel::setHpfCutoff(int value)
{
    if (m_device) {
        m_device->setHpfCutoff(fromKnob(value));
    }
}

bool SpaceFxDialogModel::keyTrack() const
{
    return m_device && m_device->keyTrack();
}

void SpaceFxDialogModel::setKeyTrack(bool value)
{
    if (m_device) {
        m_device->setKeyTrack(value);
    }
}

bool SpaceFxDialogModel::playToEnd() const
{
    return m_device && m_device->playToEnd();
}

void SpaceFxDialogModel::setPlayToEnd(bool value)
{
    if (m_device) {
        m_device->setPlayToEnd(value);
    }
}

int SpaceFxDialogModel::ampAttack() const
{
    return m_device ? toKnob(m_device->ampAttack()) : 0;
}

void SpaceFxDialogModel::setAmpAttack(int value)
{
    if (m_device) {
        m_device->setAmpAttack(fromKnob(value));
    }
}

int SpaceFxDialogModel::ampDecay() const
{
    return m_device ? toKnob(m_device->ampDecay()) : 0;
}

void SpaceFxDialogModel::setAmpDecay(int value)
{
    if (m_device) {
        m_device->setAmpDecay(fromKnob(value));
    }
}

int SpaceFxDialogModel::ampSustain() const
{
    return m_device ? toKnob(m_device->ampSustain()) : 0;
}

void SpaceFxDialogModel::setAmpSustain(int value)
{
    if (m_device) {
        m_device->setAmpSustain(fromKnob(value));
    }
}

int SpaceFxDialogModel::ampRelease() const
{
    return m_device ? toKnob(m_device->ampRelease()) : 0;
}

void SpaceFxDialogModel::setAmpRelease(int value)
{
    if (m_device) {
        m_device->setAmpRelease(fromKnob(value));
    }
}

int SpaceFxDialogModel::velocitySensitivity() const
{
    return m_device ? toKnob(m_device->velocitySensitivity()) : 0;
}

void SpaceFxDialogModel::setVelocitySensitivity(int value)
{
    if (m_device) {
        m_device->setVelocitySensitivity(fromKnob(value));
    }
}

int SpaceFxDialogModel::modFxMode() const
{
    return m_device ? static_cast<int>(m_device->modFxMode()) : 0;
}

void SpaceFxDialogModel::setModFxMode(int value)
{
    if (m_device) {
        m_device->setModFxMode(static_cast<SpaceModulator::Mode>(value));
    }
}

int SpaceFxDialogModel::modFxRate() const
{
    return m_device ? toKnob(m_device->modFxRate()) : 0;
}

void SpaceFxDialogModel::setModFxRate(int value)
{
    if (m_device) {
        m_device->setModFxRate(fromKnob(value));
    }
}

int SpaceFxDialogModel::modFxDepth() const
{
    return m_device ? toKnob(m_device->modFxDepth()) : 0;
}

void SpaceFxDialogModel::setModFxDepth(int value)
{
    if (m_device) {
        m_device->setModFxDepth(fromKnob(value));
    }
}

int SpaceFxDialogModel::modFxFeedback() const
{
    return m_device ? toKnob(m_device->modFxFeedback()) : 0;
}

void SpaceFxDialogModel::setModFxFeedback(int value)
{
    if (m_device) {
        m_device->setModFxFeedback(fromKnob(value));
    }
}

int SpaceFxDialogModel::modFxMix() const
{
    return m_device ? toKnob(m_device->modFxMix()) : 0;
}

void SpaceFxDialogModel::setModFxMix(int value)
{
    if (m_device) {
        m_device->setModFxMix(fromKnob(value));
    }
}

int SpaceFxDialogModel::delayDivision() const
{
    return m_device ? m_device->delayDivision() : 0;
}

void SpaceFxDialogModel::setDelayDivision(int value)
{
    if (m_device) {
        m_device->setDelayDivision(value);
    }
}

int SpaceFxDialogModel::delayFeedback() const
{
    return m_device ? toKnob(m_device->delayFeedback()) : 0;
}

void SpaceFxDialogModel::setDelayFeedback(int value)
{
    if (m_device) {
        m_device->setDelayFeedback(fromKnob(value));
    }
}

int SpaceFxDialogModel::delayMix() const
{
    return m_device ? toKnob(m_device->delayMix()) : 0;
}

void SpaceFxDialogModel::setDelayMix(int value)
{
    if (m_device) {
        m_device->setDelayMix(fromKnob(value));
    }
}

int SpaceFxDialogModel::reverbSize() const
{
    return m_device ? toKnob(m_device->reverbSize()) : 0;
}

void SpaceFxDialogModel::setReverbSize(int value)
{
    if (m_device) {
        m_device->setReverbSize(fromKnob(value));
    }
}

int SpaceFxDialogModel::reverbDecay() const
{
    return m_device ? toKnob(m_device->reverbDecay()) : 0;
}

void SpaceFxDialogModel::setReverbDecay(int value)
{
    if (m_device) {
        m_device->setReverbDecay(fromKnob(value));
    }
}

int SpaceFxDialogModel::reverbDamping() const
{
    return m_device ? toKnob(m_device->reverbDamping()) : 0;
}

void SpaceFxDialogModel::setReverbDamping(int value)
{
    if (m_device) {
        m_device->setReverbDamping(fromKnob(value));
    }
}

int SpaceFxDialogModel::reverbShimmer() const
{
    return m_device ? toKnob(m_device->reverbShimmer()) : 0;
}

void SpaceFxDialogModel::setReverbShimmer(int value)
{
    if (m_device) {
        m_device->setReverbShimmer(fromKnob(value));
    }
}

int SpaceFxDialogModel::reverbMix() const
{
    return m_device ? toKnob(m_device->reverbMix()) : 0;
}

void SpaceFxDialogModel::setReverbMix(int value)
{
    if (m_device) {
        m_device->setReverbMix(fromKnob(value));
    }
}

int SpaceFxDialogModel::lfoWaveform() const
{
    return m_device ? static_cast<int>(std::lround(m_device->lfoParameterValue(NahdXml::xmlKeyWaveform()))) : 0;
}

void SpaceFxDialogModel::setLfoWaveform(int value)
{
    if (m_device) {
        m_device->setLfoParameterValue(NahdXml::xmlKeyWaveform(), static_cast<float>(value));
    }
}

bool SpaceFxDialogModel::lfoSync() const
{
    return m_device && m_device->lfoParameterValue(NahdXml::xmlKeySync()) > 0.5f;
}

void SpaceFxDialogModel::setLfoSync(bool value)
{
    if (m_device) {
        m_device->setLfoParameterValue(NahdXml::xmlKeySync(), value ? 1.0f : 0.0f);
    }
}

int SpaceFxDialogModel::lfoRate() const
{
    return m_device ? toKnob(m_device->lfoParameterValue(NahdXml::xmlKeyRate())) : 0;
}

void SpaceFxDialogModel::setLfoRate(int value)
{
    if (m_device) {
        m_device->setLfoParameterValue(NahdXml::xmlKeyRate(), fromKnob(value));
    }
}

int SpaceFxDialogModel::lfoTarget1() const
{
    return m_device ? static_cast<int>(m_device->lfoTarget(0)) : 0;
}

void SpaceFxDialogModel::setLfoTarget1(int value)
{
    if (m_device) {
        m_device->setLfoTarget(0, static_cast<SpaceFxDevice::Destination>(value));
    }
}

int SpaceFxDialogModel::lfoDepth1() const
{
    return m_device ? toKnob(m_device->lfoDepth(0)) : 0;
}

void SpaceFxDialogModel::setLfoDepth1(int value)
{
    if (m_device) {
        m_device->setLfoDepth(0, fromKnob(value));
    }
}

int SpaceFxDialogModel::lfoTarget2() const
{
    return m_device ? static_cast<int>(m_device->lfoTarget(1)) : 0;
}

void SpaceFxDialogModel::setLfoTarget2(int value)
{
    if (m_device) {
        m_device->setLfoTarget(1, static_cast<SpaceFxDevice::Destination>(value));
    }
}

int SpaceFxDialogModel::lfoDepth2() const
{
    return m_device ? toKnob(m_device->lfoDepth(1)) : 0;
}

void SpaceFxDialogModel::setLfoDepth2(int value)
{
    if (m_device) {
        m_device->setLfoDepth(1, fromKnob(value));
    }
}

int SpaceFxDialogModel::lfoSyncDivision() const
{
    const auto last = static_cast<double>(SpaceFxDevice::lfoSyncBars().size() - 1);
    return m_device ? static_cast<int>(std::lround(m_device->lfoParameterValue(NahdXml::xmlKeyRate()) * last)) : 0;
}

void SpaceFxDialogModel::setLfoSyncDivision(int value)
{
    if (m_device) {
        const auto last = static_cast<float>(SpaceFxDevice::lfoSyncBars().size() - 1);
        m_device->setLfoParameterValue(NahdXml::xmlKeyRate(), static_cast<float>(value) / last);
    }
}

QVariantList SpaceFxDialogModel::sweeps() const
{
    QVariantList list;
    for (auto * sweep : m_sweeps) {
        list << QVariant::fromValue(static_cast<QObject *>(sweep));
    }
    return list;
}

QStringList SpaceFxDialogModel::syncLengthNames() const
{
    return noteValues(SpaceFxDevice::syncLengthBeats());
}

QStringList SpaceFxDialogModel::lfoSyncNames() const
{
    std::vector<double> beats;
    for (auto && bars : SpaceFxDevice::lfoSyncBars()) {
        beats.push_back(bars * 4.0);
    }
    return noteValues(beats);
}

QStringList SpaceFxDialogModel::delayDivisionNames() const
{
    return {
        "1/16",
        "1/8T",
        "1/8",
        "1/8D",
        "1/4T",
        "1/4",
        "1/4D",
        "1/2",
    };
}

void SpaceFxDialogModel::requestSettings()
{
    emit engineChanged();
    emit waveformChanged();
    emit pitchChanged();
    emit detuneChanged();
    emit modDepthChanged();
    emit airBlendChanged();
    emit airColourChanged();
    emit filterTypeChanged();
    emit cutoffChanged();
    emit resonanceChanged();
    emit stereoOffsetChanged();
    emit driveChanged();
    emit lpfCutoffChanged();
    emit hpfCutoffChanged();
    emit keyTrackChanged();
    emit playToEndChanged();
    emit ampAttackChanged();
    emit ampDecayChanged();
    emit ampSustainChanged();
    emit ampReleaseChanged();
    emit velocitySensitivityChanged();
    emit modFxModeChanged();
    emit modFxRateChanged();
    emit modFxDepthChanged();
    emit modFxFeedbackChanged();
    emit modFxMixChanged();
    emit delayDivisionChanged();
    emit delayFeedbackChanged();
    emit delayMixChanged();
    emit reverbSizeChanged();
    emit reverbDecayChanged();
    emit reverbDampingChanged();
    emit reverbShimmerChanged();
    emit reverbMixChanged();
    emit lfoWaveformChanged();
    emit lfoSyncChanged();
    emit lfoRateChanged();
    emit lfoTarget1Changed();
    emit lfoDepth1Changed();
    emit lfoTarget2Changed();
    emit lfoDepth2Changed();
    for (auto * sweep : m_sweeps) {
        emit sweep->changed();
    }
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit sampleRateChanged();
}

} // namespace noteahead
