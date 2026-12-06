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

#ifndef REDUCTION_AVERAGER_HPP
#define REDUCTION_AVERAGER_HPP

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace noteahead {

//! A compressor's average gain reduction over the last second of audible input: what its makeup
//! gain has to put back.
//!
//! Only samples whose input is above SilenceFloorDb count. The gaps between phrases would otherwise
//! pull the average towards 0 and suggest too little makeup, and when the music stops the average
//! of the last second that was heard stays on show, to be read while the makeup is turned.
//!
//! The window is a plain mean over the last WindowChunkCount chunks of about ChunkSeconds of
//! counted input each, so an old loud passage leaves it a chunk at a time.
class ReductionAverager
{
public:
    static constexpr double WindowSeconds { 1.0 };
    static constexpr size_t WindowChunkCount { 100 };
    static constexpr double ChunkSeconds { WindowSeconds / WindowChunkCount };
    static constexpr double SilenceFloorDb { -60.0 };
    //! A quiet stretch shorter than this counts after all once the input comes back: the zero
    //! crossings of a waveform are not silence. A longer one never counts.
    static constexpr double SilenceHoldSeconds { 0.05 };

    ReductionAverager() = default;
    //! Copies all of it, the published average included, so that effects stay copyable.
    ReductionAverager(const ReductionAverager & other);
    ReductionAverager & operator=(const ReductionAverager & other);

    //! Called before every block; does nothing unless the rate changes.
    void setSampleRate(double sampleRate);

    //! One sample: @p inputLevel is the input's absolute level (the larger of the channels) and
    //! @p reductionDb the reduction applied to it, 0 or below.
    void add(double inputLevel, double reductionDb);

    //! The average reduction in dB, 0 or below. Safe to read from any thread.
    float averageDb() const;

    void reset();

private:
    void count(double reductionDbSum, uint32_t sampleCount);

    std::array<double, WindowChunkCount> m_chunkSums {};
    std::array<uint32_t, WindowChunkCount> m_chunkSampleCounts {};
    size_t m_nextChunk { 0 };

    double m_chunkSum { 0.0 };
    uint32_t m_chunkSampleCount { 0 };
    uint32_t m_chunkLength { 0 };

    //! The quiet stretch going on now, counted only if the input comes back within m_holdLength
    double m_quietSum { 0.0 };
    uint32_t m_quietLength { 0 };
    uint32_t m_holdLength { 0 };

    double m_sampleRate { 0.0 };

    std::atomic<float> m_averageDb { 0.0f };
};

} // namespace noteahead

#endif // REDUCTION_AVERAGER_HPP
