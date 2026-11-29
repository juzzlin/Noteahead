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

#ifndef VOCAL_FORMANT_FILTER_HPP
#define VOCAL_FORMANT_FILTER_HPP

#include "dsp_component.hpp"
#include "svf_filter.hpp"

#include <array>
#include <cstddef>

namespace noteahead {

//! Continuous 5-vowel morphing formant filter (U -> O -> A -> E -> I) for trance vocal sweeps.
//!
//! Uses three parallel band-pass SVF resonators per channel summed with alternating polarity
//! (+F1 - F2 + F3) so valleys between vowel peaks do not collapse, preceded by a gentle 200 Hz
//! glottal tilt filter.
class VocalFormantFilter : public DspComponent
{
public:
    void setSampleRate(double sampleRate) override;

    //! Continuous vowel position 0..1 spanning U (0.0), O (0.25), A (0.5), E (0.75), I (1.0).
    void setVowel(double vowel01);
    //! 0..1 formant sharpness (maps to Q ~3.5 .. 16.0).
    void setResonance(double resonance01);
    //! -1..+1 bipolar stereo formant frequency offset (up to +-15 % opposite L/R shift).
    void setStereoOffset(double offsetBipolar);

    void processSample(double & left, double & right);
    void reset();

private:
    static constexpr size_t FormantCount { 3 };

    void updateFilters();

    double m_vowel { 0.5 };
    double m_resonance { 0.35 };
    double m_stereoOffset { 0.0 };

    double m_lastVowel { -1.0 };
    double m_lastResonance { -1.0 };
    double m_lastStereoOffset { -2.0 };
    double m_lastSampleRate { -1.0 };

    double m_tiltRate { 0.0 };
    double m_tiltL { 0.0 };
    double m_tiltR { 0.0 };

    std::array<SvfFilter, FormantCount> m_filtersL;
    std::array<SvfFilter, FormantCount> m_filtersR;
    std::array<double, FormantCount> m_gainsL { 1.0, 0.8, 0.5 };
    std::array<double, FormantCount> m_gainsR { 1.0, 0.8, 0.5 };
};

} // namespace noteahead

#endif // VOCAL_FORMANT_FILTER_HPP
