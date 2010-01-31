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

#ifndef KICK_SYNTH_EDM_DIALOG_MODEL_HPP
#define KICK_SYNTH_EDM_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"
#include "../../../view/controllers/drum_hit_waveform_model.hpp"

#include <memory>

namespace noteahead {

class KickSynthEdmDevice;

//! Kick Synth EDM as its dialog sees it. The two layers have the same knobs, so they are reached by
//! key rather than by a property each, as Drum Synth 909 reaches its voices': the dialog builds a
//! layer's columns from layerKnobs and reads every knob through knob().
class KickSynthEdmDialogModel : public DeviceDialogModel
{
    Q_OBJECT
    //! Changes on anything that can move a knob: read it in a binding to have the binding re-read
    Q_PROPERTY(int knobRevision READ knobRevision NOTIFY knobsChanged)
    //! A layer's knobs by column, Body, Amp, Beater, Click and Output: each a list of
    //! { key, label, mapping, min, max, unit, toolTip }, the key without the layer prefix
    Q_PROPERTY(QVariantList layerKnobs READ layerKnobs NOTIFY translationsChanged)
    //! The layer whose amp envelope the waveform view draws: the layer tab that is open
    Q_PROPERTY(int selectedLayer READ selectedLayer WRITE setSelectedLayer NOTIFY selectedLayerChanged)
    Q_PROPERTY(QStringList lfoWaveformNames READ lfoWaveformNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList lfoModeNames READ lfoModeNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList lfoTargetNames READ lfoTargetNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList driveModeNames READ driveModeNames NOTIFY translationsChanged)
    Q_PROPERTY(int maxLfoRateDivider READ maxLfoRateDivider CONSTANT)
    //! One hit rendered for the waveform view, with the selected layer's envelope over it
    Q_PROPERTY(QObject * waveform READ waveform CONSTANT)

public:
    explicit KickSynthEdmDialogModel(std::shared_ptr<KickSynthEdmDevice> device, QObject * parent = nullptr);
    ~KickSynthEdmDialogModel() override;

    DeviceDialogModel::DeviceS device() const override;
    bool setDevice(DeviceDialogModel::DeviceS device) override;
    void setDevice(std::shared_ptr<KickSynthEdmDevice> device);

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    int knobRevision() const;
    QVariantList layerKnobs() const;

    int selectedLayer() const;
    void setSelectedLayer(int layer);

    QStringList lfoWaveformNames() const;
    QStringList lfoModeNames() const;
    QStringList lfoTargetNames() const;
    QStringList driveModeNames() const;
    int maxLfoRateDivider() const;

    QObject * waveform() const;

    //! A knob of the device's own, by its key, scaled by Constants::uiInternalScaling()
    Q_INVOKABLE int knob(const QString & key) const;
    Q_INVOKABLE void setKnob(const QString & key, int value);
    //! A knob of a layer, by its key without the prefix
    Q_INVOKABLE int layerKnob(int layer, const QString & key) const;
    Q_INVOKABLE void setLayerKnob(int layer, const QString & key, int value);
    //! Nearest in-range MIDI note index in noteChoices for Body/Beater Tune, or -1 if off-pitch
    Q_INVOKABLE int layerNoteIndex(int layer, const QString & key) const;
    //! Initializes a layer's Tune / Beater Tune Hz parameter from a MIDI note
    Q_INVOKABLE void setLayerNote(int layer, const QString & key, int midiNote);
    //! A switch: Chromatic, the LFO's Free Run, or a layer's On and Invert with layer >= 0
    Q_INVOKABLE bool isOn(int layer, const QString & key) const;
    Q_INVOKABLE void setOn(int layer, const QString & key, bool on);
    //! A choice from a list, the LFO's waveform say
    Q_INVOKABLE int choice(const QString & key) const;
    Q_INVOKABLE void setChoice(const QString & key, int value);
    Q_INVOKABLE void copyLayer(int sourceLayer, int targetLayer);

    void retranslate() override;
    Q_INVOKABLE void requestSettings() override;

signals:
    void deviceChanged();
    void knobsChanged();
    void translationsChanged();
    void selectedLayerChanged();

private:
    QString fullKey(int layer, const QString & key) const;

    DrumHitWaveformModel * m_waveform { nullptr };
    std::shared_ptr<KickSynthEdmDevice> m_device;
    int m_knobRevision { 0 };
    int m_selectedLayer { 0 };
};

} // namespace noteahead

#endif // KICK_SYNTH_EDM_DIALOG_MODEL_HPP
