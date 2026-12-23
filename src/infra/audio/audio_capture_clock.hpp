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

#ifndef AUDIO_CAPTURE_CLOCK_HPP
#define AUDIO_CAPTURE_CLOCK_HPP

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>

namespace noteahead {

//! Works out when the first frame of a recording was captured from when its blocks arrive.
//!
//! A block can arrive late, as backends hand them over in bursts, but never before its last frame has
//! been captured. The earliest any block puts the start at is therefore the closest to it.
class AudioCaptureClock
{
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    void reset();
    //! Called on the audio thread for each block recorded.
    void addBlock(TimePoint arrival, uint32_t frameCount, uint32_t sampleRate);
    //! Nothing until a block has arrived.
    std::optional<TimePoint> start() const;

private:
    std::atomic<uint64_t> m_frames { 0 };
    std::atomic<int64_t> m_startNanoseconds { 0 };
};

} // namespace noteahead

#endif // AUDIO_CAPTURE_CLOCK_HPP
