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

#ifndef RECORDING_LATENCY_HPP
#define RECORDING_LATENCY_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace noteahead {

//! How much later than expected clicks came in
struct RecordingLatency
{
    double seconds { 0.0 };
    //! Between the earliest and the latest of the clicks
    double spreadSeconds { 0.0 };
    //! How many of the clicks came in at that latency. A dropout puts off single ones.
    size_t agreeingCount { 0 };
};

//! Finds where a click of the metronome starts in recorded audio, in seconds from its beginning.
//!
//! Compares the shape of the audio to the click, so neither its level nor its polarity matters.
std::optional<double> findClickSeconds(std::span<const float> samples, uint32_t sampleRate);

//! Finds the clicks of one recorded channel that were expected at @p expectedSeconds. Each has to
//! arrive from MinRecordingLatencySeconds to MaxRecordingLatencySeconds after that. Returns how late
//! the ones that were found are.
std::vector<double> findClickDelays(std::span<const float> samples, uint32_t sampleRate, std::span<const double> expectedSeconds);

//! The middle one of the delays, or nothing without any.
std::optional<RecordingLatency> recordingLatency(std::vector<double> delays);

constexpr double MinRecordingLatencySeconds { -0.2 };
constexpr double MaxRecordingLatencySeconds { 0.5 };

} // namespace noteahead

#endif // RECORDING_LATENCY_HPP
