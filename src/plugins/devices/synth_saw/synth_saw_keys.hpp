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

#ifndef SYNTH_SAW_KEYS_HPP
#define SYNTH_SAW_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

QString synthSawDeviceName();

namespace NahdXml {

QString xmlKeyModelMorph();
QString xmlKeyCharacter();
QString xmlKeySpectralTilt();
QString xmlKeyHarmonicLimit();
QString xmlKeyOddEven();
QString xmlKeyUnisonWidth();
QString xmlKeyUnisonBlend();
QString xmlKeyFilterWidth();
QString xmlKeyFilterEnvAmount();
QString xmlKeyVelocityToFilter();
QString xmlKeyFilterAttack();
QString xmlKeyFilterDecay();
QString xmlKeyFilterSustain();
QString xmlKeyFilterRelease();
QString xmlKeyFilterCurve();
QString xmlKeyMod1Rate();
QString xmlKeyMod1Amount();
QString xmlKeyMod1Delay();
QString xmlKeyMod1Fade();
QString xmlKeyMod2Rate();
QString xmlKeyMod2Amount();
QString xmlKeyMod2Delay();
QString xmlKeyMod2Fade();
QString xmlKeySubWaveform();
QString xmlKeyPhaseMode();
QString xmlKeyUnisonVoices();
QString xmlKeyFilterModel();
QString xmlKeyMod1Source();
QString xmlKeyMod1Waveform();
QString xmlKeyMod1Dest();
QString xmlKeyMod2Source();
QString xmlKeyMod2Waveform();
QString xmlKeyMod2Dest();
QString xmlKeyOscOctave();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // SYNTH_SAW_KEYS_HPP
