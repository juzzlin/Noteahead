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

#ifndef VC340_FORMANT_BANK_HPP
#define VC340_FORMANT_BANK_HPP

#include "cascaded_svf.hpp"
#include "one_pole_filter.hpp"

#include <array>

namespace noteahead {

//! VC340 Human Voice formant resonator bank for Male (/o/) and Female (/a/) registers.
//!
//! Uses a 200 Hz bilinear glottal tilt filter followed by four parallel 2-pole band-pass formants
//! per register (including a subtle low-mid chest body peak and gentler F3 Q), summed with
//! alternating polarity to avoid deep inter-formant cancellation notches.
class Vc340FormantBank
{
public:
    Vc340FormantBank();

    void setSampleRate(double sampleRate);
    void process(double maleIn, double femaleIn, double & maleOut, double & femaleOut);
    void reset();

private:
    struct Formant
    {
        double frequency;
        double bandwidth;
        double gain;
    };

    static constexpr size_t FormantCount { 4 };
    using FormantList = std::array<Formant, FormantCount>;

    static double filterRegister(std::array<CascadedSvf, FormantCount> & filters, const FormantList & formants, double input, double outputGain);
    void setFilterFrequency(CascadedSvf & filter, double freqHz) const;
    void setFilterQ(CascadedSvf & filter, double q) const;
    void updateFilters();

    double m_sampleRate { 0.0 };
    OnePoleFilter m_maleTilt;
    OnePoleFilter m_femaleTilt;
    std::array<CascadedSvf, FormantCount> m_filtersMale;
    std::array<CascadedSvf, FormantCount> m_filtersFemale;
};

} // namespace noteahead

#endif // VC340_FORMANT_BANK_HPP
