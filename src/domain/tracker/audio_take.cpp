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

#include "audio_take.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

PatternAudioClipList splitAudioTake(const AudioTake & take, const AudioClipTiming & timing)
{
    PatternAudioClipList result;
    const double framesPerTick = timing.secondsPerTick() * take.sampleRate;
    size_t roundTicks = 0;
    for (auto && position : take.positions) {
        roundTicks += position.lineCount * timing.ticksPerLine;
    }
    if (framesPerTick <= 0.0 || !roundTicks || !take.frameCount) {
        return result;
    }

    const double songStartFrame = take.songStartSeconds * take.sampleRate;
    const auto frameAt = [&](size_t tick) {
        return static_cast<int64_t>(std::llround(songStartFrame + static_cast<double>(tick) * framesPerTick));
    };
    auto endFrame = static_cast<int64_t>(take.frameCount);
    if (take.songSeconds) {
        endFrame = std::min(endFrame, static_cast<int64_t>(std::llround(songStartFrame + *take.songSeconds * take.sampleRate)));
    }
    // A clip starts on a tick, so a recording that started late does from the first one it has whole.
    // The epsilon keeps a start that is on a tick from being rounded up to the next.
    const auto firstTick = songStartFrame < 0.0 ? static_cast<size_t>(std::ceil(-songStartFrame / framesPerTick - 1e-6)) : size_t { 0 };
    const size_t ticksPerBeat = timing.linesPerBeat * timing.ticksPerLine;

    for (size_t round = 0; !round || take.loopTicks; round++) {
        size_t positionStart = round * std::max(take.loopTicks.value_or(0), roundTicks);
        for (auto && position : take.positions) {
            const size_t positionTicks = position.lineCount * timing.ticksPerLine;
            const size_t positionEnd = positionStart + positionTicks;
            const size_t startTick = std::max(positionStart, firstTick);
            if (startTick < positionEnd) {
                const auto startFrame = std::max<int64_t>(0, frameAt(startTick));
                const auto stopFrame = std::min(endFrame, frameAt(positionEnd));
                if (startFrame >= endFrame) {
                    return result;
                }
                // Stopping a moment into the next pattern is not meant to replace what is there
                const auto shortest = static_cast<int64_t>(framesPerTick * static_cast<double>(std::min(ticksPerBeat, positionTicks))) - 1;
                if (stopFrame > startFrame && (result.empty() || stopFrame - startFrame >= shortest)) {
                    AudioClip clip;
                    clip.filePath = take.filePath;
                    clip.name = take.name;
                    clip.line = (startTick - positionStart) / timing.ticksPerLine;
                    clip.delayTicks = (startTick - positionStart) % timing.ticksPerLine;
                    clip.startFrame = static_cast<uint64_t>(startFrame);
                    clip.frameCount = static_cast<uint64_t>(stopFrame - startFrame);
                    clip.sampleRate = take.sampleRate;
                    result.push_back({ position.pattern, clip });
                }
            }
            positionStart = positionEnd;
        }
    }
    return result;
}

} // namespace noteahead
