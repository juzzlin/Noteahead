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

#ifndef STEREO_PERCUSSION_HIT_HPP
#define STEREO_PERCUSSION_HIT_HPP

#include "../../../domain/dsp/svf_filter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace noteahead {

//! One small percussive hit, rendered in stereo. A hit is narrow on its own: it sits where its pan
//! puts it, and its two sides differ only by Decorrelation, through noise of their own and
//! resonators detuned apart. Width comes from many hits landing in different places, which keeps
//! the sum mono-compatible where a delay between the sides would comb.
class StereoPercussionHit
{
public:
    //! Saved by ordinal: append only.
    enum class Engine
    {
        //! A click, ringing into a single resonance as Color goes up
        Tick,
        //! Smooth micro-granular shell-filtered noise, from fine sand to maraca beads
        Shaker,
        //! Three modes of a struck block: claves at low Color, a hollow wood block at high
        Wood,
        //! Six modes, from harmonic to bell-like as Color goes up
        Metal,
        //! A sine that falls onto its pitch, from as far as two octaves above it with Color
        Blip,
        //! Noise rustling in grains: denser and rougher as Color goes up
        Foley,
        //! Coupled rim/shell resonators + crack: dry sidestick at low Color, snappy rim at high
        Rim,
        //! Band-passed bursts and snap mode: finger snap at low Color, multi-tap micro-clap at high
        Clap,
        //! High inharmonic jingle modes excited by envelope-scaled rattle impulses
        Tambourine,
        //! Circular membrane Bessel modes with tension-drop pitch chirp and hand-slap transient
        Membrane,
        //! Two-operator phase modulation with decaying modulation index
        Fm,
        //! Ridge impulses across hollow wood-body resonators and friction band-pass
        Scrape,
        Count
    };

    struct EngineSpec
    {
        Engine engine { Engine::Tick };
        //! Untranslated name in the "noteahead::StereoPercussionsDialogModel" context
        const char * name { nullptr };
        //! Untranslated Color knob tooltip in the "StereoPercussions" context
        const char * colorToolTip { nullptr };
        //! Calibrates the engine's default hit mean peak near -10 dBFS
        double gain { 1.0 };
    };

    static const std::array<EngineSpec, static_cast<size_t>(Engine::Count)> & engineSpecs();
    static const EngineSpec & engineSpec(Engine engine);

    struct Settings
    {
        Engine engine = Engine::Tick;
        double frequencyHz = 2000.0;
        //! To -60 dB
        double decaySeconds = 0.08;
        double attackSeconds = 0.0;
        //! 0..1, what it does depends on the engine
        double color = 0.5;
        //! Linear gain
        double level = 1.0;
        //! 0 is hard left, 1 hard right
        double pan = 0.5;
        //! 0..1: how much the two sides differ
        double decorrelation = 0.0;
        //! How long the hit waits before it sounds
        double startDelaySeconds = 0.0;
        uint32_t seed = 1;
    };

    static constexpr size_t MaxModes = 6;

    void start(const Settings & settings, double sampleRate);
    //! Adds the hit's next frame to @p left and @p right
    void process(double & left, double & right);
    void reset();

    bool isActive() const;
    //! How loud the hit still is, 0..1: what a stolen voice is chosen by
    double loudness() const;

private:
    struct Resonator
    {
        double b1 = 0.0;
        double b2 = 0.0;
        double y1 = 0.0;
        double y2 = 0.0;
        double gain = 0.0;

        void set(double frequencyHz, double t60Seconds, double gain, double sampleRate);
        double process(double input);
    };

    struct Side
    {
        std::array<Resonator, MaxModes> modes {};
        SvfFilter bandPass {};
        SvfFilter shakerHighPass {};
        SvfFilter shakerUpperBandPass {};
        double gate = 0.0;
        double gateTarget = 0.0;
        uint32_t grainCountdown = 0;
        double shakerBeadRaw { 0.0 };
        double shakerBeadSmooth { 0.0 };
        double detune = 1.0;
        double phase = 0.0;
        double modPhase = 0.0;
    };

    struct FrameInput
    {
        double sharedNoise { 0.0 };
        double sharedBead { 0.0 };
        double sharedShakerBead { 0.0 };
        double excitation { 0.0 };
        double sharedGate { 0.0 };
        double sharedRidge { 0.0 };
    };

    double noise();
    //! One side's share of @p shared and @p own, as far apart as Decorrelation says
    double mix(double shared, double own) const;
    double sideNoise(double shared);
    //! Next rattle bead at @p rateHz: mostly silence, now and then a power-normalized impulse
    double nextBead(double rateHz);
    void setUpModes(const double * ratios, const double * gains, size_t count, double decayExponent, double baseDecaySeconds);
    void startClap();
    void startShaker();
    void updateFoleyGrains();
    void updateShakerBeads();
    void updateClapTaps();
    double renderShaker(Side & side, const FrameInput & frame);
    double renderRim(Side & side, const FrameInput & frame);
    double renderClap(Side & side, const FrameInput & frame);
    double renderTambourine(Side & side, const FrameInput & frame);
    double renderMembrane(Side & side, const FrameInput & frame);
    double renderFm(Side & side) const;
    double renderScrape(Side & side, const FrameInput & frame);
    double renderSide(Side & side, const FrameInput & frame);

    Settings m_settings {};
    double m_sampleRate = 44100.0;
    std::array<Side, 2> m_sides {};
    size_t m_modeCount = 0;

    uint32_t m_random = 1;
    uint32_t m_delay = 0;
    uint64_t m_age = 0;
    uint32_t m_attackFrames = 0;
    double m_amplitude = 0.0;
    double m_decayCoefficient = 0.0;
    double m_burst = 0.0;
    double m_burstCoefficient = 0.0;
    double m_chirp = 0.0;
    double m_chirpCoefficient = 0.0;
    double m_modEnv = 0.0;
    double m_modEnvCoefficient = 0.0;
    double m_gainLeft = 0.0;
    double m_gainRight = 0.0;
    double m_engineGain = 1.0;
    double m_noiseCompensation = 1.0;
    uint32_t m_grainCountdown = 0;
    double m_sharedGate = 0.0;
    double m_sharedGateTarget = 0.0;
    double m_gateCoefficient = 0.0;
    double m_gateNormalization = 1.0;
    std::array<uint32_t, 4> m_clapTapFrames {};
    size_t m_clapTapCount = 0;
    size_t m_clapNextTap = 0;
    double m_clapBurst = 0.0;
    double m_clapBurstCoefficient = 0.0;
    double m_clapTail = 0.0;
    uint32_t m_ridgeCountdown = 0;
    uint32_t m_shakerRiseFrames { 0 };
    double m_shakerBeadProbability { 0.0 };
    double m_shakerBeadDecay { 0.0 };
    double m_shakerBeadSmoothCoeff { 0.0 };
    double m_shakerBeadInvMean { 1.0 };
    double m_shakerBeadDepth { 0.0 };
    double m_shakerSharedBeadRaw { 0.0 };
    double m_shakerSharedBeadSmooth { 0.0 };
    bool m_shakerHasUpperBand { false };
    bool m_active = false;
};

} // namespace noteahead

#endif // STEREO_PERCUSSION_HIT_HPP
