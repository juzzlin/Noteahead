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

#include "de_esser_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "de_esser.hpp"

#include <utility>

namespace noteahead {

namespace {

struct PresetValues
{
    DeEsser::FilterType filterType;
    DeEsser::DetectorMode detectorMode;
    double frequencyHz;
    double q;
    double thresholdDb;
    double rangeDb;
    double ratio;
    double attackMs;
    double releaseMs;
    DeEsser::StereoMode stereoMode;
};

EffectPreset preset(std::string name, const PresetValues & values)
{
    namespace C = Constants::NahdXml;
    return EffectPreset {
        std::move(name),
        {
          { C::xmlKeyFilterType().toStdString(), static_cast<float>(values.filterType) },
          { C::xmlKeyMode().toStdString(), static_cast<float>(values.detectorMode) },
          { C::xmlKeyFrequency().toStdString(), DeEsser::frequencyPosition(values.frequencyHz) },
          { C::xmlKeyQ().toStdString(), DeEsser::qPosition(values.q) },
          { C::xmlKeyThreshold().toStdString(), DeEsser::thresholdPosition(values.thresholdDb) },
          { C::xmlKeyRange().toStdString(), DeEsser::rangePosition(values.rangeDb) },
          { C::xmlKeyRatio().toStdString(), DeEsser::ratioPosition(values.ratio) },
          { C::xmlKeyAttack().toStdString(), DeEsser::attackPosition(values.attackMs) },
          { C::xmlKeyRelease().toStdString(), DeEsser::releasePosition(values.releaseMs) },
          { C::xmlKeyStereoMode().toStdString(), static_cast<float>(values.stereoMode) },
        }
    };
}

} // namespace

const EffectPresetList & DeEsserPresets::presets()
{
    using Filter = DeEsser::FilterType;
    using Detector = DeEsser::DetectorMode;
    using Stereo = DeEsser::StereoMode;

    // Init first, as the way back; the rest alphabetical
    static const EffectPresetList presets {
        { "Init", {} },
        preset("Drum Bus Overheads", { Filter::SplitBand, Detector::Relative, 7500.0, 2.0, -14.0, 6.0, 3.5, 0.25, 55.0, Stereo::DualMono }),
        preset("Female Vocal", { Filter::Bell, Detector::Relative, 7200.0, 2.2, -17.0, 8.0, 4.5, 0.4, 35.0, Stereo::Linked }),
        preset("FM / Acid Resonance", { Filter::Bell, Detector::Relative, 3200.0, 3.0, -16.0, 10.0, 6.0, 0.2, 45.0, Stereo::Linked }),
        preset("Harsh Synth Lead", { Filter::Bell, Detector::Absolute, 4200.0, 2.5, -24.0, 9.0, 5.0, 0.4, 60.0, Stereo::Linked }),
        preset("Hi-Hat / Cymbal Smooth", { Filter::SplitBand, Detector::Absolute, 8500.0, 2.0, -22.0, 8.0, 4.0, 0.2, 50.0, Stereo::DualMono }),
        preset("Male Vocal", { Filter::Bell, Detector::Relative, 4800.0, 2.0, -18.0, 8.0, 4.5, 0.5, 45.0, Stereo::Linked }),
        preset("Mix Bus Mid Vocal", { Filter::SplitBand, Detector::Relative, 6500.0, 2.0, -15.0, 4.0, 3.0, 0.5, 35.0, Stereo::Mid }),
        preset("Snare / Clap Bite", { Filter::Bell, Detector::Absolute, 3800.0, 1.8, -20.0, 7.0, 4.0, 0.15, 35.0, Stereo::Linked }),
        preset("Speech Synth Tamer", { Filter::Bell, Detector::Relative, 5500.0, 1.6, -20.0, 10.0, 5.0, 0.3, 35.0, Stereo::Linked }),
        preset("Supersaw Fizz Control", { Filter::SplitBand, Detector::Absolute, 7000.0, 2.0, -20.0, 6.0, 3.5, 0.5, 75.0, Stereo::Side }),
        preset("Vocal Gentle", { Filter::SplitBand, Detector::Relative, 6000.0, 2.0, -18.0, 6.0, 4.0, 0.5, 40.0, Stereo::Linked }),
        preset("Wideband Classic", { Filter::Wideband, Detector::Relative, 6500.0, 1.8, -16.0, 6.0, 4.0, 0.5, 40.0, Stereo::Linked }),
    };
    return presets;
}

} // namespace noteahead
