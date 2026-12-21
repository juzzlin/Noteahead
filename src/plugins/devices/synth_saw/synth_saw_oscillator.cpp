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

#include "synth_saw_oscillator.hpp"

#include "../../../domain/dsp/fft.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

double wrapPhase(double phase)
{
    double wrapped { phase - std::floor(phase) };
    if (wrapped >= 1.0) {
        wrapped -= 1.0;
    }
    return wrapped;
}

double polyBlep(double t, double dt)
{
    if (dt <= 0.0) {
        return 0.0;
    }
    if (t < dt) {
        const double x { t / dt };
        return x + x - x * x - 1.0;
    }
    if (t > 1.0 - dt) {
        const double x { (t - 1.0) / dt };
        return x * x + x + x + 1.0;
    }
    return 0.0;
}

void normalizePeak(std::array<double, SynthSawTableBank::TableSize> & table)
{
    double peak { 0.0 };
    for (const double s : table) {
        peak = std::max(peak, std::abs(s));
    }
    if (peak > 1e-6) {
        const double scale { 1.0 / peak };
        for (double & s : table) {
            s *= scale;
        }
    }
}

double rawCurvedSegment(double t, double expCoeff)
{
    if (std::abs(expCoeff) < 1e-3) {
        return 2.0 * t - 1.0;
    }
    return 2.0 * ((std::exp(expCoeff * t) - 1.0) / (std::exp(expCoeff) - 1.0)) - 1.0;
}

double curvedRampAt(double phase, double phaseStep, double curve, double character)
{
    const double p { wrapPhase(phase) };
    const double minReset { std::clamp(phaseStep * 2.0, 0.004, 0.25) };
    const double resetFrac { std::clamp(0.006 + character * 0.114, minReset, 0.25) };
    const double rampLen { 1.0 - resetFrac };
    const double expCoeff { (std::clamp(curve, 0.0, 1.0) * 2.0 - 1.0) * 4.5 };

    // Analytic DC of the piecewise curve (mean of exponential segment weighted by rampLen;
    // the symmetric raised-cosine reset contributes zero mean).
    double rampMean { 0.0 };
    if (std::abs(expCoeff) >= 1e-3) {
        const double expMean01 { (1.0 / expCoeff) - 1.0 / (std::exp(expCoeff) - 1.0) };
        rampMean = rampLen * (2.0 * expMean01 - 1.0);
    }

    if (p < rampLen) {
        return rawCurvedSegment(p / rampLen, expCoeff) - rampMean;
    }
    const double rt { (p - rampLen) / resetFrac };
    return std::cos(std::numbers::pi * rt) - rampMean;
}

double polyBlepSawAt(double phase, double phaseStep, double curve)
{
    const double p { wrapPhase(phase) };
    const double dt { std::clamp(phaseStep, 1e-6, 0.49) };
    const double delta { std::clamp(curve, 0.0, 1.0) - 0.5 };
    double base { 2.0 * p - 1.0 };
    if (std::abs(delta) >= 1e-4) {
        // Bend the ramp interior continuously without moving the discontinuity at p = 0/1,
        // subtracting the exact mean (2/pi) of sin(pi*p) to stay zero-DC.
        const double bend { delta * 1.4 };
        base = base + bend * (std::sin(std::numbers::pi * p) - 2.0 / std::numbers::pi);
    }
    return base - polyBlep(p, dt);
}

double applyOddEven(double fundamental, double octaveUp, double oddEven)
{
    // Pure saw = fundamental (amplitude 1). Shifting toward Odd suppresses even harmonics by
    // subtracting phase-aligned octave saw (which contains all even harmonics 2, 4, 6...).
    // Shifting toward Even emphasizes even harmonics and boosts the octave harmonic band.
    const double oe { std::clamp(oddEven, 0.0, 1.0) * 2.0 - 1.0 };
    if (oe < 0.0) {
        const double cancel { -oe * 0.5 };
        return (fundamental - cancel * octaveUp) / (1.0 + 0.35 * cancel);
    }
    const double boost { oe * 0.55 };
    return (fundamental + boost * octaveUp) / (1.0 + boost);
}

} // namespace

SynthSawTableBank::SynthSawTableBank()
{
    rebuild(SynthSawTableParams {});
}

void SynthSawTableBank::rebuild(const SynthSawTableParams & params)
{
    if (m_initialized && params == m_lastParams) {
        return;
    }
    m_lastParams = params;
    m_initialized = true;

    constexpr size_t HalfBins { TableSize / 2 + 1 };
    std::array<double, HalfBins> re {};
    std::array<double, HalfBins> im {};

    const double character { std::clamp(params.character, 0.0, 1.0) };
    const double tilt { (std::clamp(params.spectralTilt, 0.0, 1.0) * 2.0 - 1.0) * 0.65 };
    const double oe { std::clamp(params.oddEven, 0.0, 1.0) * 2.0 - 1.0 };
    const double evenGain { std::clamp(1.0 + oe, 0.0, 2.0) };
    const double oddGain { std::clamp(1.0 - oe, 0.0, 2.0) };
    const int limitH { static_cast<int>(std::lround(2.0 * std::pow(256.0, std::clamp(params.harmonicLimit, 0.0, 1.0)))) };
    const double lanczosAlpha { 0.5 + character * 3.5 };
    const double halfN { static_cast<double>(TableSize) * 0.5 };

    for (size_t m = 0; m < MipCount; m++) {
        const int nyquistMaxH { std::max(1, static_cast<int>(512u >> m)) };
        const int maxH { std::min(nyquistMaxH, std::max(1, limitH)) };

        // Model 0: Fourier / Gibbs
        re.fill(0.0);
        im.fill(0.0);
        for (int k = 1; k <= maxH; k++) {
            const double kD { static_cast<double>(k) };
            const double base { (1.0 / kD) * std::pow(kD, tilt) * ((k % 2 == 0) ? evenGain : oddGain) };
            double gibbs { 1.0 };
            if (maxH >= 4 && character > 0.0) {
                const double u { kD / static_cast<double>(maxH) };
                gibbs += character * 2.2 * std::exp(-std::pow((u - 0.92) / 0.14, 2.0));
            }
            // Positive im[k] maps to -sin(2*pi*k*p) in inverseReal(), giving a rising sawtooth.
            im[static_cast<size_t>(k)] = base * gibbs * halfN;
        }
        Fft::inverseReal(re.data(), im.data(), m_fourierTables[m].data(), static_cast<int>(TableSize));
        normalizePeak(m_fourierTables[m]);

        // Model 1: Lanczos Smooth
        re.fill(0.0);
        im.fill(0.0);
        for (int k = 1; k <= maxH; k++) {
            const double kD { static_cast<double>(k) };
            const double base { (1.0 / kD) * std::pow(kD, tilt) * ((k % 2 == 0) ? evenGain : oddGain) };
            const double arg { std::numbers::pi * kD / static_cast<double>(maxH + 1) };
            const double sigma { std::pow(std::sin(arg) / arg, lanczosAlpha) };
            im[static_cast<size_t>(k)] = base * sigma * halfN;
        }
        Fft::inverseReal(re.data(), im.data(), m_lanczosTables[m].data(), static_cast<int>(TableSize));
        normalizePeak(m_lanczosTables[m]);
    }
}

double SynthSawTableBank::sampleMipTable(const std::array<std::array<double, TableSize>, MipCount> & tables,
                                          double phase, double phaseStep, double curve)
{
    const double wrapped { wrapPhase(phase) };
    const double delta { std::clamp(curve, 0.0, 1.0) - 0.5 };
    double p { wrapped };
    double dcComp { 0.0 };
    if (std::abs(delta) >= 1e-4) {
        const double gamma { std::pow(2.5, -delta * 2.0) };
        p = std::pow(wrapped, gamma);
        dcComp = 0.85 * (1.0 - gamma) / (1.0 + gamma);
    }

    const double mipPos { std::clamp(std::log2(std::max(phaseStep, 1e-6) * 1024.0), 0.0, static_cast<double>(MipCount - 1)) };
    const auto m0 { static_cast<size_t>(std::floor(mipPos)) };
    const auto m1 { std::min(m0 + 1, MipCount - 1) };
    const double mipFrac { mipPos - static_cast<double>(m0) };

    const double pos { p * static_cast<double>(TableSize) };
    const auto i0 { static_cast<size_t>(pos) % TableSize };
    const size_t i1 { (i0 + 1) % TableSize };
    const double frac { pos - std::floor(pos) };

    const double s0 { tables[m0][i0] + (tables[m0][i1] - tables[m0][i0]) * frac };
    double out { s0 };
    if (m0 != m1 && mipFrac >= 1e-6) {
        const double s1 { tables[m1][i0] + (tables[m1][i1] - tables[m1][i0]) * frac };
        out = s0 + (s1 - s0) * mipFrac;
    }
    return std::clamp(out - dcComp, -1.2, 1.2);
}

double SynthSawTableBank::sampleFourier(double phase, double phaseStep, double curve) const
{
    return sampleMipTable(m_fourierTables, phase, phaseStep, curve);
}

double SynthSawTableBank::sampleLanczos(double phase, double phaseStep, double curve) const
{
    return sampleMipTable(m_lanczosTables, phase, phaseStep, curve);
}

double SynthSawTableBank::samplePolyBlep(double phase, double phaseStep, double curve, double oddEven, double character)
{
    const double fund { polyBlepSawAt(phase, phaseStep, curve) };
    const double oct { (phaseStep * 2.0 < 0.48) ? polyBlepSawAt(phase * 2.0, phaseStep * 2.0, curve) : 0.0 };
    double out { applyOddEven(fund, oct, oddEven) };
    if (character > 1e-4) {
        const double ch { std::clamp(character, 0.0, 1.0) };
        out = std::tanh(out * (1.0 + ch * 0.65) + ch * 0.3 * std::sin(std::numbers::pi * out));
    }
    return std::clamp(out, -1.2, 1.2);
}

double SynthSawTableBank::sampleCurvedRamp(double phase, double phaseStep, double curve, double oddEven, double character)
{
    const double fund { curvedRampAt(phase, phaseStep, curve, character) };
    const double oct { (phaseStep * 2.0 < 0.48) ? curvedRampAt(phase * 2.0, phaseStep * 2.0, curve, character) : 0.0 };
    return std::clamp(applyOddEven(fund, oct, oddEven), -1.2, 1.2);
}

double SynthSawTableBank::sampleMorphed(double phase, double phaseStep, double modelMorph, double curve, double oddEven, double character) const
{
    const double m { std::clamp(modelMorph, 0.0, 3.0) };
    const int i0 { static_cast<int>(std::floor(m)) };
    const int i1 { std::min(3, i0 + 1) };
    const double frac { m - static_cast<double>(i0) };

    const auto evalModel = [&](int model) {
        switch (model) {
        case 0:
            return sampleFourier(phase, phaseStep, curve);
        case 1:
            return sampleLanczos(phase, phaseStep, curve);
        case 2:
            return samplePolyBlep(phase, phaseStep, curve, oddEven, character);
        default:
            return sampleCurvedRamp(phase, phaseStep, curve, oddEven, character);
        }
    };

    const double v0 { evalModel(i0) };
    if (i0 == i1 || frac < 1e-5) {
        return v0;
    }
    const double v1 { evalModel(i1) };
    return v0 + (v1 - v0) * frac;
}

std::vector<float> SynthSawTableBank::previewWaveform(double modelMorph, double curve, double oddEven, double character, size_t points) const
{
    if (points == 0) {
        return {};
    }
    std::vector<float> samples;
    samples.reserve(points);
    constexpr double PreviewPhaseStep { 220.0 / 48000.0 };
    for (size_t i = 0; i < points; i++) {
        // Two full cycles for visual clarity in the preview strip
        const double phase { wrapPhase(2.0 * static_cast<double>(i) / static_cast<double>(points)) };
        const double v { sampleMorphed(phase, PreviewPhaseStep, modelMorph, curve, oddEven, character) };
        samples.push_back(static_cast<float>(std::clamp(v * 0.8, -1.0, 1.0)));
    }
    return samples;
}

} // namespace noteahead
