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

#ifndef DITHER_HPP
#define DITHER_HPP

#include "../../common/audio_backend.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace noteahead {

//! Deterministic per-channel TPDF and 3rd-order psychoacoustic noise-shaped quantizer for 16- and 24-bit PCM export.
class Dither
{
public:
    //! Resolves the effective PCM bit depth after format constraints (FLAC clamps 32-bit modes to 24-bit).
    static BitDepth effectiveBitDepth(BitDepth bitDepth, AudioFormat format);

    //! Returns true when dithering should be applied for @p mode and @p effectiveBitDepth.
    static bool appliesTo(DitherMode mode, BitDepth effectiveBitDepth);

    //! Configures the quantizer for @p mode, @p effectiveBitDepth, and @p channelCount, and resets state.
    void configure(DitherMode mode, BitDepth effectiveBitDepth, size_t channelCount);

    //! Resets deterministic PRNG seeds and error-feedback state for reproducible renders.
    void reset();

    //! Dithers (and optionally noise-shapes) @p sample on @p channel, returning left-aligned signed 32-bit PCM.
    int32_t quantizeToPcmInt32(double sample, size_t channel);

private:
    struct ChannelState
    {
        uint64_t rngState { 0 };
        std::array<double, 3> errorHistory {};
        size_t zeroRunLength { 0 };
    };

    DitherMode m_mode { DitherMode::Off };
    BitDepth m_bitDepth { BitDepth::PCM_16 };
    std::vector<ChannelState> m_channels;
};

} // namespace noteahead

#endif // DITHER_HPP
