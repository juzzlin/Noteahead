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

#ifndef SYNTH_5_KEYS_HPP
#define SYNTH_5_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

QString synth5DeviceName();

namespace NahdXml {

QString xmlKeyVco2SawEnabled();
QString xmlKeyVco2TriangleEnabled();
QString xmlKeyVco2PulseEnabled();
QString xmlKeyVco2PulseWidth();
QString xmlKeyVco2KeyboardControl();
QString xmlKeyPolyModFilterEnv();
QString xmlKeyPolyModOscB();
QString xmlKeyPolyModFreqA();
QString xmlKeyPolyModPwA();
QString xmlKeyPolyModFilter();
QString xmlKeyLfoSawEnabled();
QString xmlKeyLfoTriangleEnabled();
QString xmlKeyLfoSquareEnabled();
QString xmlKeyWheelModFreqA();
QString xmlKeyWheelModFreqB();
QString xmlKeyWheelModPwA();
QString xmlKeyWheelModPwB();
QString xmlKeyUnison();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // SYNTH_5_KEYS_HPP
