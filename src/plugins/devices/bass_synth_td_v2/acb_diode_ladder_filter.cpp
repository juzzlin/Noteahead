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

#include "acb_diode_ladder_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

inline double fastTanh(double x)
{
    if (x <= -4.2) {
        return -1.0;
    }
    if (x >= 4.2) {
        return 1.0;
    }
    const double x2 { x * x };
    const double a { x * (945.0 + x2 * (105.0 + x2)) };
    const double b { 945.0 + x2 * (420.0 + 15.0 * x2) };
    return std::clamp(a / b, -1.0, 1.0);
}

} // namespace

void AcbDiodeLadderFilter::setCutoff(double cutoff)
{
    m_cutoff = std::clamp(cutoff, 0.0, 1.0);
}

void AcbDiodeLadderFilter::setResonance(double resonance)
{
    m_resonance = std::clamp(resonance, 0.0, 1.0);
}

void AcbDiodeLadderFilter::setDrive(double drive)
{
    m_drive = std::clamp(drive, 0.0, 1.0);
}

float AcbDiodeLadderFilter::process(float input)
{
    updateCoefficients();

    const double drive { 1.0 + m_drive * 2.5 };
    const double xIn { static_cast<double>(input) * drive };

    constexpr double a { StageCoupling };
    constexpr double invVin { 1.0 / InputThermalVoltage };
    constexpr double invVd { 1.0 / DiodeThermalVoltage };
    constexpr double invVfb { 1.0 / FeedbackOtaHeadroom };

    const double g { m_g };
    const double g1 { m_g1 };
    const double k { m_k };
    const double hGain { m_hGain };
    const double tb { m_tanhBias };

    double y1 { m_y1 };
    double y2 { m_y2 };
    double y3 { m_y3 };
    double y4 { m_y4 };

    for (int iter { 0 }; iter < MaxNewtonIterations; iter++) {
        const double yHp { hGain * (y4 - m_sHp) };
        const double thFb { fastTanh(yHp * invVfb) };
        const double fFb { FeedbackOtaHeadroom * thFb };
        const double dfFb { 1.0 - thFb * thFb };
        const double u { xIn - k * fFb };
        const double duDy4 { -k * hGain * dfFb };

        const double thIn { fastTanh((u - y1) * invVin + InputAsymmetryBias) };
        const double t1 { InputThermalVoltage * (thIn - tb) };
        const double dt1 { 1.0 - thIn * thIn };

        const double th12 { fastTanh((y1 - y2) * invVd) };
        const double t12 { DiodeThermalVoltage * th12 };
        const double dt12 { 1.0 - th12 * th12 };

        const double th23 { fastTanh((y2 - y3) * invVd) };
        const double t23 { DiodeThermalVoltage * th23 };
        const double dt23 { 1.0 - th23 * th23 };

        const double th34 { fastTanh((y3 - y4) * invVd) };
        const double t34 { DiodeThermalVoltage * th34 };
        const double dt34 { 1.0 - th34 * th34 };

        const double f1 { y1 - m_s1 - g1 * (t1 - a * t12) };
        const double f2 { y2 - m_s2 - g * (t12 - a * t23) };
        const double f3 { y3 - m_s3 - g * (t23 - a * t34) };
        const double f4 { y4 - m_s4 - g * t34 };

        const double d1 { 1.0 + g1 * (dt1 + a * dt12) };
        const double u1 { -g1 * a * dt12 };
        const double r { -g1 * dt1 * duDy4 };

        const double l2 { -g * dt12 };
        const double d2 { 1.0 + g * (dt12 + a * dt23) };
        const double u2 { -g * a * dt23 };

        const double l3 { -g * dt23 };
        const double d3 { 1.0 + g * (dt23 + a * dt34) };
        const double u3 { -g * a * dt34 };

        const double l4 { -g * dt34 };
        const double d4 { 1.0 + g * dt34 };

        // Thomas elimination + Sherman-Morrison rank-1 update in one pass
        const double m1 { 1.0 / d1 };
        const double c1 { u1 * m1 };
        const double m2 { 1.0 / (d2 - l2 * c1) };
        const double c2 { u2 * m2 };
        const double m3 { 1.0 / (d3 - l3 * c2) };
        const double c3 { u3 * m3 };
        const double m4 { 1.0 / (d4 - l4 * c3) };

        const double b1 { f1 * m1 };
        const double b2 { (f2 - l2 * b1) * m2 };
        const double b3 { (f3 - l3 * b2) * m3 };
        const double b4 { (f4 - l4 * b3) * m4 };

        const double p1 { m1 };
        const double p2 { -l2 * p1 * m2 };
        const double p3 { -l3 * p2 * m3 };
        const double p4 { -l4 * p3 * m4 };

        const double alpha { (r * b4) / (1.0 + r * p4) };
        const double dy4 { b4 - alpha * p4 };
        const double dy3 { (b3 - alpha * p3) - c3 * dy4 };
        const double dy2 { (b2 - alpha * p2) - c2 * dy3 };
        const double dy1 { (b1 - alpha * p1) - c1 * dy2 };

        y1 -= dy1;
        y2 -= dy2;
        y3 -= dy3;
        y4 -= dy4;

        const double maxStep { std::max({ std::abs(dy1), std::abs(dy2), std::abs(dy3), std::abs(dy4) }) };
        if (maxStep < NewtonTolerance) {
            break;
        }
    }

    if (!std::isfinite(y4)) {
        reset();
        return 0.0f;
    }

    m_y1 = y1;
    m_y2 = y2;
    m_y3 = y3;
    m_y4 = y4;

    m_s1 = 2.0 * y1 - m_s1;
    m_s2 = 2.0 * y2 - m_s2;
    m_s3 = 2.0 * y3 - m_s3;
    m_s4 = 2.0 * y4 - m_s4;

    const double vh { (y4 - m_sHp) * m_hLpG };
    m_sHp += 2.0 * vh;

    const double out { y4 * m_gainCompensation };

    if (m_resonance > BypassMaxResonance) {
        return static_cast<float>(out);
    }
    const double filteredWeight { std::clamp((BypassThresholdCutoff - m_cutoff) / BypassBlendWidth, 0.0, 1.0) };
    return static_cast<float>(static_cast<double>(input) + (out - static_cast<double>(input)) * filteredWeight);
}

void AcbDiodeLadderFilter::reset()
{
    m_s1 = 0.0;
    m_s2 = 0.0;
    m_s3 = 0.0;
    m_s4 = 0.0;
    m_sHp = 0.0;

    m_y1 = 0.0;
    m_y2 = 0.0;
    m_y3 = 0.0;
    m_y4 = 0.0;
}

void AcbDiodeLadderFilter::updateCoefficients()
{
    const bool rateChanged { std::abs(m_sampleRate - m_lastSampleRate) >= 0.1 };
    const bool resChanged { std::abs(m_resonance - m_lastResonance) >= 1.0e-6 };
    const bool cutoffChanged { std::abs(m_cutoff - m_lastCutoff) >= 1.0e-6 };

    if (!rateChanged && !resChanged && !cutoffChanged) {
        return;
    }

    if (rateChanged) {
        const double gh { std::tan(std::numbers::pi * std::min(FeedbackHighPassHz, m_sampleRate * 0.49) / m_sampleRate) };
        m_hGain = 1.0 / (1.0 + gh);
        m_hLpG = gh * m_hGain;
        m_tanhBias = fastTanh(InputAsymmetryBias);
        const double maxFreq { std::min(20000.0, m_sampleRate * 0.49) };
        m_log2CutoffRange = std::log2(maxFreq / 20.0);
        m_lastSampleRate = m_sampleRate;
    }

    if (resChanged) {
        const double res { m_resonance };
        m_k = MaxResonanceFeedback * res * res * (3.0 - 2.0 * res);
        m_gainCompensation = std::pow(1.0 + m_k, PassbandCompensationExponent);
        m_resFreqScale = 1.0 + ResonanceCutoffShift * (m_k / MaxResonanceFeedback);
        m_lastResonance = m_resonance;
    }

    const double baseFreq { 20.0 * std::exp2(m_cutoff * m_log2CutoffRange) };
    const double freq { std::min(m_sampleRate * 0.46, (baseFreq / OscillationFrequencyRatio) * m_resFreqScale) };
    m_g = std::tan(std::numbers::pi * freq / m_sampleRate);
    m_g1 = 2.0 * m_g;

    m_lastCutoff = m_cutoff;
}

} // namespace noteahead
