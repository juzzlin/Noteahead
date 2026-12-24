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

#include "room_mics_keys.hpp"

namespace noteahead::Constants {

namespace RackEffectType {

QString roomMics()
{
    return "roommics";
}

} // namespace RackEffectType

namespace NahdXml {

QString xmlKeyRoomWidth()
{
    return "roomWidth";
}

QString xmlKeyRoomDepth()
{
    return "roomDepth";
}

QString xmlKeyRoomHeight()
{
    return "roomHeight";
}

QString xmlKeyWallMaterial()
{
    return "wallMaterial";
}

QString xmlKeyFloorMaterial()
{
    return "floorMaterial";
}

QString xmlKeyCeilingMaterial()
{
    return "ceilingMaterial";
}

QString xmlKeySourceX()
{
    return "sourceX";
}

QString xmlKeySourceY()
{
    return "sourceY";
}

QString xmlKeyMicX(size_t micIndex)
{
    return QString { "mic%1X" }.arg(micIndex + 1);
}

QString xmlKeyMicY(size_t micIndex)
{
    return QString { "mic%1Y" }.arg(micIndex + 1);
}

QString xmlKeyMicSpacing(size_t micIndex)
{
    return QString { "mic%1Spacing" }.arg(micIndex + 1);
}

QString xmlKeyMicAngle(size_t micIndex)
{
    return QString { "mic%1Angle" }.arg(micIndex + 1);
}

QString xmlKeyMicPattern(size_t micIndex)
{
    return QString { "mic%1Pattern" }.arg(micIndex + 1);
}

QString xmlKeyMicLevel(size_t micIndex)
{
    return QString { "mic%1Level" }.arg(micIndex + 1);
}

} // namespace NahdXml

} // namespace noteahead::Constants
