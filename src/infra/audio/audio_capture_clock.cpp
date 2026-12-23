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

#include "audio_capture_clock.hpp"

#include <algorithm>

namespace noteahead {

void AudioCaptureClock::reset()
{
    m_frames = 0;
    m_startNanoseconds = 0;
}

void AudioCaptureClock::addBlock(TimePoint arrival, uint32_t frameCount, uint32_t sampleRate)
{
    // Long enough to see past the bursts, short enough for the clocks not to drift apart
    constexpr uint64_t settlingSeconds = 2;
    const uint64_t before = m_frames;
    if (!sampleRate || !frameCount || before > settlingSeconds * sampleRate) {
        return;
    }
    const uint64_t frames = before + frameCount;
    const auto arrivalNanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(arrival.time_since_epoch()).count();
    const auto start = static_cast<int64_t>(arrivalNanoseconds) - static_cast<int64_t>(frames * 1'000'000'000 / sampleRate);
    m_startNanoseconds = before ? std::min(m_startNanoseconds.load(), start) : start;
    m_frames = frames;
}

std::optional<AudioCaptureClock::TimePoint> AudioCaptureClock::start() const
{
    if (!m_frames) {
        return std::nullopt;
    }
    return TimePoint { std::chrono::duration_cast<TimePoint::duration>(std::chrono::nanoseconds { m_startNanoseconds.load() }) };
}

} // namespace noteahead
