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

#include "sampler_keys.hpp"

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyNormalize()
{
    return "normalize";
}

QString xmlKeyHoldTime()
{
    return "holdTime";
}

QString xmlKeyPadParameterPrefix()
{
    return "pad";
}

QString xmlKeyAttackTime()
{
    return "attackTime";
}

QString xmlKeySample()
{
    return "Sample";
}

QString xmlKeySamples()
{
    return "Samples";
}

QString xmlKeyEmbedWaveData()
{
    return "embedWaveData";
}

QString xmlKeyStartOffset()
{
    return "startOffset";
}

QString xmlKeyEndOffset()
{
    return "endOffset";
}

QString xmlKeyReverse()
{
    return "reverse";
}

QString xmlKeyLoop()
{
    return "loop";
}

QString xmlKeyLoopStart()
{
    return "loopStart";
}

QString xmlKeyChokeGroup()
{
    return "chokeGroup";
}

QString xmlKeyMono()
{
    return "mono";
}

QString embeddedDataPathPrefix()
{
    return "nahd://";
}

QString xmlValueSamplers()
{
    return "Samplers";
}

} // namespace NahdXml

} // namespace noteahead::Constants
