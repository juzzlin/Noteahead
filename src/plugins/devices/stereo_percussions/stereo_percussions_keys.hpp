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

#ifndef STEREO_PERCUSSIONS_KEYS_HPP
#define STEREO_PERCUSSIONS_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyPitchRandom();
QString xmlKeyDecayRandom();
QString xmlKeyColorRandom();
QString xmlKeyLevelRandom();
QString xmlKeyTimingRandom();
QString xmlKeySteps();
QString xmlKeyPulses();
QString xmlKeyRotate();
QString xmlKeyStepMaskLow();
QString xmlKeyStepMaskHigh();
QString xmlKeyProbability();
QString xmlKeyRatchet();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // STEREO_PERCUSSIONS_KEYS_HPP
