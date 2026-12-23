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

#ifndef AUDIO_BACKEND_HPP
#define AUDIO_BACKEND_HPP

namespace noteahead {

enum class AudioBackend
{
    Auto = 0,
    Alsa = 1,
    PulseAudio = 2,
    Jack = 3
};

//! What of the input device is recorded. Saved in the settings, so new values go last.
enum class AudioInputChannels
{
    Stereo = 0,
    Input1 = 1,
    Input2 = 2
};

enum class AudioFormat
{
    Wav = 0,
    Flac = 1
};

enum class BitDepth
{
    PCM_16 = 0,
    PCM_24 = 1,
    PCM_32 = 2,
    Float_32 = 3
};

enum class DitherMode
{
    Off = 0,
    Tpdf = 1,
    NoiseShaped = 2
};

} // namespace noteahead

#endif // AUDIO_BACKEND_HPP
