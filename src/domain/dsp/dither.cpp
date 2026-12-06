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

#include "dither.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr size_t SilenceBlankFrames { 256 };
// 3rd-order Lipshitz/Wannamaker E-weighted error-feedback coefficients: attenuates 1-5 kHz noise while
// staying unconditionally stable across 44.1-192 kHz with mild high-frequency rise.
constexpr std::array<double, 3> ShapeCoeffs { 1.623, -0.982, 0.109 };

uint64_t seedForChannel(size_t channel)
{
    return 0x9E3779B97F4A7C15ULL * static_cast<uint64_t>(channel + 1) ^ 0xD174E20012345678ULL;
}

uint64_t nextSplitMix64(uint64_t & state)
{
    state += 0x9E3779B97F4A7C15ULL;
    uint64_t z { state };
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

double nextUniform(uint64_t & state)
{
    // 53-bit precision uniform in [0.0, 1.0)
    return static_cast<double>(nextSplitMix64(state) >> 11) * (1.0 / 9007199254740992.0);
}

} // namespace

BitDepth Dither::effectiveBitDepth(BitDepth bitDepth, AudioFormat format)
{
    if (format == AudioFormat::Flac && (bitDepth == BitDepth::PCM_32 || bitDepth == BitDepth::Float_32)) {
        return BitDepth::PCM_24;
    }
    return bitDepth;
}

bool Dither::appliesTo(DitherMode mode, BitDepth effectiveBitDepth)
{
    return mode != DitherMode::Off && (effectiveBitDepth == BitDepth::PCM_16 || effectiveBitDepth == BitDepth::PCM_24);
}

void Dither::configure(DitherMode mode, BitDepth effectiveBitDepth, size_t channelCount)
{
    m_mode = mode;
    m_bitDepth = effectiveBitDepth;
    m_channels.resize(channelCount);
    reset();
}

void Dither::reset()
{
    for (size_t i = 0; i < m_channels.size(); i++) {
        m_channels[i].rngState = seedForChannel(i);
        m_channels[i].errorHistory = {};
        m_channels[i].zeroRunLength = 0;
    }
}

int32_t Dither::quantizeToPcmInt32(double sample, size_t channel)
{
    if (m_channels.empty()) {
        return 0;
    }
    if (channel >= m_channels.size()) {
        channel = 0;
    }
    auto & ch { m_channels[channel] };

    const int bits { m_bitDepth == BitDepth::PCM_24 ? 24 : 16 };
    const int64_t minInt { -(int64_t { 1 } << (bits - 1)) };
    const int64_t maxInt { (int64_t { 1 } << (bits - 1)) - 1 };
    const double scale { static_cast<double>(int64_t { 1 } << (bits - 1)) };
    const int shift { 32 - bits };

    if (sample == 0.0) {
        ch.zeroRunLength++;
        if (ch.zeroRunLength >= SilenceBlankFrames) {
            ch.errorHistory = {};
            return 0;
        }
    } else {
        ch.zeroRunLength = 0;
    }

    double shaped { sample * scale };
    if (m_mode == DitherMode::NoiseShaped) {
        const double feedback { ShapeCoeffs[0] * ch.errorHistory[0]
                                + ShapeCoeffs[1] * ch.errorHistory[1]
                                + ShapeCoeffs[2] * ch.errorHistory[2] };
        shaped -= feedback;
    }

    double dithered { shaped };
    if (m_mode != DitherMode::Off) {
        const double u1 { nextUniform(ch.rngState) };
        const double u2 { nextUniform(ch.rngState) };
        dithered += (u1 - u2);
    }

    const int64_t q { std::clamp<int64_t>(std::llround(dithered), minInt, maxInt) };

    if (m_mode == DitherMode::NoiseShaped) {
        // Clamp feedback error so full-scale saturation does not wind up the shaper filter.
        const double err { std::clamp(static_cast<double>(q) - shaped, -1.0, 1.0) };
        ch.errorHistory[2] = ch.errorHistory[1];
        ch.errorHistory[1] = ch.errorHistory[0];
        ch.errorHistory[0] = err;
    }

    return static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(q)) << shift);
}

} // namespace noteahead
