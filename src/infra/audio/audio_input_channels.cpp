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

#include "audio_input_channels.hpp"

#include <algorithm>

namespace noteahead {

uint32_t recordedChannelCount(AudioInputChannels channels, uint32_t available)
{
    return channels == AudioInputChannels::Stereo ? available : std::min(available, 1u);
}

std::span<const int32_t> selectInputChannels(std::span<const int32_t> interleaved, uint32_t available, AudioInputChannels channels, std::vector<int32_t> & scratch)
{
    if (available < 2 || channels == AudioInputChannels::Stereo) {
        return interleaved;
    }
    const size_t frameCount = interleaved.size() / available;
    if (scratch.size() < frameCount) {
        scratch.resize(frameCount);
    }
    const size_t offset = channels == AudioInputChannels::Input2 ? 1 : 0;
    for (size_t frame = 0; frame < frameCount; frame++) {
        scratch[frame] = interleaved[frame * available + offset];
    }
    return { scratch.data(), frameCount };
}

} // namespace noteahead
