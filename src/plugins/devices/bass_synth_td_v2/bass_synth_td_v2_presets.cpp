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

#include "bass_synth_td_v2_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/dsp/poly_blep_oscillator.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace noteahead {

namespace {

std::string key(const QString & xmlKey)
{
    return xmlKey.toStdString();
}

float cutoffKnob(double hz)
{
    constexpr double lowest { 20.0 };
    constexpr double ceiling { 20000.0 };
    return static_cast<float>(std::log(std::clamp(hz, lowest, ceiling) / lowest) / std::log(ceiling / lowest));
}

float decayKnob(double seconds)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapExponential(seconds, 0.1, 10.0), 0.0, 1.0));
}

float slideKnob(double seconds)
{
    return seconds <= 0.0 ? 0.0f : static_cast<float>(std::clamp(ParameterMapper::unmapExponential(seconds, 0.01, 2.0), 0.0, 1.0));
}

float percent(double value)
{
    return static_cast<float>(std::clamp(value / 100.0, 0.0, 1.0));
}

float waveform(PolyBlepOscillator::Waveform value)
{
    return static_cast<float>(static_cast<int>(value));
}

struct Patch
{
    PolyBlepOscillator::Waveform waveform { PolyBlepOscillator::Waveform::Saw };
    double cutoffHz { 1000.0 };
    double resonance { 0.0 };
    double envMod { 50.0 };
    double decaySeconds { 0.4 };
    double accent { 50.0 };
    double slideSeconds { 0.0 };
    double subLevel { 0.0 };
    double distDrive { 0.0 };
    double distTone { 50.0 };
    double distLevel { 100.0 };
    double highPassHz { 20.0 };
};

SynthPreset preset(const std::string & name, const Patch & patch)
{
    namespace C = Constants::NahdXml;
    return SynthPreset {
        name,
        { { key(C::xmlKeyWaveform()), waveform(patch.waveform) },
          { key(C::xmlKeyLpfCutoff()), cutoffKnob(patch.cutoffHz) },
          { key(C::xmlKeyLpfResonance()), percent(patch.resonance) },
          { key(C::xmlKeyHpfCutoff()), cutoffKnob(patch.highPassHz) },
          { key(C::xmlKeyEnvMod()), percent(patch.envMod) },
          { key(C::xmlKeyDecay()), decayKnob(patch.decaySeconds) },
          { key(C::xmlKeyAccent()), percent(patch.accent) },
          { key(C::xmlKeySlide()), slideKnob(patch.slideSeconds) },
          { key(C::xmlKeySubLevel()), percent(patch.subLevel) },
          { key(C::xmlKeyDistDrive()), percent(patch.distDrive) },
          { key(C::xmlKeyDistTone()), percent(patch.distTone) },
          { key(C::xmlKeyDistLevel()), percent(patch.distLevel) } }
    };
}

} // namespace

const std::vector<SynthPreset> & BassSynthTdV2Presets::presets()
{
    static const std::vector<SynthPreset> presets {
        SynthPreset { "Init", {} },

        // Classic 303 saw line voiced for ACB EnvMod baseline shift and nonlinear diode saturation.
        preset("Acid Lead", Patch { PolyBlepOscillator::Waveform::Saw, 240.0, 78.0, 50.0, 0.55, 58.0, 0.06, 0.0, 20.0, 62.0 }),

        // Near-self-oscillating hollow squelch from the asymmetric 303 square shaper and diode ladder.
        preset("Acid Squelch", Patch { PolyBlepOscillator::Waveform::Square, 210.0, 92.0, 56.0, 0.42, 68.0, 0.05, 0.0, 28.0, 58.0 }),

        // Modeled on TD-3-MO Saw1: resonant saw anchored by a strong -1 Oct square sub-oscillator.
        preset("Acid Sub Saw", Patch { PolyBlepOscillator::Waveform::Saw, 185.0, 72.0, 42.0, 0.50, 48.0, 0.05, 75.0, 15.0, 55.0 }),

        // Modeled on TD-3-MO Squ1: asymmetric 303 square VCO reinforced by a symmetric 50% sub.
        preset("Acid Sub Square", Patch { PolyBlepOscillator::Waveform::Square, 195.0, 76.0, 44.0, 0.50, 48.0, 0.05, 75.0, 18.0, 55.0 }),

        // Low-passed triangle reinforced by the sub-oscillator for pure sub weight.
        preset("Deep Sub", Patch { PolyBlepOscillator::Waveform::Triangle, 125.0, 5.0, 10.0, 1.40, 15.0, 0.0, 85.0, 0.0, 50.0 }),

        // Slow, round and slid into: the envelope opens gently while the sub carries the low weight.
        preset("Dub Bass", Patch { PolyBlepOscillator::Waveform::Triangle, 155.0, 28.0, 20.0, 1.50, 20.0, 0.12, 65.0, 0.0, 45.0 }),

        // Wide saw thickened by sub and gentle overdrive.
        preset("Fat Saw", Patch { PolyBlepOscillator::Waveform::Saw, 540.0, 25.0, 25.0, 0.80, 25.0, 0.0, 45.0, 16.0, 58.0 }),

        // Driven hard into a dark tone filter so asymmetric clipping adds weight instead of fizz.
        preset("Growl", Patch { PolyBlepOscillator::Waveform::Square, 230.0, 72.0, 40.0, 0.65, 48.0, 0.0, 30.0, 55.0, 30.0, 90.0 }),

        // Clean, un-driven resonant 303 square line showcasing per-stage diode harmonics.
        preset("Hollow 303", Patch { PolyBlepOscillator::Waveform::Square, 275.0, 82.0, 48.0, 0.48, 52.0, 0.05, 0.0, 0.0, 50.0 }),

        // Short exponential pluck with a decoupled VCA tail so the note remains solid in the mix.
        preset("Plucked", Patch { PolyBlepOscillator::Waveform::Saw, 175.0, 45.0, 54.0, 0.30, 35.0, 0.0, 0.0, 0.0, 60.0 }),

        // Mid resonance and a long CV-domain legato slide for lines that walk between notes.
        preset("Rubber", Patch { PolyBlepOscillator::Waveform::Square, 215.0, 66.0, 38.0, 0.65, 35.0, 0.22, 25.0, 14.0, 52.0 }),

        // High resonance, deep envelope modulation and aggressive accent sweep pushed into overdrive.
        preset("Screaming 303", Patch { PolyBlepOscillator::Waveform::Saw, 195.0, 95.0, 70.0, 0.38, 82.0, 0.06, 0.0, 42.0, 68.0, 90.0 }),

        // High-passed punchy square stab that sits above a kick and sub without competing.
        preset("Skinny Stab", Patch { PolyBlepOscillator::Waveform::Square, 390.0, 55.0, 40.0, 0.32, 35.0, 0.0, 0.0, 20.0, 64.0, 100.0, 100.0 }),

        // Open, hollow square bass/lead line with moderate sub reinforcement.
        preset("Square Lead", Patch { PolyBlepOscillator::Waveform::Square, 480.0, 38.0, 30.0, 1.00, 30.0, 0.0, 25.0, 16.0, 58.0 }),

        // Tuned to showcase C42 consecutive-accent stacking, CV-domain slide, and saturated diode squelch.
        preset("Wow Accent", Patch { PolyBlepOscillator::Waveform::Saw, 160.0, 88.0, 64.0, 0.46, 90.0, 0.08, 20.0, 24.0, 60.0 })
    };

    return presets;
}

} // namespace noteahead
