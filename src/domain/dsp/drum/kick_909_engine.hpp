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

#ifndef KICK_909_ENGINE_HPP
#define KICK_909_ENGINE_HPP

#include "drum_engine.hpp"

#include <cstdint>
#include <optional>

namespace noteahead {

//! The TR-909 bass drum, modelled on recordings of an RD-9 with Tune, Attack, Decay, Pitch Depth
//! and Pitch each at 0, 2, 5, 8 and 10, the others at noon.
//!
//! A rounded triangle swept down from over three hundred hertz to its pitch, after a click: a small
//! hump at the trigger and a sharp spike down 2 ms in, where the oscillator comes in, both deeper
//! with Attack, and a burst of noise rides on the first few tens of milliseconds.
//! What the recordings showed:
//! - Tune is the length of the sweep, not its depth: every setting settles at the same 83 Hz,
//!   and starts from about 330 to 347 Hz.
//! - Decay changes the shape of the fall as well as its length: short settings fall away faster
//!   than an exponential towards their end. In Enhanced mode (the default) Decay uses the RD-9's
//!   extended range (0.23 to 1.74 s); Authentic mode switches Decay to the vintage TR-909 curve
//!   (0.10 to 0.44 s).
//! - Pitch multiplies the whole sweep, and Pitch Depth is where the sweep ends, down to 0 Hz.
//! - The waveform is the same in every recording once settled: a rounded triangle, its third
//!   harmonic 29 dB down. The oscillator plays it from a table of its first twelve harmonics.
class Kick909Engine : public DrumEngine
{
public:
    Kick909Engine();
    ~Kick909Engine() override = default;

    void trigger(float velocity) override;
    float nextSample() override;
    bool isActive() const override;
    void reset() override;
    void stop() override;

    void setTune(float tune);
    void setAttack(float attack);
    void setDecay(float decay);
    void setEnhancedDecay(bool enhanced);
    bool enhancedDecay() const;
    //! The RD-9's Pitch: the whole sweep, start and end, from 0.24 times at 0 to 2.46 at 10
    void setPitch(float pitch);
    //! The RD-9's Pitch Depth: where the sweep ends, from 0 Hz at 0 to twice noon's at 10, the
    //! sweep itself staying about the same size
    void setPitchDepth(float depth);
    //! Moves the whole sweep by a factor on top of Pitch, for a note to play the drum at
    void setNoteRatio(double ratio);
    void setDrive(float drive);

    //! Where every Tune setting settles with Pitch and Pitch Depth at noon, as on an RD-9
    static constexpr double DefaultPitchHz { 83.0 };

    //! Where the sweep ends with @p pitch and @p pitchDepth, in Hz, for a note ratio of 1
    static double settledHz(float pitch, float pitchDepth);
    //! The Pitch that ends the sweep at @p hz with @p pitchDepth, or nullopt when no Pitch reaches it
    static std::optional<float> pitchForHz(double hz, float pitchDepth);

    //! The amplitude contour on its own, for the waveform preview: 1 at the start of the body.
    double bodyEnvelope(double seconds) const;
    //! How long the drum sounds, until it is 80 dB down
    double lengthSeconds() const;

private:
    //! A two-pole band-pass, its peak at unity gain
    struct BandPass
    {
        void set(double hz, double q, double sampleRate);
        double process(double input);
        void reset();

        double b0 { 0.0 };
        double a1 { 0.0 };
        double a2 { 0.0 };
        double x1 { 0.0 };
        double x2 { 0.0 };
        double y1 { 0.0 };
        double y2 { 0.0 };
    };

    void updateShape();
    double nextNoise();

    float m_tune { 0.5f };
    float m_attack { 0.5f };
    //! Attack along the RD-9's curve: how much of its full click it adds
    double m_attackAmount { 0.247 };
    float m_decay { 0.5f };
    bool m_enhancedDecay { true };
    float m_pitch { 0.5f };
    float m_pitchDepth { 0.5f };
    double m_noteRatio { 1.0 };
    double m_pitchScale { 1.0 };
    double m_endRatio { 1.0 };
    double m_sweepRatio { 1.0 };
    float m_drive { 0.0f };

    // What the knobs stand for, worked out when one is turned
    double m_startHz { 0.0 };
    double m_sweepSeconds { 0.0 };
    double m_sweepCurve { 1.0 };
    double m_decaySeconds { 0.0 };
    double m_decayCurve { 1.0 };
    double m_driveGain { 1.0 };
    double m_driveNormalization { 1.0 };

    // The hit under way
    bool m_active { false };
    double m_time { 0.0 };
    double m_phase { 0.0 };
    double m_velocity { 1.0 };
    BandPass m_noise {};
    uint32_t m_noiseSeed { 0 };
    //! Fades a hit cut short by stop() out instead of leaving a step
    double m_choke { 1.0 };
    bool m_choking { false };
};

} // namespace noteahead

#endif // KICK_909_ENGINE_HPP
