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

#ifndef SPACE_FX_DIALOG_MODEL_HPP
#define SPACE_FX_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"

#include <QStringList>
#include <QVariantList>

#include <memory>
#include <vector>

namespace noteahead {

class SpaceFxDevice;
class SpaceFxSweepController;

//! The Space FX panel model. Continuous controls are scaled by Constants::uiInternalScaling().
class SpaceFxDialogModel : public DeviceDialogModel
{
    Q_OBJECT

    Q_PROPERTY(int engine READ engine WRITE setEngine NOTIFY engineChanged)
    Q_PROPERTY(int waveform READ waveform WRITE setWaveform NOTIFY waveformChanged)
    Q_PROPERTY(int pitch READ pitch WRITE setPitch NOTIFY pitchChanged)
    Q_PROPERTY(int detune READ detune WRITE setDetune NOTIFY detuneChanged)
    Q_PROPERTY(int modDepth READ modDepth WRITE setModDepth NOTIFY modDepthChanged)
    Q_PROPERTY(int airBlend READ airBlend WRITE setAirBlend NOTIFY airBlendChanged)
    Q_PROPERTY(int airColour READ airColour WRITE setAirColour NOTIFY airColourChanged)
    Q_PROPERTY(int filterType READ filterType WRITE setFilterType NOTIFY filterTypeChanged)
    Q_PROPERTY(int cutoff READ cutoff WRITE setCutoff NOTIFY cutoffChanged)
    Q_PROPERTY(int resonance READ resonance WRITE setResonance NOTIFY resonanceChanged)
    Q_PROPERTY(int stereoOffset READ stereoOffset WRITE setStereoOffset NOTIFY stereoOffsetChanged)
    Q_PROPERTY(int drive READ drive WRITE setDrive NOTIFY driveChanged)
    Q_PROPERTY(int lpfCutoff READ lpfCutoff WRITE setLpfCutoff NOTIFY lpfCutoffChanged)
    Q_PROPERTY(int hpfCutoff READ hpfCutoff WRITE setHpfCutoff NOTIFY hpfCutoffChanged)
    Q_PROPERTY(bool keyTrack READ keyTrack WRITE setKeyTrack NOTIFY keyTrackChanged)
    Q_PROPERTY(bool playToEnd READ playToEnd WRITE setPlayToEnd NOTIFY playToEndChanged)
    Q_PROPERTY(int ampAttack READ ampAttack WRITE setAmpAttack NOTIFY ampAttackChanged)
    Q_PROPERTY(int ampDecay READ ampDecay WRITE setAmpDecay NOTIFY ampDecayChanged)
    Q_PROPERTY(int ampSustain READ ampSustain WRITE setAmpSustain NOTIFY ampSustainChanged)
    Q_PROPERTY(int ampRelease READ ampRelease WRITE setAmpRelease NOTIFY ampReleaseChanged)
    Q_PROPERTY(int velocitySensitivity READ velocitySensitivity WRITE setVelocitySensitivity NOTIFY velocitySensitivityChanged)
    Q_PROPERTY(int modFxMode READ modFxMode WRITE setModFxMode NOTIFY modFxModeChanged)
    Q_PROPERTY(int modFxRate READ modFxRate WRITE setModFxRate NOTIFY modFxRateChanged)
    Q_PROPERTY(int modFxDepth READ modFxDepth WRITE setModFxDepth NOTIFY modFxDepthChanged)
    Q_PROPERTY(int modFxFeedback READ modFxFeedback WRITE setModFxFeedback NOTIFY modFxFeedbackChanged)
    Q_PROPERTY(int modFxMix READ modFxMix WRITE setModFxMix NOTIFY modFxMixChanged)
    Q_PROPERTY(int delayDivision READ delayDivision WRITE setDelayDivision NOTIFY delayDivisionChanged)
    Q_PROPERTY(int delayFeedback READ delayFeedback WRITE setDelayFeedback NOTIFY delayFeedbackChanged)
    Q_PROPERTY(int delayMix READ delayMix WRITE setDelayMix NOTIFY delayMixChanged)
    Q_PROPERTY(int reverbSize READ reverbSize WRITE setReverbSize NOTIFY reverbSizeChanged)
    Q_PROPERTY(int reverbDecay READ reverbDecay WRITE setReverbDecay NOTIFY reverbDecayChanged)
    Q_PROPERTY(int reverbDamping READ reverbDamping WRITE setReverbDamping NOTIFY reverbDampingChanged)
    Q_PROPERTY(int reverbShimmer READ reverbShimmer WRITE setReverbShimmer NOTIFY reverbShimmerChanged)
    Q_PROPERTY(int reverbMix READ reverbMix WRITE setReverbMix NOTIFY reverbMixChanged)
    Q_PROPERTY(int lfoWaveform READ lfoWaveform WRITE setLfoWaveform NOTIFY lfoWaveformChanged)
    Q_PROPERTY(bool lfoSync READ lfoSync WRITE setLfoSync NOTIFY lfoSyncChanged)
    Q_PROPERTY(int lfoRate READ lfoRate WRITE setLfoRate NOTIFY lfoRateChanged)
    Q_PROPERTY(int lfoTarget1 READ lfoTarget1 WRITE setLfoTarget1 NOTIFY lfoTarget1Changed)
    Q_PROPERTY(int lfoDepth1 READ lfoDepth1 WRITE setLfoDepth1 NOTIFY lfoDepth1Changed)
    Q_PROPERTY(int lfoTarget2 READ lfoTarget2 WRITE setLfoTarget2 NOTIFY lfoTarget2Changed)
    Q_PROPERTY(int lfoDepth2 READ lfoDepth2 WRITE setLfoDepth2 NOTIFY lfoDepth2Changed)
    Q_PROPERTY(int lfoSyncDivision READ lfoSyncDivision WRITE setLfoSyncDivision NOTIFY lfoRateChanged)

    Q_PROPERTY(QVariantList sweeps READ sweeps CONSTANT)
    Q_PROPERTY(QStringList syncLengthNames READ syncLengthNames CONSTANT)
    Q_PROPERTY(QStringList lfoSyncNames READ lfoSyncNames CONSTANT)
    Q_PROPERTY(QStringList delayDivisionNames READ delayDivisionNames CONSTANT)

public:
    explicit SpaceFxDialogModel(std::shared_ptr<SpaceFxDevice> device, QObject * parent = nullptr);
    ~SpaceFxDialogModel() override;

    DeviceS device() const override;
    bool setDevice(DeviceS device) override;
    void setDevice(std::shared_ptr<SpaceFxDevice> device);

    std::shared_ptr<SpaceFxDevice> spaceFxDevice() const;

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    int engine() const;
    void setEngine(int value);
    int waveform() const;
    void setWaveform(int value);
    int pitch() const;
    void setPitch(int value);
    int detune() const;
    void setDetune(int value);
    int modDepth() const;
    void setModDepth(int value);
    int airBlend() const;
    void setAirBlend(int value);
    int airColour() const;
    void setAirColour(int value);
    int filterType() const;
    void setFilterType(int value);
    int cutoff() const;
    void setCutoff(int value);
    int resonance() const;
    void setResonance(int value);
    int stereoOffset() const;
    void setStereoOffset(int value);
    int drive() const;
    void setDrive(int value);
    int lpfCutoff() const;
    void setLpfCutoff(int value);
    int hpfCutoff() const;
    void setHpfCutoff(int value);
    bool keyTrack() const;
    void setKeyTrack(bool value);
    bool playToEnd() const;
    void setPlayToEnd(bool value);
    int ampAttack() const;
    void setAmpAttack(int value);
    int ampDecay() const;
    void setAmpDecay(int value);
    int ampSustain() const;
    void setAmpSustain(int value);
    int ampRelease() const;
    void setAmpRelease(int value);
    int velocitySensitivity() const;
    void setVelocitySensitivity(int value);
    int modFxMode() const;
    void setModFxMode(int value);
    int modFxRate() const;
    void setModFxRate(int value);
    int modFxDepth() const;
    void setModFxDepth(int value);
    int modFxFeedback() const;
    void setModFxFeedback(int value);
    int modFxMix() const;
    void setModFxMix(int value);
    int delayDivision() const;
    void setDelayDivision(int value);
    int delayFeedback() const;
    void setDelayFeedback(int value);
    int delayMix() const;
    void setDelayMix(int value);
    int reverbSize() const;
    void setReverbSize(int value);
    int reverbDecay() const;
    void setReverbDecay(int value);
    int reverbDamping() const;
    void setReverbDamping(int value);
    int reverbShimmer() const;
    void setReverbShimmer(int value);
    int reverbMix() const;
    void setReverbMix(int value);
    int lfoWaveform() const;
    void setLfoWaveform(int value);
    bool lfoSync() const;
    void setLfoSync(bool value);
    int lfoRate() const;
    void setLfoRate(int value);
    int lfoTarget1() const;
    void setLfoTarget1(int value);
    int lfoDepth1() const;
    void setLfoDepth1(int value);
    int lfoTarget2() const;
    void setLfoTarget2(int value);
    int lfoDepth2() const;
    void setLfoDepth2(int value);
    int lfoSyncDivision() const;
    void setLfoSyncDivision(int value);

    QVariantList sweeps() const;
    QStringList syncLengthNames() const;
    QStringList lfoSyncNames() const;
    QStringList delayDivisionNames() const;

    Q_INVOKABLE void requestSettings() override;

signals:
    void deviceChanged();
    void engineChanged();
    void waveformChanged();
    void pitchChanged();
    void detuneChanged();
    void modDepthChanged();
    void airBlendChanged();
    void airColourChanged();
    void filterTypeChanged();
    void cutoffChanged();
    void resonanceChanged();
    void stereoOffsetChanged();
    void driveChanged();
    void lpfCutoffChanged();
    void hpfCutoffChanged();
    void keyTrackChanged();
    void playToEndChanged();
    void ampAttackChanged();
    void ampDecayChanged();
    void ampSustainChanged();
    void ampReleaseChanged();
    void velocitySensitivityChanged();
    void modFxModeChanged();
    void modFxRateChanged();
    void modFxDepthChanged();
    void modFxFeedbackChanged();
    void modFxMixChanged();
    void delayDivisionChanged();
    void delayFeedbackChanged();
    void delayMixChanged();
    void reverbSizeChanged();
    void reverbDecayChanged();
    void reverbDampingChanged();
    void reverbShimmerChanged();
    void reverbMixChanged();
    void lfoWaveformChanged();
    void lfoSyncChanged();
    void lfoRateChanged();
    void lfoTarget1Changed();
    void lfoDepth1Changed();
    void lfoTarget2Changed();
    void lfoDepth2Changed();

private:
    std::shared_ptr<SpaceFxDevice> m_device;
    std::vector<SpaceFxSweepController *> m_sweeps;
};

} // namespace noteahead

#endif // SPACE_FX_DIALOG_MODEL_HPP
