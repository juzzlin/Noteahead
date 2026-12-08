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

#ifndef VC340_VOCODER_HPP
#define VC340_VOCODER_HPP

#include "cascaded_svf.hpp"
#include "dsp_component.hpp"

#include <array>
#include <cstddef>

namespace noteahead {

//! Ten-band VP-330 / VC340 vocoder with 1/Q-normalized filter banks, alternating band polarity,
//! sample-rate-invariant asymmetric envelope followers, and a Direct Mic sibilance high-pass path.
class Vc340Vocoder : public DspComponent
{
public:
    static constexpr size_t BandCount { 10 };

    Vc340Vocoder();

    void setSampleRate(double sampleRate) override;
    void setSibilance(double sibilance);
    double sibilance() const;

    void process(double carrierL, double carrierR, double modulatorL, double modulatorR, double & outL, double & outR);
    void reset();

private:
    void setFilterFrequency(CascadedSvf & filter, double freqHz) const;
    void setFilterQ(CascadedSvf & filter, double q) const;
    void updateFilters();

    double m_sibilance { 0.25 };
    double m_attackCoeff { 1.0 };
    double m_releaseCoeff { 1.0 };

    std::array<CascadedSvf, BandCount> m_analysisL;
    std::array<CascadedSvf, BandCount> m_analysisR;
    std::array<CascadedSvf, BandCount> m_synthesisL;
    std::array<CascadedSvf, BandCount> m_synthesisR;
    std::array<double, BandCount> m_envL {};
    std::array<double, BandCount> m_envR {};

    CascadedSvf m_sibHpfL;
    CascadedSvf m_sibHpfR;
};

} // namespace noteahead

#endif // VC340_VOCODER_HPP
