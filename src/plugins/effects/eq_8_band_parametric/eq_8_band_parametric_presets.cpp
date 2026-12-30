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

#include "eq_8_band_parametric_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/dsp/svf_filter.hpp"
#include "eq_8_band_parametric_keys.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace noteahead {

namespace {

// Every patch below is written in the units it is thought in -- hertz, decibels, Q -- and converted
// to knob positions here. Writing them as positions directly is how a table like this goes wrong:
// the frequency knob is logarithmic and the Q knob exponential, so a plausible-looking number lands
// nowhere near the frequency it was meant to name.

//! Knob position for a band centre. The EQ maps this knob logarithmically over 20 Hz to 20 kHz.
float freq(double hz)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapLogFrequency(hz, 20.0, 20000.0), 0.0, 1.0));
}

//! Knob position for a band gain, which runs linearly from -24 dB to +24 dB about a flat centre.
float gain(double db)
{
    return static_cast<float>(std::clamp((db + 24.0) / 48.0, 0.0, 1.0));
}

//! Knob position for a band Q, which the EQ maps exponentially over 0.1 to 10.
float resonance(double q)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapExponential(q, 0.1, 10.0), 0.0, 1.0));
}

//! Q of a bell whose -3 dB bandwidth is \a octaves wide.
//!
//! Worth having rather than a literal: "a one-octave bell", which is what these presets are written
//! against throughout, is Q of about 1.41 and not the 1.0 the phrase invites.
double bellQForOctaves(double octaves)
{
    const auto ratio = std::pow(2.0, octaves);
    return std::sqrt(ratio) / (ratio - 1.0);
}

//! Maximally flat: -3 dB at the corner, with no dip below it or peak above it.
//!
//! 12 dB/octave is used as the general starting-point slope, while 24 dB/octave is used on kick
//! and bass presets for tight sub-rumble cleanup; 48 dB/octave is also available per band via Slope.
constexpr double HighPassQ = 0.70711;

//! Standard flat shelf. Higher would put a dip below the corner and a bump above it.
constexpr double ShelfQ = 0.70711;

struct Band
{
    SvfFilter::Type type { SvfFilter::Type::Bypass };
    double hz { 1000.0 };
    double db { 0.0 };
    double q { 0.70711 };
    int slope { 0 };
};

//! A one-octave bell, the shape the source notes prescribe wherever they do not give a Q.
Band bell(double hz, double db)
{
    return { SvfFilter::Type::Bell, hz, db, bellQForOctaves(1.0) };
}

//! A bell at an explicitly given Q.
Band bell(double hz, double db, double q)
{
    return { SvfFilter::Type::Bell, hz, db, q };
}

Band highShelf(double hz, double db)
{
    return { SvfFilter::Type::HighShelf, hz, db, ShelfQ };
}

//! A 12 dB/octave high pass at \a hz.
Band highPass(double hz)
{
    return { SvfFilter::Type::LowCut, hz, 0.0, HighPassQ, 0 };
}

//! A 24 dB/octave high pass at \a hz.
Band highPass24(double hz)
{
    return { SvfFilter::Type::LowCut, hz, 0.0, HighPassQ, 1 };
}

//! Bands are filled from band 1 upwards and in ascending frequency, so the dialog reads across like
//! a spectrum. Whatever is left over stays Bypass, which is its default.
EffectPreset preset(std::string name, std::vector<Band> bands)
{
    namespace C = Constants::NahdXml;
    EffectPreset result { std::move(name), {} };
    for (size_t i = 0; i < bands.size(); i++) {
        const auto & band = bands.at(i);
        result.parameters[C::xmlKeyBandType(i).toStdString()] = static_cast<float>(static_cast<int>(band.type));
        result.parameters[C::xmlKeyBandFreq(i).toStdString()] = freq(band.hz);
        result.parameters[C::xmlKeyBandGain(i).toStdString()] = gain(band.db);
        result.parameters[C::xmlKeyBandQ(i).toStdString()] = resonance(band.q);
        result.parameters[C::xmlKeyBandSlope(i).toStdString()] = static_cast<float>(band.slope);
    }
    return result;
}

} // namespace

const EffectPresetList & Eq8BandParametricPresets::presets()
{
    // Starting points rather than finished curves, and deliberately gentle: every move is a few dB,
    // which is the range in which an EQ decision is still reversible by ear.
    //
    // Flat comes first because it is the way back; the rest are alphabetical, so a source is found
    // by name in a list this long rather than by reading all of it.
    static const EffectPresetList presets {
        // Every band bypassed, which is also the effect's own default.
        preset("Flat", {}),

        // Deep sub plus the punch an 808 is played for, with a 300 Hz trim for boxiness.
        preset("808 Kick", { highPass24(30.0), bell(50.0, 2.0, 1.0), bell(110.0, 1.5, 1.4), bell(300.0, -2.0, 1.4) }),

        // A 909 sits higher than an 808: punch at 55 Hz, a 300 Hz trim for boxiness, and beater click at 3.5 kHz.
        preset("909 Kick", { highPass24(30.0), bell(55.0, 2.0, 1.0), bell(300.0, -2.0, 1.4), bell(3500.0, 1.5, 1.5) }),

        // Sub clean-up with warm fundamental, midrange growl, and finger/pick definition.
        preset("Bass Guitar", { highPass24(35.0), bell(100.0, 1.5, 1.2), bell(800.0, 1.5, 1.4), bell(2500.0, 1.5, 1.5) }),

        // Gentle low cut keeps sub-bass clear while leaving chest warmth intact.
        preset("Choir", { highPass(150.0), bell(2500.0, 1.0, 1.5), highShelf(10000.0, 1.5) }),

        // Low rumble removed, narrow boxiness trim, and gentle snap.
        preset("Clap", { highPass(200.0), bell(400.0, -1.5, 1.8), bell(2000.0, 1.5, 1.5), bell(8000.0, 1.0, 1.5) }),

        // Tight low cut keeps kick and snare bleed out; smooths 3.5 kHz ring while adding top sheen.
        preset("Closed Hi-Hat", { highPass(500.0), bell(3500.0, -1.5, 2.0), highShelf(10000.0, 1.5) }),

        // Preserves bronze body above 300 Hz, tames harsh 4 kHz wash, and opens the decay tail.
        preset("Crash", { highPass(300.0), bell(4000.0, -1.5, 1.8), highShelf(11000.0, 1.5) }),

        // Clean high pass only, leaving tonal shaping to the guitar recording itself.
        preset("Guitar", { highPass(80.0) }),

        // 350 Hz high pass clears kick and snare bleed without thinning cymbal shimmer.
        preset("Hi-Hats & Cymbals", { highPass(350.0), bell(800.0, -1.5, 1.5), highShelf(10000.0, 1.5) }),

        // Punchy fundamental, 300 Hz boxiness trim, and beater attack without harsh cymbal hiss.
        preset("Kick Drum", { highPass24(30.0), bell(60.0, 2.0), bell(300.0, -2.0, 1.4), bell(3500.0, 2.0) }),

        // Clean sub roll-off, narrow mud tidy, clear presence below sibilance, and gentle air.
        preset("Lead Vocal", { highPass(85.0), bell(260.0, -1.5, 2.0), bell(3500.0, 1.5), highShelf(12000.0, 1.5) }),

        // Mastering-scale tilt: gentle sub roll-off, subtle low weight, and open top without scooping the mids.
        preset("Master Bus", { highPass(25.0), bell(75.0, 1.0, 0.8), highShelf(14000.0, 1.0) }),

        // Lower high pass than a closed hat so metallic body breathes, trimming clang and glare.
        preset("Open Hi-Hat", { highPass(400.0), bell(900.0, -1.5, 1.8), bell(3800.0, -1.0, 2.0), highShelf(10000.0, 1.5) }),

        // High pass clears kick/bass room while keeping 250-400 Hz warmth intact.
        preset("Pads", { highPass(180.0), highShelf(6000.0, 1.0) }),

        // Gentle low cut preserves lower-register warmth while adding hammer clarity and air.
        preset("Piano", { highPass(70.0), bell(2500.0, 1.5, 1.4), highShelf(10000.0, 1.0) }),

        // Clears sub rumble, tidies boxy ring narrowly, and brings out the wooden stick knock.
        preset("Rim", { highPass(200.0), bell(450.0, -1.0, 2.0), bell(2200.0, 2.0, 1.6), bell(6000.0, 1.0, 1.5) }),

        // Snare body at 190 Hz above kick territory, narrow shell-ring tidy, plus crack and wire.
        preset("Snare Drum", { highPass(120.0), bell(190.0, 2.0), bell(450.0, -1.5, 2.0), bell(2500.0, 1.5, 1.5), bell(6500.0, 1.0, 1.5) }),

        // High pass clears sub rumble without hollowing cello/viola body; smooth top sheen.
        preset("Strings", { highPass(120.0), highShelf(7000.0, 1.5) }),

        // Solid low foundation with a 350 Hz mud trim so lower bass warmth and harmonics stay intact.
        preset("Synth Bass", { highPass24(30.0), bell(85.0, 1.5, 1.0), bell(350.0, -2.0, 1.4), bell(1500.0, 1.0, 1.5) }),

        // Clears bass space cleanly with light low-mid control and smooth presence.
        preset("Synth Lead", { highPass(150.0), bell(320.0, -1.0, 2.0), bell(3500.0, 1.5, 1.5), highShelf(9000.0, 1.0) })
    };
    return presets;
}

} // namespace noteahead
