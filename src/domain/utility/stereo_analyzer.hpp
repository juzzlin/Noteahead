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

#ifndef STEREO_ANALYZER_HPP
#define STEREO_ANALYZER_HPP

#include "../dsp/linkwitz_riley_crossover.hpp"

#include <cstddef>

namespace noteahead {

//! Measures full-band and frequency-split stereo correlation and Side/Mid energy ratio over a rendered mix.
class StereoAnalyzer
{
public:
    struct BandMetrics
    {
        double correlation { 1.0 };
        double sideToMidRatio { 0.0 };
        bool hasEnergy { false };
    };

    struct Result
    {
        BandMetrics overall {};
        BandMetrics bass {};
        BandMetrics lowMid {};
        BandMetrics mid {};
        BandMetrics high {};
        bool isValid { false };
    };

    explicit StereoAnalyzer(double sampleRate);

    //! Processes @p numSamples interleaved stereo samples (2 * frameCount).
    void process(const float * data, size_t numSamples);

    Result calculate() const;

private:
    struct Accumulator
    {
        double sumLL { 0.0 };
        double sumRR { 0.0 };
        double sumLR { 0.0 };
        double sumMM { 0.0 };
        double sumSS { 0.0 };

        void add(double left, double right);
        BandMetrics metrics() const;
    };

    double m_sampleRate { 48000.0 };

    LinkwitzRileyCrossover m_xoLowL;
    LinkwitzRileyCrossover m_xoLowR;
    LinkwitzRileyCrossover m_xoMidL;
    LinkwitzRileyCrossover m_xoMidR;
    LinkwitzRileyCrossover m_xoHighL;
    LinkwitzRileyCrossover m_xoHighR;

    Accumulator m_overall {};
    Accumulator m_bass {};
    Accumulator m_lowMid {};
    Accumulator m_mid {};
    Accumulator m_high {};
    size_t m_activeFrames { 0 };
};

} // namespace noteahead

#endif // STEREO_ANALYZER_HPP
