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

#ifndef STEREO_PERCUSSIONS_PRESETS_HPP
#define STEREO_PERCUSSIONS_PRESETS_HPP

#include "../synth/synth_presets.hpp"

#include <vector>

namespace noteahead {

//! Factory presets for StereoPercussionsDevice: Init first, then the single hits for Manual mode,
//! then the patterns.
class StereoPercussionsPresets
{
public:
    static const std::vector<SynthPreset> & presets();
};

} // namespace noteahead

#endif // STEREO_PERCUSSIONS_PRESETS_HPP
