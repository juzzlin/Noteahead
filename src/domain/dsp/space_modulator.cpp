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

#include "space_modulator.hpp"

#include "../../common/parameter_mapper.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double TwoPi { 2.0 * std::numbers::pi };
constexpr double MaxFlangerSeconds { 0.030 };
constexpr double MaxCombSeconds { 0.050 };
constexpr double DenormalFloor { 1.0e-15 };
constexpr double QuietFloor { 1.0e-6 };

// Matched quadrature Hilbert all-pass pole radii (Olli Niemitalo coefficients).
// Branch 1 carries an additional 1-sample delay to achieve ~90-degree phase difference across 30 Hz..15 kHz.
constexpr std::array<double, 4> HilbertCoeffA {
    0.6923878 * 0.6923878,
    0.9360654322959 * 0.9360654322959,
    0.9882295226860 * 0.9882295226860,
    0.9987488452737 * 0.9987488452737
};
constexpr std::array<double, 4> HilbertCoeffB {
    0.4021921162426 * 0.4021921162426,
    0.8561710882420 * 0.8561710882420,
    0.9722909545651 * 0.9722909545651,
    0.9952884791278 * 0.9952884791278
};

double flushDenormal(double value)
{
    return std::abs(value) < DenormalFloor ? 0.0 : value;
}

} // namespace

double SpaceModulator::PhaserChannel::process(double input, double apCoeff, double fb)
{
    double s = std::tanh(input + feedbackState * fb);
    for (int stage = 0; stage < PhaserStages; stage++) {
        const double x0 = s;
        const double y0 = apCoeff * (x0 - y1[stage]) + x1[stage];
        x1[stage] = flushDenormal(x0);
        y1[stage] = flushDenormal(y0);
        s = y0;
    }
    feedbackState = flushDenormal(s);
    return s;
}

void SpaceModulator::PhaserChannel::reset()
{
    x1.fill(0.0);
    y1.fill(0.0);
    feedbackState = 0.0;
}

void SpaceModulator::HilbertPair::process(double input, double & outI, double & outQ)
{
    // 1-sample delay sits on branch A (HilbertCoeffA) for exact -90 deg relative quadrature phase
    double a = branch1DelayX1;
    branch1DelayX1 = input;
    for (int i = 0; i < HilbertSections; i++) {
        const double c = HilbertCoeffA[i];
        const double y = aX2[i] - c * (a - aY2[i]);
        aX2[i] = aX1[i];
        aX1[i] = flushDenormal(a);
        aY2[i] = aY1[i];
        aY1[i] = flushDenormal(y);
        a = y;
    }

    double b = input;
    for (int i = 0; i < HilbertSections; i++) {
        const double c = HilbertCoeffB[i];
        const double y = bX2[i] - c * (b - bY2[i]);
        bX2[i] = bX1[i];
        bX1[i] = flushDenormal(b);
        bY2[i] = bY1[i];
        bY1[i] = flushDenormal(y);
        b = y;
    }

    outI = a;
    outQ = b;
}

void SpaceModulator::HilbertPair::reset()
{
    aX1.fill(0.0);
    aX2.fill(0.0);
    aY1.fill(0.0);
    aY2.fill(0.0);
    bX1.fill(0.0);
    bX2.fill(0.0);
    bY1.fill(0.0);
    bY2.fill(0.0);
    branch1DelayX1 = 0.0;
    feedbackState = 0.0;
}

SpaceModulator::SpaceModulator()
{
    allocateDelays();
}

void SpaceModulator::setSampleRate(double sampleRate)
{
    DspComponent::setSampleRate(sampleRate);
    allocateDelays();
}

void SpaceModulator::allocateDelays()
{
    const double sr = sampleRate();
    if (sr <= 0.0) {
        return;
    }
    if (std::abs(sr - m_allocatedSampleRate) < 1.0 && m_flangerL.capacity() > 0) {
        return;
    }
    m_allocatedSampleRate = sr;
    const size_t maxFlanger = static_cast<size_t>(std::ceil(MaxFlangerSeconds * sr)) + 8;
    const size_t maxComb = static_cast<size_t>(std::ceil(MaxCombSeconds * sr)) + 8;
    m_flangerL.setMaxDelay(maxFlanger);
    m_flangerR.setMaxDelay(maxFlanger);
    m_combL.setMaxDelay(maxComb);
    m_combR.setMaxDelay(maxComb);
    reset();
}

void SpaceModulator::setMode(Mode mode)
{
    m_mode = mode;
}

SpaceModulator::Mode SpaceModulator::mode() const
{
    return m_mode;
}

void SpaceModulator::setRate(double rate)
{
    m_rate = std::clamp(rate, 0.0, 1.0);
}

void SpaceModulator::setDepth(double depth)
{
    m_depth = std::clamp(depth, 0.0, 1.0);
}

void SpaceModulator::setFeedback(double feedback)
{
    m_feedback = std::clamp(feedback, -1.0, 1.0);
}

void SpaceModulator::setMix(double mix)
{
    m_mix = std::clamp(mix, 0.0, 1.0);
}

void SpaceModulator::processSample(double & left, double & right)
{
    const double sr = sampleRate();
    if (sr <= 0.0 || m_mode == Mode::Off || m_mix <= 1.0e-4) {
        if (m_quietFrames < SettledQuietFrames) {
            m_quietFrames++;
        }
        return;
    }

    const double dryL = left;
    const double dryR = right;
    const double dryMag = std::max(std::abs(dryL), std::abs(dryR));
    double wetL = dryL;
    double wetR = dryR;
    double tailEnergy = 0.0;

    switch (m_mode) {
    case Mode::Off:
        return;

    case Mode::Phaser: {
        const double lfoHz = ParameterMapper::mapExponential(m_rate, 0.05, 10.0);
        const double lfoL = 0.5 + 0.5 * std::sin(TwoPi * m_lfoPhase);
        const double lfoR = 0.5 + 0.5 * std::cos(TwoPi * m_lfoPhase);
        m_lfoPhase += lfoHz / sr;
        m_lfoPhase -= std::floor(m_lfoPhase);

        const double minHz = 120.0;
        const double maxHz = std::min(4400.0, sr * 0.42);
        const double sweepL = minHz * std::pow(maxHz / minHz, 0.5 + (lfoL - 0.5) * m_depth);
        const double sweepR = minHz * std::pow(maxHz / minHz, 0.5 + (lfoR - 0.5) * m_depth);
        const auto toAllPassCoeff = [sr](double hz) {
            const double t = std::tan(std::numbers::pi * hz / sr);
            return (t - 1.0) / (t + 1.0);
        };
        const double fb = m_feedback * 0.85;
        const double phasedL = m_phaserL.process(dryL, toAllPassCoeff(sweepL), fb);
        const double phasedR = m_phaserR.process(dryR, toAllPassCoeff(sweepR), fb);
        // Classic phaser notch response sums dry + phase-shifted signal
        wetL = 0.5 * (dryL + phasedL);
        wetR = 0.5 * (dryR + phasedR);
        tailEnergy = std::max(std::abs(m_phaserL.feedbackState), std::abs(m_phaserR.feedbackState));
        break;
    }

    case Mode::Flanger: {
        const double lfoHz = ParameterMapper::mapExponential(m_rate, 0.05, 6.0);
        const double lfoL = 0.5 + 0.5 * std::sin(TwoPi * m_lfoPhase);
        const double lfoR = 0.5 + 0.5 * std::cos(TwoPi * m_lfoPhase);
        m_lfoPhase += lfoHz / sr;
        m_lfoPhase -= std::floor(m_lfoPhase);

        const double minSamples = 0.0004 * sr;
        const double maxSamples = std::min(0.012 * sr, static_cast<double>(m_flangerL.capacity()) - 4.0);
        const double dL = std::clamp(minSamples + (maxSamples - minSamples) * (0.5 + (lfoL - 0.5) * m_depth), 1.0, maxSamples);
        const double dR = std::clamp(minSamples + (maxSamples - minSamples) * (0.5 + (lfoR - 0.5) * m_depth), 1.0, maxSamples);

        m_flangerL.setFractionalDelay(dL);
        m_flangerR.setFractionalDelay(dR);
        const double tapL = m_flangerL.read();
        const double tapR = m_flangerR.read();
        const double fb = m_feedback * 0.88;
        m_flangerL.write(flushDenormal(std::tanh(dryL + tapL * fb)));
        m_flangerR.write(flushDenormal(std::tanh(dryR + tapR * fb)));
        m_flangerFbL = tapL;
        m_flangerFbR = tapR;
        wetL = 0.5 * (dryL + tapL);
        wetR = 0.5 * (dryR + tapR);
        tailEnergy = std::max(std::abs(tapL), std::abs(tapR));
        break;
    }

    case Mode::Comb: {
        const double baseHz = ParameterMapper::mapExponential(m_rate, 30.0, 1800.0);
        const double detuneFactor = 1.0 + m_depth * 0.12;
        const double maxDelay = static_cast<double>(m_combL.capacity()) - 4.0;
        const double dL = std::clamp(sr / (baseHz * detuneFactor), 2.0, maxDelay);
        const double dR = std::clamp(sr / (baseHz / detuneFactor), 2.0, maxDelay);

        m_combL.setFractionalDelay(dL);
        m_combR.setFractionalDelay(dR);
        const double tapL = m_combL.read();
        const double tapR = m_combR.read();

        const double damp = 0.35;
        m_combLpL = flushDenormal(tapL + damp * (m_combLpL - tapL));
        m_combLpR = flushDenormal(tapR + damp * (m_combLpR - tapR));

        const double fb = m_feedback * 0.93;
        m_combL.write(flushDenormal(1.5 * std::tanh((dryL + m_combLpL * fb) / 1.5)));
        m_combR.write(flushDenormal(1.5 * std::tanh((dryR + m_combLpR * fb) / 1.5)));
        m_combFbL = tapL;
        m_combFbR = tapR;
        wetL = 0.5 * dryL + 0.7 * tapL;
        wetR = 0.5 * dryR + 0.7 * tapR;
        tailEnergy = std::max(std::abs(tapL), std::abs(tapR));
        break;
    }

    case Mode::FreqShift: {
        // Rate covers bipolar exponential shift sensitivity via depth + rate: rate below 0.5 shifts down, above shifts up
        const double shiftMagnitudeHz = ParameterMapper::mapExponential(std::abs(m_rate - 0.5) * 2.0, 0.1, 180.0) * (0.1 + 0.9 * m_depth);
        const double signedHz = (m_rate >= 0.5 ? 1.0 : -1.0) * shiftMagnitudeHz;
        m_shiftPhase += signedHz / sr;
        m_shiftPhase -= std::floor(m_shiftPhase);

        const double fb = std::clamp(m_feedback, -1.0, 1.0) * 0.65;
        const double inL = std::tanh(dryL + m_hilbertL.feedbackState * fb);
        const double inR = std::tanh(dryR + m_hilbertR.feedbackState * fb);

        double iL = 0.0;
        double qL = 0.0;
        double iR = 0.0;
        double qR = 0.0;
        m_hilbertL.process(inL, iL, qL);
        m_hilbertR.process(inR, iR, qR);

        const double c = std::cos(TwoPi * m_shiftPhase);
        const double s = std::sin(TwoPi * m_shiftPhase);
        // Shift left +signedHz and stereo-offset right slightly in opposite/detuned direction when depth > 0
        const double shiftedL = iL * c + qL * s;
        const double stereoSignR = m_depth > 0.05 ? -1.0 : 1.0;
        const double shiftedR = iR * c + qR * (s * stereoSignR);

        m_hilbertL.feedbackState = flushDenormal(shiftedL);
        m_hilbertR.feedbackState = flushDenormal(shiftedR);
        wetL = shiftedL;
        wetR = shiftedR;
        tailEnergy = std::max(std::abs(shiftedL), std::abs(shiftedR));
        break;
    }
    }

    if (dryMag < QuietFloor && tailEnergy < QuietFloor) {
        if (m_quietFrames < SettledQuietFrames) {
            m_quietFrames++;
        }
    } else {
        m_quietFrames = 0;
    }

    left = dryL * (1.0 - m_mix) + wetL * m_mix;
    right = dryR * (1.0 - m_mix) + wetR * m_mix;
}

bool SpaceModulator::isSettled() const
{
    return m_quietFrames >= SettledQuietFrames;
}

void SpaceModulator::reset()
{
    m_lfoPhase = 0.0;
    m_shiftPhase = 0.0;
    m_flangerFbL = 0.0;
    m_flangerFbR = 0.0;
    m_combFbL = 0.0;
    m_combFbR = 0.0;
    m_combLpL = 0.0;
    m_combLpR = 0.0;
    m_phaserL.reset();
    m_phaserR.reset();
    m_flangerL.reset();
    m_flangerR.reset();
    m_combL.reset();
    m_combR.reset();
    m_hilbertL.reset();
    m_hilbertR.reset();
    m_quietFrames = SettledQuietFrames;
}

} // namespace noteahead
