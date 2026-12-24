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

#ifndef ROOM_MICS_KEYS_HPP
#define ROOM_MICS_KEYS_HPP

#include <cstddef>

#include <QString>

namespace noteahead::Constants {

namespace RackEffectType {

QString roomMics();

} // namespace RackEffectType

namespace NahdXml {

QString xmlKeyRoomWidth();
QString xmlKeyRoomDepth();
QString xmlKeyRoomHeight();
QString xmlKeyWallMaterial();
QString xmlKeyFloorMaterial();
QString xmlKeyCeilingMaterial();
QString xmlKeySourceX();
QString xmlKeySourceY();
//! A mic pair's controls, the pair numbered from zero
QString xmlKeyMicX(size_t micIndex);
QString xmlKeyMicY(size_t micIndex);
QString xmlKeyMicSpacing(size_t micIndex);
QString xmlKeyMicAngle(size_t micIndex);
QString xmlKeyMicPattern(size_t micIndex);
QString xmlKeyMicLevel(size_t micIndex);

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // ROOM_MICS_KEYS_HPP
