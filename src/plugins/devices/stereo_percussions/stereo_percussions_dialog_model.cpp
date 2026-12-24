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

#include "stereo_percussions_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "stereo_percussion_hit.hpp"
#include "stereo_percussions_device.hpp"
#include "stereo_percussions_keys.hpp"
#include "stereo_percussions_presets.hpp"

#include <QCoreApplication>

#include <cmath>

namespace noteahead {

namespace {
namespace Xml = Constants::NahdXml;
constexpr int SectionCount = static_cast<int>(StereoPercussionsDevice::Section::Output) + 1;
} // namespace

StereoPercussionsDialogModel::StereoPercussionsDialogModel(std::shared_ptr<StereoPercussionsDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    connectDeviceSignals();
}

StereoPercussionsDialogModel::~StereoPercussionsDialogModel() = default;

DeviceDialogModel::DeviceS StereoPercussionsDialogModel::device() const
{
    return m_device;
}

bool StereoPercussionsDialogModel::setDevice(DeviceDialogModel::DeviceS device)
{
    if (const auto percussions = std::dynamic_pointer_cast<StereoPercussionsDevice>(device)) {
        setDevice(percussions);
        return true;
    }
    return false;
}

void StereoPercussionsDialogModel::setDevice(std::shared_ptr<StereoPercussionsDevice> device)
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

QStringList StereoPercussionsDialogModel::factoryPresetNames() const
{
    QStringList names;
    for (auto && preset : StereoPercussionsPresets::presets()) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

void StereoPercussionsDialogModel::loadFactoryPreset(int index)
{
    if (m_device) {
        m_device->loadPreset(index);
        requestSettings();
    }
}

int StereoPercussionsDialogModel::knobRevision() const
{
    return m_knobRevision;
}

QVariantList StereoPercussionsDialogModel::knobColumns() const
{
    std::vector<QVariantList> sections(SectionCount);
    for (auto && parameter : StereoPercussionsDevice::knobParameters()) {
        const auto & display = parameter.display;
        QString filter;
        if (parameter.key == Xml::xmlKeyLpfCutoff()) {
            filter = "lpf";
        } else if (parameter.key == Xml::xmlKeyHpfCutoff()) {
            filter = "hpf";
        }
        sections.at(static_cast<size_t>(parameter.section)).push_back(QVariantMap {
          { "key", parameter.key },
          { "label", QCoreApplication::translate("StereoPercussions", parameter.shortLabel) },
          { "mapping", QString::fromStdString(display.mappingName()) },
          { "min", display.min },
          { "max", display.max },
          { "unit", QString::fromStdString(display.unit) },
          { "toolTip", parameter.toolTip ? QCoreApplication::translate("StereoPercussions", parameter.toolTip) : QString {} },
          { "filter", filter },
        });
    }
    QVariantList columns;
    for (auto && section : sections) {
        columns.push_back(section);
    }
    return columns;
}

QStringList StereoPercussionsDialogModel::engineNames() const
{
    // In Engine's order, which is what is saved
    QStringList names;
    for (auto && spec : StereoPercussionHit::engineSpecs()) {
        names.append(QCoreApplication::translate("noteahead::StereoPercussionsDialogModel", spec.name));
    }
    return names;
}

QString StereoPercussionsDialogModel::colorToolTip() const
{
    const auto activeEngine { static_cast<StereoPercussionHit::Engine>(engine()) };
    return QCoreApplication::translate("StereoPercussions", StereoPercussionHit::engineSpec(activeEngine).colorToolTip);
}

QStringList StereoPercussionsDialogModel::modeNames() const
{
    // In Mode's order, which is what is saved
    return { tr("Manual"), tr("Euclidean"), tr("Manual Pattern") };
}

QStringList StereoPercussionsDialogModel::rateNames() const
{
    // In Rate's order, which is what is saved
    return { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
}

int StereoPercussionsDialogModel::maxSteps() const
{
    return StereoPercussionsDevice::MaxSteps;
}

int StereoPercussionsDialogModel::discrete(const QString & key) const
{
    return m_device ? m_device->discrete(key) : 0;
}

void StereoPercussionsDialogModel::setDiscrete(const QString & key, int value)
{
    if (m_device && m_device->discrete(key) != value) {
        m_device->setDiscrete(key, value);
    }
}

int StereoPercussionsDialogModel::engine() const
{
    return discrete(Xml::xmlKeyEngine());
}

void StereoPercussionsDialogModel::setEngine(int engine)
{
    setDiscrete(Xml::xmlKeyEngine(), engine);
}

int StereoPercussionsDialogModel::mode() const
{
    return discrete(Xml::xmlKeyMode());
}

void StereoPercussionsDialogModel::setMode(int mode)
{
    setDiscrete(Xml::xmlKeyMode(), mode);
}

int StereoPercussionsDialogModel::steps() const
{
    return discrete(Xml::xmlKeySteps());
}

void StereoPercussionsDialogModel::setSteps(int steps)
{
    setDiscrete(Xml::xmlKeySteps(), steps);
}

int StereoPercussionsDialogModel::pulses() const
{
    return discrete(Xml::xmlKeyPulses());
}

void StereoPercussionsDialogModel::setPulses(int pulses)
{
    setDiscrete(Xml::xmlKeyPulses(), pulses);
}

int StereoPercussionsDialogModel::rotate() const
{
    return discrete(Xml::xmlKeyRotate());
}

void StereoPercussionsDialogModel::setRotate(int rotate)
{
    setDiscrete(Xml::xmlKeyRotate(), rotate);
}

int StereoPercussionsDialogModel::rate() const
{
    return discrete(Xml::xmlKeyRate());
}

void StereoPercussionsDialogModel::setRate(int rate)
{
    setDiscrete(Xml::xmlKeyRate(), rate);
}

QVariantList StereoPercussionsDialogModel::pattern() const
{
    QVariantList result;
    const int stepCount = steps();
    for (int step = 0; step < stepCount; step++) {
        result.push_back(m_device ? m_device->isStepActive(step) : false);
    }
    return result;
}

int StereoPercussionsDialogModel::playheadStep() const
{
    return m_playheadStep;
}

void StereoPercussionsDialogModel::pollPlayhead()
{
    const int step { m_device ? m_device->currentStep() : -1 };
    if (m_playheadStep != step) {
        m_playheadStep = step;
        emit playheadStepChanged();
    }
}

void StereoPercussionsDialogModel::setStepEnabled(int step, bool enabled)
{
    if (m_device) {
        m_device->setStepEnabled(step, enabled);
    }
}

void StereoPercussionsDialogModel::clearManualSteps()
{
    if (m_device) {
        m_device->clearManualSteps();
    }
}

int StereoPercussionsDialogModel::knob(const QString & key) const
{
    return m_device ? static_cast<int>(std::round(m_device->knob(key) * Constants::uiInternalScaling())) : 0;
}

void StereoPercussionsDialogModel::setKnob(const QString & key, int value)
{
    if (m_device) {
        m_device->setKnob(key, static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

void StereoPercussionsDialogModel::retranslate()
{
    DeviceDialogModel::retranslate();
    emit translationsChanged();
    emit colorToolTipChanged();
}

void StereoPercussionsDialogModel::requestSettings()
{
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    m_knobRevision++;
    emit knobsChanged();
    emit colorToolTipChanged();
    pollPlayhead();
}

} // namespace noteahead
