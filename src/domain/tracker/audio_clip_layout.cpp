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

#include "audio_clip_layout.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <utility>

namespace noteahead {

namespace {

//! Cutting at the pattern boundaries rounds each cut to a whole frame
constexpr int64_t RoundingFrames = 2;

int64_t framesInTicks(const AudioClip & clip, size_t ticks, const AudioClipTiming & timing)
{
    return std::llround(static_cast<double>(ticks) * timing.secondsPerTick() * clip.sampleRate);
}

int64_t endFrame(const AudioClip & clip)
{
    return clip.startFrame + static_cast<int64_t>(clip.frameCount);
}

//! Clips that play as one
struct Run
{
    struct Piece
    {
        size_t pattern { 0 };
        AudioClip clip;

        std::pair<size_t, uint64_t> id() const
        {
            return { pattern, clip.id };
        }
    };

    std::vector<Piece> pieces;
    //! Of the last piece, in the positions
    size_t lastPosition { 0 };
    size_t startTick { 0 };
    //! What the pieces play together
    AudioClip played;
};

std::vector<Run> findRuns(const std::map<size_t, AudioClipList> & clips, const PatternPositionList & positions, const AudioClipTiming & timing)
{
    std::vector<Run> runs;
    size_t positionTick = 0;
    for (size_t position = 0; position < positions.size(); position++) {
        const auto [pattern, lineCount] = positions.at(position);
        const size_t patternTicks = lineCount * timing.ticksPerLine;
        const auto columnClips = clips.find(pattern);
        for (auto && clip : columnClips != clips.end() ? columnClips->second : AudioClipList {}) {
            const size_t offset = timing.startTick(clip);
            if (offset >= patternTicks) {
                continue;
            }
            auto played = clip;
            played.frameCount = std::min(clip.frameCount, static_cast<uint64_t>(framesInTicks(clip, patternTicks - offset, timing)));
            if (!offset && !runs.empty() && isAudioContinued(runs.back().played, positionTick - runs.back().startTick, clip, timing)) {
                auto & run = runs.back();
                run.played.frameCount = static_cast<uint64_t>(endFrame(played) - run.played.startFrame);
                run.played.fadeOutFrames = clip.fadeOutFrames;
                run.pieces.push_back({ pattern, clip });
                run.lastPosition = position;
            } else {
                runs.push_back({ { { pattern, clip } }, position, positionTick + offset, played });
            }
        }
        positionTick += patternTicks;
    }
    return runs;
}

//! The patterns of the run, and those after it that have room for more of it
PatternPositionList patternsForRun(const Run & run, const std::map<size_t, AudioClipList> & clips, const PatternPositionList & positions)
{
    PatternPositionList result;
    for (auto position = run.lastPosition + 1 - run.pieces.size(); position <= run.lastPosition; position++) {
        result.push_back(positions.at(position));
    }
    for (auto position = run.lastPosition + 1; position < positions.size(); position++) {
        const auto pattern = positions.at(position).pattern;
        const auto columnClips = clips.find(pattern);
        const bool isEmpty = columnClips == clips.end() || columnClips->second.empty();
        if (!isEmpty || std::ranges::count(positions, pattern, &AudioTake::Position::pattern) > 1) {
            break;
        }
        result.push_back(positions.at(position));
    }
    return result;
}

} // namespace

bool isAudioContinued(const AudioClip & previous, size_t ticksBetween, const AudioClip & clip, const AudioClipTiming & timing)
{
    const bool isSameSound = previous.filePath == clip.filePath && previous.sampleRate == clip.sampleRate && previous.gainTenths == clip.gainTenths;
    return isSameSound && !previous.fadeOutFrames && !clip.fadeInFrames
      && std::abs(endFrame(previous) - clip.startFrame) <= RoundingFrames
      && static_cast<int64_t>(previous.frameCount) + RoundingFrames >= framesInTicks(clip, ticksBetween, timing);
}

bool isAudioClipCut(const AudioClip & clip, size_t patternLineCount, const AudioClipTiming & timing)
{
    const size_t patternTicks = patternLineCount * timing.ticksPerLine;
    const size_t offset = timing.startTick(clip);
    if (offset >= patternTicks) {
        return false;
    }
    // Less than a tick over is a loop whose length was rounded, not audio that is missed
    return static_cast<int64_t>(clip.frameCount) > framesInTicks(clip, patternTicks - offset + 1, timing);
}

PatternAudioClipList spreadAudioClip(const AudioClip & clip, const PatternPositionList & positions, const AudioClipTiming & timing)
{
    PatternAudioClipList result;
    const auto clipEnd = endFrame(clip);
    const size_t offset = timing.startTick(clip);
    size_t positionTick = 0;
    for (auto && [pattern, lineCount] : positions) {
        const size_t positionEnd = positionTick + lineCount * timing.ticksPerLine;
        const size_t startTick = std::max(positionTick, offset);
        positionTick = positionEnd;
        if (startTick >= positionEnd) {
            break;
        }
        auto piece = clip;
        piece.startFrame = clip.startFrame + framesInTicks(clip, startTick - offset, timing);
        if (!result.empty()) {
            if (clipEnd - piece.startFrame <= RoundingFrames) {
                break;
            }
            piece.line = 0;
            piece.delayTicks = 0;
            piece.fadeInFrames = 0;
            result.back().clip.fadeOutFrames = 0;
            result.back().clip.frameCount = static_cast<uint64_t>(piece.startFrame - result.back().clip.startFrame);
        }
        piece.frameCount = static_cast<uint64_t>(clipEnd - piece.startFrame);
        result.push_back({ pattern, piece });
    }
    return result;
}

AudioClipRefit refitAudioClips(const std::map<size_t, AudioClipList> & clips, const PatternPositionList & positions, const AudioClipTiming & oldTiming, const AudioClipTiming & newTiming, uint64_t nextFreeId)
{
    auto runs = findRuns(clips, positions, oldTiming);
    std::erase_if(runs, [](auto && run) { return run.pieces.size() < 2; });
    // Patterns played again may repeat a part of a run
    std::ranges::stable_sort(runs, std::ranges::greater {}, [](auto && run) { return run.pieces.size(); });

    auto refitted = clips;
    AudioClipRefit result;
    std::set<std::pair<size_t, uint64_t>> handled;
    for (auto && run : runs) {
        if (std::ranges::any_of(run.pieces, [&](auto && piece) { return handled.contains(piece.id()); })) {
            continue;
        }
        const auto & last = run.pieces.back().clip;
        auto whole = run.pieces.front().clip;
        whole.frameCount = static_cast<uint64_t>(endFrame(last) - whole.startFrame);
        whole.fadeOutFrames = last.fadeOutFrames;

        for (auto && piece : run.pieces) {
            handled.insert(piece.id());
            std::erase_if(refitted[piece.pattern], [&piece](auto && clip) { return clip.id == piece.clip.id; });
        }
        // As changed so far, so that two runs do not take the same room
        const auto patterns = patternsForRun(run, refitted, positions);
        const auto pieces = spreadAudioClip(whole, patterns, newTiming);
        for (size_t i = 0; i < pieces.size(); i++) {
            auto [pattern, clip] = pieces.at(i);
            clip.id = i < run.pieces.size() ? run.pieces.at(i).clip.id : nextFreeId++;
            refitted[pattern].push_back(clip);
            std::ranges::stable_sort(refitted[pattern], {}, [&newTiming](auto && other) { return newTiming.startTick(other); });
        }
        const auto wasCut = isAudioClipCut(last, positions.at(run.lastPosition).lineCount, oldTiming);
        result.isCut |= !wasCut && isAudioClipCut(pieces.back().clip, patterns.at(pieces.size() - 1).lineCount, newTiming);
    }
    for (auto && [pattern, columnClips] : refitted) {
        if (const auto before = clips.find(pattern); before == clips.end() ? !columnClips.empty() : before->second != columnClips) {
            result.clips[pattern] = columnClips;
        }
    }
    return result;
}

} // namespace noteahead
