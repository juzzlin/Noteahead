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

#ifndef AUDIO_CLIP_LIBRARY_HPP
#define AUDIO_CLIP_LIBRARY_HPP

#include "../../domain/dsp/audio_clip_player.hpp"

#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace noteahead {

//! The files of the audio clips being played, in memory. Thread-safe.
class AudioClipLibrary
{
public:
    using SourceS = AudioClipPlayer::SourceS;

    //! Reads the files that are not in memory yet and lets go of all others.
    void prepare(const std::vector<std::string> & filePaths);

    //! The file, read now if it is not in memory or has changed since. Null if it cannot be read.
    SourceS source(const std::string & filePath);

private:
    struct Entry
    {
        SourceS source;
        std::filesystem::file_time_type modified;
    };

    static SourceS read(const std::string & filePath);

    std::mutex m_mutex;
    std::map<std::string, Entry> m_entries;
};

} // namespace noteahead

#endif // AUDIO_CLIP_LIBRARY_HPP
