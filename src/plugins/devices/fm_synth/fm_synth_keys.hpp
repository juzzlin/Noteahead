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

#ifndef FM_SYNTH_KEYS_HPP
#define FM_SYNTH_KEYS_HPP

#include <cstddef>

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyOperatorDetune(size_t operatorIndex);
QString xmlKeyOperatorVelocitySensitivity(size_t operatorIndex);
QString xmlKeyOperatorKeyScale(size_t operatorIndex);
QString xmlKeyOperatorSustain(size_t operatorIndex);

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // FM_SYNTH_KEYS_HPP
