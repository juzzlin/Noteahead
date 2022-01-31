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

#ifndef WAVETABLE_OSCILLATOR_STAGE_HPP
#define WAVETABLE_OSCILLATOR_STAGE_HPP

#include "../../../domain/dsp/wavetable_oscillator.hpp"

#include <array>
#include <functional>

namespace noteahead {

//! The Wavetable Synth's three oscillators and what couples them: hard sync and ring modulation
//! from Osc 1 into Osc 2 and from Osc 2 into Osc 3. One sample at a time, so that a voice and
//! the dialog's waveform previews run the very same code.
class WavetableOscillatorStage
{
public:
    static constexpr size_t OscillatorCount = 3;

    using Values = std::array<double, OscillatorCount>;
    using Flags = std::array<bool, OscillatorCount>;
    using Oscillators = std::array<std::reference_wrapper<WavetableOscillator>, OscillatorCount>;

    struct Settings
    {
        Values levels {};
        Values positions {};
        //! Index 0 is unused: Osc 1 has nothing before it to sync to or ring with.
        Flags syncs {};
        Flags rings {};
    };

    //! Which oscillators must evaluate their wavetable for the output: a muted one skips table
    //! lookup via advanceSilent() unless a sounding oscillator after it ring-modulates with it.
    static Flags needsSample(const Settings & settings);

    //! Advances all three oscillators by one sample at the given frequencies. Returns each
    //! oscillator's raw output (ring-modulated where enabled, not yet scaled by levels), or zero
    //! where needsSample is false.
    static Values process(const Oscillators & oscillators, const Values & frequencies, const Flags & needsSample, const Settings & settings, double sampleRate);
};

} // namespace noteahead

#endif // WAVETABLE_OSCILLATOR_STAGE_HPP
