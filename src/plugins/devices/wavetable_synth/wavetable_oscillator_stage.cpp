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

#include "wavetable_oscillator_stage.hpp"

#include <algorithm>

namespace noteahead {

WavetableOscillatorStage::Flags WavetableOscillatorStage::needsSample(const Settings & settings)
{
    const bool osc3 = settings.levels.at(2) != 0.0;
    const bool osc2 = settings.levels.at(1) != 0.0 || (osc3 && settings.rings.at(2));
    const bool osc1 = settings.levels.at(0) != 0.0 || (osc2 && settings.rings.at(1));
    return { osc1, osc2, osc3 };
}

WavetableOscillatorStage::Values WavetableOscillatorStage::process(const Oscillators & oscillators, const Values & frequencies, const Flags & needsSample, const Settings & settings, double sampleRate)
{
    Values values {};
    Flags wrapped {};
    Values wrapFractions {};

    for (size_t i = 0; i < OscillatorCount; i++) {
        auto & oscillator = oscillators.at(i).get();
        oscillator.setFrequency(frequencies.at(i));
        oscillator.setPosition(std::clamp(settings.positions.at(i), 0.0, 1.0));

        const double oldPhase = oscillator.phase();
        if (needsSample.at(i)) {
            values.at(i) = oscillator.nextSample();
        } else {
            oscillator.advanceSilent();
        }

        if (i > 0 && settings.rings.at(i)) {
            values.at(i) *= values.at(i - 1);
        }

        const double step = sampleRate > 0.0 ? frequencies.at(i) / sampleRate : 0.0;
        if (i > 0 && settings.syncs.at(i) && wrapped.at(i - 1)) {
            // Place the synced oscillator's restart at the exact subsample point where its master wrapped.
            oscillator.sync(wrapFractions.at(i - 1) * step);
            wrapped.at(i) = true;
            wrapFractions.at(i) = wrapFractions.at(i - 1);
        } else if (oscillator.phase() < oldPhase) {
            wrapped.at(i) = true;
            wrapFractions.at(i) = step > 0.0 ? std::clamp(oscillator.phase() / step, 0.0, 1.0) : 0.0;
        }
    }

    return values;
}

} // namespace noteahead
