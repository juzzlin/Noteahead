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

#ifndef SPACE_MODULATOR_HPP
#define SPACE_MODULATOR_HPP

#include "delay_line.hpp"
#include "dsp_component.hpp"

#include <array>
#include <cstddef>

namespace noteahead {

//! Stereo spectral motion processor for trance/space sound design: Off, Phaser, Flanger, Comb, and
//! Bode-style quadrature SSB FreqShift.
class SpaceModulator : public DspComponent
{
public:
    //! Append only: persisted as ordinal in project files.
    enum class Mode
    {
        Off = 0,
        Phaser,
        Flanger,
        Comb,
        FreqShift
    };
    static constexpr int ModeCount { 5 };

    SpaceModulator();

    void setSampleRate(double sampleRate) override;

    void setMode(Mode mode);
    Mode mode() const;

    //! 0..1 mapped appropriately per mode (LFO Hz for Phaser/Flanger, pitch Hz for Comb, shift Hz for FreqShift).
    void setRate(double rate);
    //! 0..1 sweep/spread depth.
    void setDepth(double depth);
    //! -1..+1 bipolar feedback.
    void setFeedback(double feedback);
    //! 0..1 wet/dry mix.
    void setMix(double mix);

    void processSample(double & left, double & right);
    bool isSettled() const;
    void reset();

private:
    static constexpr int PhaserStages { 6 };
    static constexpr int HilbertSections { 4 };
    static constexpr size_t SettledQuietFrames { 256 };

    struct PhaserChannel
    {
        std::array<double, PhaserStages> x1 {};
        std::array<double, PhaserStages> y1 {};
        double feedbackState { 0.0 };

        double process(double input, double apCoeff, double fb);
        void reset();
    };

    struct HilbertPair
    {
        std::array<double, HilbertSections> aX1 {};
        std::array<double, HilbertSections> aX2 {};
        std::array<double, HilbertSections> aY1 {};
        std::array<double, HilbertSections> aY2 {};
        std::array<double, HilbertSections> bX1 {};
        std::array<double, HilbertSections> bX2 {};
        std::array<double, HilbertSections> bY1 {};
        std::array<double, HilbertSections> bY2 {};
        double branch1DelayX1 { 0.0 };
        double feedbackState { 0.0 };

        void process(double input, double & outI, double & outQ);
        void reset();
    };

    void allocateDelays();

    Mode m_mode { Mode::Off };
    double m_rate { 0.35 };
    double m_depth { 0.65 };
    double m_feedback { 0.45 };
    double m_mix { 0.5 };

    double m_lfoPhase { 0.0 };
    double m_shiftPhase { 0.0 };
    double m_flangerFbL { 0.0 };
    double m_flangerFbR { 0.0 };
    double m_combFbL { 0.0 };
    double m_combFbR { 0.0 };
    double m_combLpL { 0.0 };
    double m_combLpR { 0.0 };

    PhaserChannel m_phaserL;
    PhaserChannel m_phaserR;
    DelayLine m_flangerL;
    DelayLine m_flangerR;
    DelayLine m_combL;
    DelayLine m_combR;
    HilbertPair m_hilbertL;
    HilbertPair m_hilbertR;

    double m_allocatedSampleRate { 0.0 };
    size_t m_quietFrames { SettledQuietFrames };
};

} // namespace noteahead

#endif // SPACE_MODULATOR_HPP
