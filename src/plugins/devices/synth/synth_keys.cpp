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

#include "synth_keys.hpp"

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyMultiKeyTrack()
{
    return "multiKeyTrack";
}

QString xmlKeyMultiLpfCutoff()
{
    return "multiLpfCutoff";
}

QString xmlKeyMultiLpfResonance()
{
    return "multiLpfResonance";
}

QString xmlKeyMultiLpfSlope()
{
    return "multiLpfSlope";
}

QString xmlKeyMultiHpfCutoff()
{
    return "multiHpfCutoff";
}

QString xmlKeyMultiHpfSlope()
{
    return "multiHpfSlope";
}

QString xmlKeyMultiEngine()
{
    return "multiEngine";
}

QString xmlKeyMultiOctave()
{
    return "multiOctave";
}

QString xmlKeyVpmType()
{
    return "vpmType";
}

QString xmlKeyVpmRatioOffset()
{
    return "vpmRatioOffset";
}

QString xmlKeyVpmFeedback()
{
    return "vpmFeedback";
}

QString xmlKeyVpmNoiseDepth()
{
    return "vpmNoiseDepth";
}

QString xmlKeyVpmShapeModInt()
{
    return "vpmShapeModInt";
}

QString xmlKeyVpmModAttack()
{
    return "vpmModAttack";
}

QString xmlKeyVpmModDecay()
{
    return "vpmModDecay";
}

QString xmlKeyVpmModKeyTrack()
{
    return "vpmModKeyTrack";
}

QString xmlKeyChorusRate()
{
    return "chorusRate";
}

QString xmlKeyChorusDepth()
{
    return "chorusDepth";
}

QString xmlKeyChorusDelay()
{
    return "chorusDelay";
}

QString xmlKeyChorusWidth()
{
    return "chorusWidth";
}

QString xmlKeyChorusMix()
{
    return "chorusMix";
}

QString xmlKeyCrossModDepth()
{
    return "crossModDepth";
}

QString xmlKeyVco1Octave()
{
    return "vco1Octave";
}

QString xmlKeyVco1Shape()
{
    return "vco1Shape";
}

QString xmlKeyVco1Roundness()
{
    return "vco1Roundness";
}

QString xmlKeyVco2Octave()
{
    return "vco2Octave";
}

QString xmlKeyVco2Shape()
{
    return "vco2Shape";
}

QString xmlKeyVco2Roundness()
{
    return "vco2Roundness";
}

QString xmlKeyVco2Ring()
{
    return "vco2Ring";
}

QString xmlKeyVco3Octave()
{
    return "vco3Octave";
}

QString xmlKeyVco3Shape()
{
    return "vco3Shape";
}

QString xmlKeyVco3Roundness()
{
    return "vco3Roundness";
}

QString xmlKeyVco3Sync()
{
    return "vco3Sync";
}

QString xmlKeyVco4Waveform()
{
    return "vco4Waveform";
}

QString xmlKeyVco4Octave()
{
    return "vco4Octave";
}

QString xmlKeyVco4Pitch()
{
    return "vco4Pitch";
}

QString xmlKeyVco4Shape()
{
    return "vco4Shape";
}

QString xmlKeyVco4Roundness()
{
    return "vco4Roundness";
}

QString xmlKeyVco4Sync()
{
    return "vco4Sync";
}

QString xmlKeyVcoLpfCutoff(size_t vcoIndex)
{
    return QString { "vco%1LpfCutoff" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoHpfCutoff(size_t vcoIndex)
{
    return QString { "vco%1HpfCutoff" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoLpfResonance(size_t vcoIndex)
{
    return QString { "vco%1LpfResonance" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoLpfSlope(size_t vcoIndex)
{
    return QString { "vco%1LpfSlope" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoHpfSlope(size_t vcoIndex)
{
    return QString { "vco%1HpfSlope" }.arg(vcoIndex + 1);
}

QString xmlKeyMultiMode()
{
    return "multiMode";
}

QString xmlKeyMultiShape()
{
    return "multiShape";
}

QString xmlKeyMultiLevel()
{
    return "multiLevel";
}

QString xmlKeyMixLevel1()
{
    return "mixLevel1";
}

QString xmlKeyMixLevel2()
{
    return "mixLevel2";
}

QString xmlKeyMixLevel3()
{
    return "mixLevel3";
}

QString xmlKeyMixLevel4()
{
    return "mixLevel4";
}

} // namespace NahdXml

} // namespace noteahead::Constants
