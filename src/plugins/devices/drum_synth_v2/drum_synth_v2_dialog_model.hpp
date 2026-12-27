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

#ifndef DRUM_SYNTH_V2_DIALOG_MODEL_HPP
#define DRUM_SYNTH_V2_DIALOG_MODEL_HPP

#include "../../../view/controllers/drum_pad_dialog_model.hpp"

namespace noteahead {

class DrumSynthV2DialogModel : public DrumPadDialogModel
{
    Q_OBJECT

    Q_PROPERTY(int voiceTune READ voiceTune WRITE setVoiceTune NOTIFY voiceTuneChanged)
    Q_PROPERTY(bool hasNoteTuning READ hasNoteTuning NOTIFY selectedVoiceChanged)
    //! Notes the selected voice's Tune knob can settle on (Kick: 40..100 Hz; Toms: 39..204.2 Hz). Empty for other voices.
    Q_PROPERTY(QVariantList voiceNoteChoices READ voiceNoteChoices NOTIFY selectedVoiceChanged)
    //! Index in voiceNoteChoices matching the selected voice's Tune, or -1 when between notes or unsupported.
    Q_PROPERTY(int voiceNoteIndex READ voiceNoteIndex NOTIFY voiceTuneChanged)
    Q_PROPERTY(int voiceDecay READ voiceDecay WRITE setVoiceDecay NOTIFY voiceDecayChanged)
    Q_PROPERTY(int voiceAttack READ voiceAttack WRITE setVoiceAttack NOTIFY voiceAttackChanged)

    // Kick Specific
    Q_PROPERTY(int kickAttack READ kickAttack WRITE setKickAttack NOTIFY kickAttackChanged)
    Q_PROPERTY(int kickClickTune READ kickClickTune WRITE setKickClickTune NOTIFY kickClickTuneChanged)
    Q_PROPERTY(int kickPitchDepth READ kickPitchDepth WRITE setKickPitchDepth NOTIFY kickPitchDepthChanged)
    Q_PROPERTY(int kickPitchDecay READ kickPitchDecay WRITE setKickPitchDecay NOTIFY kickPitchDecayChanged)

    // Snare Specific
    Q_PROPERTY(int rimClick READ rimClick WRITE setRimClick NOTIFY rimClickChanged)
    Q_PROPERTY(int snareSnappy READ snareSnappy WRITE setSnareSnappy NOTIFY snareSnappyChanged)
    Q_PROPERTY(int snareTone READ snareTone WRITE setSnareTone NOTIFY snareToneChanged)

    // Tom Specific
    Q_PROPERTY(int tomPitchDepth READ tomPitchDepth WRITE setTomPitchDepth NOTIFY tomPitchDepthChanged)
    Q_PROPERTY(int tomPitchDecay READ tomPitchDecay WRITE setTomPitchDecay NOTIFY tomPitchDecayChanged)

    // HiHat / Cymbal Specific
    Q_PROPERTY(int voiceResonance READ voiceResonance WRITE setVoiceResonance NOTIFY voiceResonanceChanged)
    Q_PROPERTY(int voiceWobble READ voiceWobble WRITE setVoiceWobble NOTIFY voiceWobbleChanged)

    // Global

    // UI Helpers
    Q_PROPERTY(bool isKick READ isKick NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool isRim READ isRim NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool isSnare READ isSnare NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool isTom READ isTom NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool isCymbal READ isCymbal NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool hasResonance READ hasResonance NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool hasAttack READ hasAttack NOTIFY selectedVoiceChanged)
    Q_PROPERTY(bool hasWobble READ hasWobble NOTIFY selectedVoiceChanged)

public:
    explicit DrumSynthV2DialogModel(std::shared_ptr<DeviceService> deviceService, QObject * parent = nullptr);

    int voiceTune() const;
    void setVoiceTune(int value);

    bool hasNoteTuning() const;
    QVariantList voiceNoteChoices() const;
    int voiceNoteIndex() const;
    //! Sets the selected voice's Tune so its settled pitch matches @p midiNote. Only sets the knob.
    Q_INVOKABLE void setVoiceNote(int midiNote);

    int voiceDecay() const;
    void setVoiceDecay(int value);

    int voiceAttack() const;
    void setVoiceAttack(int value);
    int kickAttack() const;
    void setKickAttack(int value);

    int kickClickTune() const;
    void setKickClickTune(int value);

    int kickPitchDepth() const;
    void setKickPitchDepth(int value);

    int kickPitchDecay() const;
    void setKickPitchDecay(int value);

    int rimClick() const;
    void setRimClick(int value);
    bool isRim() const;
    int snareSnappy() const;
    void setSnareSnappy(int value);

    int snareTone() const;
    void setSnareTone(int value);

    int tomPitchDepth() const;
    void setTomPitchDepth(int value);

    int tomPitchDecay() const;
    void setTomPitchDecay(int value);

    int voiceResonance() const;
    void setVoiceResonance(int value);
    int voiceWobble() const;
    void setVoiceWobble(int value);

    bool isKick() const;
    bool isSnare() const;
    bool isTom() const;
    bool isCymbal() const;
    bool hasResonance() const;
    bool hasAttack() const;
    bool hasWobble() const;

    void requestSettings() override;

    //! Only Init, the kit as the device starts out. The rest are the user's own.
    QStringList factoryPresetNames() const override;
    void loadFactoryPreset(int index) override;

signals:
    void voiceTuneChanged();
    void voiceDecayChanged();
    void voiceAttackChanged();
    void kickAttackChanged();
    void kickClickTuneChanged();
    void kickPitchDepthChanged();
    void kickPitchDecayChanged();
    void rimClickChanged();
    void snareSnappyChanged();
    void snareToneChanged();
    void tomPitchDepthChanged();
    void tomPitchDecayChanged();
    void voiceResonanceChanged();
    void voiceWobbleChanged();

protected:
    bool acceptsDevice(const DeviceS & device) const override;
};

} // namespace noteahead

#endif // DRUM_SYNTH_V2_DIALOG_MODEL_HPP
