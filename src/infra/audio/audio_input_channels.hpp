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

#ifndef AUDIO_INPUT_CHANNELS_HPP
#define AUDIO_INPUT_CHANNELS_HPP

#include "../../common/audio_backend.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace noteahead {

//! How many channels a recording gets from a device with @p available inputs, of which one or two
//! are open. A device with a single input gives that whatever is asked for.
uint32_t recordedChannelCount(AudioInputChannels channels, uint32_t available);

//! The channels asked for out of an interleaved block. Uses @p scratch only when there are channels
//! to leave out.
std::span<const int32_t> selectInputChannels(std::span<const int32_t> interleaved, uint32_t available, AudioInputChannels channels, std::vector<int32_t> & scratch);

} // namespace noteahead

#endif // AUDIO_INPUT_CHANNELS_HPP
