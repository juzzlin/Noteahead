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

#include "divide_down_generator.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

//! Highest phase increment that still yields a usable band-limited saw. Above it the tap would be
//! at or beyond Nyquist and polyBLEP has nothing left to correct, so the tap is dropped instead.
constexpr double MaxIncrement { 0.45 };

double noteToFrequency(int note)
{
    return 440.0 * std::pow(2.0, (static_cast<double>(note) - 69.0) / 12.0);
}

//! Standard polyBLEP residual for the saw discontinuity at the phase wrap.
double polyBlep(double t, double dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

} // namespace

DivideDownGenerator::DivideDownGenerator()
{
    // The increments have to exist before the first setSampleRate() call, which skips the update
    // when the rate already matches the default: the phasors would otherwise never advance.
    updateIncrements();
}

void DivideDownGenerator::setSampleRate(double sampleRate)
{
    if (std::abs(m_sampleRate - sampleRate) < 0.1) {
        return;
    }
    DspComponent::setSampleRate(sampleRate);
    updateIncrements();
}

void DivideDownGenerator::updateIncrements()
{
    if (m_sampleRate <= 0.0) {
        return;
    }
    for (int pitchClass = 0; pitchClass < PitchClassCount; pitchClass++) {
        m_masters.at(static_cast<size_t>(pitchClass)).increment = noteToFrequency(LowestNote + pitchClass) / m_sampleRate;
    }
}

void DivideDownGenerator::tick()
{
    tick(1.0);
}

void DivideDownGenerator::tick(double pitchRatio)
{
    const double ratio = std::max(0.01, pitchRatio);
    m_lastPitchRatio = ratio;
    for (auto && master : m_masters) {
        master.phase += master.increment * ratio;
        if (master.phase >= 1.0) {
            master.phase -= std::floor(master.phase);
        }
    }
}

std::optional<std::pair<double, double>> DivideDownGenerator::tapPhaseAndIncrement(uint8_t note, int octaveOffset) const
{
    const int octave = static_cast<int>(note) / PitchClassCount + octaveOffset;
    if (octave < 0) {
        return std::nullopt;
    }

    const auto & master = m_masters.at(static_cast<size_t>(note % PitchClassCount));
    const double divider = std::exp2(static_cast<double>(octave));
    const double increment = master.increment * divider * m_lastPitchRatio;
    if (increment <= 0.0 || increment > MaxIncrement) {
        return std::nullopt;
    }

    const double scaled = master.phase * divider;
    const double phase = scaled - std::floor(scaled);
    return std::pair<double, double> { phase, increment };
}

double DivideDownGenerator::saw(uint8_t note, int octaveOffset) const
{
    double unusedPhase = 0.0;
    return sawWithPhase(note, octaveOffset, unusedPhase);
}

double DivideDownGenerator::sawWithPhase(uint8_t note, int octaveOffset, double & phaseOut) const
{
    const auto tap = tapPhaseAndIncrement(note, octaveOffset);
    if (!tap) {
        phaseOut = 0.0;
        return 0.0;
    }
    const double phase = tap->first;
    const double increment = tap->second;
    phaseOut = phase;
    return 2.0 * phase - 1.0 - polyBlep(phase, increment);
}

double DivideDownGenerator::pulse(uint8_t note, int octaveOffset, double pulseWidth) const
{
    const auto tap = tapPhaseAndIncrement(note, octaveOffset);
    if (!tap) {
        return 0.0;
    }
    const double phase = tap->first;
    const double increment = tap->second;
    const double pw = std::clamp(pulseWidth, 0.01, 0.99);

    double value = (phase < pw) ? 1.0 : -1.0;
    value -= (2.0 * pw - 1.0);
    value += polyBlep(phase, increment);
    double fallingPhase = phase + (1.0 - pw);
    if (fallingPhase >= 1.0) {
        fallingPhase -= 1.0;
    }
    value -= polyBlep(fallingPhase, increment);
    return value;
}

void DivideDownGenerator::reset()
{
    m_lastPitchRatio = 1.0;
    for (auto && master : m_masters) {
        master.phase = 0.0;
    }
}

} // namespace noteahead
