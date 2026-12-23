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

#ifndef AUDIO_CLIP_HPP
#define AUDIO_CLIP_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace noteahead {

class ProjectReader;
class ProjectWriter;

//! A stretch of an audio file placed on a column of a pattern, e.g. a recorded take.
//!
//! Belongs to its pattern the way the notes do, so it is heard wherever the pattern is played. The
//! file itself is never changed: trimming only moves the ends of the stretch.
struct AudioClip
{
    //! Unique within the song
    uint64_t id { 0 };
    //! Absolute while the song is open. See Song::makeAudioClipPathsRelative().
    std::string filePath;
    std::string name;

    //! Where in the pattern the clip starts
    size_t line { 0 };
    //! Ticks past the start of the line
    size_t delayTicks { 0 };

    //! The stretch of the file that is played, in the file's own frames. A start before the file's
    //! is silence, which lets audio begin between two ticks.
    int64_t startFrame { 0 };
    uint64_t frameCount { 0 };
    uint32_t sampleRate { 0 };

    //! In tenths of a decibel
    int gainTenths { 0 };
    //! From the ends of what is played inwards, in the file's frames
    uint64_t fadeInFrames { 0 };
    uint64_t fadeOutFrames { 0 };

    double durationSeconds() const;
    //! The gain as a factor
    double gain() const;
    //! How many frames of the file one line lasts
    double framesPerLine(double beatsPerMinute, size_t linesPerBeat) const;

    void serializeToXml(ProjectWriter & writer) const;
    static AudioClip deserializeFromXml(ProjectReader & reader);

    bool operator==(const AudioClip &) const = default;
};

//! A clip as the player gets it: cut to its pattern, and joined with the clips that carry on from it.
struct AudioClipEventData
{
    size_t track { 0 };
    size_t column { 0 };
    AudioClip clip;
};

using AudioClipList = std::vector<AudioClip>;
using AudioClipVisitor = std::function<void(AudioClip &)>;

//! What a line and a tick last, for telling which clips overlap
struct AudioClipTiming
{
    double beatsPerMinute { 120.0 };
    size_t linesPerBeat { 4 };
    size_t ticksPerLine { 24 };

    double secondsPerTick() const;
    size_t startTick(const AudioClip & clip) const;
};

//! @p clips with @p newClip added, in the order they start. The new clip replaces whatever it
//! overlaps: a clip under it is trimmed, removed, or split in two when it reaches past both ends.
//! A part split off takes its id from @p nextFreeId. A cut takes with it what it covers of a fade.
AudioClipList placeAudioClip(const AudioClipList & clips, const AudioClip & newClip, const AudioClipTiming & timing, uint64_t nextFreeId);

} // namespace noteahead

#endif // AUDIO_CLIP_HPP
