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

#ifndef SYNTH_KEYS_HPP
#define SYNTH_KEYS_HPP

#include <cstddef>

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyMultiKeyTrack();
QString xmlKeyMultiLpfCutoff();
QString xmlKeyMultiLpfResonance();
QString xmlKeyMultiLpfSlope();
QString xmlKeyMultiHpfCutoff();
QString xmlKeyMultiHpfSlope();
QString xmlKeyMultiEngine();
QString xmlKeyMultiOctave();
QString xmlKeyVpmType();
QString xmlKeyVpmRatioOffset();
QString xmlKeyVpmFeedback();
QString xmlKeyVpmNoiseDepth();
QString xmlKeyVpmShapeModInt();
QString xmlKeyVpmModAttack();
QString xmlKeyVpmModDecay();
QString xmlKeyVpmModKeyTrack();
QString xmlKeyChorusRate();
QString xmlKeyChorusDepth();
QString xmlKeyChorusDelay();
QString xmlKeyChorusWidth();
QString xmlKeyChorusMix();
QString xmlKeyCrossModDepth();
QString xmlKeyVco1Octave();
QString xmlKeyVco1Shape();
QString xmlKeyVco1Roundness();
QString xmlKeyVco2Octave();
QString xmlKeyVco2Shape();
QString xmlKeyVco2Roundness();
QString xmlKeyVco2Ring();
QString xmlKeyVco3Octave();
QString xmlKeyVco3Shape();
QString xmlKeyVco3Roundness();
QString xmlKeyVco3Sync();
QString xmlKeyVco4Waveform();
QString xmlKeyVco4Octave();
QString xmlKeyVco4Pitch();
QString xmlKeyVco4Shape();
QString xmlKeyVco4Roundness();
QString xmlKeyVco4Sync();

//! Per-oscillator tone filters, indexed from zero. Each VCO has a low pass and a high pass of its
//! own, ahead of the mix and of the filter section the whole voice runs through.
QString xmlKeyVcoLpfCutoff(size_t vcoIndex);
QString xmlKeyVcoHpfCutoff(size_t vcoIndex);
QString xmlKeyVcoLpfResonance(size_t vcoIndex);
QString xmlKeyVcoLpfSlope(size_t vcoIndex);
QString xmlKeyVcoHpfSlope(size_t vcoIndex);

QString xmlKeyMultiMode();
QString xmlKeyMultiShape();
QString xmlKeyMultiLevel();

QString xmlKeyMixLevel1();
QString xmlKeyMixLevel2();
QString xmlKeyMixLevel3();
QString xmlKeyMixLevel4();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // SYNTH_KEYS_HPP
