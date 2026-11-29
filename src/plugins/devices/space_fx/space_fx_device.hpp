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

#ifndef SPACE_FX_DEVICE_HPP
#define SPACE_FX_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/delay_line.hpp"
#include "../../../domain/dsp/fm_operator.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "../../../domain/dsp/noise_source.hpp"
#include "../../../domain/dsp/ota_ladder_filter.hpp"
#include "../../../domain/dsp/poly_blep_oscillator.hpp"
#include "../../../domain/dsp/saturating_svf.hpp"
#include "../../../domain/dsp/shimmer_reverb_core.hpp"
#include "../../../domain/dsp/space_modulator.hpp"
#include "../../../domain/dsp/sweep_envelope.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"
#include "../../../domain/dsp/vocal_formant_filter.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! Trance space-effects, risers, downlifters, reverse cymbals and cosmic texture synthesizer.
//!
//! Combines five stereo sound engines (Cluster, FmSpace, RingWarp, Harmonic and MetalCrash) blended
//! with coloured stereo air noise, seven stereo filter modes including 24 dB/oct LP 24 / BP 24 and
//! continuous 5-vowel Formant morphing, two beat-synced sweep envelopes, an LFO, and a built-in
//! stereo FX chain of SpaceModulator (Phaser / Flanger / Comb / FreqShift), tempo ping-pong delay,
//! and a shared ShimmerReverbCore.
class SpaceFxDevice : public Device
{
public:
    static constexpr size_t VoiceCount { 4 };
    static constexpr size_t SweepCount { 2 };
    static constexpr size_t DestinationCount { 2 };
    static constexpr size_t HarmonicPartialCount { 5 };
    static constexpr size_t CrashPartialCount { 12 };

    //! Append only: persisted as ordinal in project files.
    enum class Engine
    {
        Cluster = 0,
        FmSpace,
        RingWarp,
        Harmonic,
        MetalCrash
    };
    static constexpr int EngineCount { 5 };

    //! Append only: persisted as ordinal in project files.
    enum class FilterType
    {
        LowPass = 0,
        BandPass,
        HighPass,
        Notch,
        Formant,
        LowPass24,
        BandPass24
    };
    static constexpr int FilterTypeCount { 7 };

    //! Append only: persisted as ordinal in project files.
    enum class Destination
    {
        None = 0,
        Cutoff,
        Resonance,
        Pitch,
        DetuneRatio,
        ModDepth,
        AirBlend,
        StereoOffset,
        Level,
        Pan,
        LfoRate,
        LfoDepth,
        ModFxRate,
        ModFxDepth,
        Shimmer
    };
    static constexpr int DestinationTypeCount { 15 };

    static constexpr int SmoothRandomWaveform { 5 };

    //! Synced sweep lengths, in beats (1/16 bar to 32 bars).
    static const std::vector<double> & syncLengthBeats();
    //! Synced LFO cycle lengths, in bars (4 bars down to 1/32).
    static const std::vector<double> & lfoSyncBars();
    //! Synced ping-pong delay divisions, in beats.
    static const std::vector<double> & delayDivisionBeats();

    explicit SpaceFxDevice(std::string name);
    ~SpaceFxDevice() override;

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
    void processMidiAllNotesOff() override;
    void processMidiProgramChange(uint8_t program, uint8_t channel) override;

    //! Loads factory preset @p index of SpaceFxPresets as the user's own settings.
    void loadPreset(int index);

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    // Source
    Engine engine() const;
    void setEngine(Engine engine);
    PolyBlepOscillator::Waveform waveform() const;
    void setWaveform(PolyBlepOscillator::Waveform waveform);
    //! Bipolar, 0..1 about 0.5 (+-24 semitones).
    float pitch() const;
    void setPitch(float pitch);
    float detune() const;
    void setDetune(float detune);
    float modDepth() const;
    void setModDepth(float modDepth);
    //! 0 = pure sound engine, 1 = pure stereo air noise.
    float airBlend() const;
    void setAirBlend(float blend);
    float airColour() const;
    void setAirColour(float colour);

    // Filter
    FilterType filterType() const;
    void setFilterType(FilterType type);
    float cutoff() const;
    void setCutoff(float cutoff);
    float resonance() const;
    void setResonance(float resonance);
    //! Bipolar 0..1 about 0.5: L/R symmetric filter/formant spread.
    float stereoOffset() const;
    void setStereoOffset(float offset);
    float drive() const;
    void setDrive(float drive);

    // Output filters & global behavior
    float lpfCutoff() const;
    void setLpfCutoff(float cutoff);
    float hpfCutoff() const;
    void setHpfCutoff(float cutoff);
    bool keyTrack() const;
    void setKeyTrack(bool keyTrack);
    bool playToEnd() const;
    void setPlayToEnd(bool playToEnd);

    // Amp
    float ampAttack() const;
    void setAmpAttack(float attack);
    float ampDecay() const;
    void setAmpDecay(float decay);
    float ampSustain() const;
    void setAmpSustain(float sustain);
    float ampRelease() const;
    void setAmpRelease(float release);
    float velocitySensitivity() const;
    void setVelocitySensitivity(float sensitivity);

    // Mod FX / Delay / Shimmer Reverb
    static std::string modFxKey(const QString & key);
    static std::string reverbKey(const QString & key);

    SpaceModulator::Mode modFxMode() const;
    void setModFxMode(SpaceModulator::Mode mode);
    float modFxRate() const;
    void setModFxRate(float rate);
    float modFxDepth() const;
    void setModFxDepth(float depth);
    float modFxFeedback() const;
    void setModFxFeedback(float feedback);
    float modFxMix() const;
    void setModFxMix(float mix);

    int delayDivision() const;
    void setDelayDivision(int division);
    float delayFeedback() const;
    void setDelayFeedback(float feedback);
    float delayMix() const;
    void setDelayMix(float mix);

    float reverbSize() const;
    void setReverbSize(float size);
    float reverbDecay() const;
    void setReverbDecay(float decay);
    float reverbDamping() const;
    void setReverbDamping(float damping);
    float reverbShimmer() const;
    void setReverbShimmer(float shimmer);
    float reverbMix() const;
    void setReverbMix(float mix);

    // Sweeps & LFO
    static std::string sweepKey(size_t sweep, const QString & key);
    static std::string sweepDestinationKey(size_t sweep, const QString & key, size_t destination);
    static std::string lfoKey(const QString & key);
    static std::string lfoDestinationKey(const QString & key, size_t destination);

    float sweepParameterValue(size_t sweep, const QString & key) const;
    void setSweepParameterValue(size_t sweep, const QString & key, float value);

    Destination sweepTarget(size_t sweep, size_t destination) const;
    void setSweepTarget(size_t sweep, size_t destination, Destination target);
    float sweepDepth(size_t sweep, size_t destination) const;
    void setSweepDepth(size_t sweep, size_t destination, float depth);

    float lfoParameterValue(const QString & key) const;
    void setLfoParameterValue(const QString & key, float value);

    Destination lfoTarget(size_t destination) const;
    void setLfoTarget(size_t destination, Destination target);
    float lfoDepth(size_t destination) const;
    void setLfoDepth(size_t destination, float depth);

protected:
    void syncParameters() override;

private:
    struct Route
    {
        std::array<Destination, DestinationCount> targets {};
        std::array<float, DestinationCount> depths { 0.5f, 0.5f };
    };

    struct SweepSettings
    {
        float start { 0.0f };
        float end { 1.0f };
        float curve { 0.5f };
        SweepEnvelope::Mode mode { SweepEnvelope::Mode::Hold };
        bool sync { true };
        int syncLength { 0 };
        float length { 0.5f };
        Route route;
    };

    struct LfoSettings
    {
        int waveform { static_cast<int>(Lfo::Waveform::Sine) };
        bool sync { false };
        float rate { 0.45f };
        Route route;
    };

    struct Modulation
    {
        double cutoff { 0.0 };
        double resonance { 0.0 };
        double pitch { 0.0 };
        double detuneRatio { 0.0 };
        double modDepth { 0.0 };
        double airBlend { 0.0 };
        double stereoOffset { 0.0 };
        double level { 1.0 };
        double pan { 0.0 };
        double lfoRate { 0.0 };
        double lfoDepth { 1.0 };
        double modFxRate { 0.0 };
        double modFxDepth { 0.0 };
        double shimmer { 0.0 };
    };

    struct Voice
    {
        Voice(uint32_t noiseSeed, uint32_t sideNoiseSeed);

        std::array<PolyBlepOscillator, 3> clusterOscs;
        FmOperator fmCarrierL;
        FmOperator fmCarrierR;
        FmOperator fmModL;
        FmOperator fmModR;
        PolyBlepOscillator ringCarrierL;
        PolyBlepOscillator ringCarrierR;
        PolyBlepOscillator ringModL;
        PolyBlepOscillator ringModR;
        std::array<double, HarmonicPartialCount> harmonicPhasesL {};
        std::array<double, HarmonicPartialCount> harmonicPhasesR {};
        std::array<double, CrashPartialCount> crashPhasesL {};
        std::array<double, CrashPartialCount> crashPhasesR {};
        double crashWobblePhase { 0.0 };
        double crashHpStateL { 0.0 };
        double crashHpPrevL { 0.0 };
        double crashHpStateR { 0.0 };
        double crashHpPrevR { 0.0 };

        NoiseSource noiseL;
        NoiseSource noiseR;

        SaturatingSvf filterL;
        SaturatingSvf filterR;
        SaturatingSvf filter2L;
        SaturatingSvf filter2R;
        OtaLadderFilter ladderL;
        OtaLadderFilter ladderR;
        VocalFormantFilter formantFilter;

        AdsrEnvelope amp;
        std::array<SweepEnvelope, SweepCount> sweeps;
        Lfo lfo;
        double lfoGlideFrom { 0.0 };
        std::optional<double> lfoGlideTo;
        double levelModSmoothed { 1.0 };
        bool levelModInitialized { false };

        uint8_t note { 60 };
        uint64_t ageOrder { 0 };
        double velocityGain { 1.0 };
        bool active { false };
        bool releaseAtSweepEnd { false };

        void reset();
    };

    void applyPreset(int index, bool authored);

    void addSweepParameters(size_t sweep);
    void addLfoParameters();
    void addRouteParameters(const std::string & targetKeyBase, const std::string & depthKeyBase, Destination defaultTarget, float defaultDepth);
    void syncRoute(const std::string & targetKeyBase, const std::string & depthKeyBase, Route & route);

    float keyedParameterValue(const std::string & key) const;
    void setKeyedParameterValue(const std::string & key, float value);

    void configureSweep(SweepEnvelope & envelope, const SweepSettings & settings) const;
    void configureAmp(AdsrEnvelope & amp) const;
    size_t allocateVoice();
    void releaseVoice(Voice & voice);

    static void applyRoute(const Route & route, double value, double value01, bool isLfo, Modulation & modulation);
    double lfoFrequency(double rate, double bpm) const;
    double nextLfoValue(Voice & voice) const;
    void renderVoiceSource(Voice & voice, double baseHz, double detune01, double modDepth01, double sampleRate, double & outL, double & outR);
    void renderVoice(Voice & voice, double sampleRate, double bpm, double & left, double & right, double & modFxRateMod, double & modFxDepthMod, double & shimmerMod);

    void allocateDelayLines(double sampleRate);
    void processPingPongDelay(double & left, double & right, double bpm, double sampleRate);

    std::string m_name;

    std::vector<Voice> m_voices;
    size_t m_nextVoiceToSteal { 0 };
    uint64_t m_voiceAgeCounter { 0 };
    TrueStereoPanner m_voicePanner;
    TrueStereoPanner m_panner;

    SpaceModulator m_modulator;
    DelayLine m_delayL;
    DelayLine m_delayR;
    double m_delayAllocatedSampleRate { 0.0 };
    double m_delaySamplesSmoothed { 1.0 };
    double m_delayLpStateL { 0.0 };
    double m_delayLpStateR { 0.0 };
    double m_delayHpStateL { 0.0 };
    double m_delayHpPrevInL { 0.0 };
    double m_delayHpStateR { 0.0 };
    double m_delayHpPrevInR { 0.0 };
    size_t m_delayQuietFrames { 256 };

    ShimmerReverbCore m_shimmerReverb;
    double m_busModRateSmoothed { 0.0 };
    double m_busModDepthSmoothed { 0.0 };
    double m_busShimmerSmoothed { 0.0 };

    CascadedSvf m_lpfL {};
    CascadedSvf m_lpfR {};
    CascadedSvf m_hpfL {};
    CascadedSvf m_hpfR {};

    Engine m_engine { Engine::Cluster };
    PolyBlepOscillator::Waveform m_waveform { PolyBlepOscillator::Waveform::Saw };
    float m_pitch { 0.5f };
    float m_detune { 0.35f };
    float m_modDepth { 0.45f };
    float m_airBlend { 0.35f };
    float m_airColour { 0.70f };

    FilterType m_filterType { FilterType::LowPass };
    float m_cutoff { 0.25f };
    float m_resonance { 0.35f };
    float m_stereoOffset { 0.5f };
    float m_drive { 0.15f };

    float m_lpfCutoff { 1.0f };
    float m_hpfCutoff { 0.0f };
    bool m_keyTrack { true };
    bool m_playToEnd { true };

    float m_ampAttack { 0.08f };
    float m_ampDecay { 0.5f };
    float m_ampSustain { 1.0f };
    float m_ampRelease { 0.30f };
    float m_velocitySensitivity { 0.5f };

    SpaceModulator::Mode m_modFxMode { SpaceModulator::Mode::Phaser };
    float m_modFxRate { 0.28f };
    float m_modFxDepth { 0.65f };
    float m_modFxFeedback { 0.70f };
    float m_modFxMix { 0.28f };

    int m_delayDivision { 3 }; // 1/8D
    float m_delayFeedback { 0.38f };
    float m_delayMix { 0.22f };

    float m_reverbSize { 0.72f };
    float m_reverbDecay { 0.72f };
    float m_reverbDamping { 0.35f };
    float m_reverbShimmer { 0.40f };
    float m_reverbMix { 0.30f };

    std::array<SweepSettings, SweepCount> m_sweeps {};
    LfoSettings m_lfo;
};

} // namespace noteahead

#endif // SPACE_FX_DEVICE_HPP
