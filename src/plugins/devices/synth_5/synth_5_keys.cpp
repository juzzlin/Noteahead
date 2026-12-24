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

#include "synth_5_keys.hpp"

namespace noteahead::Constants {

QString synth5DeviceName()
{
    return "Noteahead Synth5";
}

namespace NahdXml {

QString xmlKeyVco2SawEnabled()
{
    return "vco2SawEnabled";
}

QString xmlKeyVco2TriangleEnabled()
{
    return "vco2TriangleEnabled";
}

QString xmlKeyVco2PulseEnabled()
{
    return "vco2PulseEnabled";
}

QString xmlKeyVco2PulseWidth()
{
    return "vco2PulseWidth";
}

QString xmlKeyVco2KeyboardControl()
{
    return "vco2KeyboardControl";
}

QString xmlKeyPolyModFilterEnv()
{
    return "polyModFilterEnv";
}

QString xmlKeyPolyModOscB()
{
    return "polyModOscB";
}

QString xmlKeyPolyModFreqA()
{
    return "polyModFreqA";
}

QString xmlKeyPolyModPwA()
{
    return "polyModPwA";
}

QString xmlKeyPolyModFilter()
{
    return "polyModFilter";
}

QString xmlKeyLfoSawEnabled()
{
    return "lfoSawEnabled";
}

QString xmlKeyLfoTriangleEnabled()
{
    return "lfoTriangleEnabled";
}

QString xmlKeyLfoSquareEnabled()
{
    return "lfoSquareEnabled";
}

QString xmlKeyWheelModFreqA()
{
    return "wheelModFreqA";
}

QString xmlKeyWheelModFreqB()
{
    return "wheelModFreqB";
}

QString xmlKeyWheelModPwA()
{
    return "wheelModPwA";
}

QString xmlKeyWheelModPwB()
{
    return "wheelModPwB";
}

QString xmlKeyUnison()
{
    return "unison";
}

} // namespace NahdXml

} // namespace noteahead::Constants
