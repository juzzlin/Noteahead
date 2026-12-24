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

#include "multiband_compressor_keys.hpp"

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyBandThreshold(size_t bandIndex)
{
    return QString { "band%1Threshold" }.arg(bandIndex + 1);
}

QString xmlKeyBandRatio(size_t bandIndex)
{
    return QString { "band%1Ratio" }.arg(bandIndex + 1);
}

QString xmlKeyBandKnee(size_t bandIndex)
{
    return QString { "band%1Knee" }.arg(bandIndex + 1);
}

QString xmlKeyBandAttack(size_t bandIndex)
{
    return QString { "band%1Attack" }.arg(bandIndex + 1);
}

QString xmlKeyBandRelease(size_t bandIndex)
{
    return QString { "band%1Release" }.arg(bandIndex + 1);
}

QString xmlKeyBandMakeup(size_t bandIndex)
{
    return QString { "band%1Makeup" }.arg(bandIndex + 1);
}

QString xmlKeyBandBypass(size_t bandIndex)
{
    return QString { "band%1Bypass" }.arg(bandIndex + 1);
}

} // namespace NahdXml

} // namespace noteahead::Constants
