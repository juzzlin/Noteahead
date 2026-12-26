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

#include "waveform_peaks.hpp"

#include <algorithm>
#include <utility>

namespace noteahead {

WaveformPeakCollector::WaveformPeakCollector(size_t channelCount)
  : m_samplesPerPeak { FramesPerPeak * std::max(size_t { 1 }, channelCount) }
{
}

void WaveformPeakCollector::add(std::span<const float> interleaved)
{
    for (auto && sample : interleaved) {
        m_peak.min = std::min(m_peak.min, sample);
        m_peak.max = std::max(m_peak.max, sample);
        if (++m_samplesInPeak == m_samplesPerPeak) {
            m_peaks.push_back(std::exchange(m_peak, {}));
            m_samplesInPeak = 0;
        }
    }
}

WaveformPeakList WaveformPeakCollector::take()
{
    return std::exchange(m_peaks, {});
}

WaveformPeakList WaveformPeakCollector::takeAll()
{
    if (m_samplesInPeak) {
        m_peaks.push_back(std::exchange(m_peak, {}));
        m_samplesInPeak = 0;
    }
    return take();
}

} // namespace noteahead
