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

#ifndef STEREO_PERCUSSIONS_DIALOG_MODEL_HPP
#define STEREO_PERCUSSIONS_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"

#include <memory>

namespace noteahead {

class StereoPercussionsDevice;

//! Stereo Percussions as its dialog sees it. The knobs are reached by key, column by column, as
//! Kick Synth EDM's are; the engine, the mode and the pattern's shape have a property each.
class StereoPercussionsDialogModel : public DeviceDialogModel
{
    Q_OBJECT
    //! Changes on anything that can move a knob: read it in a binding to have the binding re-read
    Q_PROPERTY(int knobRevision READ knobRevision NOTIFY knobsChanged)
    //! The knobs by column, Sound, Random, Pattern and Output: each a list of
    //! { key, label, mapping, min, max, unit, toolTip, filter }, filter "lpf", "hpf" or empty
    Q_PROPERTY(QVariantList knobColumns READ knobColumns NOTIFY translationsChanged)
    Q_PROPERTY(QStringList engineNames READ engineNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList modeNames READ modeNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList rateNames READ rateNames CONSTANT)
    Q_PROPERTY(int maxSteps READ maxSteps CONSTANT)

    Q_PROPERTY(int engine READ engine WRITE setEngine NOTIFY knobsChanged)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY knobsChanged)
    Q_PROPERTY(int steps READ steps WRITE setSteps NOTIFY knobsChanged)
    Q_PROPERTY(int pulses READ pulses WRITE setPulses NOTIFY knobsChanged)
    Q_PROPERTY(int rotate READ rotate WRITE setRotate NOTIFY knobsChanged)
    Q_PROPERTY(int rate READ rate WRITE setRate NOTIFY knobsChanged)
    //! The pattern, a bool per step: whether the step is a pulse
    Q_PROPERTY(QVariantList pattern READ pattern NOTIFY knobsChanged)
    Q_PROPERTY(int playheadStep READ playheadStep NOTIFY playheadStepChanged)
    Q_PROPERTY(QString colorToolTip READ colorToolTip NOTIFY colorToolTipChanged)

public:
    explicit StereoPercussionsDialogModel(std::shared_ptr<StereoPercussionsDevice> device, QObject * parent = nullptr);
    ~StereoPercussionsDialogModel() override;

    DeviceDialogModel::DeviceS device() const override;
    bool setDevice(DeviceDialogModel::DeviceS device) override;
    void setDevice(std::shared_ptr<StereoPercussionsDevice> device);

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    int knobRevision() const;
    QVariantList knobColumns() const;
    QStringList engineNames() const;
    QStringList modeNames() const;
    QStringList rateNames() const;
    int maxSteps() const;

    int engine() const;
    void setEngine(int engine);
    int mode() const;
    void setMode(int mode);
    int steps() const;
    void setSteps(int steps);
    int pulses() const;
    void setPulses(int pulses);
    int rotate() const;
    void setRotate(int rotate);
    int rate() const;
    void setRate(int rate);
    QVariantList pattern() const;
    int playheadStep() const;
    QString colorToolTip() const;

    Q_INVOKABLE void pollPlayhead();
    Q_INVOKABLE void setStepEnabled(int step, bool enabled);
    Q_INVOKABLE void clearManualSteps();

    //! A knob by its key, scaled by Constants::uiInternalScaling()
    Q_INVOKABLE int knob(const QString & key) const;
    Q_INVOKABLE void setKnob(const QString & key, int value);

    void retranslate() override;
    Q_INVOKABLE void requestSettings() override;

signals:
    void deviceChanged();
    void knobsChanged();
    void playheadStepChanged();
    void translationsChanged();
    void colorToolTipChanged();

private:
    int discrete(const QString & key) const;
    void setDiscrete(const QString & key, int value);

    std::shared_ptr<StereoPercussionsDevice> m_device;
    int m_knobRevision { 0 };
    int m_playheadStep { -1 };
};

} // namespace noteahead

#endif // STEREO_PERCUSSIONS_DIALOG_MODEL_HPP
