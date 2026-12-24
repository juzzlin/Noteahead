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

#include "magic_master_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "magic_master.hpp"
#include "magic_master_keys.hpp"

#include <utility>

namespace noteahead {

namespace {

struct PresetValues
{
    MagicMaster::EqProfile eqProfile;
    bool subClean;
    bool eq;
    bool multiband;
    bool stereo;
    bool clipper;
    bool limiter;
    double lowGainDb;
    double midGainDb;
    double highGainDb;
};

EffectPreset preset(std::string name, const PresetValues & values)
{
    namespace C = Constants::NahdXml;
    return EffectPreset {
        std::move(name),
        {
          { C::xmlKeyEqProfile().toStdString(), static_cast<float>(values.eqProfile) },
          { C::xmlKeySubCleanEnabled().toStdString(), values.subClean ? 1.0f : 0.0f },
          { C::xmlKeyEqEnabled().toStdString(), values.eq ? 1.0f : 0.0f },
          { C::xmlKeyMultibandEnabled().toStdString(), values.multiband ? 1.0f : 0.0f },
          { C::xmlKeyLowGain().toStdString(), MagicMaster::toneGainPosition(values.lowGainDb) },
          { C::xmlKeyMidGain().toStdString(), MagicMaster::toneGainPosition(values.midGainDb) },
          { C::xmlKeyHighGain().toStdString(), MagicMaster::toneGainPosition(values.highGainDb) },
          { C::xmlKeyStereoEnabled().toStdString(), values.stereo ? 1.0f : 0.0f },
          { C::xmlKeyClipperEnabled().toStdString(), values.clipper ? 1.0f : 0.0f },
          { C::xmlKeyLimiterEnabled().toStdString(), values.limiter ? 1.0f : 0.0f },
        }
    };
}

} // namespace

const EffectPresetList & MagicMasterPresets::presets()
{
    using Profile = MagicMaster::EqProfile;

    // Init first, as the way back; the rest alphabetical. Threshold & Ceiling are exempt from presets
    // so switching mastering style preserves the project's gain staging.
    static const EffectPresetList presets {
        { "Init", {} },
        preset("90s Eurodance", { Profile::Synthwave, true, true, true, true, true, true, 1.0, 1.5, -1.0 }),
        preset("Acoustic & Ambient", { Profile::AcousticAmbient, true, true, true, true, false, true, 0.0, 0.0, 0.0 }),
        preset("Bass Heavy", { Profile::ClubBass, true, true, true, true, true, true, 3.0, -1.0, 0.0 }),
        preset("Bright & Airy", { Profile::TranceAir, true, true, true, true, true, true, 0.0, -1.0, 2.0 }),
        preset("Classic Trance", { Profile::HouseWarm, true, true, true, true, true, true, 1.5, 0.5, -0.5 }),
        preset("Clip & Limit Only", { Profile::FlatPink, false, false, false, false, true, true, 0.0, 0.0, 0.0 }),
        preset("Deep House", { Profile::HouseWarm, true, true, true, true, false, true, 2.0, -0.5, -2.0 }),
        preset("Drum & Bass", { Profile::ClubBass, true, true, true, true, true, true, 3.0, -1.5, 1.0 }),
        preset("Festival Drop", { Profile::Festival, true, true, true, true, true, true, 3.0, -2.5, 1.5 }),
        preset("Hip-Hop & Trap", { Profile::HipHopTrap, true, true, true, true, true, true, 2.5, 0.5, 1.0 }),
        preset("Keep Mix Tone", { Profile::FlatPink, true, false, true, true, true, true, 0.0, 0.0, 0.0 }),
        preset("Lo-Fi Vintage", { Profile::LoFiVintage, true, true, true, true, true, true, -1.0, 1.5, -2.5 }),
        preset("Mix Bus Polish", { Profile::Edm, true, true, true, true, false, false, 0.5, 0.0, 0.0 }),
        preset("Modern EDM", { Profile::Edm, true, true, true, true, true, true, 1.0, -0.5, 0.0 }),
        preset("Peak Safety Only", { Profile::FlatPink, true, false, false, false, false, true, 0.0, 0.0, 0.0 }),
        preset("Pop & Vocal", { Profile::PopVocal, true, true, true, true, true, true, 0.5, 1.0, 0.5 }),
        preset("Punchy", { Profile::TechnoPunch, true, true, true, true, true, true, 2.0, 1.0, -0.5 }),
        preset("Punchy Open", { Profile::TechnoPunch, true, true, false, true, true, true, 2.0, 0.5, 0.0 }),
        preset("Synthwave", { Profile::Synthwave, true, true, true, true, true, true, 1.5, 0.5, -1.5 }),
        preset("Techno Raw", { Profile::TechnoPunch, true, true, true, false, true, true, 2.5, 1.0, -1.0 }),
        preset("Transparent", { Profile::FlatPink, true, true, true, true, false, true, 0.0, 0.0, 0.0 }),
        preset("Vinyl & Dynamic", { Profile::HouseWarm, true, true, false, true, false, true, 1.0, 0.5, -2.0 }),
    };
    return presets;
}

} // namespace noteahead
