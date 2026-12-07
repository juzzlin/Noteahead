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

#ifndef KICK_EDM_LAYER_HPP
#define KICK_EDM_LAYER_HPP

#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/drum/drum_amp_envelope.hpp"
#include "../../../domain/dsp/svf_filter.hpp"

#include <array>
#include <cstdint>

namespace noteahead {

//! One layer of Kick Synth EDM: a pitched body, a beater knock and an attack click, side by side,
//! then drive and filters.
//!
//! - Body: an oscillator from sine towards square, swept down from Pitch Depth above Tune over
//!   Pitch Time, under an attack-hold-decay envelope.
//! - Beater: two damped modes in the low mids, the knock of a beater on a head. Their decay is
//!   independent of the body's, so a short knock rides on a long tail.
//! - Click: a short tick and a band-passed noise burst at the same tone, the attack transient.
//!
//! One voice, as a drum machine's kick has: a new hit takes over at once and the old one is faded
//! out under it over RetriggerFadeSeconds, so a fast roll neither clicks nor piles up.
class KickEdmLayer
{
public:
    //! What the layer plays, in the units the knobs read out in
    struct Settings
    {
        bool enabled { true };
        bool bodyEnabled { true };
        bool beaterEnabled { true };
        bool clickEnabled { true };

        double tuneHz { 50.0 };
        //! 0 a sine, 1 almost a square
        double shape { 0.0 };
        double startPhaseDegrees { 0.0 };
        double pitchDepthSemitones { 24.0 };
        double pitchTimeSeconds { 0.08 };
        //! How the sweep bends: 0 straight, 1 most of the drop in its first moments
        double pitchCurve { 0.6 };
        double bodyLevel { 1.0 };

        double attackSeconds { 0.0 };
        double holdSeconds { 0.02 };
        double decaySeconds { 0.45 };
        double decayCurve { 0.5 };

        double beaterLevel { 0.0 };
        double beaterTuneHz { 300.0 };
        double beaterDecaySeconds { 0.04 };
        //! 0 one mode, 1 a second mode two octaves above the first
        double beaterSpread { 0.3 };
        double beaterDropSemitones { 0.0 };

        double clickLevel { 0.0 };
        //! 0 a tick, 1 a noise burst
        double clickNoise { 0.3 };
        double clickToneHz { 4000.0 };
        double clickLengthSeconds { 0.006 };

        double drive { 0.0 };
        //! The CascadedSvf positions, 0..1 over 20 Hz..20 kHz
        double lpfCutoff { 1.0 };
        double hpfCutoff { 0.0 };
        double level { 1.0 };
        double offsetSeconds { 0.0 };
        bool polarityInverted { false };
    };

    static constexpr double RetriggerFadeSeconds { 0.004 };
    static constexpr double MaxOffsetSeconds { 0.05 };

    KickEdmLayer();

    void setSampleRate(double sampleRate);
    //! Takes effect on the hit that is sounding as well, so that an LFO can move it
    void setSettings(const Settings & settings);
    const Settings & settings() const;

    //! @param velocity 0..1, the level of the whole hit
    //! @param transposeSemitones Moves the body, not the beater or the click: a note plays the kick's
    //!        pitch, and the knock and the click stay the same sound on every note
    void trigger(double velocity, double transposeSemitones);
    double nextSample();
    bool isActive() const;
    void reset();

    //! How long the body envelope takes from the hit to silence, in seconds
    double envelopeSeconds() const;

private:
    struct Voice
    {
        bool active { false };
        //! Samples still to wait for the layer's Offset
        uint32_t pendingSamples { 0 };
        double velocity { 1.0 };
        double transposeRatio { 1.0 };

        double bodyPhase { 0.0 };
        double pitchProgress { 0.0 };
        DrumAmpEnvelope envelope {};

        std::array<double, 2> beaterPhases {};
        double beaterAmplitude { 0.0 };
        double beaterGlide { 0.0 };

        double tickPhase { 0.0 };
        double tickAmplitude { 0.0 };
        double tickSweep { 0.0 };
        double clickAmplitude { 0.0 };
        SvfFilter noiseBandPass {};
        SvfFilter noiseHighPass {};
        uint32_t noiseState { 0x9E3779B9u };

        //! 1 while the voice plays, falling to 0 once a new hit has taken over
        double fade { 1.0 };
        bool fadingOut { false };
    };

    void startVoice(Voice & voice);
    double renderVoice(Voice & voice);
    void updateCoefficients();
    void configureEnvelope(DrumAmpEnvelope & envelope) const;

    Settings m_settings {};
    double m_sampleRate { 44100.0 };

    std::array<Voice, 2> m_voices {};
    size_t m_currentVoice { 0 };

    CascadedSvf m_lpf {};
    CascadedSvf m_hpf {};

    // Per-sample steps worked out from the settings
    double m_pitchStep { 0.0 };
    double m_pitchCurvature { 0.0 };
    double m_shapeGain { 1.0 };
    double m_shapeNormalisation { 1.0 };
    double m_beaterDecayPerSample { 0.0 };
    double m_beaterGlidePerSample { 0.0 };
    double m_beaterRatio { 1.0 };
    double m_beaterSecondLevel { 0.0 };
    double m_tickDecayPerSample { 0.0 };
    double m_tickSweepDecayPerSample { 0.0 };
    double m_tickStartHz { 0.0 };
    double m_tickEndHz { 0.0 };
    double m_tickNormalisation { 1.0 };
    double m_clickDecayPerSample { 0.0 };
    double m_noiseGain { 1.0 };
    double m_driveGain { 1.0 };
    double m_driveNormalisation { 1.0 };
    double m_fadeStep { 0.0 };
    uint32_t m_filterTailSamples { 0 };

    // Cached parameters so LFO modulation only updates what actually moved
    double m_lastSampleRate { -1.0 };
    double m_lastPitchTimeSeconds { -1.0 };
    double m_lastPitchCurve { -1.0 };
    double m_lastShape { -1.0 };
    double m_lastBeaterDecaySeconds { -1.0 };
    double m_lastBeaterSpread { -1.0 };
    double m_lastClickLengthSeconds { -1.0 };
    double m_lastClickToneHz { -1.0 };
    double m_lastDrive { -1.0 };
    double m_lastAttackSeconds { -1.0 };
    double m_lastHoldSeconds { -1.0 };
    double m_lastDecaySeconds { -1.0 };
    double m_lastDecayCurve { -1.0 };
};

} // namespace noteahead

#endif // KICK_EDM_LAYER_HPP
