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

#include "td_diode_ladder_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

void TdDiodeLadderFilter::setCutoff(double cutoff)
{
    m_cutoff = std::clamp(cutoff, 0.0, 1.0);
}

void TdDiodeLadderFilter::setResonance(double resonance)
{
    m_resonance = std::clamp(resonance, 0.0, 1.0);
}

void TdDiodeLadderFilter::setDrive(double drive)
{
    m_drive = std::clamp(drive, 0.0, 1.0);
}

float TdDiodeLadderFilter::process(float input)
{
    updateCoefficients();

    const double drive { 1.0 + m_drive * 2.5 };
    const double in { static_cast<double>(input) * drive };

    // Exact closed-form tridiagonal Zero-Delay Feedback solver for the coupled 4-pole TB-303
    // diode ladder (C1 = 0.5*C, inter-stage coupling = StageCoupling, AC-coupled feedback HPF).
    const double b4 { m_s4 / m_d4 };
    const double b3 { (m_s3 + m_c3 * b4) * m_inv3 };
    const double b2 { (m_s2 + m_c2 * b3) * m_inv2 };
    const double b1 { (m_s1 + m_c1 * b2) * m_inv1 };
    const double sTotal { m_a4 * (m_a3 * (m_a2 * b1 + b2) + b3) + b4 };

    const double hState { m_sHp * m_hGain };
    const double u { (in - m_k * (m_hGain * sTotal - hState)) / (1.0 + m_k * m_hGain * m_gTotal) };

    // Soft differential-pair diode saturation with natural headroom
    const double v { SaturationHeadroom * std::tanh(u / SaturationHeadroom) };

    const double y1 { m_a1 * v + b1 };
    const double y2 { m_a2 * y1 + b2 };
    const double y3 { m_a3 * y2 + b3 };
    const double y4 { m_a4 * y3 + b4 };

    m_s1 = 2.0 * y1 - m_s1;
    m_s2 = 2.0 * y2 - m_s2;
    m_s3 = 2.0 * y3 - m_s3;
    m_s4 = 2.0 * y4 - m_s4;

    const double vh { (y4 - m_sHp) * m_hLpG };
    const double lpH { vh + m_sHp };
    m_sHp = lpH + vh;

    if (!std::isfinite(y4)) {
        reset();
        return 0.0f;
    }

    const double out { y4 * m_gainCompensation };

    // Wide open and undriven, the ladder is "off" and hands the signal straight through, which is
    // what a patch parked there expects. The stages above still ran: skipping them would freeze
    // s1..s4 at whatever they held when the cutoff last reached the top, so a sweep coming back
    // down would re-enter with stale state and step the output.
    if (m_resonance > BypassMaxResonance) {
        return static_cast<float>(out);
    }
    const double filteredWeight { std::clamp((BypassThresholdCutoff - m_cutoff) / BypassBlendWidth, 0.0, 1.0) };
    return static_cast<float>(static_cast<double>(input) + (out - static_cast<double>(input)) * filteredWeight);
}

void TdDiodeLadderFilter::reset()
{
    m_s1 = 0.0;
    m_s2 = 0.0;
    m_s3 = 0.0;
    m_s4 = 0.0;
    m_sHp = 0.0;
}

void TdDiodeLadderFilter::updateCoefficients()
{
    if (std::abs(m_cutoff - m_lastCutoff) < 0.000001 && std::abs(m_resonance - m_lastResonance) < 0.000001 && std::abs(m_sampleRate - m_lastSampleRate) < 0.1) {
        return;
    }

    if (std::abs(m_sampleRate - m_lastSampleRate) >= 0.1) {
        const double gh { std::tan(std::numbers::pi * std::min(FeedbackHighPassHz, m_sampleRate * 0.49) / m_sampleRate) };
        m_hGain = 1.0 / (1.0 + gh);
        m_hLpG = gh * m_hGain;
    }

    // S-curve resonance mapping fitted to TD-3-MO V2 resonance sweeps, staying below the coupled ladder self-oscillation ceiling.
    const double res { m_resonance };
    m_k = MaxResonanceFeedback * res * res * (3.0 - 2.0 * res);

    // Partial passband gain compensation applied at output to match the TD-3-MO V2 passband drop.
    m_gainCompensation = std::pow(1.0 + m_k, PassbandCompensationExponent);

    // Standard filter range 20Hz to 20kHz, scaled by OscillationFrequencyRatio so the resonant peak lands on cutoff, plus upward shift under resonance.
    const double maxFreq { std::min(20000.0, m_sampleRate * 0.49) };
    const double baseFreq { 20.0 * std::pow(maxFreq / 20.0, m_cutoff) };
    const double freq { std::min(m_sampleRate * 0.46, (baseFreq / OscillationFrequencyRatio) * (1.0 + ResonanceCutoffShift * (m_k / MaxResonanceFeedback))) };
    const double g { std::tan(std::numbers::pi * freq / m_sampleRate) };
    const double g1 { 2.0 * g };
    const double a { StageCoupling };

    const double d1 { 1.0 + g1 * (1.0 + a) };
    m_c1 = g1 * a;
    const double d2 { 1.0 + g * (1.0 + a) };
    m_c2 = g * a;
    const double d3 { 1.0 + g * (1.0 + a) };
    m_c3 = g * a;
    m_d4 = 1.0 + g;

    m_a4 = g / m_d4;
    m_inv3 = 1.0 / (d3 - m_c3 * m_a4);
    m_a3 = g * m_inv3;
    m_inv2 = 1.0 / (d2 - m_c2 * m_a3);
    m_a2 = g * m_inv2;
    m_inv1 = 1.0 / (d1 - m_c1 * m_a2);
    m_a1 = g1 * m_inv1;
    m_gTotal = m_a1 * m_a2 * m_a3 * m_a4;

    m_lastCutoff = m_cutoff;
    m_lastResonance = m_resonance;
    m_lastSampleRate = m_sampleRate;
}

} // namespace noteahead
