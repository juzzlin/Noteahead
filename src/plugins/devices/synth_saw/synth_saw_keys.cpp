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

#include "synth_saw_keys.hpp"

namespace noteahead::Constants {

QString synthSawDeviceName()
{
    return "Noteahead SynthSaw";
}

namespace NahdXml {

QString xmlKeyModelMorph()
{
    return "modelMorph";
}

QString xmlKeyCharacter()
{
    return "character";
}

QString xmlKeySpectralTilt()
{
    return "spectralTilt";
}

QString xmlKeyHarmonicLimit()
{
    return "harmonicLimit";
}

QString xmlKeyOddEven()
{
    return "oddEven";
}

QString xmlKeyUnisonWidth()
{
    return "unisonWidth";
}

QString xmlKeyUnisonBlend()
{
    return "unisonBlend";
}

QString xmlKeyFilterWidth()
{
    return "filterWidth";
}

QString xmlKeyFilterEnvAmount()
{
    return "filterEnvAmount";
}

QString xmlKeyVelocityToFilter()
{
    return "velocityToFilter";
}

QString xmlKeyFilterAttack()
{
    return "filterAttack";
}

QString xmlKeyFilterDecay()
{
    return "filterDecay";
}

QString xmlKeyFilterSustain()
{
    return "filterSustain";
}

QString xmlKeyFilterRelease()
{
    return "filterRelease";
}

QString xmlKeyFilterCurve()
{
    return "filterCurve";
}

QString xmlKeyMod1Rate()
{
    return "mod1Rate";
}

QString xmlKeyMod1Amount()
{
    return "mod1Amount";
}

QString xmlKeyMod1Delay()
{
    return "mod1Delay";
}

QString xmlKeyMod1Fade()
{
    return "mod1Fade";
}

QString xmlKeyMod2Rate()
{
    return "mod2Rate";
}

QString xmlKeyMod2Amount()
{
    return "mod2Amount";
}

QString xmlKeyMod2Delay()
{
    return "mod2Delay";
}

QString xmlKeyMod2Fade()
{
    return "mod2Fade";
}

QString xmlKeySubWaveform()
{
    return "subWaveform";
}

QString xmlKeyPhaseMode()
{
    return "phaseMode";
}

QString xmlKeyUnisonVoices()
{
    return "unisonVoices";
}

QString xmlKeyFilterModel()
{
    return "filterModel";
}

QString xmlKeyMod1Source()
{
    return "mod1Source";
}

QString xmlKeyMod1Waveform()
{
    return "mod1Waveform";
}

QString xmlKeyMod1Dest()
{
    return "mod1Dest";
}

QString xmlKeyMod2Source()
{
    return "mod2Source";
}

QString xmlKeyMod2Waveform()
{
    return "mod2Waveform";
}

QString xmlKeyMod2Dest()
{
    return "mod2Dest";
}

QString xmlKeyOscOctave()
{
    return "oscOctave";
}

} // namespace NahdXml

} // namespace noteahead::Constants
