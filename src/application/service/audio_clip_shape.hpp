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

#ifndef AUDIO_CLIP_SHAPE_HPP
#define AUDIO_CLIP_SHAPE_HPP

#include "../../domain/dsp/waveform_peaks.hpp"
#include "audio_clip_service.hpp"

#include <cstdint>
#include <optional>

namespace noteahead {

//! What a clip looks like where it is drawn: its waveform as it is heard, gain and fades included.
struct AudioClipShape
{
    //! Nothing while the file is being read, and without peaks if it cannot be
    AudioClipService::WaveformS waveform;
    //! The stretch drawn, in the file's frames
    double startFrame { 0.0 };
    double endFrame { 0.0 };
    uint32_t sampleRate { 0 };
    double gain { 1.0 };
    double fadeInFrames { 0.0 };
    double fadeOutFrames { 0.0 };

    bool isMissing() const;
    //! The extremes of the pixel around @p centerFrame, from -1 to 0 and from 0 to 1. Nothing where
    //! the file has no audio.
    std::optional<WaveformPeak> peakAt(double centerFrame, double framesPerPixel) const;
};

} // namespace noteahead

#endif // AUDIO_CLIP_SHAPE_HPP
