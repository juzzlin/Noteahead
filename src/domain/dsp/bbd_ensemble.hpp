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

#ifndef BBD_ENSEMBLE_HPP
#define BBD_ENSEMBLE_HPP

#include "dsp_component.hpp"
#include "one_pole_filter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace noteahead {

//! Three-phase BBD ensemble chorus modeled on the VP-330 / VC340 delay line matrix.
//!
//! Uses short (4.5-5 ms) bucket-brigade delay lines modulated by 120-degree-offset slow and fast
//! sine LFOs, Catmull-Rom cubic interpolation, two-pole BBD reconstruction low-pass filtering, and
//! a stereo-preserving tap layout (no L/R cross-bleed so upstream stereo spread stays intact).
class BbdEnsemble : public DspComponent
{
public:
    enum class Profile
    {
        Voice,
        Strings
    };

    explicit BbdEnsemble(Profile profile = Profile::Voice);

    void setSampleRate(double sampleRate) override;
    void setEnabled(bool enabled);
    bool enabled() const;

    void process(double & left, double & right);
    void reset();

    //! Approximate BBD tail length in samples so devices can drain the delay line after envelopes end.
    uint32_t tailSamples() const;

private:
    double readCubic(const std::vector<double> & buffer, double delaySamples) const;
    void updateBuffers();

    Profile m_profile { Profile::Voice };
    bool m_enabled { true };
    double m_wetMix { 1.0 };
    bool m_hasProcessed { false };

    std::vector<double> m_bufferL;
    std::vector<double> m_bufferR;
    size_t m_mask { 0 };
    size_t m_writePos { 0 };

    double m_slowPhase { 0.0 };
    double m_fastPhase { 0.0 };

    std::array<OnePoleFilter, 2> m_lowPassL;
    std::array<OnePoleFilter, 2> m_lowPassR;
};

} // namespace noteahead

#endif // BBD_ENSEMBLE_HPP
