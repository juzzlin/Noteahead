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

#include "audio_clip_editing.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr float SilentPeak { 1.0e-6f };

//! Keeps a place that is on a tick from being rounded to the one next to it
constexpr double TickEpsilon { 1.0e-6 };

double framesPerTick(const AudioClip & clip, const AudioClipTiming & timing)
{
    return timing.secondsPerTick() * clip.sampleRate;
}

int64_t framesInTicks(int64_t ticks, double framesPerTick)
{
    return std::llround(static_cast<double>(ticks) * framesPerTick);
}

void setStartTick(AudioClip & clip, int64_t tick, const AudioClipTiming & timing)
{
    clip.line = static_cast<size_t>(tick) / timing.ticksPerLine;
    clip.delayTicks = static_cast<size_t>(tick) % timing.ticksPerLine;
}

//! Moves the start alone: the audio stays where it is
AudioClip withStartTick(AudioClip clip, int64_t tick, const AudioClipTiming & timing)
{
    const auto shift = framesInTicks(tick - static_cast<int64_t>(timing.startTick(clip)), framesPerTick(clip, timing));
    if (shift >= static_cast<int64_t>(clip.frameCount)) {
        return clip;
    }
    setStartTick(clip, tick, timing);
    clip.startFrame += shift;
    clip.frameCount = static_cast<uint64_t>(static_cast<int64_t>(clip.frameCount) - shift);
    return clip;
}

//! The tick or the line nearest to a dragged end
int64_t snapped(double tick, bool free, const AudioClipTiming & timing)
{
    const auto step = static_cast<double>(free ? 1 : timing.ticksPerLine);
    return std::llround(std::round(tick / step) * step);
}

} // namespace

AudioClip draggedAudioClip(const AudioClip & clip, const AudioClipDrag & drag, const AudioClipTiming & timing, size_t patternTicks, std::optional<uint64_t> fileFrameCount)
{
    const double ticksPerLine = static_cast<double>(timing.ticksPerLine);
    const double ticks = drag.lines * ticksPerLine;
    const double perTick = framesPerTick(clip, timing);
    // Snapping an end that is off the lines is not to move it before the mouse has moved
    if (perTick <= 0.0 || !patternTicks || std::abs(ticks) < (drag.free ? 0.5 : ticksPerLine / 2.0)) {
        return clip;
    }

    const auto start = static_cast<int64_t>(timing.startTick(clip));
    const auto lastTick = static_cast<int64_t>(patternTicks);
    const double end = std::min(static_cast<double>(start) + static_cast<double>(clip.frameCount) / perTick, static_cast<double>(patternTicks));

    auto result = clip;
    switch (drag.part) {
    case AudioClipPart::Body:
        if (drag.free) {
            setStartTick(result, std::clamp<int64_t>(start + std::llround(ticks), 0, lastTick - 1), timing);
        } else {
            const auto lineCount = static_cast<int64_t>(patternTicks / timing.ticksPerLine);
            result.line = static_cast<size_t>(std::clamp<int64_t>(static_cast<int64_t>(clip.line) + std::llround(drag.lines), 0, std::max<int64_t>(lineCount - 1, 0)));
        }
        return result;
    case AudioClipPart::Start: {
        const auto ticksInFile = static_cast<int64_t>(std::floor(static_cast<double>(std::max<int64_t>(clip.startFrame, 0)) / perTick + TickEpsilon));
        const auto lowest = std::max<int64_t>(start - ticksInFile, 0);
        const auto highest = std::max(static_cast<int64_t>(std::ceil(end - TickEpsilon)) - 1, start);
        return withStartTick(result, std::clamp(snapped(static_cast<double>(start) + ticks, drag.free, timing), lowest, highest), timing);
    }
    case AudioClipPart::End: {
        if (start >= lastTick) {
            return clip;
        }
        const auto endTick = std::clamp(snapped(end + ticks, drag.free, timing), start + 1, lastTick);
        const auto framesInFile = fileFrameCount ? std::max<int64_t>(static_cast<int64_t>(*fileFrameCount) - clip.startFrame, 1) : static_cast<int64_t>(clip.frameCount);
        result.frameCount = static_cast<uint64_t>(std::min(framesInTicks(endTick - start, perTick), framesInFile));
        return result;
    }
    }
    return result;
}

AudioClipList nudgedAudioClips(const AudioClipList & clips, const std::string & filePath, double seconds, const AudioClipTiming & timing, size_t patternTicks, uint64_t nextFreeId)
{
    //! What cutting a take at the edges of the patterns may have rounded
    constexpr double RoundingFrames { 2.0 };

    const auto nudged = [&](AudioClip clip) {
        const double perTick = framesPerTick(clip, timing);
        const auto start = static_cast<int64_t>(timing.startTick(clip));
        if (perTick <= 0.0 || start >= static_cast<int64_t>(patternTicks)) {
            return clip;
        }
        const auto shift = std::llround(seconds * clip.sampleRate);
        const double startFrame = static_cast<double>(start) * perTick;
        const auto newStart = start ? std::clamp<int64_t>(static_cast<int64_t>(std::floor((startFrame + static_cast<double>(shift)) / perTick + TickEpsilon)), 0, static_cast<int64_t>(patternTicks) - 1) : 0;
        const auto startShift = framesInTicks(newStart - start, perTick);
        const bool endsWithPattern = std::abs(startFrame + static_cast<double>(clip.frameCount) - static_cast<double>(patternTicks) * perTick) <= RoundingFrames;
        const auto frameCount = static_cast<int64_t>(clip.frameCount) + (endsWithPattern ? 0 : shift) - startShift;
        if (frameCount <= 0) {
            return clip; // Would be out of the pattern as a whole
        }
        setStartTick(clip, newStart, timing);
        clip.startFrame += startShift - shift;
        clip.frameCount = static_cast<uint64_t>(frameCount);
        return clip;
    };

    AudioClipList result;
    const auto place = [&](const AudioClip & clip) {
        result = placeAudioClip(result, clip, timing, nextFreeId);
        for (auto && placed : result) {
            nextFreeId = std::max(nextFreeId, placed.id + 1);
        }
    };
    for (auto && clip : clips) {
        if (clip.filePath == filePath) {
            place(nudged(clip));
        }
    }
    for (auto && clip : clips) {
        if (clip.filePath != filePath) {
            place(clip);
        }
    }
    return result;
}

std::optional<SoundRange> findSound(std::span<const float> samples, size_t channelCount, float peak)
{
    //! Relative to the peak, as an absolute floor would trim a quiet recording down to nothing and
    //! leave a loud one with its noise still in
    constexpr float SilenceUnderPeak { 0.004f }; // -48 dB

    if (!channelCount || peak < SilentPeak) {
        return std::nullopt;
    }
    const auto isLoud = [floor = peak * SilenceUnderPeak](float sample) { return std::abs(sample) > floor; };
    const auto first = std::ranges::find_if(samples, isLoud);
    if (first == samples.end()) {
        return std::nullopt;
    }
    const auto last = std::find_if(samples.rbegin(), samples.rend(), isLoud);
    return SoundRange { static_cast<size_t>(first - samples.begin()) / channelCount, static_cast<size_t>(samples.rend() - last - 1) / channelCount + 1 };
}

std::optional<int> normalizingGainTenths(float peak)
{
    //! Room for the effects and the mix that come after
    constexpr double TargetDb { -6.0 };

    if (peak < SilentPeak) {
        return std::nullopt;
    }
    return std::clamp(static_cast<int>(std::lround((TargetDb - 20.0 * std::log10(peak)) * 10.0)), MinAudioClipGainTenths, MaxAudioClipGainTenths);
}

AudioClip trimmedAudioClip(const AudioClip & clip, const SoundRange & sound, const AudioClipTiming & timing)
{
    //! Starting on the very first sound would shave the edge off its attack
    constexpr double LeadInSeconds { 0.005 };

    const double perTick = framesPerTick(clip, timing);
    if (perTick <= 0.0 || sound.endFrame <= sound.firstFrame) {
        return clip;
    }
    auto result = clip;
    result.frameCount = std::min<uint64_t>(clip.frameCount, sound.endFrame);
    const double leadIn = std::max(0.0, static_cast<double>(sound.firstFrame) - LeadInSeconds * clip.sampleRate);
    return withStartTick(result, static_cast<int64_t>(timing.startTick(clip)) + static_cast<int64_t>(std::floor(leadIn / perTick + TickEpsilon)), timing);
}

} // namespace noteahead
