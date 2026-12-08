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

#ifndef STRING_VOICE_V4_DEVICE_HPP
#define STRING_VOICE_V4_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/bbd_ensemble.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/divide_down_generator.hpp"
#include "../../../domain/dsp/one_pole_filter.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"
#include "../../../domain/dsp/vc340_formant_bank.hpp"
#include "../../../domain/dsp/vc340_vocoder.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! Fourth-generation VC340/VP-330 string, choir, and vocoder instrument.
//!
//! Uses a shared top-octave divide-down master clock, RC-shaped envelopes with click-free
//! retriggering, dedicated short-delay 3-phase BBD choruses for Strings (always on) and Voice
//! (switchable), a four-formant VC340 vocal bank, and a pre-formant 10-band vocoder with
//! Direct Mic sibilance.
class StringVoiceV4Device : public Device
{
    Q_OBJECT

public:
    explicit StringVoiceV4Device(std::string name);
    ~StringVoiceV4Device() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;
    std::vector<std::string> modulationWheelTargets() const override;

    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    static std::string typeIdString();

    void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) override;
    void processDeviceMidiNoteOff(uint8_t note) override;
    void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) override;
    void processMidiPitchBend(uint16_t value, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;

    std::vector<size_t> sidechainDependencies() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    void loadPreset(int index);

    // Getters and Setters for Parameters
    float stringsBalance() const;
    void setStringsBalance(float val);

    float voiceBalance() const;
    void setVoiceBalance(float val);

    bool stringsUpper() const;
    void setStringsUpper(bool val);

    bool stringsLower() const;
    void setStringsLower(bool val);

    float stringsTone() const;
    void setStringsTone(float val);

    float velocitySensitivity() const;
    void setVelocitySensitivity(float val);

    float stringsAttack() const;
    void setStringsAttack(float val);

    float stringsRelease() const;
    void setStringsRelease(float val);

    float voiceMale8() const;
    void setVoiceMale8(float val);

    float voiceMale4() const;
    void setVoiceMale4(float val);

    float voiceUpperMale8() const;
    void setVoiceUpperMale8(float val);

    float voiceFemale4() const;
    void setVoiceFemale4(float val);

    float voiceAttack() const;
    void setVoiceAttack(float val);

    float voiceRelease() const;
    void setVoiceRelease(float val);

    float vibratoRate() const;
    void setVibratoRate(float val);

    float vibratoDepth() const;
    void setVibratoDepth(float val);

    float vibratoDelay() const;
    void setVibratoDelay(float val);

    float panSpread() const;
    void setPanSpread(float val);

    int pitchBendRange() const;
    void setPitchBendRange(int range);

    bool ensembleEnabled() const;
    void setEnsembleEnabled(bool val);

    bool vocoderEnabled() const;
    void setVocoderEnabled(bool val);

    int vocoderSidechain() const;
    void setVocoderSidechain(int val);

    float vocoderSibilance() const;
    void setVocoderSibilance(float val);

    float lpfCutoff() const;
    void setLpfCutoff(float val);

    float hpfCutoff() const;
    void setHpfCutoff(float val);

protected:
    void syncParameters() override;

private:
    static constexpr int MaxVoices { 32 };
    static constexpr uint8_t SplitNote { 60 }; // C4
    static constexpr double EnvelopeCurve { 0.6 };

    struct Voice
    {
        AdsrEnvelope stringEg;
        AdsrEnvelope voiceEg;

        uint8_t note { 0 };
        float velocity { 1.0f };
        bool active { false };
        bool gated { false };
        bool sustained { false };
        uint64_t triggerId { 0 };
        double panPosition { 0.0 };
        double targetPanPosition { 0.0 };
        bool snapPan { true };

        void reset();
    };

    std::optional<size_t> vocoderSidechainIndex() const;
    int findVoiceForNote(uint8_t note) const;
    int allocateVoice();
    void updateChordPanTargets();
    void liftSustainPedal();
    void releaseVoice(Voice & voice);
    void applyPreset(const std::map<std::string, float> & values);
    void snapSmoothedParameters();

    std::string m_name;
    std::array<Voice, MaxVoices> m_voices;
    uint64_t m_nextTriggerId { 1 };
    size_t m_nextVoice { 0 };

    // Device Parameters cache
    float m_stringsBalance { 1.0f };
    float m_voiceBalance { 1.0f };

    bool m_stringsUpper { true };
    bool m_stringsLower { true };
    float m_stringsTone { 0.5f };

    float m_velocitySensitivity { 0.5f };
    float m_stringsAttack { 0.2f };
    float m_stringsRelease { 0.4f };

    float m_voiceMale8 { 0.8f };
    float m_voiceMale4 { 0.0f };
    float m_voiceUpperMale8 { 0.8f };
    float m_voiceFemale4 { 0.0f };
    float m_voiceAttack { 0.25f };
    float m_voiceRelease { 0.45f };

    float m_vibratoRate { 0.596f };
    float m_vibratoDepth { 0.0f };
    float m_vibratoDelay { 0.0f };
    float m_panSpread { 0.0f };
    int m_pitchBendRange { 2 };

    bool m_ensembleEnabled { true };
    bool m_sustainPedal { false };
    uint16_t m_pitchBend { 8192 };

    bool m_vocoderEnabled { false };
    int m_vocoderSidechain { -1 };
    float m_vocoderSibilance { 0.25f };

    float m_lpfCutoff { 1.0f };
    float m_hpfCutoff { 0.0f };

    // Smoothed per-sample controls
    bool m_smoothedInitialized { false };
    double m_smoothStringsBalance { 1.0 };
    double m_smoothVoiceBalance { 1.0 };
    double m_smoothStringsTone { 0.5 };
    double m_smoothLpfCutoff { 1.0 };
    double m_smoothHpfCutoff { 0.0 };
    double m_smoothVocoderSibilance { 0.25 };

    // Global master-clock vibrato & BBD tail state
    double m_vibratoPhase { 0.0 };
    uint32_t m_vibratoAgeFrames { 0 };
    uint32_t m_tailSamplesRemaining { 0 };

    // Common DSP blocks
    DivideDownGenerator m_divider;
    Vc340FormantBank m_formantFiltersL;
    Vc340FormantBank m_formantFiltersR;
    BbdEnsemble m_stringsEnsemble { BbdEnsemble::Profile::Strings };
    BbdEnsemble m_voiceEnsemble { BbdEnsemble::Profile::Voice };
    TrueStereoPanner m_panner;
    Vc340Vocoder m_vocoder;
    CascadedSvf m_lpfL;
    CascadedSvf m_lpfR;
    CascadedSvf m_hpfL;
    CascadedSvf m_hpfR;

    OnePoleFilter m_stringsHpfL;
    OnePoleFilter m_stringsHpfR;
    CascadedSvf m_stringsLpfL;
    CascadedSvf m_stringsLpfR;

    double m_lastAudioSampleRate { -1.0 };
};

} // namespace noteahead

#endif // STRING_VOICE_V4_DEVICE_HPP
