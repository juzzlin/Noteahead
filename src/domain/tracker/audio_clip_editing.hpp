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

#ifndef AUDIO_CLIP_EDITING_HPP
#define AUDIO_CLIP_EDITING_HPP

#include "audio_clip.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace noteahead {

//! What of a clip a drag takes hold of
enum class AudioClipPart
{
    Body,
    Start,
    End
};

//! The first frame that sounds, and the one after the last
struct SoundRange
{
    size_t firstFrame { 0 };
    size_t endFrame { 0 };
};

struct AudioClipDrag
{
    AudioClipPart part { AudioClipPart::Body };
    //! How far, down the pattern
    double lines { 0.0 };
    //! By ticks instead of by lines
    bool free { false };
};

//! @p clip after the drag. Dragging the body moves the clip, by whole lines unless free, so that it
//! keeps its place within the line. Dragging an end trims or extends the clip, while its audio stays
//! where it is. The clip stays in the pattern, and within its file as far as @p fileFrameCount tells.
AudioClip draggedAudioClip(const AudioClip & clip, const AudioClipDrag & drag, const AudioClipTiming & timing, size_t patternTicks, std::optional<uint64_t> fileFrameCount);

//! The clips of a column with the audio of @p filePath @p seconds later, or earlier when negative.
//!
//! The clips move with their audio, except for ends at the edges of the pattern: a take that crosses
//! into the next pattern stays whole when that is moved as much. Clips of other files keep their room.
AudioClipList nudgedAudioClips(const AudioClipList & clips, const std::string & filePath, double seconds, const AudioClipTiming & timing, size_t patternTicks, uint64_t nextFreeId);

//! What is left of interleaved audio without the silence around it, or nothing if all of it is
//! silent. What is silent is judged against @p peak, the loudest sample of the whole recording.
std::optional<SoundRange> findSound(std::span<const float> samples, size_t channelCount, float peak);

//! What brings audio that peaks at @p peak to the level recordings are normalized to, in tenths of a
//! decibel, or nothing if it is silent.
std::optional<int> normalizingGainTenths(float peak);

//! The gains a clip can have, in tenths of a decibel
constexpr int MinAudioClipGainTenths { -600 };
constexpr int MaxAudioClipGainTenths { 400 };

//! @p clip without the silence around @p sound, which is in frames from the start of the clip. The
//! audio stays where it is, and a moment is kept before it.
AudioClip trimmedAudioClip(const AudioClip & clip, const SoundRange & sound, const AudioClipTiming & timing);

} // namespace noteahead

#endif // AUDIO_CLIP_EDITING_HPP
