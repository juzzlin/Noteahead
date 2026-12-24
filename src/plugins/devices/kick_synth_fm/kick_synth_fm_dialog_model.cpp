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

#include "kick_synth_fm_dialog_model.hpp"

#include "../../../application/note_converter.hpp"
#include "../../../application/service/drum_hit_preview.hpp"
#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../fm_synth/fm_synth_device.hpp"
#include "kick_synth_fm_device.hpp"
#include "kick_synth_fm_keys.hpp"
#include "kick_synth_fm_operator_controller.hpp"
#include "kick_synth_fm_presets.hpp"

#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
constexpr double NoteMatchToleranceCents { 15.0 };

double midiNoteToHz(int midiNote)
{
    return 440.0 * std::exp2((static_cast<double>(midiNote) - 69.0) / 12.0);
}

QString formatNoteHz(double hz)
{
    if (hz < 100.0) {
        return QString { "%1 Hz" }.arg(hz, 0, 'f', 1);
    }
    return QString { "%1 Hz" }.arg(std::round(hz));
}

std::vector<int> inRangeMidiNotes()
{
    std::vector<int> notes {};
    for (int midi { 0 }; midi <= 127; midi++) {
        const double hz { midiNoteToHz(midi) };
        if (hz >= KickSynthFmDevice::MinFrequency && hz <= KickSynthFmDevice::MaxFrequency) {
            notes.push_back(midi);
        }
    }
    return notes;
}

} // namespace

KickSynthFmDialogModel::KickSynthFmDialogModel(std::shared_ptr<KickSynthFmDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    for (size_t op { 0 }; op < KickSynthFmDevice::OperatorCount; op++) {
        m_operators.push_back(new KickSynthFmOperatorController { op, *this });
    }

    m_waveform = new DrumHitWaveformModel {
        {
          .render = [this](int peakCount) -> DrumHitPreview::Preview {
              if (!m_device) {
                  return {};
              }
              const auto createCopy = [this] { return std::make_unique<KickSynthFmDevice>(m_device->name()); };
              return DrumHitPreview::render(*m_device, createCopy, {}, KickSynthFmDevice::RootNote, peakCount, Constants::defaultSampleRate());
          },
          .envelope = [this]() -> DrumHitWaveformModel::Envelope {
              if (!m_device) {
                  return {};
              }
              return {
                  .attack = m_device->carrierAttackSeconds(),
                  .hold = 0.0,
                  .decay = m_device->carrierDecaySeconds(),
                  .sustain = 0.0,
                  .release = 0.0,
                  .curve = m_device->carrierCurve(),
              };
          },
          .elapsedSeconds = [this]() -> std::optional<double> {
              return m_device ? m_device->elapsedSeconds() : std::nullopt;
          },
          .device = [this]() -> std::shared_ptr<Device> {
              return m_device;
          },
        },
        this
    };

    connectDeviceSignals();
}

KickSynthFmDialogModel::~KickSynthFmDialogModel() = default;

DeviceDialogModel::DeviceS KickSynthFmDialogModel::device() const
{
    return m_device;
}

bool KickSynthFmDialogModel::setDevice(DeviceDialogModel::DeviceS device)
{
    if (const auto kick = std::dynamic_pointer_cast<KickSynthFmDevice>(device)) {
        setDevice(kick);
        return true;
    }
    return false;
}

void KickSynthFmDialogModel::setDevice(std::shared_ptr<KickSynthFmDevice> device)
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

QStringList KickSynthFmDialogModel::factoryPresetNames() const
{
    QStringList names {};
    for (auto && preset : KickSynthFmPresets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void KickSynthFmDialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

QVariantList KickSynthFmDialogModel::operators() const
{
    QVariantList list {};
    for (auto * op : m_operators) {
        list << QVariant::fromValue(static_cast<QObject *>(op));
    }
    return list;
}

QStringList KickSynthFmDialogModel::algorithmNames() const
{
    QStringList list {};
    for (auto && name : FmSynthDevice::algorithmNames()) {
        list << QString::fromStdString(name);
    }
    return list;
}

QStringList KickSynthFmDialogModel::operatorWaveformNames() const
{
    QStringList list {};
    for (auto && name : FmOperator::waveformNames()) {
        list << QString::fromStdString(name);
    }
    return list;
}

QStringList KickSynthFmDialogModel::noiseFilterModeNames() const
{
    return { "LP", "BP", "HP" };
}

QStringList KickSynthFmDialogModel::driveModeNames() const
{
    return { tr("Soft"), tr("Hard"), tr("Fold"), tr("Tube") };
}

QVariantList KickSynthFmDialogModel::tuneNoteChoices() const
{
    QVariantList choices {};
    for (const int midi : inRangeMidiNotes()) {
        const auto noteName { QString::fromStdString(NoteConverter::midiToString(static_cast<uint8_t>(midi))) };
        const double hz { midiNoteToHz(midi) };
        choices.push_back(QVariantMap {
          { "midiNote", midi },
          { "note", noteName },
          { "label", QString { "%1 (%2)" }.arg(noteName, formatNoteHz(hz)) },
        });
    }
    return choices;
}

int KickSynthFmDialogModel::tuneNoteIndex() const
{
    if (!m_device) {
        return -1;
    }
    const double currentHz { ParameterMapper::mapExponential(static_cast<double>(m_device->knob(Xml::xmlKeyFrequency())), KickSynthFmDevice::MinFrequency, KickSynthFmDevice::MaxFrequency) };
    if (currentHz <= 0.0) {
        return -1;
    }
    const auto notes { inRangeMidiNotes() };
    int bestIndex { -1 };
    double bestCents { std::numeric_limits<double>::max() };
    for (size_t i { 0 }; i < notes.size(); i++) {
        const double cents { std::abs(1200.0 * std::log2(currentHz / midiNoteToHz(notes.at(i)))) };
        if (cents < bestCents) {
            bestCents = cents;
            bestIndex = static_cast<int>(i);
        }
    }
    return bestCents <= NoteMatchToleranceCents ? bestIndex : -1;
}

void KickSynthFmDialogModel::setTuneNote(int midiNote)
{
    if (!m_device || midiNote < 0 || midiNote > 127) {
        return;
    }
    const double hz { midiNoteToHz(midiNote) };
    if (hz < KickSynthFmDevice::MinFrequency || hz > KickSynthFmDevice::MaxFrequency) {
        return;
    }
    const float position { static_cast<float>(ParameterMapper::unmapExponential(hz, KickSynthFmDevice::MinFrequency, KickSynthFmDevice::MaxFrequency)) };
    m_device->setKnob(Xml::xmlKeyFrequency(), position);
}

int KickSynthFmDialogModel::knob(const QString & key) const
{
    return m_device ? static_cast<int>(std::round(m_device->knob(key) * Constants::uiInternalScaling())) : 0;
}

void KickSynthFmDialogModel::setKnob(const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(key, static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int KickSynthFmDialogModel::choice(const QString & key) const
{
    return m_device ? m_device->discrete(key) : 0;
}

void KickSynthFmDialogModel::setChoice(const QString & key, int value)
{
    if (m_device) {
        m_device->setDiscrete(key, value);
    }
}

int KickSynthFmDialogModel::algorithm() const
{
    return choice(Xml::xmlKeyAlgorithm());
}

void KickSynthFmDialogModel::setAlgorithm(int algorithm)
{
    setChoice(Xml::xmlKeyAlgorithm(), algorithm);
}

int KickSynthFmDialogModel::tune() const
{
    return knob(Xml::xmlKeyFrequency());
}

void KickSynthFmDialogModel::setTune(int value)
{
    setKnob(Xml::xmlKeyFrequency(), value);
}

int KickSynthFmDialogModel::feedback() const
{
    return knob(Xml::xmlKeyFeedback());
}

void KickSynthFmDialogModel::setFeedback(int value)
{
    setKnob(Xml::xmlKeyFeedback(), value);
}

int KickSynthFmDialogModel::pitchDepth() const
{
    return knob(Xml::xmlKeyPitchDepth());
}

void KickSynthFmDialogModel::setPitchDepth(int value)
{
    setKnob(Xml::xmlKeyPitchDepth(), value);
}

int KickSynthFmDialogModel::pitchDecay() const
{
    return knob(Xml::xmlKeyPitchDecay());
}

void KickSynthFmDialogModel::setPitchDecay(int value)
{
    setKnob(Xml::xmlKeyPitchDecay(), value);
}

int KickSynthFmDialogModel::velocitySensitivity() const
{
    return knob(Xml::xmlKeyVelocitySensitivity());
}

void KickSynthFmDialogModel::setVelocitySensitivity(int value)
{
    setKnob(Xml::xmlKeyVelocitySensitivity(), value);
}

int KickSynthFmDialogModel::modVelocitySensitivity() const
{
    return knob(Xml::xmlKeyModVelocitySensitivity());
}

void KickSynthFmDialogModel::setModVelocitySensitivity(int value)
{
    setKnob(Xml::xmlKeyModVelocitySensitivity(), value);
}

bool KickSynthFmDialogModel::noiseEnabled() const
{
    return knob(Xml::xmlKeyNoiseEnabled()) >= 500;
}

void KickSynthFmDialogModel::setNoiseEnabled(bool enabled)
{
    setKnob(Xml::xmlKeyNoiseEnabled(), enabled ? static_cast<int>(Constants::uiInternalScaling()) : 0);
}

int KickSynthFmDialogModel::noiseLevel() const
{
    return knob(Xml::xmlKeyNoiseLevel());
}

void KickSynthFmDialogModel::setNoiseLevel(int value)
{
    setKnob(Xml::xmlKeyNoiseLevel(), value);
}

int KickSynthFmDialogModel::noiseModulation() const
{
    return knob(Xml::xmlKeyNoiseModulation());
}

void KickSynthFmDialogModel::setNoiseModulation(int value)
{
    setKnob(Xml::xmlKeyNoiseModulation(), value);
}

int KickSynthFmDialogModel::noiseTarget() const
{
    return choice(Xml::xmlKeyNoiseTarget());
}

void KickSynthFmDialogModel::setNoiseTarget(int value)
{
    setChoice(Xml::xmlKeyNoiseTarget(), value);
}

int KickSynthFmDialogModel::noiseAttack() const
{
    return knob(Xml::xmlKeyNoiseAttack());
}

void KickSynthFmDialogModel::setNoiseAttack(int value)
{
    setKnob(Xml::xmlKeyNoiseAttack(), value);
}

int KickSynthFmDialogModel::noiseDecay() const
{
    return knob(Xml::xmlKeyNoiseDecay());
}

void KickSynthFmDialogModel::setNoiseDecay(int value)
{
    setKnob(Xml::xmlKeyNoiseDecay(), value);
}

int KickSynthFmDialogModel::noiseCurve() const
{
    return knob(Xml::xmlKeyNoiseCurve());
}

void KickSynthFmDialogModel::setNoiseCurve(int value)
{
    setKnob(Xml::xmlKeyNoiseCurve(), value);
}

int KickSynthFmDialogModel::noiseFilterMode() const
{
    return choice(Xml::xmlKeyNoiseFilterMode());
}

void KickSynthFmDialogModel::setNoiseFilterMode(int value)
{
    setChoice(Xml::xmlKeyNoiseFilterMode(), value);
}

int KickSynthFmDialogModel::noiseCutoff() const
{
    return knob(Xml::xmlKeyNoiseCutoff());
}

void KickSynthFmDialogModel::setNoiseCutoff(int value)
{
    setKnob(Xml::xmlKeyNoiseCutoff(), value);
}

int KickSynthFmDialogModel::noiseResonance() const
{
    return knob(Xml::xmlKeyNoiseResonance());
}

void KickSynthFmDialogModel::setNoiseResonance(int value)
{
    setKnob(Xml::xmlKeyNoiseResonance(), value);
}

int KickSynthFmDialogModel::drive() const
{
    return knob(Xml::xmlKeyDrive());
}

void KickSynthFmDialogModel::setDrive(int value)
{
    setKnob(Xml::xmlKeyDrive(), value);
}

int KickSynthFmDialogModel::driveMode() const
{
    return choice(Xml::xmlKeyDriveMode());
}

void KickSynthFmDialogModel::setDriveMode(int mode)
{
    setChoice(Xml::xmlKeyDriveMode(), mode);
}

int KickSynthFmDialogModel::lpfCutoff() const
{
    return knob(Xml::xmlKeyLpfCutoff());
}

void KickSynthFmDialogModel::setLpfCutoff(int value)
{
    setKnob(Xml::xmlKeyLpfCutoff(), value);
}

int KickSynthFmDialogModel::hpfCutoff() const
{
    return knob(Xml::xmlKeyHpfCutoff());
}

void KickSynthFmDialogModel::setHpfCutoff(int value)
{
    setKnob(Xml::xmlKeyHpfCutoff(), value);
}

bool KickSynthFmDialogModel::chromatic() const
{
    return knob(Xml::xmlKeyChromaticMode()) >= 500;
}

void KickSynthFmDialogModel::setChromatic(bool enabled)
{
    setKnob(Xml::xmlKeyChromaticMode(), enabled ? static_cast<int>(Constants::uiInternalScaling()) : 0);
}

QObject * KickSynthFmDialogModel::waveform() const
{
    return m_waveform;
}

void KickSynthFmDialogModel::retranslate()
{
    DeviceDialogModel::retranslate();
    emit translationsChanged();
}

void KickSynthFmDialogModel::requestSettings()
{
    m_waveform->schedule();
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit algorithmChanged();
    emit tuneChanged();
    emit feedbackChanged();
    emit pitchDepthChanged();
    emit pitchDecayChanged();
    emit velocitySensitivityChanged();
    emit modVelocitySensitivityChanged();
    emit noiseEnabledChanged();
    emit noiseLevelChanged();
    emit noiseModulationChanged();
    emit noiseTargetChanged();
    emit noiseAttackChanged();
    emit noiseDecayChanged();
    emit noiseCurveChanged();
    emit noiseFilterModeChanged();
    emit noiseCutoffChanged();
    emit noiseResonanceChanged();
    emit driveChanged();
    emit driveModeChanged();
    emit lpfCutoffChanged();
    emit hpfCutoffChanged();
    emit chromaticChanged();
    for (auto * op : m_operators) {
        emit op->changed();
    }
}

} // namespace noteahead
