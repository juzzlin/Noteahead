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

#include "kick_synth_edm_keys.hpp"

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyBeaterLevel()
{
    return "beaterLevel";
}

QString xmlKeyBeaterTune()
{
    return "beaterTune";
}

QString xmlKeyBeaterDecay()
{
    return "beaterDecay";
}

QString xmlKeyBeaterSpread()
{
    return "beaterSpread";
}

QString xmlKeyBeaterDrop()
{
    return "beaterDrop";
}

QString xmlKeyBeaterEnabled()
{
    return "beaterEnabled";
}

QString xmlKeyBodyLevel()
{
    return "bodyLevel";
}

QString xmlKeyBodyEnabled()
{
    return "bodyEnabled";
}

QString xmlKeyClickLevel()
{
    return "clickLevel";
}

QString xmlKeyClickEnabled()
{
    return "clickEnabled";
}

QString xmlKeyClickNoise()
{
    return "clickNoise";
}

QString xmlKeyClickTone()
{
    return "clickTone";
}

QString xmlKeyClickLength()
{
    return "clickLength";
}

QString xmlKeyPitchCurve()
{
    return "pitchCurve";
}

QString xmlKeyPolarity()
{
    return "polarity";
}

QString xmlKeyLayerPrefix(size_t layer)
{
    return QString { "layer%1_" }.arg(QChar { static_cast<char16_t>(u'A' + layer) });
}

} // namespace NahdXml

} // namespace noteahead::Constants
