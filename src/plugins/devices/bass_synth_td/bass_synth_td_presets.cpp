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

#include "bass_synth_td_presets.hpp"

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

//! Knob position for a filter corner on 20 Hz * (20000 / 20)^knob.
float cutoffKnob(double hz)
{
    constexpr double lowest { 20.0 };
    constexpr double ceiling { 20000.0 };
    return static_cast<float>(std::log(std::clamp(hz, lowest, ceiling) / lowest) / std::log(ceiling / lowest));
}

//! Knob position for the filter envelope's decay, exponential over 0.1 s to 10 s.
float decayKnob(double seconds)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapExponential(seconds, 0.1, 10.0), 0.0, 1.0));
}

//! Knob position for the slide, exponential over 10 ms to 2 s (0 disables slide).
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

const std::vector<SynthPreset> & BassSynthTdPresets::presets()
{
    // Init first because it is the way back, then alphabetical, as in the other lists.
    static const std::vector<SynthPreset> presets {
        SynthPreset { "Init", {} },

        // Classic 303 saw line: resonant 18 dB/oct diode ladder pushed by an exponential envelope
        // and warm post-VCA asymmetric grit.
        preset("Acid Lead", Patch { PolyBlepOscillator::Waveform::Saw, 220.0, 78.0, 48.0, 0.55, 55.0, 0.06, 0.0, 22.0, 62.0 }),

        // Near-self-oscillating hollow squelch from the asymmetric 303 square shaper.
        preset("Acid Squelch", Patch { PolyBlepOscillator::Waveform::Square, 190.0, 92.0, 55.0, 0.42, 65.0, 0.05, 0.0, 30.0, 58.0 }),

        // Modeled on TD-3-MO Saw1: resonant saw anchored by a strong -1 Oct square sub-oscillator.
        preset("Acid Sub Saw", Patch { PolyBlepOscillator::Waveform::Saw, 170.0, 72.0, 40.0, 0.50, 45.0, 0.05, 75.0, 15.0, 55.0 }),

        // Modeled on TD-3-MO Squ1: asymmetric 303 square VCO reinforced by a symmetric 50% sub.
        preset("Acid Sub Square", Patch { PolyBlepOscillator::Waveform::Square, 180.0, 76.0, 42.0, 0.50, 45.0, 0.05, 75.0, 18.0, 55.0 }),

        // Low-passed triangle reinforced by the sub-oscillator for pure sub weight.
        preset("Deep Sub", Patch { PolyBlepOscillator::Waveform::Triangle, 120.0, 5.0, 8.0, 1.40, 15.0, 0.0, 85.0, 0.0, 50.0 }),

        // Slow, round and slid into: the envelope opens a little and takes its time closing, while
        // the sub carries the weight the filter takes away.
        preset("Dub Bass", Patch { PolyBlepOscillator::Waveform::Triangle, 150.0, 28.0, 18.0, 1.50, 20.0, 0.12, 65.0, 0.0, 45.0 }),

        // Wide saw thickened by sub and gentle overdrive.
        preset("Fat Saw", Patch { PolyBlepOscillator::Waveform::Saw, 520.0, 25.0, 24.0, 0.80, 25.0, 0.0, 45.0, 16.0, 58.0 }),

        // Driven hard into a dark tone filter so asymmetric clipping adds weight instead of fizz.
        preset("Growl", Patch { PolyBlepOscillator::Waveform::Square, 220.0, 72.0, 38.0, 0.65, 45.0, 0.0, 30.0, 55.0, 30.0, 90.0 }),

        // Clean, un-driven resonant 303 square line showcasing the hollow odd/even harmonic interplay.
        preset("Hollow 303", Patch { PolyBlepOscillator::Waveform::Square, 260.0, 82.0, 46.0, 0.48, 50.0, 0.05, 0.0, 0.0, 50.0 }),

        // Short exponential pluck with a decoupled VCA tail so the note remains solid in the mix.
        preset("Plucked", Patch { PolyBlepOscillator::Waveform::Saw, 160.0, 45.0, 52.0, 0.30, 35.0, 0.0, 0.0, 0.0, 60.0 }),

        // Mid resonance and a long legato slide for lines that walk between notes.
        preset("Rubber", Patch { PolyBlepOscillator::Waveform::Square, 200.0, 66.0, 36.0, 0.65, 35.0, 0.22, 25.0, 14.0, 52.0 }),

        // High resonance, deep envelope modulation and aggressive accent sweep pushed into overdrive.
        preset("Screaming 303", Patch { PolyBlepOscillator::Waveform::Saw, 180.0, 95.0, 68.0, 0.38, 80.0, 0.06, 0.0, 45.0, 68.0, 90.0 }),

        // High-passed punchy square stab that sits above a kick and sub without competing.
        preset("Skinny Stab", Patch { PolyBlepOscillator::Waveform::Square, 380.0, 55.0, 38.0, 0.32, 35.0, 0.0, 0.0, 20.0, 64.0, 100.0, 100.0 }),

        // Open, hollow square bass/lead line with moderate sub reinforcement.
        preset("Square Lead", Patch { PolyBlepOscillator::Waveform::Square, 460.0, 38.0, 28.0, 1.00, 30.0, 0.0, 25.0, 16.0, 58.0 })
    };

    return presets;
}

} // namespace noteahead
