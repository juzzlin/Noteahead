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

#ifndef WAVETABLE_SYNTH_KEYS_HPP
#define WAVETABLE_SYNTH_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyOsc1Pos();
QString xmlKeyOsc1Octave();
QString xmlKeyOsc1Pitch();
QString xmlKeyOsc1Level();

QString xmlKeyOsc2Pos();
QString xmlKeyOsc2Octave();
QString xmlKeyOsc2Pitch();
QString xmlKeyOsc2Level();
QString xmlKeyOsc2Sync();
QString xmlKeyOsc2Ring();

QString xmlKeyOsc3Pos();
QString xmlKeyOsc3Octave();
QString xmlKeyOsc3Pitch();
QString xmlKeyOsc3Level();
QString xmlKeyOsc3Sync();
QString xmlKeyOsc3Ring();
QString xmlKeyWavetableIndex();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // WAVETABLE_SYNTH_KEYS_HPP
