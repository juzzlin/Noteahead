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

#include "ju_synth_08_keys.hpp"

namespace noteahead::Constants {

QString juSynth08DeviceName()
{
    return "Noteahead JU Synth 08";
}

namespace NahdXml {

QString xmlKeyCrossMod()
{
    return "crossMod";
}

QString xmlKeyPitchEnvDepth()
{
    return "pitchEnvDepth";
}

QString xmlKeyPitchEnvTarget()
{
    return "pitchEnvTarget";
}

QString xmlKeyVcfEnvSource()
{
    return "vcfEnvSource";
}

QString xmlKeyVcfSlope()
{
    return "vcfSlope";
}

QString xmlKeyVcaLfoDepth()
{
    return "vcaLfoDepth";
}

QString xmlKeyEnv1KeyFollow()
{
    return "env1KeyFollow";
}

QString xmlKeyEnv2KeyFollow()
{
    return "env2KeyFollow";
}

QString xmlKeyDelayLevel()
{
    return "delayLevel";
}

} // namespace NahdXml

} // namespace noteahead::Constants
