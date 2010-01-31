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

#include "kick_synth_edm_dialog_model.hpp"

#include "../../../application/note_converter.hpp"
#include "../../../application/service/drum_hit_preview.hpp"
#include "../../../common/constants.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "kick_synth_edm_device.hpp"
#include "kick_synth_edm_presets.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace noteahead {

namespace {
namespace Xml = Constants::NahdXml;
constexpr int SectionCount { static_cast<int>(KickSynthEdmDevice::Section::Output) + 1 };
constexpr double NoteMatchToleranceCents { 15.0 };

bool supportsNoteTuning(const QString & key)
{
    return key == Xml::xmlKeyTune() || key == Xml::xmlKeyBeaterTune();
}

double midiNoteToHz(int midiNote)
{
    return 440.0 * std::exp2((static_cast<double>(midiNote) - 69.0) / 12.0);
}

QString formatNoteHz(double hz)
{
    if (hz < 100.0) {
        return QString { "%1 Hz" }.arg(hz, 0, 'f', 1);
    }
    if (hz < 1000.0) {
        return QString { "%1 Hz" }.arg(std::round(hz));
    }
    return QString { "%1 kHz" }.arg(hz / 1000.0, 0, 'f', 2);
}

const KickSynthEdmDevice::LayerParameter * findLayerParameter(const QString & key)
{
    const auto & params { KickSynthEdmDevice::layerParameters() };
    const auto it { std::ranges::find(params, key, &KickSynthEdmDevice::LayerParameter::key) };
    return it != params.end() ? &(*it) : nullptr;
}

std::vector<int> inRangeMidiNotes(const ParameterDisplay & display)
{
    std::vector<int> notes;
    for (int midi { 0 }; midi <= 127; midi++) {
        const double hz { midiNoteToHz(midi) };
        if (hz >= display.min && hz <= display.max) {
            notes.push_back(midi);
        }
    }
    return notes;
}

QVariantList noteChoicesFor(const ParameterDisplay & display)
{
    QVariantList choices;
    for (const int midi : inRangeMidiNotes(display)) {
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
} // namespace

KickSynthEdmDialogModel::KickSynthEdmDialogModel(std::shared_ptr<KickSynthEdmDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    m_waveform = new DrumHitWaveformModel {
        {
          .render = [this](int peakCount) -> DrumHitPreview::Preview {
              if (!m_device) {
                  return {};
              }
              const auto createCopy = [this] { return std::make_unique<KickSynthEdmDevice>(m_device->name()); };
              // The layers' envelopes are the sound itself rather than a stage after it: the
              // picture is the hit as heard, and the envelope is drawn over it to set it by
              return DrumHitPreview::render(*m_device, createCopy, {}, KickSynthEdmDevice::RootNote, peakCount, Constants::defaultSampleRate());
          },
          .envelope = [this]() -> DrumHitWaveformModel::Envelope {
              if (!m_device) {
                  return {};
              }
              const auto layer = static_cast<size_t>(m_selectedLayer);
              return {
                  .attack = m_device->ampAttackSeconds(layer),
                  .hold = m_device->ampHoldSeconds(layer),
                  .decay = m_device->ampDecaySeconds(layer),
                  .sustain = 0.0,
                  .release = 0.0,
                  .curve = m_device->ampCurve(layer),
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

KickSynthEdmDialogModel::~KickSynthEdmDialogModel() = default;

DeviceDialogModel::DeviceS KickSynthEdmDialogModel::device() const
{
    return m_device;
}

bool KickSynthEdmDialogModel::setDevice(DeviceDialogModel::DeviceS device)
{
    if (const auto kick = std::dynamic_pointer_cast<KickSynthEdmDevice>(device)) {
        setDevice(kick);
        return true;
    }
    return false;
}

void KickSynthEdmDialogModel::setDevice(std::shared_ptr<KickSynthEdmDevice> device)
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

QStringList KickSynthEdmDialogModel::factoryPresetNames() const
{
    QStringList names;
    for (auto && preset : KickSynthEdmPresets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void KickSynthEdmDialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

int KickSynthEdmDialogModel::knobRevision() const
{
    return m_knobRevision;
}

QVariantList KickSynthEdmDialogModel::layerKnobs() const
{
    std::vector<QVariantList> sections(SectionCount);
    for (auto && parameter : KickSynthEdmDevice::layerParameters()) {
        const auto & display = parameter.display;
        sections.at(static_cast<size_t>(parameter.section)).push_back(QVariantMap {
          { "key", parameter.key },
          { "label", QCoreApplication::translate("KickSynthEdm", parameter.shortLabel) },
          { "mapping", QString::fromStdString(display.mappingName()) },
          { "min", display.min },
          { "max", display.max },
          { "unit", QString::fromStdString(display.unit) },
          { "toolTip", parameter.toolTip ? QCoreApplication::translate("KickSynthEdm", parameter.toolTip) : QString {} },
          { "noteChoices", supportsNoteTuning(parameter.key) ? noteChoicesFor(display) : QVariantList {} },
        });
    }
    QVariantList knobs;
    for (auto && section : sections) {
        knobs.push_back(section);
    }
    return knobs;
}

int KickSynthEdmDialogModel::selectedLayer() const
{
    return m_selectedLayer;
}

void KickSynthEdmDialogModel::setSelectedLayer(int layer)
{
    layer = std::clamp(layer, 0, static_cast<int>(KickSynthEdmDevice::LayerCount) - 1);
    if (m_selectedLayer != layer) {
        m_selectedLayer = layer;
        emit selectedLayerChanged();
        // The overlay is the selected layer's envelope; the picture underneath stays the same
        m_waveform->schedule();
    }
}

QStringList KickSynthEdmDialogModel::lfoWaveformNames() const
{
    QStringList names;
    for (auto && name : Lfo::waveformNames()) {
        names << QString::fromStdString(name);
    }
    return names;
}

QStringList KickSynthEdmDialogModel::lfoModeNames() const
{
    return { tr("Normal"), tr("BPM"), tr("1-Shot") };
}

QStringList KickSynthEdmDialogModel::lfoTargetNames() const
{
    // In LfoTarget's order, which is what is saved
    return { tr("Tune"), tr("A Tune"), tr("B Tune"), tr("A Pitch Depth"), tr("B Pitch Depth"),
             tr("A Shape"), tr("B Shape"), tr("A Decay"), tr("B Decay"), tr("A Beater Tune"), tr("B Beater Tune"),
             tr("A Level"), tr("B Level"), tr("Drive"), tr("LPF Cutoff") };
}

QStringList KickSynthEdmDialogModel::driveModeNames() const
{
    // In DriveMode's order, which is what is saved
    return { tr("Soft"), tr("Hard"), tr("Fold"), tr("Tube") };
}

int KickSynthEdmDialogModel::maxLfoRateDivider() const
{
    return Lfo::MaxRateDivider;
}

QObject * KickSynthEdmDialogModel::waveform() const
{
    return m_waveform;
}

QString KickSynthEdmDialogModel::fullKey(int layer, const QString & key) const
{
    return layer >= 0 ? QString::fromStdString(KickSynthEdmDevice::layerKey(static_cast<size_t>(layer), key)) : key;
}

int KickSynthEdmDialogModel::knob(const QString & key) const
{
    return layerKnob(-1, key);
}

void KickSynthEdmDialogModel::setKnob(const QString & key, int value)
{
    setLayerKnob(-1, key, value);
}

int KickSynthEdmDialogModel::layerKnob(int layer, const QString & key) const
{
    return m_device ? static_cast<int>(std::round(m_device->knob(fullKey(layer, key)) * Constants::uiInternalScaling())) : 0;
}

void KickSynthEdmDialogModel::setLayerKnob(int layer, const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(fullKey(layer, key), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int KickSynthEdmDialogModel::layerNoteIndex(int layer, const QString & key) const
{
    if (!m_device || layer < 0 || layer >= static_cast<int>(KickSynthEdmDevice::LayerCount) || !supportsNoteTuning(key)) {
        return -1;
    }
    const auto * param { findLayerParameter(key) };
    if (!param) {
        return -1;
    }
    const double currentHz { param->display.toUnits(m_device->knob(fullKey(layer, key))) };
    if (currentHz <= 0.0) {
        return -1;
    }
    const auto notes { inRangeMidiNotes(param->display) };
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

void KickSynthEdmDialogModel::setLayerNote(int layer, const QString & key, int midiNote)
{
    if (!m_device || layer < 0 || layer >= static_cast<int>(KickSynthEdmDevice::LayerCount) || !supportsNoteTuning(key) || midiNote < 0 || midiNote > 127) {
        return;
    }
    const auto * param { findLayerParameter(key) };
    if (!param) {
        return;
    }
    const double hz { midiNoteToHz(midiNote) };
    const float position { static_cast<float>(param->display.toPosition(hz)) };
    m_device->setKnob(fullKey(layer, key), position);
}

bool KickSynthEdmDialogModel::isOn(int layer, const QString & key) const
{
    return m_device && m_device->knob(fullKey(layer, key)) >= 0.5f;
}

void KickSynthEdmDialogModel::setOn(int layer, const QString & key, bool on)
{
    if (m_device) {
        m_device->setKnob(fullKey(layer, key), on ? 1.0f : 0.0f);
    }
}

int KickSynthEdmDialogModel::choice(const QString & key) const
{
    return m_device ? m_device->discrete(key) : 0;
}

void KickSynthEdmDialogModel::setChoice(const QString & key, int value)
{
    if (m_device) {
        m_device->setDiscrete(key, value);
    }
}

void KickSynthEdmDialogModel::copyLayer(int sourceLayer, int targetLayer)
{
    if (m_device && sourceLayer >= 0 && targetLayer >= 0) {
        m_device->copyLayer(static_cast<size_t>(sourceLayer), static_cast<size_t>(targetLayer));
        requestSettings();
    }
}

void KickSynthEdmDialogModel::retranslate()
{
    DeviceDialogModel::retranslate();
    emit translationsChanged();
}

void KickSynthEdmDialogModel::requestSettings()
{
    m_waveform->schedule();
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    m_knobRevision++;
    emit knobsChanged();
}

} // namespace noteahead
