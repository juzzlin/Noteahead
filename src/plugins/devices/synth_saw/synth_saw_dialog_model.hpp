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

#ifndef SYNTH_SAW_DIALOG_MODEL_HPP
#define SYNTH_SAW_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"

#include <QVariantList>

#include <memory>

namespace noteahead {

class SynthSawDevice;

class SynthSawDialogModel : public DeviceDialogModel
{
    Q_OBJECT

    Q_PROPERTY(int fineKnobScaling READ fineKnobScaling CONSTANT)

    Q_PROPERTY(int modelMorph READ modelMorph WRITE setModelMorph NOTIFY controlsChanged)
    Q_PROPERTY(int character READ character WRITE setCharacter NOTIFY controlsChanged)
    Q_PROPERTY(int spectralTilt READ spectralTilt WRITE setSpectralTilt NOTIFY controlsChanged)
    Q_PROPERTY(int harmonicLimit READ harmonicLimit WRITE setHarmonicLimit NOTIFY controlsChanged)
    Q_PROPERTY(int curve READ curve WRITE setCurve NOTIFY controlsChanged)
    Q_PROPERTY(int oddEven READ oddEven WRITE setOddEven NOTIFY controlsChanged)
    Q_PROPERTY(int subLevel READ subLevel WRITE setSubLevel NOTIFY controlsChanged)
    Q_PROPERTY(int subWaveform READ subWaveform WRITE setSubWaveform NOTIFY controlsChanged)
    Q_PROPERTY(int phaseMode READ phaseMode WRITE setPhaseMode NOTIFY controlsChanged)
    Q_PROPERTY(int phaseRandom READ phaseRandom WRITE setPhaseRandom NOTIFY controlsChanged)

    Q_PROPERTY(int unisonVoices READ unisonVoices WRITE setUnisonVoices NOTIFY controlsChanged)
    Q_PROPERTY(int unisonDetune READ unisonDetune WRITE setUnisonDetune NOTIFY controlsChanged)
    Q_PROPERTY(int unisonWidth READ unisonWidth WRITE setUnisonWidth NOTIFY controlsChanged)
    Q_PROPERTY(int unisonBlend READ unisonBlend WRITE setUnisonBlend NOTIFY controlsChanged)
    Q_PROPERTY(int analogDrift READ analogDrift WRITE setAnalogDrift NOTIFY controlsChanged)

    Q_PROPERTY(int filterModel READ filterModel WRITE setFilterModel NOTIFY controlsChanged)
    Q_PROPERTY(int cutoff READ cutoff WRITE setCutoff NOTIFY controlsChanged)
    Q_PROPERTY(int resonance READ resonance WRITE setResonance NOTIFY controlsChanged)
    Q_PROPERTY(int filterDrive READ filterDrive WRITE setFilterDrive NOTIFY controlsChanged)
    Q_PROPERTY(int filterWidth READ filterWidth WRITE setFilterWidth NOTIFY controlsChanged)
    Q_PROPERTY(int filterKeyTrack READ filterKeyTrack WRITE setFilterKeyTrack NOTIFY controlsChanged)
    Q_PROPERTY(int filterEnvAmount READ filterEnvAmount WRITE setFilterEnvAmount NOTIFY controlsChanged)
    Q_PROPERTY(int velocityToFilter READ velocityToFilter WRITE setVelocityToFilter NOTIFY controlsChanged)

    Q_PROPERTY(int ampAttack READ ampAttack WRITE setAmpAttack NOTIFY controlsChanged)
    Q_PROPERTY(int ampDecay READ ampDecay WRITE setAmpDecay NOTIFY controlsChanged)
    Q_PROPERTY(int ampSustain READ ampSustain WRITE setAmpSustain NOTIFY controlsChanged)
    Q_PROPERTY(int ampRelease READ ampRelease WRITE setAmpRelease NOTIFY controlsChanged)
    Q_PROPERTY(int ampCurve READ ampCurve WRITE setAmpCurve NOTIFY controlsChanged)

    Q_PROPERTY(int filterAttack READ filterAttack WRITE setFilterAttack NOTIFY controlsChanged)
    Q_PROPERTY(int filterDecay READ filterDecay WRITE setFilterDecay NOTIFY controlsChanged)
    Q_PROPERTY(int filterSustain READ filterSustain WRITE setFilterSustain NOTIFY controlsChanged)
    Q_PROPERTY(int filterRelease READ filterRelease WRITE setFilterRelease NOTIFY controlsChanged)
    Q_PROPERTY(int filterCurve READ filterCurve WRITE setFilterCurve NOTIFY controlsChanged)
    Q_PROPERTY(bool envLink READ envLink WRITE setEnvLink NOTIFY controlsChanged)

    Q_PROPERTY(int mod1Source READ mod1Source WRITE setMod1Source NOTIFY controlsChanged)
    Q_PROPERTY(int mod1Waveform READ mod1Waveform WRITE setMod1Waveform NOTIFY controlsChanged)
    Q_PROPERTY(int mod1Rate READ mod1Rate WRITE setMod1Rate NOTIFY controlsChanged)
    Q_PROPERTY(int mod1Dest READ mod1Dest WRITE setMod1Dest NOTIFY controlsChanged)
    Q_PROPERTY(int mod1Amount READ mod1Amount WRITE setMod1Amount NOTIFY controlsChanged)
    Q_PROPERTY(int mod1Delay READ mod1Delay WRITE setMod1Delay NOTIFY controlsChanged)
    Q_PROPERTY(int mod1Fade READ mod1Fade WRITE setMod1Fade NOTIFY controlsChanged)

    Q_PROPERTY(int mod2Source READ mod2Source WRITE setMod2Source NOTIFY controlsChanged)
    Q_PROPERTY(int mod2Waveform READ mod2Waveform WRITE setMod2Waveform NOTIFY controlsChanged)
    Q_PROPERTY(int mod2Rate READ mod2Rate WRITE setMod2Rate NOTIFY controlsChanged)
    Q_PROPERTY(int mod2Dest READ mod2Dest WRITE setMod2Dest NOTIFY controlsChanged)
    Q_PROPERTY(int mod2Amount READ mod2Amount WRITE setMod2Amount NOTIFY controlsChanged)
    Q_PROPERTY(int mod2Delay READ mod2Delay WRITE setMod2Delay NOTIFY controlsChanged)
    Q_PROPERTY(int mod2Fade READ mod2Fade WRITE setMod2Fade NOTIFY controlsChanged)

    Q_PROPERTY(int voiceMode READ voiceMode WRITE setVoiceMode NOTIFY controlsChanged)
    Q_PROPERTY(int oscOctave READ oscOctave WRITE setOscOctave NOTIFY controlsChanged)
    Q_PROPERTY(int tune READ tune WRITE setTune NOTIFY controlsChanged)
    Q_PROPERTY(int glide READ glide WRITE setGlide NOTIFY controlsChanged)
    Q_PROPERTY(int panSpread READ panSpread WRITE setPanSpread NOTIFY controlsChanged)
    Q_PROPERTY(int pitchBendRange READ pitchBendRange WRITE setPitchBendRange NOTIFY controlsChanged)
    Q_PROPERTY(int velocitySensitivity READ velocitySensitivity WRITE setVelocitySensitivity NOTIFY controlsChanged)
    Q_PROPERTY(int lpfCutoff READ lpfCutoff WRITE setLpfCutoff NOTIFY controlsChanged)
    Q_PROPERTY(int hpfCutoff READ hpfCutoff WRITE setHpfCutoff NOTIFY controlsChanged)

    Q_PROPERTY(QVariantList oscillatorPreview READ oscillatorPreview NOTIFY controlsChanged)

public:
    explicit SynthSawDialogModel(std::shared_ptr<SynthSawDevice> device, QObject * parent = nullptr);
    ~SynthSawDialogModel() override;

    DeviceDialogModel::DeviceS device() const override;
    bool setDevice(DeviceDialogModel::DeviceS device) override;
    void setDevice(std::shared_ptr<SynthSawDevice> device);

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    static constexpr int FineKnobScaling { 10000 };
    int fineKnobScaling() const;

    int modelMorph() const;
    void setModelMorph(int value);
    int character() const;
    void setCharacter(int value);
    int spectralTilt() const;
    void setSpectralTilt(int value);
    int harmonicLimit() const;
    void setHarmonicLimit(int value);
    int curve() const;
    void setCurve(int value);
    int oddEven() const;
    void setOddEven(int value);
    int subLevel() const;
    void setSubLevel(int value);
    int subWaveform() const;
    void setSubWaveform(int value);
    int phaseMode() const;
    void setPhaseMode(int value);
    int phaseRandom() const;
    void setPhaseRandom(int value);

    int unisonVoices() const;
    void setUnisonVoices(int value);
    int unisonDetune() const;
    void setUnisonDetune(int value);
    int unisonWidth() const;
    void setUnisonWidth(int value);
    int unisonBlend() const;
    void setUnisonBlend(int value);
    int analogDrift() const;
    void setAnalogDrift(int value);

    int filterModel() const;
    void setFilterModel(int value);
    int cutoff() const;
    void setCutoff(int value);
    int resonance() const;
    void setResonance(int value);
    int filterDrive() const;
    void setFilterDrive(int value);
    int filterWidth() const;
    void setFilterWidth(int value);
    int filterKeyTrack() const;
    void setFilterKeyTrack(int value);
    int filterEnvAmount() const;
    void setFilterEnvAmount(int value);
    int velocityToFilter() const;
    void setVelocityToFilter(int value);

    int ampAttack() const;
    void setAmpAttack(int value);
    int ampDecay() const;
    void setAmpDecay(int value);
    int ampSustain() const;
    void setAmpSustain(int value);
    int ampRelease() const;
    void setAmpRelease(int value);
    int ampCurve() const;
    void setAmpCurve(int value);

    int filterAttack() const;
    void setFilterAttack(int value);
    int filterDecay() const;
    void setFilterDecay(int value);
    int filterSustain() const;
    void setFilterSustain(int value);
    int filterRelease() const;
    void setFilterRelease(int value);
    int filterCurve() const;
    void setFilterCurve(int value);

    int mod1Source() const;
    void setMod1Source(int value);
    int mod1Waveform() const;
    void setMod1Waveform(int value);
    int mod1Rate() const;
    void setMod1Rate(int value);
    int mod1Dest() const;
    void setMod1Dest(int value);
    int mod1Amount() const;
    void setMod1Amount(int value);
    int mod1Delay() const;
    void setMod1Delay(int value);
    int mod1Fade() const;
    void setMod1Fade(int value);

    int mod2Source() const;
    void setMod2Source(int value);
    int mod2Waveform() const;
    void setMod2Waveform(int value);
    int mod2Rate() const;
    void setMod2Rate(int value);
    int mod2Dest() const;
    void setMod2Dest(int value);
    int mod2Amount() const;
    void setMod2Amount(int value);
    int mod2Delay() const;
    void setMod2Delay(int value);
    int mod2Fade() const;
    void setMod2Fade(int value);

    int voiceMode() const;
    void setVoiceMode(int value);
    int oscOctave() const;
    void setOscOctave(int value);
    int tune() const;
    void setTune(int value);
    int glide() const;
    void setGlide(int value);
    int panSpread() const;
    void setPanSpread(int value);
    int pitchBendRange() const;
    void setPitchBendRange(int value);
    int velocitySensitivity() const;
    void setVelocitySensitivity(int value);
    int lpfCutoff() const;
    void setLpfCutoff(int value);
    int hpfCutoff() const;
    void setHpfCutoff(int value);
    bool envLink() const;
    void setEnvLink(bool linked);

    QVariantList oscillatorPreview() const;

    Q_INVOKABLE void requestSettings() override;

signals:
    void controlsChanged();
    void deviceChanged();

private:
    int knob(const QString & key) const;
    void setKnob(const QString & key, int value);
    int fineKnob(const QString & key) const;
    void setFineKnob(const QString & key, int value);
    int choice(const QString & key) const;
    void setChoice(const QString & key, int value);

    std::shared_ptr<SynthSawDevice> m_device;
};

} // namespace noteahead

#endif // SYNTH_SAW_DIALOG_MODEL_HPP
