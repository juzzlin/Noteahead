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

#ifndef KICK_SYNTH_FM_PRESETS_HPP
#define KICK_SYNTH_FM_PRESETS_HPP

#include <map>
#include <string>
#include <vector>

namespace noteahead {

struct KickSynthFmPreset
{
    std::string name;
    std::map<std::string, float> parameters;
};

//! Factory presets for KickSynthFmDevice: Init first, followed by 20 FM kick presets.
class KickSynthFmPresets
{
public:
    static const std::vector<KickSynthFmPreset> & presets();
};

} // namespace noteahead

#endif // KICK_SYNTH_FM_PRESETS_HPP
