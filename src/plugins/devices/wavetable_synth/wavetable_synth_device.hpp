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

#ifndef WAVETABLE_SYNTH_DEVICE_HPP
#define WAVETABLE_SYNTH_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "../../../domain/dsp/one_pole_filter.hpp"
#include "../../../domain/dsp/upsampler.hpp"
#include "../../../domain/dsp/wavetable_oscillator.hpp"

#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <vector>

namespace noteahead {

class WavetableSynthDevice : public Device
{
    Q_OBJECT

public:
    static constexpr int MaxVoices = 8;

    //! Serialized as a raw ordinal, so this is append-only: inserting a value would silently change
    //! projects saved before the change.
    enum class ModTarget
    {
        Cutoff,
        Pitch1,
        Pitch2,
        Osc1Pos,
        Osc2Pos,
        Pitch3,
        Osc3Pos
    };

    //! Serialized as a raw ordinal, so this is append-only: inserting a value would silently change
    //! projects saved before the change.
    enum class LfoTarget
    {
        Pitch,
        Cutoff,
        Osc1Pos,
        Osc2Pos,
        Volume,
        Resonance,
        Pan,
        Osc3Pos
    };

    //! Serialized as a raw ordinal, so this is append-only: inserting a value would silently change
    //! the voice mode of every project saved before the change. The order matches SynthDevice's.
    enum class VoiceMode
    {
        Poly,
        Unison,
        Dual,
        //! JP-8000 style: unevenly spaced detune around a centre voice held at full level, so the
        //! stack keeps a solid core pitch instead of equal voices smearing it.
        Supersaw,
        //! No fixed detune at all. Each voice wanders at its own slow rate, so no pair ever settles
        //! into a steady beat and the comb pattern that makes plain unison harsh never forms.
        Drift,
        //! Poly with a single voice: notes glide into each other instead of stacking. Appended last
        //! because the ordinal is persisted, so it cannot sit next to Poly where it belongs.
        Mono
    };

    //! Voice modes that spend every voice on a single note.
    static bool isStacked(VoiceMode mode);

    //! Voices a supersaw stack takes. One short of the pool: the JP-8000 arrangement is seven saws.
    static constexpr int SupersawVoices = 7;

    explicit WavetableSynthDevice(std::string name);
    ~WavetableSynthDevice() override;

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
    void advanceIdle(const AudioContext & context) override;

    void setBpm(float bpm) override;

    void reset() override;
    void resetDeviceAudio() override;

    //! 0 for 12 dB/oct, 1 for 24, which is what these voices have always been.

    int lpfSlope() const;
    void setLpfSlope(int slope);
    int hpfSlope() const;
    void setHpfSlope(int slope);

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    //! Frequency voice @p index is currently gliding towards, or 0 if it has never been triggered.
    //! Exposed so tests can read the detune a voice mode hands out without rendering audio.
    double voiceGlideFrequency(size_t index) const;

    //! Loads the factory patch at @p index of WavetableSynthPresets::presets(). Everything the patch
    //! does not name goes back to its default first, so a preset is the whole panel.
    void loadPreset(int index);

    // Voice / Global
    VoiceMode voiceMode() const;
    void setVoiceMode(VoiceMode mode);
    float voiceDepth() const;
    void setVoiceDepth(float depth);
    //! How random the voices' starting phases are: 1 is a fresh random phase for every voice of every
    //! note, as there always was; 0 is the same fixed spread for every note, so each one starts as
    //! loud as the next. See startPhase().
    float phaseRandomness() const;
    void setPhaseRandomness(float randomness);
    float panSpread() const;
    void setPanSpread(float spread);
    float portamento() const;
    void setPortamento(float p);
    int pitchBendRange() const;
    void setPitchBendRange(int range);

    // Parameter accessors (Osc 1)
    float osc1Pos() const;
    void setOsc1Pos(float pos);
    int osc1Octave() const;
    void setOsc1Octave(int octave);
    float osc1Pitch() const;
    void setOsc1Pitch(float pitch);
    float osc1Level() const;
    void setOsc1Level(float level);

    // Parameter accessors (Osc 2)
    float osc2Pos() const;
    void setOsc2Pos(float pos);
    int osc2Octave() const;
    void setOsc2Octave(int octave);
    float osc2Pitch() const;
    void setOsc2Pitch(float pitch);
    float osc2Level() const;
    void setOsc2Level(float level);
    bool osc2Sync() const;
    void setOsc2Sync(bool sync);
    bool osc2Ring() const;
    void setOsc2Ring(bool ring);

    // Parameter accessors (Osc 3)
    float osc3Pos() const;
    void setOsc3Pos(float pos);
    int osc3Octave() const;
    void setOsc3Octave(int octave);
    float osc3Pitch() const;
    void setOsc3Pitch(float pitch);
    float osc3Level() const;
    void setOsc3Level(float level);
    bool osc3Sync() const;
    void setOsc3Sync(bool sync);
    bool osc3Ring() const;
    void setOsc3Ring(bool ring);

    // Noise
    float noiseLevel() const;
    void setNoiseLevel(float level);

    // Filter
    float lpfCutoff() const;
    void setLpfCutoff(float cutoff);
    float lpfResonance() const;
    void setLpfResonance(float resonance);
    float hpfCutoff() const;
    void setHpfCutoff(float cutoff);

    // Amp EG
    float ampAttack() const;
    void setAmpAttack(float a);
    float ampDecay() const;
    void setAmpDecay(float d);
    float ampSustain() const;
    void setAmpSustain(float s);
    float ampRelease() const;
    void setAmpRelease(float r);
    float ampCurve() const;
    void setAmpCurve(float curve);
    //! How far the level follows the note's velocity: at 0 every note is as loud as the hardest, at 1
    //! the level is the velocity. 1 by default, which is how the synth played before it had this.
    float ampVelocitySensitivity() const;
    void setAmpVelocitySensitivity(float sensitivity);

    // Mod EG
    float modAttack() const;
    void setModAttack(float a);
    float modDecay() const;
    void setModDecay(float d);
    float modSustain() const;
    void setModSustain(float sustain);
    float modInt() const;
    void setModInt(float intensity);
    ModTarget modTarget() const;
    void setModTarget(ModTarget target);
    float modCurve() const;
    void setModCurve(float curve);

    // LFO 1
    Lfo::Waveform lfoWaveform() const;
    void setLfoWaveform(Lfo::Waveform wave);
    Lfo::Mode lfoMode() const;
    void setLfoMode(Lfo::Mode mode);
    float lfoRate() const;
    void setLfoRate(float rate);
    float lfoInt() const;
    void setLfoInt(float intensity);
    LfoTarget lfoTarget() const;
    void setLfoTarget(LfoTarget target);
    //! How long after a note the LFO waits before it engages, and how long it then takes to reach
    //! full depth. Both zero, the default, engage it on the note at full depth.
    float lfoDelay() const;
    void setLfoDelay(float delay);
    float lfoFade() const;
    void setLfoFade(float fade);

    // LFO 2
    Lfo::Waveform lfo2Waveform() const;
    void setLfo2Waveform(Lfo::Waveform wave);
    Lfo::Mode lfo2Mode() const;
    void setLfo2Mode(Lfo::Mode mode);
    float lfo2Rate() const;
    void setLfo2Rate(float rate);
    float lfo2Int() const;
    void setLfo2Int(float intensity);
    LfoTarget lfo2Target() const;
    void setLfo2Target(LfoTarget target);
    float lfo2Delay() const;
    void setLfo2Delay(float delay);
    float lfo2Fade() const;
    void setLfo2Fade(float fade);
    //! How many times slower than its Rate each LFO runs, 1 to Lfo::MaxRateDivider.
    int lfoRateDivider() const;
    void setLfoRateDivider(int divider);
    int lfo2RateDivider() const;
    void setLfo2RateDivider(int divider);
    //! Whether the LFO is one for the whole device that runs on regardless of the notes, rather than
    //! one per voice restarted by every note. Its delay and fade restart on the first note after
    //! silence.
    bool lfoFreeRun() const;
    void setLfoFreeRun(bool freeRun);
    bool lfo2FreeRun() const;
    void setLfo2FreeRun(bool freeRun);

    // Wavetable selection
    int wavetableIndex() const;
    void setWavetableIndex(int index);
    std::vector<std::string> wavetableNames() const;

    //! Builds the given set into the shared cache if it isn't there yet. Call this off the audio
    //! path before selecting a set: the selection itself runs under the device lock, and building
    //! a set there would hold the audio thread off for as long as it takes.
    static void prepareWavetable(int index);

    //! Two cycles of oscillator @p oscillator (0, 1, or 2) at its Position, including any Sync
    //! or Ring coupling, as @p points values from -1 to 1, played by the very oscillator a voice
    //! uses. Modulation is left out: the picture is where the knob is. Empty for an oscillator out
    //! of range or fewer than two points.
    std::vector<float> oscillatorPreview(size_t oscillator, size_t points) const;

private:
    struct Voice
    {
        WavetableOscillator osc1;
        WavetableOscillator osc2;
        WavetableOscillator osc3;
        CascadedSvf lpf;
        CascadedSvf hpf;
        AdsrEnvelope ampEg;
        AdsrEnvelope modEg;
        Lfo lfo;
        Lfo lfo2;

        uint8_t note { 0 };
        uint64_t triggerId { 0 };
        bool active { false };
        float velocity { 1.0f };
        double frequency { 0.0 };
        double glideFrequency { 0.0 };
        float pan { 0.5f };
        //! Drift mode's per-voice wander. The rates are set apart at construction so that no two
        //! voices ever settle into a steady beat.
        double driftPhase { 0.0 };
        double driftRate { 0.2 };
        //! Takes the edge off the outer voices of a wide stack. Idle in the modes that do not stack.
        OnePoleFilter damping;

        void reset();
        //! @p startPhase spreads unison voices apart. Voices started at the same phase stay
        //! correlated and simply sum, which is a level jump rather than the thickening unison is
        //! for; poly needs no spread and leaves it at zero.
        void trigger(uint8_t note, double freq, float pan, float velocity, uint64_t triggerId, double startPhase = 0.0);
        void release();
    };

    std::vector<Voice> m_voices;
    size_t m_polyNextVoice { 0 };
    size_t m_dualNextPair { 0 };
    //! Pan slot the sounding mono note took, so a mono line still travels across the field.
    std::optional<size_t> m_monoPanSlot;
    uint64_t m_nextTriggerId { 1 };

    int m_wavetableIndex { 0 };

    //! Fixed so a render is reproducible: re-seeded in resetAudio(), which every render
    //! start runs, rather than carrying state over from earlier playback.
    static constexpr uint32_t RngSeed { 2002 };
    mutable std::mt19937 m_rng { RngSeed };
    mutable std::uniform_real_distribution<float> m_noiseDist { -1.0f, 1.0f };
    mutable std::uniform_real_distribution<double> m_phaseDist { 0.0, 1.0 };

    // Internal parameter storage
    float m_osc1Pos { 0.0f };
    int m_osc1Octave { 0 };
    float m_osc1Pitch { 0.5f };
    float m_osc1Level { 1.0f };

    float m_osc2Pos { 0.5f };
    int m_osc2Octave { 0 };
    float m_osc2Pitch { 0.5f };
    float m_osc2Level { 0.0f };
    bool m_osc2Sync { false };
    bool m_osc2Ring { false };

    float m_osc3Pos { 1.0f };
    int m_osc3Octave { 0 };
    float m_osc3Pitch { 0.5f };
    float m_osc3Level { 0.0f };
    bool m_osc3Sync { false };
    bool m_osc3Ring { false };

    float m_noiseLevel { 0.0f };
    //! Compensation for drawing one noise sample per clock at the oversampled rate.
    float m_noiseOversampleGain { 1.0f };

    float m_lpfCutoff { 1.0f };
    float m_lpfResonance { 0.0f };
    //! 0 for 12 dB/oct, 1 for 24, which is what these voices have always been.
    float m_lpfSlope { 1.0f };
    float m_hpfSlope { 1.0f };
    float m_hpfCutoff { 0.0f };

    float m_ampAttack { 0.01f };
    float m_ampDecay { 0.1f };
    float m_ampSustain { 1.0f };
    float m_ampRelease { 0.1f };
    float m_ampCurve { 0.0f };
    float m_ampVelocitySensitivity { 1.0f };

    float m_modAttack { 0.01f };
    float m_modDecay { 0.1f };
    float m_modSustain { 0.0f };
    float m_modInt { 0.5f };
    //! m_modInt is the knob position, this is the depth it stands for once tapered.
    double m_modDepth { 0.0 };
    ModTarget m_modTarget { ModTarget::Cutoff };
    float m_modCurve { 0.0f };

    Lfo::Waveform m_lfoWaveform { Lfo::Waveform::Triangle };
    Lfo::Mode m_lfoMode { Lfo::Mode::Normal };
    float m_lfoRate { 0.5f };
    float m_lfoInt { 0.5f };
    double m_lfoDepth { 0.0 };
    LfoTarget m_lfoTarget { LfoTarget::Pitch };
    float m_lfoDelay { 0.0f };
    float m_lfoFade { 0.0f };

    Lfo::Waveform m_lfo2Waveform { Lfo::Waveform::Triangle };
    Lfo::Mode m_lfo2Mode { Lfo::Mode::Normal };
    float m_lfo2Rate { 0.5f };
    float m_lfo2Int { 0.5f };
    double m_lfo2Depth { 0.0 };
    LfoTarget m_lfo2Target { LfoTarget::Pitch };
    float m_lfo2Delay { 0.0f };
    float m_lfo2Fade { 0.0f };
    int m_lfoRateDivider { 1 };
    int m_lfo2RateDivider { 1 };
    bool m_lfoFreeRun { false };
    bool m_lfo2FreeRun { false };
    //! Device-wide LFO 1 and 2. What the voices read in Free Run; otherwise restarted by every note,
    //! like the newest voice's own, and only shown on the phase LEDs.
    Lfo m_globalLfo;
    Lfo m_globalLfo2;
    //! This block's values of the device-wide LFOs, one per frame.
    std::vector<double> m_globalLfoBlock;
    std::vector<double> m_globalLfo2Block;

    VoiceMode m_voiceMode { VoiceMode::Poly };
    float m_voiceDepth { 0.1f };
    float m_phaseRandomness { 1.0f };
    float m_panSpread { 0.5f };
    float m_portamento { 0.0f };
    float m_bpm { 120.0f };

    uint16_t m_pitchBend { 8192 };
    int m_pitchBendRange { 2 };

    double m_osc1BasePitchRatio { 1.0 };
    double m_osc2BasePitchRatio { 1.0 };
    double m_osc3BasePitchRatio { 1.0 };

    void applyPreset(const std::map<std::string, float> & values);
    void handleNoteOn(uint8_t note, uint8_t velocity);
    //! The phase a voice that starts from silence is given. @p stackIndex is the voice's place among
    //! the voices playing its note: 0 or 1 in a Dual pair, whichever pair that is, so that every
    //! note starts alike.
    double startPhase(size_t stackIndex) const;
    void handleNoteOff(uint8_t note);
    double midiNoteToFreq(uint8_t note) const;
    void syncParameters() override;

    struct ModulationValues
    {
        double ampEnvelope { 0.0 };
        double modEnvelope { 0.0 };
        double lfoValue { 0.0 };
        double lfo2Value { 0.0 };
        double cutoffMod { 0.0 };
        double osc1PosMod { 0.0 };
        double osc2PosMod { 0.0 };
        double osc3PosMod { 0.0 };
        double resonanceMod { 0.0 };
        double panMod { 0.0 };
        double volumeMod { 0.0 };
    };

    ModulationValues calculateModulation(Voice & voice, uint32_t frame) const;
    void configureLfo1(Lfo & lfo) const;
    void configureLfo2(Lfo & lfo) const;
    //! Steps the device-wide LFOs through the block and publishes them to the phase LEDs.
    void renderGlobalLfos(const AudioContext & context);
    void publishLfoLeds();
    float generateVoiceSample(Voice & voice, const ModulationValues & mods, double oversampledRate, double pbRatio);

    void prepareForProcessing(AudioContext & context);
    void updateVoiceParameters(Voice & voice, uint32_t oversampledRate, size_t index);
    //! Voices the current voice mode spends on a single note. Poly and mono play one, dual pairs
    //! them up, and the stacked modes take the lot.
    int voicesPerNote() const;
    //! Detune of the stack's voice @p index, in semitones. Zero for the modes that do not stack.
    double voiceDetuneSemitones(size_t index) const;
    //! Level weighting the current voice mode gives this voice. Only Supersaw uses anything but
    //! unity: its centre saw and its side saws follow different curves as the detune opens up.
    float voiceLevel(size_t index) const;
    //! Gain that keeps one note at the same loudness whatever the voice mode.
    float voiceStackNormalization() const;
    //! Pan for the voice occupying @p slot, spread out from the centre by the pan spread knob.
    float voiceSpreadPan(size_t slot) const;
    //! Corner for the voice's damping filter, or 0 when the mode damps nothing.
    double voiceDampingHz(size_t index) const;

    void handleMonoNoteOn(uint8_t note, double frequency, float velocity);
    //! Silences the voices past the end of the current stack, which a mode change can leave ringing.
    void releaseVoicesAbove(size_t count);

    void renderVoice(Voice & voice, AudioContext & context, uint8_t oversampleFactor, uint32_t oversampledRate, double portamentoCoeff, double pbRatio, size_t index);

    std::string m_name;

    std::vector<float> m_oversampledBuffer;
    Decimator m_downsamplerL;
    Decimator m_downsamplerR;
};

} // namespace noteahead

#endif // WAVETABLE_SYNTH_DEVICE_HPP
