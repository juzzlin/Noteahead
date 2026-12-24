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

#include "compressor_vca_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "compressor_vca.hpp"

#include <utility>

namespace noteahead {

namespace {

struct PresetValues
{
    double thresholdDb;
    double makeupDb;
    CompressorVca::Ratio ratio;
    CompressorVca::Attack attack;
    CompressorVca::ReleaseMode releaseMode;
    CompressorVca::Release release;
    double lowCutHz;
    float drive;
    bool stereoLink;
    float mix;
};

EffectPreset preset(std::string name, const PresetValues & values)
{
    namespace C = Constants::NahdXml;
    return EffectPreset {
        std::move(name),
        {
          { C::xmlKeyThreshold().toStdString(), CompressorVca::thresholdPosition(values.thresholdDb) },
          { C::xmlKeyMakeup().toStdString(), CompressorVca::makeupPosition(values.makeupDb) },
          { C::xmlKeyRatio().toStdString(), static_cast<float>(values.ratio) },
          { C::xmlKeyAttack().toStdString(), static_cast<float>(values.attack) },
          { C::xmlKeyMode().toStdString(), static_cast<float>(values.releaseMode) },
          { C::xmlKeyRelease().toStdString(), static_cast<float>(values.release) },
          { C::xmlKeyHpfCutoff().toStdString(), CompressorVca::lowCutPosition(values.lowCutHz) },
          { C::xmlKeyDrive().toStdString(), values.drive },
          { C::xmlKeyStereoLink().toStdString(), values.stereoLink ? 1.0f : 0.0f },
          { C::xmlKeyMix().toStdString(), values.mix },
        }
    };
}

} // namespace

const EffectPresetList & CompressorVcaPresets::presets()
{
    using Ratio = CompressorVca::Ratio;
    using Attack = CompressorVca::Attack;
    using Release = CompressorVca::Release;
    using ReleaseMode = CompressorVca::ReleaseMode;

    // Init first, as the way back; the rest alphabetical
    static const EffectPresetList presets {
        { "Init", {} },
        preset("Drum Bus Parallel", { -28.0, 6.0, Ratio::TenToOne, Attack::Ms10, ReleaseMode::Manual, Release::Ms100, 80.0, 0.45f, true, 0.45f }),
        preset("Drum Bus Punch", { -22.0, 3.0, Ratio::FourToOne, Attack::Ms30, ReleaseMode::Manual, Release::Ms100, 70.0, 0.35f, true, 1.0f }),
        preset("EDM Bus Glue", { -20.0, 2.0, Ratio::TwoToOne, Attack::Ms10, ReleaseMode::BpmAuto, Release::Ms300, 110.0, 0.20f, true, 1.0f }),
        preset("Master Clean", { -18.0, 1.5, Ratio::TwoToOne, Attack::Ms30, ReleaseMode::ClassicAuto, Release::Ms300, 90.0, 0.00f, true, 1.0f }),
        preset("Mix Bus Classic", { -20.0, 2.5, Ratio::FourToOne, Attack::Ms10, ReleaseMode::ClassicAuto, Release::Ms300, 80.0, 0.25f, true, 1.0f }),
        preset("Overhead Wide", { -22.0, 3.0, Ratio::FourToOne, Attack::Ms10, ReleaseMode::Manual, Release::Ms300, 120.0, 0.15f, false, 1.0f }),
        preset("Synth Bus Cohesion", { -22.0, 2.0, Ratio::TwoToOne, Attack::Ms3, ReleaseMode::Manual, Release::Ms300, 60.0, 0.20f, true, 1.0f }),
    };
    return presets;
}

} // namespace noteahead
