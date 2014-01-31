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

#ifndef KICK_909_DIALOG_MODEL_HPP
#define KICK_909_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"
#include "../../../view/controllers/drum_hit_waveform_model.hpp"

#include <memory>

namespace noteahead {

class Kick909Device;

//! The Kick 909 as its dialog sees it: one property per knob, scaled by
//! Constants::uiInternalScaling(), and one hit of the drum rendered for the waveform view.
class Kick909DialogModel : public DeviceDialogModel
{
    Q_OBJECT

    // Every knob changes with the others on a preset or a reload, so they share one signal
    Q_PROPERTY(int tune READ tune WRITE setTune NOTIFY knobsChanged)
    Q_PROPERTY(int attack READ attack WRITE setAttack NOTIFY knobsChanged)
    Q_PROPERTY(int decay READ decay WRITE setDecay NOTIFY knobsChanged)
    Q_PROPERTY(int pitch READ pitch WRITE setPitch NOTIFY knobsChanged)
    Q_PROPERTY(int pitchDepth READ pitchDepth WRITE setPitchDepth NOTIFY knobsChanged)
    //! The notes Pitch can end the sweep at with the current Pitch Depth, as heard at C-3 (MIDI 36):
    //! with Chromatic on, the notes played move it from there. Empty at Pitch Depth 0.
    Q_PROPERTY(QVariantList noteChoices READ noteChoices NOTIFY knobsChanged)
    //! The index in noteChoices where the sweep ends, or -1 when it is between notes
    Q_PROPERTY(int noteIndex READ noteIndex NOTIFY knobsChanged)
    Q_PROPERTY(int drive READ drive WRITE setDrive NOTIFY knobsChanged)
    Q_PROPERTY(int ampAttack READ ampAttack WRITE setAmpAttack NOTIFY knobsChanged)
    Q_PROPERTY(int ampHold READ ampHold WRITE setAmpHold NOTIFY knobsChanged)
    Q_PROPERTY(int ampDecay READ ampDecay WRITE setAmpDecay NOTIFY knobsChanged)
    Q_PROPERTY(int ampSustain READ ampSustain WRITE setAmpSustain NOTIFY knobsChanged)
    Q_PROPERTY(int ampRelease READ ampRelease WRITE setAmpRelease NOTIFY knobsChanged)
    Q_PROPERTY(int ampCurve READ ampCurve WRITE setAmpCurve NOTIFY knobsChanged)
    Q_PROPERTY(int velocitySensitivity READ velocitySensitivity WRITE setVelocitySensitivity NOTIFY knobsChanged)
    Q_PROPERTY(int lpfCutoff READ lpfCutoff WRITE setLpfCutoff NOTIFY knobsChanged)
    Q_PROPERTY(int hpfCutoff READ hpfCutoff WRITE setHpfCutoff NOTIFY knobsChanged)
    Q_PROPERTY(bool chromatic READ chromatic WRITE setChromatic NOTIFY knobsChanged)
    Q_PROPERTY(bool enhancedDecay READ enhancedDecay WRITE setEnhancedDecay NOTIFY knobsChanged)

    //! One hit rendered for the waveform view, with the envelope and the playhead over it
    Q_PROPERTY(QObject * waveform READ waveform CONSTANT)

public:
    explicit Kick909DialogModel(std::shared_ptr<Kick909Device> device, QObject * parent = nullptr);
    ~Kick909DialogModel() override;

    DeviceDialogModel::DeviceS device() const override;
    bool setDevice(DeviceDialogModel::DeviceS device) override;
    void setDevice(std::shared_ptr<Kick909Device> device);

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    int tune() const;
    void setTune(int value);
    int attack() const;
    void setAttack(int value);
    int decay() const;
    void setDecay(int value);
    int pitch() const;
    void setPitch(int value);
    QVariantList noteChoices() const;
    int noteIndex() const;
    //! Sets Pitch to end the sweep at @p midiNote. Only the knob is set, so it can still be moved
    //! off the note.
    Q_INVOKABLE void setNote(int midiNote);
    int pitchDepth() const;
    void setPitchDepth(int value);
    int drive() const;
    void setDrive(int value);
    int ampAttack() const;
    void setAmpAttack(int value);
    int ampHold() const;
    void setAmpHold(int value);
    int ampDecay() const;
    void setAmpDecay(int value);
    int ampSustain() const;
    void setAmpSustain(int value);
    int ampRelease() const;
    void setAmpRelease(int value);
    int ampCurve() const;
    void setAmpCurve(int value);
    int velocitySensitivity() const;
    void setVelocitySensitivity(int value);
    int lpfCutoff() const;
    void setLpfCutoff(int value);
    int hpfCutoff() const;
    void setHpfCutoff(int value);
    bool chromatic() const;
    void setChromatic(bool value);
    bool enhancedDecay() const;
    void setEnhancedDecay(bool value);

    QObject * waveform() const;

    Q_INVOKABLE void requestSettings() override;

signals:
    void deviceChanged();
    void knobsChanged();

private:
    int knob(const QString & key) const;
    void setKnob(const QString & key, int value);
    std::shared_ptr<Kick909Device> m_device;
    DrumHitWaveformModel * m_waveform { nullptr };
};

} // namespace noteahead

#endif // KICK_909_DIALOG_MODEL_HPP
