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

#ifndef SSM2040_FILTER_HPP
#define SSM2040_FILTER_HPP

#include "dsp_component.hpp"

#include <array>

namespace noteahead {

//! Four-pole (24 dB/oct) resonant low-pass OTA cascade filter modelled after the SSM2040 IC.
//!
//! Uses ZDF/TPT one-pole stages with soft tanh saturation between every stage, producing the
//! warmer low-mid body, harmonic bloom on hot signals, and rounder resonance peak characteristic
//! of discrete OTA differential pairs.
class Ssm2040Filter : public DspComponent
{
public:
    //! \param frequency Corner frequency in Hz.
    void setCutoff(double frequency);
    //! \param resonance 0 for none, about 0.88 for the edge of self-oscillation, 1 for steady sine.
    void setResonance(double resonance);

    double cutoff() const;
    double process(double input);
    void reset();

    static constexpr double MaxFeedback { 4.18 };
    static constexpr double BassCompensation { 0.55 };
    static constexpr double StageDrive { 0.85 };

private:
    double m_cutoff { 1000.0 };
    double m_feedback { 0.0 };
    double m_lastCutoff { -1.0 };
    double m_lastSampleRate { -1.0 };
    double m_g { 0.0 };
    double m_stageGain { 0.0 };
    std::array<double, 4> m_state {};
};

} // namespace noteahead

#endif // SSM2040_FILTER_HPP
