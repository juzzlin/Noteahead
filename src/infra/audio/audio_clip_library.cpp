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

#include "audio_clip_library.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "backend/sndfile_reader.hpp"

#include <algorithm>
#include <system_error>

namespace noteahead {

static const auto TAG = "AudioClipLibrary";

void AudioClipLibrary::prepare(const std::vector<std::string> & filePaths)
{
    {
        const std::lock_guard<std::mutex> lock { m_mutex };
        std::erase_if(m_entries, [&filePaths](auto && entry) { return std::ranges::find(filePaths, entry.first) == filePaths.end(); });
    }
    for (auto && filePath : filePaths) {
        source(filePath);
    }
}

AudioClipLibrary::SourceS AudioClipLibrary::source(const std::string & filePath)
{
    std::error_code error;
    const auto modified = std::filesystem::last_write_time(filePath, error);
    const std::lock_guard<std::mutex> lock { m_mutex };
    if (const auto it = m_entries.find(filePath); it != m_entries.end() && it->second.modified == modified) {
        return it->second.source;
    }
    // Kept even when it could not be read, so that a missing file is not looked for at every clip
    const auto source = error ? nullptr : read(filePath);
    if (!source) {
        juzzlin::L(TAG).error() << "Cannot read audio clip file: " << filePath;
    }
    m_entries[filePath] = { source, modified };
    return source;
}

AudioClipLibrary::SourceS AudioClipLibrary::read(const std::string & filePath)
{
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(filePath, AudioFileReader::Mode::Read, info) || info.channels <= 0 || info.samplerate <= 0 || info.frames <= 0) {
        return nullptr;
    }
    auto source = std::make_shared<AudioClipSource>();
    source->channels = static_cast<size_t>(info.channels);
    source->sampleRate = static_cast<uint32_t>(info.samplerate);
    source->samples.resize(static_cast<size_t>(info.frames) * source->channels);
    const auto frames = reader.readFloat(source->samples);
    source->samples.resize(static_cast<size_t>(std::max<int64_t>(0, frames)) * source->channels);
    reader.close();
    return source;
}

} // namespace noteahead
