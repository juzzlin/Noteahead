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

#ifndef WAVETABLE_SYNTH_DIALOG_MODEL_HPP
#define WAVETABLE_SYNTH_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"

#include <QStringList>
#include <memory>

namespace noteahead {

class DeviceService;
class WavetableSynthDevice;

class WavetableSynthDialogModel : public DeviceDialogModel
{
    Q_OBJECT

    // Osc 1
    //! Moves whenever an oscillator preview may have changed, for a binding to depend on.
    Q_PROPERTY(int oscillatorPreviewRevision READ oscillatorPreviewRevision NOTIFY oscillatorPreviewChanged)

    Q_PROPERTY(int osc1Pos READ osc1Pos WRITE setOsc1Pos NOTIFY osc1PosChanged)
    Q_PROPERTY(int osc1Octave READ osc1Octave WRITE setOsc1Octave NOTIFY osc1OctaveChanged)
    Q_PROPERTY(int osc1Pitch READ osc1Pitch WRITE setOsc1Pitch NOTIFY osc1PitchChanged)
    Q_PROPERTY(int osc1Level READ osc1Level WRITE setOsc1Level NOTIFY osc1LevelChanged)

    // Osc 2
    Q_PROPERTY(int osc2Pos READ osc2Pos WRITE setOsc2Pos NOTIFY osc2PosChanged)
    Q_PROPERTY(int osc2Octave READ osc2Octave WRITE setOsc2Octave NOTIFY osc2OctaveChanged)
    Q_PROPERTY(int osc2Pitch READ osc2Pitch WRITE setOsc2Pitch NOTIFY osc2PitchChanged)
    Q_PROPERTY(int osc2Level READ osc2Level WRITE setOsc2Level NOTIFY osc2LevelChanged)
    Q_PROPERTY(bool osc2Sync READ osc2Sync WRITE setOsc2Sync NOTIFY osc2SyncChanged)
    Q_PROPERTY(bool osc2Ring READ osc2Ring WRITE setOsc2Ring NOTIFY osc2RingChanged)

    // Osc 3
    Q_PROPERTY(int osc3Pos READ osc3Pos WRITE setOsc3Pos NOTIFY osc3PosChanged)
    Q_PROPERTY(int osc3Octave READ osc3Octave WRITE setOsc3Octave NOTIFY osc3OctaveChanged)
    Q_PROPERTY(int osc3Pitch READ osc3Pitch WRITE setOsc3Pitch NOTIFY osc3PitchChanged)
    Q_PROPERTY(int osc3Level READ osc3Level WRITE setOsc3Level NOTIFY osc3LevelChanged)
    Q_PROPERTY(bool osc3Sync READ osc3Sync WRITE setOsc3Sync NOTIFY osc3SyncChanged)
    Q_PROPERTY(bool osc3Ring READ osc3Ring WRITE setOsc3Ring NOTIFY osc3RingChanged)

    // Noise
    Q_PROPERTY(int noiseLevel READ noiseLevel WRITE setNoiseLevel NOTIFY noiseLevelChanged)

    // Filter
    Q_PROPERTY(int lpfCutoff READ lpfCutoff WRITE setLpfCutoff NOTIFY lpfCutoffChanged)
    Q_PROPERTY(int lpfResonance READ lpfResonance WRITE setLpfResonance NOTIFY lpfResonanceChanged)
    Q_PROPERTY(int lpfSlope READ lpfSlope WRITE setLpfSlope NOTIFY lpfSlopeChanged)
    Q_PROPERTY(int hpfSlope READ hpfSlope WRITE setHpfSlope NOTIFY hpfSlopeChanged)
    Q_PROPERTY(int hpfCutoff READ hpfCutoff WRITE setHpfCutoff NOTIFY hpfCutoffChanged)

    // Amp EG
    Q_PROPERTY(int ampAttack READ ampAttack WRITE setAmpAttack NOTIFY ampAttackChanged)
    Q_PROPERTY(int ampDecay READ ampDecay WRITE setAmpDecay NOTIFY ampDecayChanged)
    Q_PROPERTY(int ampSustain READ ampSustain WRITE setAmpSustain NOTIFY ampSustainChanged)
    Q_PROPERTY(int ampRelease READ ampRelease WRITE setAmpRelease NOTIFY ampReleaseChanged)
    Q_PROPERTY(int ampCurve READ ampCurve WRITE setAmpCurve NOTIFY ampCurveChanged)
    Q_PROPERTY(int ampVelocitySensitivity READ ampVelocitySensitivity WRITE setAmpVelocitySensitivity NOTIFY ampVelocitySensitivityChanged)

    // Mod EG
    Q_PROPERTY(int modAttack READ modAttack WRITE setModAttack NOTIFY modAttackChanged)
    Q_PROPERTY(int modDecay READ modDecay WRITE setModDecay NOTIFY modDecayChanged)
    Q_PROPERTY(int modSustain READ modSustain WRITE setModSustain NOTIFY modSustainChanged)
    Q_PROPERTY(int modInt READ modInt WRITE setModInt NOTIFY modIntChanged)
    Q_PROPERTY(int modTarget READ modTarget WRITE setModTarget NOTIFY modTargetChanged)
    Q_PROPERTY(int modCurve READ modCurve WRITE setModCurve NOTIFY modCurveChanged)
    Q_PROPERTY(bool envLink READ envLink WRITE setEnvLink NOTIFY envLinkChanged)

    // LFO 1
    Q_PROPERTY(int lfoWaveform READ lfoWaveform WRITE setLfoWaveform NOTIFY lfoWaveformChanged)
    Q_PROPERTY(int lfoMode READ lfoMode WRITE setLfoMode NOTIFY lfoModeChanged)
    Q_PROPERTY(int lfoRate READ lfoRate WRITE setLfoRate NOTIFY lfoRateChanged)
    Q_PROPERTY(int lfoInt READ lfoInt WRITE setLfoInt NOTIFY lfoIntChanged)
    Q_PROPERTY(int lfoTarget READ lfoTarget WRITE setLfoTarget NOTIFY lfoTargetChanged)
    Q_PROPERTY(int lfoDelay READ lfoDelay WRITE setLfoDelay NOTIFY lfoDelayChanged)
    Q_PROPERTY(int lfoFade READ lfoFade WRITE setLfoFade NOTIFY lfoFadeChanged)

    // LFO 2
    Q_PROPERTY(int lfo2Waveform READ lfo2Waveform WRITE setLfo2Waveform NOTIFY lfo2WaveformChanged)
    Q_PROPERTY(int lfo2Mode READ lfo2Mode WRITE setLfo2Mode NOTIFY lfo2ModeChanged)
    Q_PROPERTY(int lfo2Rate READ lfo2Rate WRITE setLfo2Rate NOTIFY lfo2RateChanged)
    Q_PROPERTY(int lfo2Int READ lfo2Int WRITE setLfo2Int NOTIFY lfo2IntChanged)
    Q_PROPERTY(int lfo2Target READ lfo2Target WRITE setLfo2Target NOTIFY lfo2TargetChanged)
    Q_PROPERTY(int lfo2Delay READ lfo2Delay WRITE setLfo2Delay NOTIFY lfo2DelayChanged)
    Q_PROPERTY(int lfo2Fade READ lfo2Fade WRITE setLfo2Fade NOTIFY lfo2FadeChanged)
    Q_PROPERTY(int lfoRateDivider READ lfoRateDivider WRITE setLfoRateDivider NOTIFY lfoRateDividerChanged)
    Q_PROPERTY(int lfo2RateDivider READ lfo2RateDivider WRITE setLfo2RateDivider NOTIFY lfo2RateDividerChanged)
    Q_PROPERTY(bool lfoFreeRun READ lfoFreeRun WRITE setLfoFreeRun NOTIFY lfoFreeRunChanged)
    Q_PROPERTY(bool lfo2FreeRun READ lfo2FreeRun WRITE setLfo2FreeRun NOTIFY lfo2FreeRunChanged)
    Q_PROPERTY(int maxLfoRateDivider READ maxLfoRateDivider CONSTANT)

    // Global
    Q_PROPERTY(int voiceMode READ voiceMode WRITE setVoiceMode NOTIFY voiceModeChanged)
    Q_PROPERTY(int voiceDepth READ voiceDepth WRITE setVoiceDepth NOTIFY voiceDepthChanged)
    Q_PROPERTY(int phaseRandomness READ phaseRandomness WRITE setPhaseRandomness NOTIFY phaseRandomnessChanged)
    Q_PROPERTY(int panSpread READ panSpread WRITE setPanSpread NOTIFY panSpreadChanged)
    Q_PROPERTY(int portamento READ portamento WRITE setPortamento NOTIFY portamentoChanged)
    Q_PROPERTY(int pitchBendRange READ pitchBendRange WRITE setPitchBendRange NOTIFY pitchBendRangeChanged)
    Q_PROPERTY(int wavetableIndex READ wavetableIndex WRITE setWavetableIndex NOTIFY wavetableIndexChanged)
    Q_PROPERTY(QStringList wavetableNames READ wavetableNames NOTIFY wavetableNamesChanged)
    Q_PROPERTY(QStringList voiceModes READ voiceModes NOTIFY translationsChanged)
    Q_PROPERTY(QStringList octaveNames READ octaveNames CONSTANT)
    Q_PROPERTY(QStringList modTargetNames READ modTargetNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList lfoWaveformNames READ lfoWaveformNames CONSTANT)
    Q_PROPERTY(QStringList lfoModeNames READ lfoModeNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList lfoTargetNames READ lfoTargetNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList lfo2WaveformNames READ lfo2WaveformNames CONSTANT)
    Q_PROPERTY(QStringList lfo2ModeNames READ lfo2ModeNames NOTIFY translationsChanged)
    Q_PROPERTY(QStringList lfo2TargetNames READ lfo2TargetNames NOTIFY translationsChanged)

public:
    explicit WavetableSynthDialogModel(std::shared_ptr<WavetableSynthDevice> synth, QObject * parent = nullptr);
    ~WavetableSynthDialogModel() override;

    //! Re-emits the notifications for everything holding translated strings. The lists below are
    //! built with tr() and QML binds them once, so a language change is invisible without this.
    void retranslate() override;

    DeviceS device() const override;
    bool setDevice(DeviceS device) override;

    // Accessors (Osc 1)
    int osc1Pos() const;
    void setOsc1Pos(int pos);
    int osc1Octave() const;
    void setOsc1Octave(int oct);
    int osc1Pitch() const;
    void setOsc1Pitch(int p);
    int osc1Level() const;
    void setOsc1Level(int lvl);

    // Accessors (Osc 2)
    int osc2Pos() const;
    void setOsc2Pos(int pos);
    int osc2Octave() const;
    void setOsc2Octave(int oct);
    int osc2Pitch() const;
    void setOsc2Pitch(int p);
    int osc2Level() const;
    void setOsc2Level(int lvl);
    bool osc2Sync() const;
    void setOsc2Sync(bool sync);
    bool osc2Ring() const;
    void setOsc2Ring(bool ring);

    // Accessors (Osc 3)
    int osc3Pos() const;
    void setOsc3Pos(int pos);
    int osc3Octave() const;
    void setOsc3Octave(int oct);
    int osc3Pitch() const;
    void setOsc3Pitch(int p);
    int osc3Level() const;
    void setOsc3Level(int lvl);
    bool osc3Sync() const;
    void setOsc3Sync(bool sync);
    bool osc3Ring() const;
    void setOsc3Ring(bool ring);

    // Noise
    int noiseLevel() const;
    void setNoiseLevel(int lvl);

    // Filter
    int lpfCutoff() const;
    void setLpfCutoff(int c);
    int lpfResonance() const;
    void setLpfResonance(int r);
    int lpfSlope() const;
    void setLpfSlope(int value);
    int hpfSlope() const;
    void setHpfSlope(int value);
    int hpfCutoff() const;
    void setHpfCutoff(int c);

    // Amp EG
    int ampAttack() const;
    void setAmpAttack(int a);
    int ampDecay() const;
    void setAmpDecay(int d);
    int ampSustain() const;
    void setAmpSustain(int s);
    int ampRelease() const;
    void setAmpRelease(int r);
    int ampCurve() const;
    int ampVelocitySensitivity() const;
    void setAmpVelocitySensitivity(int sensitivity);
    void setAmpCurve(int curve);

    // Mod EG
    int modAttack() const;
    void setModAttack(int a);
    int modDecay() const;
    void setModDecay(int d);
    int modSustain() const;
    void setModSustain(int sustain);
    int modInt() const;
    void setModInt(int i);
    int modTarget() const;
    void setModTarget(int t);
    int modCurve() const;
    void setModCurve(int curve);
    bool envLink() const;
    void setEnvLink(bool linked);

    // LFO 1
    int lfoWaveform() const;
    void setLfoWaveform(int wave);
    int lfoMode() const;
    void setLfoMode(int mode);
    int lfoRate() const;
    void setLfoRate(int rate);
    int lfoInt() const;
    void setLfoInt(int i);
    int lfoTarget() const;
    void setLfoTarget(int target);
    int lfoDelay() const;
    void setLfoDelay(int delay);
    int lfoFade() const;
    void setLfoFade(int fade);

    // LFO 2
    int lfo2Waveform() const;
    void setLfo2Waveform(int wave);
    int lfo2Mode() const;
    void setLfo2Mode(int mode);
    int lfo2Rate() const;
    void setLfo2Rate(int rate);
    int lfo2Int() const;
    void setLfo2Int(int i);
    int lfo2Target() const;
    void setLfo2Target(int target);
    int lfo2Delay() const;
    void setLfo2Delay(int delay);
    int lfo2Fade() const;
    void setLfo2Fade(int fade);
    int lfoRateDivider() const;
    void setLfoRateDivider(int divider);
    int lfo2RateDivider() const;
    void setLfo2RateDivider(int divider);
    bool lfoFreeRun() const;
    void setLfoFreeRun(bool freeRun);
    bool lfo2FreeRun() const;
    void setLfo2FreeRun(bool freeRun);
    int maxLfoRateDivider() const;

    // Global
    int voiceMode() const;
    void setVoiceMode(int mode);
    int voiceDepth() const;
    void setVoiceDepth(int depth);
    int phaseRandomness() const;
    void setPhaseRandomness(int randomness);
    int panSpread() const;
    void setPanSpread(int spread);
    int portamento() const;
    void setPortamento(int p);
    int pitchBendRange() const;
    void setPitchBendRange(int range);

    int wavetableIndex() const;
    void setWavetableIndex(int index);
    QStringList wavetableNames() const;
    QStringList voiceModes() const;
    QStringList octaveNames() const;
    QStringList modTargetNames() const;
    QStringList lfoWaveformNames() const;
    QStringList lfoModeNames() const;
    QStringList lfoTargetNames() const;
    QStringList lfo2WaveformNames() const;
    QStringList lfo2ModeNames() const;
    QStringList lfo2TargetNames() const;

    Q_INVOKABLE void requestSettings() override;

    int oscillatorPreviewRevision() const;
    //! Two cycles of oscillator @p oscillator (0, 1, or 2) as @p points values from -1 to 1.
    Q_INVOKABLE QList<qreal> oscillatorPreview(int oscillator, int points) const;

    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

    void setDeviceService(std::shared_ptr<DeviceService> deviceService);

signals:
    //! Emitted when the UI language changed and the translated lists must be re-read.
    void translationsChanged();

    void osc1PosChanged();
    void osc1OctaveChanged();
    void osc1PitchChanged();
    void osc1LevelChanged();
    void osc2PosChanged();
    void osc2OctaveChanged();
    void osc2PitchChanged();
    void osc2LevelChanged();
    void osc2SyncChanged();
    void osc2RingChanged();
    void osc3PosChanged();
    void osc3OctaveChanged();
    void osc3PitchChanged();
    void osc3LevelChanged();
    void osc3SyncChanged();
    void osc3RingChanged();
    void noiseLevelChanged();
    void lpfCutoffChanged();
    void lpfResonanceChanged();
    void lpfSlopeChanged();
    void hpfSlopeChanged();
    void hpfCutoffChanged();
    void ampAttackChanged();
    void ampDecayChanged();
    void ampSustainChanged();
    void ampReleaseChanged();
    void ampCurveChanged();
    void ampVelocitySensitivityChanged();
    void modAttackChanged();
    void modDecayChanged();
    void modSustainChanged();
    void modIntChanged();
    void modTargetChanged();
    void modCurveChanged();
    void envLinkChanged();
    void lfoWaveformChanged();
    void lfoModeChanged();
    void lfoRateChanged();
    void lfoIntChanged();
    void lfoTargetChanged();
    void lfoDelayChanged();
    void lfoFadeChanged();
    void lfo2WaveformChanged();
    void lfo2ModeChanged();
    void lfo2RateChanged();
    void lfo2IntChanged();
    void lfo2TargetChanged();
    void lfo2DelayChanged();
    void lfo2FadeChanged();
    void lfoRateDividerChanged();
    void lfo2RateDividerChanged();
    void lfoFreeRunChanged();
    void lfo2FreeRunChanged();
    void voiceModeChanged();
    void voiceDepthChanged();
    void phaseRandomnessChanged();
    void panSpreadChanged();
    void portamentoChanged();
    void pitchBendRangeChanged();
    void wavetableIndexChanged();
    void wavetableNamesChanged();
    void oscillatorPreviewChanged();

private:
    std::shared_ptr<WavetableSynthDevice> m_synth;
    std::shared_ptr<DeviceService> m_deviceService;
    int m_oscillatorPreviewRevision { 0 };
};

} // namespace noteahead

#endif // WAVETABLE_SYNTH_DIALOG_MODEL_HPP
