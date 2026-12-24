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

#ifndef KICK_SYNTH_EDM_KEYS_HPP
#define KICK_SYNTH_EDM_KEYS_HPP

#include <cstddef>

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyBeaterLevel();
QString xmlKeyBeaterTune();
QString xmlKeyBeaterDecay();
QString xmlKeyBeaterSpread();
QString xmlKeyBeaterDrop();
QString xmlKeyBeaterEnabled();
QString xmlKeyBodyLevel();
QString xmlKeyBodyEnabled();
QString xmlKeyClickLevel();
QString xmlKeyClickEnabled();
QString xmlKeyClickNoise();
QString xmlKeyClickTone();
QString xmlKeyClickLength();
QString xmlKeyPitchCurve();
QString xmlKeyPolarity();
//! What a Kick Synth EDM layer's parameter keys start with: "layerA_" for the first layer
QString xmlKeyLayerPrefix(size_t layer);

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // KICK_SYNTH_EDM_KEYS_HPP
