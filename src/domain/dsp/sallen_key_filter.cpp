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

#include "sallen_key_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

double asymmetricDiodeClip(double v)
{
    return v >= 0.0 ? std::tanh(v * 1.15) : std::tanh(v * 0.85);
}

} // namespace

void SallenKeyFilter::setSampleRate(double sampleRate)
{
    DspComponent::setSampleRate(sampleRate);
    updateCoefficients();
}

void SallenKeyFilter::setCutoff(double frequency)
{
    m_cutoff = frequency;
    updateCoefficients();
}

void SallenKeyFilter::setResonance(double resonance)
{
    m_k = std::clamp(resonance, 0.0, 1.0) * 1.98;
}

void SallenKeyFilter::setDrive(double drive)
{
    m_drive = 1.0 + std::clamp(drive, 0.0, 1.0) * 3.5;
}

void SallenKeyFilter::updateCoefficients()
{
    const double sr { std::max(1.0, m_sampleRate) };
    const double fc { std::clamp(m_cutoff, 10.0, 0.45 * sr) };
    if (fc == m_lastCutoff && sr == m_lastSampleRate) {
        return;
    }
    m_lastCutoff = fc;
    m_lastSampleRate = sr;

    const double g { std::tan(std::numbers::pi * fc / sr) };
    m_G = g / (1.0 + g);
}

double SallenKeyFilter::process(double input)
{
    updateCoefficients();

    const double xSat { std::tanh(input * m_drive) / m_drive };
    const double oneMinusG { 1.0 - m_G };
    const double s1 { oneMinusG * m_s1 };
    const double s2 { oneMinusG * m_s2 };

    // Estimate the linear band-pass state before applying asymmetric diode feedback clipping.
    const double denom { std::max(0.25, 1.0 - m_k * m_G * oneMinusG) };
    const double y1Lin { (m_G * xSat + s1 - m_k * m_G * s2) / denom };
    const double y2Lin { m_G * y1Lin + s2 };
    const double bp { y1Lin - y2Lin };

    const double clipScale { 1.0 + (m_drive - 1.0) * 0.25 };
    const double fb { asymmetricDiodeClip(bp * clipScale) / clipScale };
    const double u1 { xSat + m_k * fb };
    const double y1 { m_G * u1 + s1 };
    const double y2 { m_G * y1 + s2 };

    m_s1 = std::tanh((2.0 * y1 - m_s1) * 0.5) * 2.0;
    m_s2 = std::tanh((2.0 * y2 - m_s2) * 0.5) * 2.0;
    return y2;
}

void SallenKeyFilter::reset()
{
    m_s1 = 0.0;
    m_s2 = 0.0;
}

} // namespace noteahead
