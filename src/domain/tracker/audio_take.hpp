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

#ifndef AUDIO_TAKE_HPP
#define AUDIO_TAKE_HPP

#include "audio_clip.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! A recorded file and the stretch of the song that was playing while it was recorded.
struct AudioTake
{
    struct Position
    {
        size_t pattern { 0 };
        size_t lineCount { 0 };
    };

    std::string filePath;
    std::string name;
    uint64_t frameCount { 0 };
    uint32_t sampleRate { 0 };

    //! Where in the file the song starts. Negative when the recording started after the song.
    double songStartSeconds { 0.0 };
    //! How long the song played, or nothing if it played to its end.
    std::optional<double> songSeconds;
    //! Still being recorded, so that where it ends now says nothing of where it was meant to end
    bool isRunning { false };

    //! The play order positions that were played, in order
    std::vector<Position> positions;
    //! How long one round of the positions takes, or nothing if they were played once.
    std::optional<size_t> loopTicks;
};

struct PatternAudioClip
{
    size_t pattern { 0 };
    AudioClip clip;
};

using PatternAudioClipList = std::vector<PatternAudioClip>;

//! Cuts a take at the pattern boundaries: a clip for each position played, in the order they were
//! recorded and without ids. All of them point at stretches of the one file.
PatternAudioClipList splitAudioTake(const AudioTake & take, const AudioClipTiming & timing);

} // namespace noteahead

#endif // AUDIO_TAKE_HPP
