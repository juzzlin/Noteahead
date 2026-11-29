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

#ifndef DOMAIN_DEVICES_JU_SYNTH_08_DEVICE_HPP
#define DOMAIN_DEVICES_JU_SYNTH_08_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/analog_drift.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "../../../domain/dsp/one_pole_filter.hpp"
#include "../../../domain/dsp/ota_ladder_filter.hpp"
#include "../../../domain/dsp/upsampler.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace noteahead {

class JuSynth08Device : public Device
{
    Q_OBJECT

public:
    static constexpr size_t MaxVoices { 8 };
    static constexpr uint8_t MaxOversampling { 4 };

    enum class VoiceMode
    {
        Poly = 0,
        Solo = 1,
        Unison = 2,
    };

    enum class Vco1Waveform
    {
        Triangle = 0,
        Saw = 1,
        Square = 2,
        Sine = 3,
    };

    enum class Vco2Waveform
    {
        Saw = 0,
        Square = 1,
        Triangle = 2,
        Noise = 3,
    };

    //! VCO1 has the four footages only: the low frequency range is VCO2's alone, as on the
    //! hardware, so its range parameter stops at Feet2 on purpose.
    enum class Vco1Range
    {
        Feet16 = 0,
        Feet8 = 1,
        Feet4 = 2,
        Feet2 = 3,
    };

    enum class Vco2Range
    {
        Feet16 = 0,
        Feet8 = 1,
        Feet4 = 2,
        Feet2 = 3,
        LowFreq = 4,
    };

    enum class VcfSlope
    {
        Slope12dB = 0,
        Slope24dB = 1,
    };

    enum class VcfEnvSource
    {
        Env1 = 0,
        Env2 = 1,
    };

    enum class VcaMode
    {
        Env2 = 0,
        Gate = 1,
    };

    enum class PwmSource
    {
        Manual = 0,
        Lfo = 1,
        Env1 = 2,
    };

    enum class PitchEnvTarget
    {
        Vco1 = 0,
        Vco2 = 1,
        Both = 2,
    };

    explicit JuSynth08Device(const std::string & name = "");
    ~JuSynth08Device() override;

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
    void processMidiProgramChange(uint8_t program, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;
    void advanceIdle(const AudioContext & context) override;

    void reset() override;
    void resetDeviceAudio() override;
    void syncParameters() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    void loadPreset(int index);

    // Getters and Setters
    float lfoRate() const;
    void setLfoRate(float rate);

    float lfoDelay() const;
    void setLfoDelay(float delay);

    int lfoWaveform() const;
    void setLfoWaveform(int waveform);

    float pitchLfoDepth() const;
    void setPitchLfoDepth(float depth);

    float pitchEnvDepth() const;
    void setPitchEnvDepth(float depth);

    int pitchEnvTarget() const;
    void setPitchEnvTarget(int target);

    float pulseWidth() const;
    void setPulseWidth(float width);

    int pwmSource() const;
    void setPwmSource(int source);

    float crossMod() const;
    void setCrossMod(float amount);

    int vco1Waveform() const;
    void setVco1Waveform(int waveform);

    int vco1Range() const;
    void setVco1Range(int range);

    float vco1Level() const;
    void setVco1Level(float level);

    int vco2Waveform() const;
    void setVco2Waveform(int waveform);

    int vco2Range() const;
    void setVco2Range(int range);

    int vco2CoarseTune() const;
    void setVco2CoarseTune(int semitones);

    float vco2FineTune() const;
    void setVco2FineTune(float tune);

    bool sync() const;
    void setSync(bool enable);

    float vco2Level() const;
    void setVco2Level(float level);

    float noiseLevel() const;
    void setNoiseLevel(float level);

    float hpfCutoff() const;
    void setHpfCutoff(float cutoff);

    int vcfSlope() const;
    void setVcfSlope(int slope);

    float lpfCutoff() const;
    void setLpfCutoff(float cutoff);

    float lpfResonance() const;
    void setLpfResonance(float resonance);

    float envMod() const;
    void setEnvMod(float mod);

    int vcfEnvSource() const;
    void setVcfEnvSource(int source);

    float filterVelocitySensitivity() const;
    void setFilterVelocitySensitivity(float sens);

    bool envPolarity() const;
    void setEnvPolarity(bool positive);

    float filterLfoDepth() const;
    void setFilterLfoDepth(float depth);

    float keyTrack() const;
    void setKeyTrack(float track);

    int vcaMode() const;
    void setVcaMode(int mode);

    float velocitySensitivity() const;
    void setVelocitySensitivity(float sens);

    float vcaLfoDepth() const;
    void setVcaLfoDepth(float depth);

    float env1Attack() const;
    void setEnv1Attack(float val);

    float env1Decay() const;
    void setEnv1Decay(float val);

    float env1Sustain() const;
    void setEnv1Sustain(float val);

    float env1Release() const;
    void setEnv1Release(float val);

    bool env1KeyFollow() const;
    void setEnv1KeyFollow(bool val);

    float env2Attack() const;
    void setEnv2Attack(float val);

    float env2Decay() const;
    void setEnv2Decay(float val);

    float env2Sustain() const;
    void setEnv2Sustain(float val);

    float env2Release() const;
    void setEnv2Release(float val);

    bool env2KeyFollow() const;
    void setEnv2KeyFollow(bool val);

    float delayTime() const;
    void setDelayTime(float val);

    float delayFeedback() const;
    void setDelayFeedback(float val);

    float delayLevel() const;
    void setDelayLevel(float val);

    int voiceMode() const;
    void setVoiceMode(int mode);

    float unisonDetune() const;
    void setUnisonDetune(float detune);

    float portamento() const;
    void setPortamento(float port);

    int pitchBendRange() const;
    void setPitchBendRange(int range);

    float panSpread() const;
    void setPanSpread(float spread);

    //! How far each voice wanders out of tune, both VCOs together, slowly and on a course of its own.
    float oscillatorDrift() const;
    void setOscillatorDrift(float drift);
    //! How far each VCO wanders on its own, so that the two of a voice beat slowly against each other.
    float oscillatorInstability() const;
    void setOscillatorInstability(float instability);
    //! How far the voices differ from each other in tuning and in filter cutoff, as the parts of
    //! eight voices built by hand do.
    float voiceTolerance() const;
    void setVoiceTolerance(float tolerance);

private:
    struct Voice
    {
        bool active { false };
        bool gated { false };
        uint8_t note { 0 };
        double velocity { 0.0 };
        uint64_t startedAt { 0 };

        double frequency { 440.0 };
        double glideFrequency { 440.0 };
        double targetNote { 69.0 };
        double glideNote { 69.0 };
        double detuneCents { 0.0 };
        //! Where the voice sits at full pan spread, -1 left to 1 right. The spread scales it as the
        //! voice renders, so turning the knob moves notes already sounding.
        double panPosition { 0.0 };

        double phaseVco1 { 0.0 };
        double phaseVco2 { 0.0 };
        double prevVco2 { 0.0 };
        double lastVco2 { 0.0 };
        bool hasPrevVco2 { false };

        OtaLadderFilter vcf;
        AdsrEnvelope env1;
        AdsrEnvelope env2;
        AdsrEnvelope gate;

        uint32_t noiseState { 0x12345678 };

        void reset()
        {
            active = false;
            gated = false;
            note = 0;
            velocity = 0.0;
            startedAt = 0;
            frequency = 440.0;
            glideFrequency = 440.0;
            targetNote = 69.0;
            glideNote = 69.0;
            detuneCents = 0.0;
            panPosition = 0.0;
            phaseVco1 = 0.0;
            phaseVco2 = 0.0;
            prevVco2 = 0.0;
            lastVco2 = 0.0;
            hasPrevVco2 = false;
            vcf.reset();
            env1.reset();
            env2.reset();
            gate.reset();
            gate.setAttackTime(0.001);
            gate.setDecayTime(0.001);
            gate.setSustainLevel(1.0);
            gate.setReleaseTime(0.005);
        }
    };

    void applyPreset(int index, bool authored);
    void setupParameters();
    void updateSampleRateDependencies();
    void applyVoiceEnvelopes(Voice & voice);
    void handleNoteOn(uint8_t note, uint8_t velocity);
    void handleNoteOff(uint8_t note);
    size_t allocateVoice(uint8_t note);
    double rangeMultiplier(int range) const;
    //! Where the voice that takes @p index sits at full pan spread, -1 to 1.
    double spreadPosition(size_t index) const;
    //! Puts every voice's and every VCO's wander back to where it starts.
    void initializeDrift();

    std::string m_name;
    uint16_t m_pitchBend { 8192 };
    int m_pitchBendRange { 2 };

    // Synth Parameters
    float m_lfoRate { 0.2f };
    float m_lfoDelay { 0.0f };
    int m_lfoWaveform { 0 };

    float m_pitchLfoDepth { 0.0f };
    float m_pitchEnvDepth { 0.0f };
    PitchEnvTarget m_pitchEnvTarget { PitchEnvTarget::Both };
    float m_pulseWidth { 0.5f };
    PwmSource m_pwmSource { PwmSource::Manual };
    float m_crossMod { 0.0f };

    Vco1Waveform m_vco1Waveform { Vco1Waveform::Saw };
    Vco1Range m_vco1Range { Vco1Range::Feet8 };
    float m_vco1Level { 0.8f };

    Vco2Waveform m_vco2Waveform { Vco2Waveform::Saw };
    Vco2Range m_vco2Range { Vco2Range::Feet8 };
    int m_vco2CoarseTune { 0 };
    float m_vco2FineTune { 0.0f };
    bool m_sync { false };
    float m_vco2Level { 0.8f };

    float m_noiseLevel { 0.0f };
    float m_hpfCutoff { 0.0f };

    VcfSlope m_vcfSlope { VcfSlope::Slope24dB };
    float m_lpfCutoff { 1.0f };
    float m_lpfResonance { 0.0f };
    float m_envMod { 0.0f };
    VcfEnvSource m_vcfEnvSource { VcfEnvSource::Env1 };
    float m_filterVelocitySensitivity { 0.0f };
    bool m_envPolarity { false }; // false = positive, true = inverted
    float m_filterLfoDepth { 0.0f };
    float m_keyTrack { 1.0f };

    VcaMode m_vcaMode { VcaMode::Env2 };
    float m_velocitySensitivity { 0.0f };
    float m_vcaLfoDepth { 0.0f };

    float m_env1Attack { 0.01f };
    float m_env1Decay { 0.3f };
    float m_env1Sustain { 0.5f };
    float m_env1Release { 0.2f };
    bool m_env1KeyFollow { false };

    float m_env2Attack { 0.01f };
    float m_env2Decay { 0.3f };
    float m_env2Sustain { 1.0f };
    float m_env2Release { 0.2f };
    bool m_env2KeyFollow { false };

    float m_delayTime { 0.3f };
    float m_delayFeedback { 0.3f };
    float m_delayLevel { 0.0f };

    VoiceMode m_voiceMode { VoiceMode::Poly };
    float m_unisonDetune { 0.2f };
    float m_portamento { 0.0f };
    float m_panSpread { 0.3f };
    float m_oscillatorDrift { 0.0f };
    float m_oscillatorInstability { 0.0f };
    float m_voiceTolerance { 0.0f };

    // DSP Engine State
    std::array<Voice, MaxVoices> m_voices;
    //! The wander of each voice and of each of its two VCOs, by slot. Outside Voice so that a note
    //! starting does not put it back.
    std::array<AnalogDrift, MaxVoices> m_drifts;
    std::array<std::array<AnalogDrift, 2>, MaxVoices> m_vcoDrifts;
    uint64_t m_noteCounter { 0 };
    //! Where the search for a silent voice starts, so that successive notes take successive voices
    //! and, with the pan spread open, alternate sides. The solo voice steps through the same
    //! positions note by note.
    size_t m_nextVoice { 0 };
    Lfo m_lfo;
    double m_lfoDelayElapsed { 0.0 };
    std::vector<double> m_lfoBlock;
    std::vector<float> m_oversampledBuffer;

    uint32_t m_lastConfiguredSampleRate { 0 };
    bool m_envelopesDirty { true };

    std::array<DcBlocker, 2> m_dcBlockers;
    std::array<Decimator, 2> m_decimators;
    std::array<OnePoleFilter, 2> m_hpfs;
    std::array<OnePoleFilter, 2> m_delayLpfs;

    std::vector<std::pair<uint8_t, double>> m_soloHeldNotes;
    std::vector<float> m_delayBufferL;
    std::vector<float> m_delayBufferR;
    size_t m_delayWritePos { 0 };
    double m_smoothedDelayFrames { 0.0 };
    bool m_delayTimeInitialized { false };
    bool m_delayWasActive { false };

    size_t m_tailFrames { 0 };
};

} // namespace noteahead

#endif // DOMAIN_DEVICES_JU_SYNTH_08_DEVICE_HPP
