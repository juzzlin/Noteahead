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

#include "ssm2040_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

void Ssm2040Filter::setCutoff(double frequency)
{
    m_cutoff = frequency;
}

void Ssm2040Filter::setResonance(double resonance)
{
    const double distance { 1.0 - std::clamp(resonance, 0.0, 1.0) };
    m_feedback = (1.0 - distance * std::sqrt(distance)) * MaxFeedback;
}

double Ssm2040Filter::cutoff() const
{
    return m_cutoff;
}

double Ssm2040Filter::process(double input)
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
    const double ladderInput { std::tanh((compensated - m_feedback * fromStates) / (1.0 + m_feedback * G * G * G * G)) };

    double stageInput { ladderInput };
    double output { 0.0 };
    for (size_t i { 0 }; i < m_state.size(); i++) {
        const double v { (stageInput - m_state[i]) * G };
        output = v + m_state[i];
        m_state[i] = output + v;
        if (std::abs(m_state[i]) < 1.0e-15) {
            m_state[i] = 0.0;
        }
        // Per-stage OTA saturation rounds peaks softly between poles while keeping small-signal gain unity
        stageInput = std::tanh(output * StageDrive) / StageDrive;
    }

    if (!std::isfinite(output)) {
        reset();
        return 0.0;
    }
    return output;
}

void Ssm2040Filter::reset()
{
    m_state.fill(0.0);
}

} // namespace noteahead
