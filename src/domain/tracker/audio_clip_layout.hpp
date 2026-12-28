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

#ifndef AUDIO_CLIP_LAYOUT_HPP
#define AUDIO_CLIP_LAYOUT_HPP

#include "audio_clip.hpp"
#include "audio_take.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace noteahead {

using PatternPositionList = std::vector<AudioTake::Position>;

//! Whether @p clip, on the first tick of its pattern, is the rest of what @p previous plays, which
//! started @p ticksBetween earlier. Such clips are played as one.
bool isAudioContinued(const AudioClip & previous, size_t ticksBetween, const AudioClip & clip, const AudioClipTiming & timing);

//! Whether the clip has more to play than its pattern has room for
bool isAudioClipCut(const AudioClip & clip, size_t patternLineCount, const AudioClipTiming & timing);

//! Cuts a clip of the first pattern at the pattern boundaries, so that it plays on over the others.
//! The last one keeps what does not fit. All of them have the id of @p clip.
PatternAudioClipList spreadAudioClip(const AudioClip & clip, const PatternPositionList & positions, const AudioClipTiming & timing);

struct AudioClipRefit
{
    //! The clips of the patterns that change
    std::map<size_t, AudioClipList> clips;
    //! Some audio that was heard to its end no longer fits in its patterns
    bool isCut { false };
};

//! Moves the cuts of audio that plays on over patterns to where the boundaries are when the tempo
//! changes, so that it still plays without a seam. A clip that is alone is left as it is.
//! @p positions are what is played, in order, and @p clips the clips of one column by pattern.
AudioClipRefit refitAudioClips(const std::map<size_t, AudioClipList> & clips, const PatternPositionList & positions, const AudioClipTiming & oldTiming, const AudioClipTiming & newTiming, uint64_t nextFreeId);

} // namespace noteahead

#endif // AUDIO_CLIP_LAYOUT_HPP
