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

#include "audio_clip_shape.hpp"

#include "../../domain/dsp/audio_clip_player.hpp"

#include <algorithm>

namespace noteahead {

namespace {

//! What a pixel covers at least, a cycle of a low note: with less, a bass draws as a comb
constexpr double MinPixelSeconds { 0.02 };

} // namespace

bool AudioClipShape::isMissing() const
{
    return waveform && waveform->peaks.empty();
}

std::optional<WaveformPeak> AudioClipShape::peakAt(double centerFrame, double framesPerPixel) const
{
    if (!waveform) {
        return {};
    }
    const double reach = std::max(framesPerPixel, MinPixelSeconds * sampleRate) / 2.0;
    const auto peak = waveform->peak(std::max(startFrame, centerFrame - reach), std::min(endFrame, centerFrame + reach));
    if (!peak) {
        return {};
    }
    const double level = gain * AudioClipPlayer::fadeLevel(centerFrame, startFrame, endFrame, fadeInFrames, fadeOutFrames);
    return WaveformPeak { static_cast<float>(std::clamp(peak->min * level, -1.0, 0.0)), static_cast<float>(std::clamp(peak->max * level, 0.0, 1.0)) };
}

} // namespace noteahead
