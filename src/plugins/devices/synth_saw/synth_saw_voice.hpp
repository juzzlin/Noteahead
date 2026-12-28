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

#ifndef SYNTH_SAW_VOICE_HPP
#define SYNTH_SAW_VOICE_HPP

#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/analog_drift.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "../../../domain/dsp/poly_blep_oscillator.hpp"
#include "../../../domain/dsp/sallen_key_filter.hpp"
#include "../../../domain/dsp/saturating_svf.hpp"
#include "../../../domain/dsp/transistor_ladder_filter.hpp"
#include "synth_saw_oscillator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>

namespace noteahead {

//! One polyphonic voice of Synth Saw: up to 8 stereo unison saw layers + -1 oct sub oscillator,
//! stereo non-linear per-voice filter (Ladder, MS Sallen-Key, or SVF), curved Amp & Filter ADSRs,
//! and 2 internal modulation slots.
class SynthSawVoice
{
public:
    static constexpr size_t MaxUnison { 8 };
    static constexpr size_t ModSlotCount { 2 };
    static constexpr double LowestCutoffHz { 20.0 };
    static constexpr double HighestCutoffHz { 20000.0 };
    static constexpr double MinAttackMs { 0.8 };
    static constexpr double MaxAttackMs { 5000.0 };
    static constexpr double MinDecayReleaseMs { 5.0 };
    static constexpr double MaxDecayReleaseMs { 12000.0 };
    static constexpr double MinModEnvDecayMs { 5.0 };
    static constexpr double MaxModEnvDecayMs { 3600.0 };

    enum class FilterModel
    {
        Ladder = 0,
        Ms = 1,
        Svf = 2
    };

    enum class SubWaveform
    {
        Sine = 0,
        Triangle = 1,
        Saw = 2
    };

    enum class PhaseMode
    {
        Free = 0,
        Retrigger = 1
    };

    enum class ModSource
    {
        LfoFree = 0,
        LfoSync = 1,
        Envelope = 2,
        LfoOneShot = 3
    };

    enum class ModDest
    {
        Off = 0,
        Cutoff = 1,
        Resonance = 2,
        ModelMorph = 3,
        Curve = 4,
        Character = 5,
        OddEven = 6,
        Pitch = 7,
        UnisonDetune = 8,
        UnisonWidth = 9,
        Amp = 10
    };

    struct ModSlotSettings
    {
        ModSource source { ModSource::LfoFree };
        Lfo::Waveform lfoWaveform { Lfo::Waveform::Triangle };
        double rate { 0.5 };
        ModDest dest { ModDest::Off };
        double amount { 0.0 }; // -1..+1
        double delay { 0.0 }; // 0..1
        double fade { 0.0 }; // 0..1
    };

    struct Settings
    {
        double modelMorph { 0.0 }; // 0..3
        double character { 0.0 }; // 0..1
        double spectralTilt { 0.5 }; // 0..1
        double harmonicLimit { 1.0 }; // 0..1
        double curve { 0.5 }; // 0..1
        double oddEven { 0.5 }; // 0..1
        double subLevel { 0.0 }; // 0..1
        SubWaveform subWaveform { SubWaveform::Sine };
        PhaseMode phaseMode { PhaseMode::Retrigger };
        double phaseRandom { 0.35 }; // 0..1

        int unisonVoices { 4 }; // 1..8
        double unisonDetune { 0.25 };
        double unisonWidth { 0.75 };
        double unisonBlend { 0.85 };
        double analogDrift { 0.15 };

        FilterModel filterModel { FilterModel::Ladder };
        double cutoff { 0.75 }; // 0..1 exponential
        double resonance { 0.15 }; // 0..1
        double filterDrive { 0.1 }; // 0..1
        double filterWidth { 0.0 }; // 0..1
        double keyTracking { 0.5 }; // 0..1
        double filterEnvAmount { 0.35 }; // -1..+1
        double velocityToFilter { 0.25 }; // 0..1

        double ampAttack { 0.0 };
        double ampDecay { 0.35 };
        double ampSustain { 0.85 };
        double ampRelease { 0.25 };
        double ampCurve { 0.5 };

        double filterAttack { 0.0 };
        double filterDecay { 0.35 };
        double filterSustain { 0.3 };
        double filterRelease { 0.25 };
        double filterCurve { 0.55 };

        std::array<ModSlotSettings, ModSlotCount> modSlots {};

        double tuneSemitones { 0.0 }; // -2..+2
        int octave { 0 }; // -2..+2
        double glide { 0.0 }; // 0..1
        double pitchBendSemitones { 0.0 };
        double velocitySensitivity { 0.5 };
        double bpm { 120.0 };
    };

    void initialize(size_t voiceIndex);
    void setSampleRate(double sampleRate);
    void setSettings(const Settings & settings);

    void trigger(uint8_t note, double velocity, uint64_t age, double startNote);
    void glideToNote(uint8_t note, double velocity, uint64_t age);
    void release();
    void reset();

    void process(const SynthSawTableBank & tables, double & outL, double & outR);

    bool isActive() const;
    bool isReleased() const;
    uint8_t note() const;
    uint64_t age() const;
    double currentNote() const;

private:
    void applyEnvelopeParameters();
    void applyModSlotParameters();
    double applySelectedFilter(double input, double cutoffHz, bool rightChannel);

    size_t m_voiceIndex { 0 };
    double m_sampleRate { 48000.0 };
    Settings m_settings {};

    bool m_active { false };
    bool m_released { false };
    uint8_t m_note { 60 };
    uint64_t m_age { 0 };
    double m_velocity { 1.0 };
    double m_currentNote { 60.0 };
    double m_targetNote { 60.0 };

    std::array<double, MaxUnison> m_phases {};
    PolyBlepOscillator m_subOsc {};
    std::array<AnalogDrift, MaxUnison> m_drifts {};
    std::mt19937 m_rng {};

    TransistorLadderFilter m_ladderL {};
    TransistorLadderFilter m_ladderR {};
    SallenKeyFilter m_msL {};
    SallenKeyFilter m_msR {};
    SaturatingSvf m_svfL {};
    SaturatingSvf m_svfR {};

    AdsrEnvelope m_ampEnv {};
    AdsrEnvelope m_filterEnv {};
    std::array<Lfo, ModSlotCount> m_modLfos {};
    std::array<AdsrEnvelope, ModSlotCount> m_modEnvs {};
};

} // namespace noteahead

#endif // SYNTH_SAW_VOICE_HPP
