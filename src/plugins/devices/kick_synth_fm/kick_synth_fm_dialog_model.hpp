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

#ifndef KICK_SYNTH_FM_DIALOG_MODEL_HPP
#define KICK_SYNTH_FM_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"
#include "../../../view/controllers/drum_hit_waveform_model.hpp"

#include <QStringList>
#include <QVariantList>

#include <memory>
#include <vector>

namespace noteahead {

class KickSynthFmDevice;
class KickSynthFmOperatorController;

class KickSynthFmDialogModel : public DeviceDialogModel
{
    Q_OBJECT

    Q_PROPERTY(QVariantList operators READ operators CONSTANT)
    Q_PROPERTY(QStringList algorithmNames READ algorithmNames CONSTANT)
    Q_PROPERTY(QStringList operatorWaveformNames READ operatorWaveformNames CONSTANT)
    Q_PROPERTY(QStringList noiseFilterModeNames READ noiseFilterModeNames CONSTANT)
    Q_PROPERTY(QStringList driveModeNames READ driveModeNames NOTIFY translationsChanged)
    Q_PROPERTY(QVariantList tuneNoteChoices READ tuneNoteChoices CONSTANT)
    Q_PROPERTY(int tuneNoteIndex READ tuneNoteIndex NOTIFY tuneChanged)

    Q_PROPERTY(int algorithm READ algorithm WRITE setAlgorithm NOTIFY algorithmChanged)
    Q_PROPERTY(int tune READ tune WRITE setTune NOTIFY tuneChanged)
    Q_PROPERTY(int feedback READ feedback WRITE setFeedback NOTIFY feedbackChanged)
    Q_PROPERTY(int pitchDepth READ pitchDepth WRITE setPitchDepth NOTIFY pitchDepthChanged)
    Q_PROPERTY(int pitchDecay READ pitchDecay WRITE setPitchDecay NOTIFY pitchDecayChanged)
    Q_PROPERTY(int velocitySensitivity READ velocitySensitivity WRITE setVelocitySensitivity NOTIFY velocitySensitivityChanged)
    Q_PROPERTY(int modVelocitySensitivity READ modVelocitySensitivity WRITE setModVelocitySensitivity NOTIFY modVelocitySensitivityChanged)

    Q_PROPERTY(bool noiseEnabled READ noiseEnabled WRITE setNoiseEnabled NOTIFY noiseEnabledChanged)
    Q_PROPERTY(int noiseLevel READ noiseLevel WRITE setNoiseLevel NOTIFY noiseLevelChanged)
    Q_PROPERTY(int noiseModulation READ noiseModulation WRITE setNoiseModulation NOTIFY noiseModulationChanged)
    Q_PROPERTY(int noiseTarget READ noiseTarget WRITE setNoiseTarget NOTIFY noiseTargetChanged)
    Q_PROPERTY(int noiseAttack READ noiseAttack WRITE setNoiseAttack NOTIFY noiseAttackChanged)
    Q_PROPERTY(int noiseDecay READ noiseDecay WRITE setNoiseDecay NOTIFY noiseDecayChanged)
    Q_PROPERTY(int noiseCurve READ noiseCurve WRITE setNoiseCurve NOTIFY noiseCurveChanged)
    Q_PROPERTY(int noiseFilterMode READ noiseFilterMode WRITE setNoiseFilterMode NOTIFY noiseFilterModeChanged)
    Q_PROPERTY(int noiseCutoff READ noiseCutoff WRITE setNoiseCutoff NOTIFY noiseCutoffChanged)
    Q_PROPERTY(int noiseResonance READ noiseResonance WRITE setNoiseResonance NOTIFY noiseResonanceChanged)

    Q_PROPERTY(int drive READ drive WRITE setDrive NOTIFY driveChanged)
    Q_PROPERTY(int driveMode READ driveMode WRITE setDriveMode NOTIFY driveModeChanged)
    Q_PROPERTY(int lpfCutoff READ lpfCutoff WRITE setLpfCutoff NOTIFY lpfCutoffChanged)
    Q_PROPERTY(int hpfCutoff READ hpfCutoff WRITE setHpfCutoff NOTIFY hpfCutoffChanged)
    Q_PROPERTY(bool chromatic READ chromatic WRITE setChromatic NOTIFY chromaticChanged)

    Q_PROPERTY(QObject * waveform READ waveform CONSTANT)

public:
    explicit KickSynthFmDialogModel(std::shared_ptr<KickSynthFmDevice> device, QObject * parent = nullptr);
    ~KickSynthFmDialogModel() override;

    DeviceDialogModel::DeviceS device() const override;
    bool setDevice(DeviceDialogModel::DeviceS device) override;
    void setDevice(std::shared_ptr<KickSynthFmDevice> device);

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    QVariantList operators() const;
    QStringList algorithmNames() const;
    QStringList operatorWaveformNames() const;
    QStringList noiseFilterModeNames() const;
    QStringList driveModeNames() const;
    QVariantList tuneNoteChoices() const;
    int tuneNoteIndex() const;
    Q_INVOKABLE void setTuneNote(int midiNote);

    int knob(const QString & key) const;
    void setKnob(const QString & key, int value);
    int choice(const QString & key) const;
    void setChoice(const QString & key, int value);

    int algorithm() const;
    void setAlgorithm(int algorithm);
    int tune() const;
    void setTune(int value);
    int feedback() const;
    void setFeedback(int value);
    int pitchDepth() const;
    void setPitchDepth(int value);
    int pitchDecay() const;
    void setPitchDecay(int value);
    int velocitySensitivity() const;
    void setVelocitySensitivity(int value);
    int modVelocitySensitivity() const;
    void setModVelocitySensitivity(int value);

    bool noiseEnabled() const;
    void setNoiseEnabled(bool enabled);
    int noiseLevel() const;
    void setNoiseLevel(int value);
    int noiseModulation() const;
    void setNoiseModulation(int value);
    int noiseTarget() const;
    void setNoiseTarget(int value);
    int noiseAttack() const;
    void setNoiseAttack(int value);
    int noiseDecay() const;
    void setNoiseDecay(int value);
    int noiseCurve() const;
    void setNoiseCurve(int value);
    int noiseFilterMode() const;
    void setNoiseFilterMode(int value);
    int noiseCutoff() const;
    void setNoiseCutoff(int value);
    int noiseResonance() const;
    void setNoiseResonance(int value);

    int drive() const;
    void setDrive(int value);
    int driveMode() const;
    void setDriveMode(int mode);
    int lpfCutoff() const;
    void setLpfCutoff(int value);
    int hpfCutoff() const;
    void setHpfCutoff(int value);
    bool chromatic() const;
    void setChromatic(bool enabled);

    QObject * waveform() const;

    void retranslate() override;
    Q_INVOKABLE void requestSettings() override;

signals:
    void deviceChanged();
    void translationsChanged();

    void algorithmChanged();
    void tuneChanged();
    void feedbackChanged();
    void pitchDepthChanged();
    void pitchDecayChanged();
    void velocitySensitivityChanged();
    void modVelocitySensitivityChanged();

    void noiseEnabledChanged();
    void noiseLevelChanged();
    void noiseModulationChanged();
    void noiseTargetChanged();
    void noiseAttackChanged();
    void noiseDecayChanged();
    void noiseCurveChanged();
    void noiseFilterModeChanged();
    void noiseCutoffChanged();
    void noiseResonanceChanged();

    void driveChanged();
    void driveModeChanged();
    void lpfCutoffChanged();
    void hpfCutoffChanged();
    void chromaticChanged();

private:
    std::shared_ptr<KickSynthFmDevice> m_device;
    DrumHitWaveformModel * m_waveform { nullptr };
    std::vector<KickSynthFmOperatorController *> m_operators {};
};

} // namespace noteahead

#endif // KICK_SYNTH_FM_DIALOG_MODEL_HPP
