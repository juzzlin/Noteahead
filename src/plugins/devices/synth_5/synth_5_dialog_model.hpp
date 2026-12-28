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

#ifndef SYNTH_5_DIALOG_MODEL_HPP
#define SYNTH_5_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"

#include <QList>

#include <memory>

namespace noteahead {

class Synth5Device;

class Synth5DialogModel : public DeviceDialogModel
{
    Q_OBJECT

    Q_PROPERTY(int fineKnobScaling READ fineKnobScaling CONSTANT)
    Q_PROPERTY(int oscillatorPreviewRevision READ oscillatorPreviewRevision NOTIFY oscillatorPreviewChanged)

    Q_PROPERTY(int oscACoarse READ oscACoarse WRITE setOscACoarse NOTIFY controlsChanged)
    Q_PROPERTY(bool oscASaw READ oscASaw WRITE setOscASaw NOTIFY controlsChanged)
    Q_PROPERTY(bool oscAPulse READ oscAPulse WRITE setOscAPulse NOTIFY controlsChanged)
    Q_PROPERTY(int oscAPulseWidth READ oscAPulseWidth WRITE setOscAPulseWidth NOTIFY controlsChanged)
    Q_PROPERTY(bool oscASync READ oscASync WRITE setOscASync NOTIFY controlsChanged)

    Q_PROPERTY(int oscBCoarse READ oscBCoarse WRITE setOscBCoarse NOTIFY controlsChanged)
    Q_PROPERTY(int oscBFine READ oscBFine WRITE setOscBFine NOTIFY controlsChanged)
    Q_PROPERTY(bool oscBSaw READ oscBSaw WRITE setOscBSaw NOTIFY controlsChanged)
    Q_PROPERTY(bool oscBTriangle READ oscBTriangle WRITE setOscBTriangle NOTIFY controlsChanged)
    Q_PROPERTY(bool oscBPulse READ oscBPulse WRITE setOscBPulse NOTIFY controlsChanged)
    Q_PROPERTY(int oscBPulseWidth READ oscBPulseWidth WRITE setOscBPulseWidth NOTIFY controlsChanged)
    Q_PROPERTY(bool oscBLowFreq READ oscBLowFreq WRITE setOscBLowFreq NOTIFY controlsChanged)
    Q_PROPERTY(bool oscBKeyboardControl READ oscBKeyboardControl WRITE setOscBKeyboardControl NOTIFY controlsChanged)

    Q_PROPERTY(int oscALevel READ oscALevel WRITE setOscALevel NOTIFY controlsChanged)
    Q_PROPERTY(int oscBLevel READ oscBLevel WRITE setOscBLevel NOTIFY controlsChanged)
    Q_PROPERTY(int noiseLevel READ noiseLevel WRITE setNoiseLevel NOTIFY controlsChanged)

    Q_PROPERTY(int polyModFilterEnv READ polyModFilterEnv WRITE setPolyModFilterEnv NOTIFY controlsChanged)
    Q_PROPERTY(int polyModOscB READ polyModOscB WRITE setPolyModOscB NOTIFY controlsChanged)
    Q_PROPERTY(bool polyModFreqA READ polyModFreqA WRITE setPolyModFreqA NOTIFY controlsChanged)
    Q_PROPERTY(bool polyModPwA READ polyModPwA WRITE setPolyModPwA NOTIFY controlsChanged)
    Q_PROPERTY(bool polyModFilter READ polyModFilter WRITE setPolyModFilter NOTIFY controlsChanged)

    Q_PROPERTY(int filterRevision READ filterRevision WRITE setFilterRevision NOTIFY controlsChanged)
    Q_PROPERTY(int cutoff READ cutoff WRITE setCutoff NOTIFY controlsChanged)
    Q_PROPERTY(int resonance READ resonance WRITE setResonance NOTIFY controlsChanged)
    Q_PROPERTY(int envAmount READ envAmount WRITE setEnvAmount NOTIFY controlsChanged)
    Q_PROPERTY(int keyTrack READ keyTrack WRITE setKeyTrack NOTIFY controlsChanged)

    Q_PROPERTY(int filterAttack READ filterAttack WRITE setFilterAttack NOTIFY controlsChanged)
    Q_PROPERTY(int filterDecay READ filterDecay WRITE setFilterDecay NOTIFY controlsChanged)
    Q_PROPERTY(int filterSustain READ filterSustain WRITE setFilterSustain NOTIFY controlsChanged)
    Q_PROPERTY(int filterRelease READ filterRelease WRITE setFilterRelease NOTIFY controlsChanged)
    Q_PROPERTY(bool envLink READ envLink WRITE setEnvLink NOTIFY controlsChanged)

    Q_PROPERTY(int ampAttack READ ampAttack WRITE setAmpAttack NOTIFY controlsChanged)
    Q_PROPERTY(int ampDecay READ ampDecay WRITE setAmpDecay NOTIFY controlsChanged)
    Q_PROPERTY(int ampSustain READ ampSustain WRITE setAmpSustain NOTIFY controlsChanged)
    Q_PROPERTY(int ampRelease READ ampRelease WRITE setAmpRelease NOTIFY controlsChanged)

    Q_PROPERTY(bool lfoSaw READ lfoSaw WRITE setLfoSaw NOTIFY controlsChanged)
    Q_PROPERTY(bool lfoTriangle READ lfoTriangle WRITE setLfoTriangle NOTIFY controlsChanged)
    Q_PROPERTY(bool lfoSquare READ lfoSquare WRITE setLfoSquare NOTIFY controlsChanged)
    Q_PROPERTY(int lfoRate READ lfoRate WRITE setLfoRate NOTIFY controlsChanged)

    Q_PROPERTY(int wheelModMix READ wheelModMix WRITE setWheelModMix NOTIFY controlsChanged)
    Q_PROPERTY(int wheelModDepth READ wheelModDepth WRITE setWheelModDepth NOTIFY controlsChanged)
    Q_PROPERTY(bool wheelModFreqA READ wheelModFreqA WRITE setWheelModFreqA NOTIFY controlsChanged)
    Q_PROPERTY(bool wheelModFreqB READ wheelModFreqB WRITE setWheelModFreqB NOTIFY controlsChanged)
    Q_PROPERTY(bool wheelModPwA READ wheelModPwA WRITE setWheelModPwA NOTIFY controlsChanged)
    Q_PROPERTY(bool wheelModPwB READ wheelModPwB WRITE setWheelModPwB NOTIFY controlsChanged)
    Q_PROPERTY(bool wheelModFilter READ wheelModFilter WRITE setWheelModFilter NOTIFY controlsChanged)

    Q_PROPERTY(bool unison READ unison WRITE setUnison NOTIFY controlsChanged)
    Q_PROPERTY(int unisonDetune READ unisonDetune WRITE setUnisonDetune NOTIFY controlsChanged)
    Q_PROPERTY(int notePriority READ notePriority WRITE setNotePriority NOTIFY controlsChanged)
    Q_PROPERTY(int glide READ glide WRITE setGlide NOTIFY controlsChanged)
    Q_PROPERTY(int vintage READ vintage WRITE setVintage NOTIFY controlsChanged)
    Q_PROPERTY(int panSpread READ panSpread WRITE setPanSpread NOTIFY controlsChanged)
    Q_PROPERTY(int velocitySensitivity READ velocitySensitivity WRITE setVelocitySensitivity NOTIFY controlsChanged)
    Q_PROPERTY(int pitchBendRange READ pitchBendRange WRITE setPitchBendRange NOTIFY controlsChanged)
    Q_PROPERTY(int lpfCutoff READ lpfCutoff WRITE setLpfCutoff NOTIFY controlsChanged)
    Q_PROPERTY(int hpfCutoff READ hpfCutoff WRITE setHpfCutoff NOTIFY controlsChanged)

public:
    explicit Synth5DialogModel(std::shared_ptr<Synth5Device> device, QObject * parent = nullptr);
    ~Synth5DialogModel() override;

    DeviceDialogModel::DeviceS device() const override;
    bool setDevice(DeviceDialogModel::DeviceS device) override;
    void setDevice(std::shared_ptr<Synth5Device> device);

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    static constexpr int FineKnobScaling { 10000 };
    int fineKnobScaling() const;

    int oscACoarse() const;
    void setOscACoarse(int value);
    bool oscASaw() const;
    void setOscASaw(bool value);
    bool oscAPulse() const;
    void setOscAPulse(bool value);
    int oscAPulseWidth() const;
    void setOscAPulseWidth(int value);
    bool oscASync() const;
    void setOscASync(bool value);

    int oscBCoarse() const;
    void setOscBCoarse(int value);
    int oscBFine() const;
    void setOscBFine(int value);
    bool oscBSaw() const;
    void setOscBSaw(bool value);
    bool oscBTriangle() const;
    void setOscBTriangle(bool value);
    bool oscBPulse() const;
    void setOscBPulse(bool value);
    int oscBPulseWidth() const;
    void setOscBPulseWidth(int value);
    bool oscBLowFreq() const;
    void setOscBLowFreq(bool value);
    bool oscBKeyboardControl() const;
    void setOscBKeyboardControl(bool value);

    int oscALevel() const;
    void setOscALevel(int value);
    int oscBLevel() const;
    void setOscBLevel(int value);
    int noiseLevel() const;
    void setNoiseLevel(int value);

    int polyModFilterEnv() const;
    void setPolyModFilterEnv(int value);
    int polyModOscB() const;
    void setPolyModOscB(int value);
    bool polyModFreqA() const;
    void setPolyModFreqA(bool value);
    bool polyModPwA() const;
    void setPolyModPwA(bool value);
    bool polyModFilter() const;
    void setPolyModFilter(bool value);

    int filterRevision() const;
    void setFilterRevision(int value);
    int cutoff() const;
    void setCutoff(int value);
    int resonance() const;
    void setResonance(int value);
    int envAmount() const;
    void setEnvAmount(int value);
    int keyTrack() const;
    void setKeyTrack(int value);

    int filterAttack() const;
    void setFilterAttack(int value);
    int filterDecay() const;
    void setFilterDecay(int value);
    int filterSustain() const;
    void setFilterSustain(int value);
    int filterRelease() const;
    void setFilterRelease(int value);

    int ampAttack() const;
    void setAmpAttack(int value);
    int ampDecay() const;
    void setAmpDecay(int value);
    int ampSustain() const;
    void setAmpSustain(int value);
    int ampRelease() const;
    void setAmpRelease(int value);

    bool lfoSaw() const;
    void setLfoSaw(bool value);
    bool lfoTriangle() const;
    void setLfoTriangle(bool value);
    bool lfoSquare() const;
    void setLfoSquare(bool value);
    int lfoRate() const;
    void setLfoRate(int value);

    int wheelModMix() const;
    void setWheelModMix(int value);
    int wheelModDepth() const;
    void setWheelModDepth(int value);
    bool wheelModFreqA() const;
    void setWheelModFreqA(bool value);
    bool wheelModFreqB() const;
    void setWheelModFreqB(bool value);
    bool wheelModPwA() const;
    void setWheelModPwA(bool value);
    bool wheelModPwB() const;
    void setWheelModPwB(bool value);
    bool wheelModFilter() const;
    void setWheelModFilter(bool value);

    bool unison() const;
    void setUnison(bool value);
    int unisonDetune() const;
    void setUnisonDetune(int value);
    int notePriority() const;
    void setNotePriority(int value);
    int glide() const;
    void setGlide(int value);
    int vintage() const;
    void setVintage(int value);
    int panSpread() const;
    void setPanSpread(int value);
    int velocitySensitivity() const;
    void setVelocitySensitivity(int value);
    int pitchBendRange() const;
    void setPitchBendRange(int value);
    int lpfCutoff() const;
    void setLpfCutoff(int value);
    int hpfCutoff() const;
    void setHpfCutoff(int value);
    bool envLink() const;
    void setEnvLink(bool linked);

    int oscillatorPreviewRevision() const;
    Q_INVOKABLE QList<qreal> oscillatorPreview(int oscillator, int points) const;

    void requestSettings() override;

signals:
    void controlsChanged();
    void deviceChanged();
    void oscillatorPreviewChanged();

private:
    int knob(const QString & key) const;
    void setKnob(const QString & key, int value);
    int fineKnob(const QString & key) const;
    void setFineKnob(const QString & key, int value);
    int choice(const QString & key) const;
    void setChoice(const QString & key, int value);
    bool flag(const QString & key) const;
    void setFlag(const QString & key, bool value);

    std::shared_ptr<Synth5Device> m_device;
    int m_oscillatorPreviewRevision { 0 };
};

} // namespace noteahead

#endif // SYNTH_5_DIALOG_MODEL_HPP
