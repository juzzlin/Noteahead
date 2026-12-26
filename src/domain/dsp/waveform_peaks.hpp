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

#ifndef WAVEFORM_PEAKS_HPP
#define WAVEFORM_PEAKS_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace noteahead {

//! The extremes of a short stretch of audio, all channels in one, for drawing it.
struct WaveformPeak
{
    float min { 0.0f };
    float max { 0.0f };

    bool operator==(const WaveformPeak &) const = default;
};

using WaveformPeakList = std::vector<WaveformPeak>;

//! Works out the peaks of audio that comes in blocks of any length.
class WaveformPeakCollector
{
public:
    static constexpr uint64_t FramesPerPeak { 128 };

    explicit WaveformPeakCollector(size_t channelCount);

    void add(std::span<const float> interleaved);
    //! The peaks completed since the last call
    WaveformPeakList take();
    //! The same with the last one, which can be shorter than the others
    WaveformPeakList takeAll();

private:
    size_t m_samplesPerPeak;
    size_t m_samplesInPeak { 0 };
    WaveformPeak m_peak;
    WaveformPeakList m_peaks;
};

} // namespace noteahead

#endif // WAVEFORM_PEAKS_HPP
