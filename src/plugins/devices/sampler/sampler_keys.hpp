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

#ifndef SAMPLER_KEYS_HPP
#define SAMPLER_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyNormalize();
QString xmlKeyHoldTime();
QString xmlKeyPadParameterPrefix();
QString xmlKeyAttackTime();

QString xmlKeySample();
QString xmlKeySamples();
QString xmlKeyEmbedWaveData();
QString xmlKeyStartOffset();
QString xmlKeyEndOffset();
QString xmlKeyReverse();
QString xmlKeyLoop();
QString xmlKeyLoopStart();
QString xmlKeyChokeGroup();
QString xmlKeyMono();

QString embeddedDataPathPrefix();
QString xmlValueSamplers();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // SAMPLER_KEYS_HPP
