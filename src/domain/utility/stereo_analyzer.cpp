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

#include "stereo_analyzer.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

void StereoAnalyzer::Accumulator::add(double left, double right)
{
    sumLL += left * left;
    sumRR += right * right;
    sumLR += left * right;
    const double mid { 0.5 * (left + right) };
    const double side { 0.5 * (left - right) };
    sumMM += mid * mid;
    sumSS += side * side;
}

StereoAnalyzer::BandMetrics StereoAnalyzer::Accumulator::metrics() const
{
    BandMetrics out {};
    const double totalEnergy { sumLL + sumRR };
    if (totalEnergy <= 1.0e-6) {
        return out;
    }

    out.hasEnergy = true;
    const double denom { std::sqrt(sumLL * sumRR) };
    if (denom > 1.0e-12) {
        out.correlation = std::clamp(sumLR / denom, -1.0, 1.0);
    }
    out.sideToMidRatio = std::sqrt(sumSS / std::max(sumMM, 1.0e-12));
    return out;
}

StereoAnalyzer::StereoAnalyzer(double sampleRate)
  : m_sampleRate { std::max(1000.0, sampleRate) }
{
    for (auto * xo : { &m_xoLowL, &m_xoLowR, &m_xoMidL, &m_xoMidR, &m_xoHighL, &m_xoHighR }) {
        xo->setSampleRate(m_sampleRate);
    }
    m_xoLowL.setCutoff(125.0);
    m_xoLowR.setCutoff(125.0);
    m_xoMidL.setCutoff(500.0);
    m_xoMidR.setCutoff(500.0);
    m_xoHighL.setCutoff(2500.0);
    m_xoHighR.setCutoff(2500.0);
}

void StereoAnalyzer::process(const float * data, size_t numSamples)
{
    if (!data || numSamples < 2) {
        return;
    }

    const size_t frames { numSamples / 2 };
    for (size_t i = 0; i < frames; i++) {
        const double l { static_cast<double>(data[i * 2]) };
        const double r { static_cast<double>(data[i * 2 + 1]) };

        double bassL { 0.0 };
        double aboveBassL { 0.0 };
        m_xoLowL.process(l, bassL, aboveBassL);

        double bassR { 0.0 };
        double aboveBassR { 0.0 };
        m_xoLowR.process(r, bassR, aboveBassR);

        double lowMidL { 0.0 };
        double upperL { 0.0 };
        m_xoMidL.process(aboveBassL, lowMidL, upperL);

        double lowMidR { 0.0 };
        double upperR { 0.0 };
        m_xoMidR.process(aboveBassR, lowMidR, upperR);

        double midL { 0.0 };
        double highL { 0.0 };
        m_xoHighL.process(upperL, midL, highL);

        double midR { 0.0 };
        double highR { 0.0 };
        m_xoHighR.process(upperR, midR, highR);

        // Gate silence so long trailing tails don't bias correlation/width
        if (l * l + r * r > 1.0e-8) {
            m_activeFrames++;
            m_overall.add(l, r);
            m_bass.add(bassL, bassR);
            m_lowMid.add(lowMidL, lowMidR);
            m_mid.add(midL, midR);
            m_high.add(highL, highR);
        }
    }
}

StereoAnalyzer::Result StereoAnalyzer::calculate() const
{
    Result result {};
    if (m_activeFrames == 0) {
        return result;
    }

    result.overall = m_overall.metrics();
    result.bass = m_bass.metrics();
    result.lowMid = m_lowMid.metrics();
    result.mid = m_mid.metrics();
    result.high = m_high.metrics();
    result.isValid = result.overall.hasEnergy;
    return result;
}

} // namespace noteahead
