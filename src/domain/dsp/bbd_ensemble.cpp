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

#include "bbd_ensemble.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double BbdCutoffHz { 9500.0 };
constexpr double MixSmoothSeconds { 0.015 };
constexpr double TailSeconds { 0.015 };
constexpr std::array<double, 3> LeftTapPhases { 0.0, 1.0 / 3.0, 2.0 / 3.0 };
constexpr std::array<double, 3> RightTapPhases { 1.0 / 6.0, 0.5, 5.0 / 6.0 };

double sineCycle(double phase)
{
    return std::sin(2.0 * std::numbers::pi * (phase - std::floor(phase)));
}

double softClipBbd(double sample)
{
    return sample / (1.0 + 0.06 * std::abs(sample));
}

} // namespace

BbdEnsemble::BbdEnsemble(Profile profile)
  : m_profile { profile }
{
    updateBuffers();
}

void BbdEnsemble::setSampleRate(double sampleRate)
{
    if (sampleRate <= 0.0 || (!m_bufferL.empty() && std::abs(m_sampleRate - sampleRate) < 0.1)) {
        return;
    }
    DspComponent::setSampleRate(sampleRate);
    updateBuffers();
}

void BbdEnsemble::updateBuffers()
{
    if (m_sampleRate <= 0.0) {
        return;
    }
    const size_t minSize = static_cast<size_t>(std::ceil(0.050 * m_sampleRate));
    size_t size = 64;
    while (size < minSize) {
        size *= 2;
    }
    m_bufferL.assign(size, 0.0);
    m_bufferR.assign(size, 0.0);
    m_mask = size - 1;
    m_writePos = 0;

    for (auto & f : m_lowPassL) {
        f.calculate(BbdCutoffHz, m_sampleRate);
        f.reset();
    }
    for (auto & f : m_lowPassR) {
        f.calculate(BbdCutoffHz, m_sampleRate);
        f.reset();
    }
}

void BbdEnsemble::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!m_hasProcessed) {
        m_wetMix = enabled ? 1.0 : 0.0;
    }
}

bool BbdEnsemble::enabled() const
{
    return m_enabled;
}

uint32_t BbdEnsemble::tailSamples() const
{
    if (m_sampleRate <= 0.0) {
        return 0;
    }
    return static_cast<uint32_t>(std::ceil(TailSeconds * m_sampleRate));
}

double BbdEnsemble::readCubic(const std::vector<double> & buffer, double delaySamples) const
{
    const double clampedDelay = std::clamp(delaySamples, 2.0, static_cast<double>(buffer.size() - 4));
    const double readPos = static_cast<double>(m_writePos) - clampedDelay + static_cast<double>(buffer.size());
    const double floored = std::floor(readPos);
    const size_t i1 = static_cast<size_t>(floored) & m_mask;
    const size_t i0 = (i1 - 1) & m_mask;
    const size_t i2 = (i1 + 1) & m_mask;
    const size_t i3 = (i1 + 2) & m_mask;
    const double t = readPos - floored;

    const double y0 = buffer[i0];
    const double y1 = buffer[i1];
    const double y2 = buffer[i2];
    const double y3 = buffer[i3];

    const double a = -0.5 * y0 + 1.5 * y1 - 1.5 * y2 + 0.5 * y3;
    const double b = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double c = -0.5 * y0 + 0.5 * y2;
    const double d = y1;
    return ((a * t + b) * t + c) * t + d;
}

void BbdEnsemble::process(double & left, double & right)
{
    if (m_sampleRate <= 0.0 || m_bufferL.empty()) {
        return;
    }

    m_hasProcessed = true;

    const double dryL = left;
    const double dryR = right;
    m_bufferL[m_writePos] = dryL;
    m_bufferR[m_writePos] = dryR;

    const double targetMix = m_enabled ? 1.0 : 0.0;
    if (m_wetMix != targetMix) {
        const double step = 1.0 / std::max(1.0, MixSmoothSeconds * m_sampleRate);
        if (m_wetMix < targetMix) {
            m_wetMix = std::min(targetMix, m_wetMix + step);
        } else {
            m_wetMix = std::max(targetMix, m_wetMix - step);
        }
    }

    double baseDelayMs = 5.0;
    double slowRateHz = 0.6;
    double slowDepthMs = 0.75;
    double fastRateHz = 6.0;
    double fastDepthMs = 0.18;

    if (m_profile == Profile::Strings) {
        baseDelayMs = 4.5;
        slowRateHz = 0.75;
        slowDepthMs = 0.55;
        fastRateHz = 5.5;
        fastDepthMs = 0.08;
    }

    m_slowPhase += slowRateHz / m_sampleRate;
    if (m_slowPhase >= 1.0) {
        m_slowPhase -= 1.0;
    }
    m_fastPhase += fastRateHz / m_sampleRate;
    if (m_fastPhase >= 1.0) {
        m_fastPhase -= 1.0;
    }

    if (m_wetMix > 0.0) {
        const double msToSamples = m_sampleRate * 0.001;
        double sumL = 0.0;
        double sumR = 0.0;

        for (size_t i = 0; i < 3; i++) {
            const double delayL = (baseDelayMs + slowDepthMs * sineCycle(m_slowPhase + LeftTapPhases[i])
                                   + fastDepthMs * sineCycle(m_fastPhase + LeftTapPhases[i]))
              * msToSamples;
            const double delayR = (baseDelayMs + slowDepthMs * sineCycle(m_slowPhase + RightTapPhases[i])
                                   + fastDepthMs * sineCycle(m_fastPhase + RightTapPhases[i]))
              * msToSamples;
            sumL += readCubic(m_bufferL, delayL);
            sumR += readCubic(m_bufferR, delayR);
        }

        double wetL = softClipBbd(sumL * (1.0 / 3.0));
        double wetR = softClipBbd(sumR * (1.0 / 3.0));

        for (auto & f : m_lowPassL) {
            f.process(wetL);
            wetL = f.lowPass();
        }
        for (auto & f : m_lowPassR) {
            f.process(wetR);
            wetR = f.lowPass();
        }

        left = dryL + (wetL - dryL) * m_wetMix;
        right = dryR + (wetR - dryR) * m_wetMix;
    }

    m_writePos = (m_writePos + 1) & m_mask;
}

void BbdEnsemble::reset()
{
    std::fill(m_bufferL.begin(), m_bufferL.end(), 0.0);
    std::fill(m_bufferR.begin(), m_bufferR.end(), 0.0);
    m_writePos = 0;
    m_slowPhase = 0.0;
    m_fastPhase = 0.0;
    m_hasProcessed = false;
    m_wetMix = m_enabled ? 1.0 : 0.0;
    for (auto & f : m_lowPassL) {
        f.reset();
    }
    for (auto & f : m_lowPassR) {
        f.reset();
    }
}

} // namespace noteahead
