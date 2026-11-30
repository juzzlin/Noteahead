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

#include "cem3320_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

void Cem3320Filter::setCutoff(double frequency)
{
    m_cutoff = frequency;
}

void Cem3320Filter::setResonance(double resonance)
{
    const double distance { 1.0 - std::clamp(resonance, 0.0, 1.0) };
    m_feedback = (1.0 - distance * std::sqrt(distance)) * MaxFeedback;
}

double Cem3320Filter::cutoff() const
{
    return m_cutoff;
}

double Cem3320Filter::process(double input)
{
    if (m_cutoff != m_lastCutoff || m_sampleRate != m_lastSampleRate) {
        const double sampleRate { m_sampleRate > 0.0 ? m_sampleRate : 48000.0 };
        const double cutoff { std::clamp(m_cutoff, 10.0, sampleRate * 0.45) };
        m_g = std::tan(std::numbers::pi * cutoff / sampleRate);
        m_stageGain = m_g / (1.0 + m_g);
        m_lastCutoff = m_cutoff;
        m_lastSampleRate = m_sampleRate;
    }

    const double G { m_stageGain };
    const double stateShare { 1.0 / (1.0 + m_g) };
    const double compensated { input * (1.0 + BassCompensation * m_feedback) };

    const double fromStates { (G * G * G * m_state[0] + G * G * m_state[1] + G * m_state[2] + m_state[3]) * stateShare };
    const double rawInput { (compensated - m_feedback * fromStates) / (1.0 + m_feedback * G * G * G * G) };
    // Mild feedback limiter bounds self-oscillation cleanly while keeping the linear passband punch
    const double ladderInput { std::tanh(rawInput) };

    double value { ladderInput };
    for (size_t i { 0 }; i < m_state.size(); i++) {
        const double v { (value - m_state[i]) * G };
        value = v + m_state[i];
        m_state[i] = value + v;
        if (std::abs(m_state[i]) < 1.0e-15) {
            m_state[i] = 0.0;
        }
    }

    if (!std::isfinite(value)) {
        reset();
        return 0.0;
    }
    return value;
}

void Cem3320Filter::reset()
{
    m_state.fill(0.0);
}

} // namespace noteahead
