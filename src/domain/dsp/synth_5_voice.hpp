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

#ifndef SYNTH_5_VOICE_HPP
#define SYNTH_5_VOICE_HPP

#include "adsr_envelope.hpp"
#include "analog_drift.hpp"
#include "cem3320_filter.hpp"
#include "noise_source.hpp"
#include "ssm2040_filter.hpp"
#include "upsampler.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace noteahead {

//! A single voice of Synth 5 (after the Prophet-5): two oscillators with additive waveforms and
//! Osc A -> Osc B hard sync, white noise, per-voice audio-rate Poly-Mod, switchable Rev 3
//! (CEM3320) / Rev 2 (SSM2040) four-pole low-pass filter, dual exponential ADSRs, and per-voice
//! deterministic Vintage variance.
class Synth5Voice
{
public:
    enum class FilterRevision
    {
        Rev3,
        Rev2
    };

    struct EnvelopeSettings
    {
        double attack { 0.0 };
        double decay { 0.35 };
        double sustain { 0.5 };
        double release { 0.15 };
    };

    struct Settings
    {
        // Osc A
        double oscACoarseSemitones { 0.0 };
        bool oscASaw { true };
        bool oscAPulse { false };
        double oscAPulseWidth { 0.5 };
        bool oscASync { false };

        // Osc B
        double oscBCoarseSemitones { 0.0 };
        double oscBFineSemitones { 0.0 };
        bool oscBSaw { false };
        bool oscBTriangle { false };
        bool oscBPulse { false };
        double oscBPulseWidth { 0.5 };
        bool oscBLowFreq { false };
        bool oscBKeyboardControl { true };

        // Mixer
        double oscALevel { 1.0 };
        double oscBLevel { 0.0 };
        double noiseLevel { 0.0 };

        // Poly-Mod (bipolar source amounts -1..1)
        double polyModFilterEnv { 0.0 };
        double polyModOscB { 0.0 };
        bool polyModFreqA { false };
        bool polyModPwA { false };
        bool polyModFilter { false };

        // Filter
        FilterRevision filterRevision { FilterRevision::Rev3 };
        double cutoff { 0.65 };
        double resonance { 0.0 };
        double envAmount { 0.3 };
        double keyTrack { 0.5 };

        // Envelopes
        EnvelopeSettings filterEnv;
        EnvelopeSettings ampEnv { .attack = 0.0, .decay = 0.3, .sustain = 1.0, .release = 0.15 };

        // Global / modulation
        double glide { 0.0 };
        double vintage { 0.25 };
        double pitchBendSemitones { 0.0 };
        double wheelModDepth { 0.0 };
        double wheelModMix { 0.0 }; //!< 0 = LFO, 1 = Noise
        bool wheelModFreqA { false };
        bool wheelModFreqB { false };
        bool wheelModPwA { false };
        bool wheelModPwB { false };
        bool wheelModFilter { false };
    };

    struct SharedModulation
    {
        double lfoValue { 0.0 };
        double noiseValue { 0.0 };
    };

    explicit Synth5Voice(size_t voiceIndex = 0);

    void setSampleRate(double sampleRate);
    double sampleRate() const;

    void setOversampleFactor(uint8_t factor);
    uint8_t oversampleFactor() const;

    void setSettings(const Settings & settings);
    const Settings & settings() const;

    void trigger(uint8_t note, double targetFrequencyHz, double velocity, double startNote, bool retriggerEnvelopes);
    void release();
    void reset();
    void setPhases(double phaseA, double phaseB);

    double process(const SharedModulation & sharedMod);

    bool isActive() const;
    bool isGated() const;
    uint8_t note() const;
    double currentNote() const;
    double detuneCents() const;
    void setDetuneCents(double cents);
    double panPosition() const;
    void setPanPosition(double pan);
    uint64_t startedAt() const;
    void setStartedAt(uint64_t order);

    static double cutoffHz(double knob);
    static double attackSeconds(double knob);
    static double decayReleaseSeconds(double knob);
    static double glideSeconds(double knob);
    static std::vector<float> oscillatorPreview(const Settings & settings, size_t oscillatorIndex, size_t points);

    static constexpr double LowestCutoffHz { 20.0 };
    static constexpr double HighestCutoffHz { 20000.0 };

private:
    void applyEnvelopes();
    void applyFilters();

    size_t m_voiceIndex { 0 };
    double m_sampleRate { 48000.0 };
    uint8_t m_oversampleFactor { 1 };
    Settings m_settings {};
    FilterRevision m_lastFilterRevision { FilterRevision::Rev3 };

    uint8_t m_note { 60 };
    double m_targetNote { 60.0 };
    double m_currentNote { 60.0 };
    double m_detuneCents { 0.0 };
    double m_panPosition { 0.0 };
    double m_velocity { 1.0 };
    uint64_t m_startedAt { 0 };
    bool m_gated { false };
    bool m_active { false };

    double m_phaseA { 0.0 };
    double m_phaseB { 0.0 };
    double m_oscBOut { 0.0 };

    double m_glideCoefficient { 1.0 };
    double m_baseCutoffHz { 2000.0 };

    AdsrEnvelope m_filterEnv;
    AdsrEnvelope m_ampEnv;
    Cem3320Filter m_cem3320;
    Ssm2040Filter m_ssm2040;
    NoiseSource m_noise;
    AnalogDrift m_driftA;
    AnalogDrift m_driftB;
    Upsampler m_noiseUpsampler { HalfBandStage::Outer };
    Decimator m_decimator;
};

} // namespace noteahead

#endif // SYNTH_5_VOICE_HPP
