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

#include "vocal_formant_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

struct VowelTarget
{
    std::array<double, 3> freqHz;
    std::array<double, 3> amp;
};

// Five sung/trance vowels: U -> O -> A -> E -> I
constexpr std::array<VowelTarget, 5> VowelTable { {
  { { 320.0, 800.0, 2400.0 }, { 1.0, 0.75, 0.45 } }, // /u/
  { { 450.0, 900.0, 2550.0 }, { 1.0, 0.80, 0.50 } }, // /o/
  { { 730.0, 1180.0, 2650.0 }, { 1.0, 0.90, 0.55 } }, // /a/
  { { 530.0, 1840.0, 2650.0 }, { 0.95, 0.95, 0.65 } }, // /e/
  { { 290.0, 2290.0, 3010.0 }, { 0.90, 1.00, 0.70 } }, // /i/
} };

constexpr double TiltFrequencyHz { 900.0 };
constexpr double DenormalFloor { 1.0e-15 };

} // namespace

void VocalFormantFilter::setSampleRate(double sampleRate)
{
    DspComponent::setSampleRate(sampleRate);
    updateFilters();
}

void VocalFormantFilter::setVowel(double vowel01)
{
    m_vowel = std::clamp(vowel01, 0.0, 1.0);
}

void VocalFormantFilter::setResonance(double resonance01)
{
    m_resonance = std::clamp(resonance01, 0.0, 1.0);
}

void VocalFormantFilter::setStereoOffset(double offsetBipolar)
{
    m_stereoOffset = std::clamp(offsetBipolar, -1.0, 1.0);
}

void VocalFormantFilter::updateFilters()
{
    const double sr = sampleRate();
    if (sr <= 0.0) {
        return;
    }

    if (std::abs(m_vowel - m_lastVowel) < 1.0e-5 && std::abs(m_resonance - m_lastResonance) < 1.0e-5 && std::abs(m_stereoOffset - m_lastStereoOffset) < 1.0e-5 && sr == m_lastSampleRate) {
        return;
    }

    m_lastVowel = m_vowel;
    m_lastResonance = m_resonance;
    m_lastStereoOffset = m_stereoOffset;
    m_lastSampleRate = sr;

    m_tiltRate = 1.0 - std::exp(-2.0 * std::numbers::pi * std::min(TiltFrequencyHz, sr * 0.45) / sr);

    const double pos = m_vowel * static_cast<double>(VowelTable.size() - 1);
    const size_t i0 = std::min(static_cast<size_t>(std::floor(pos)), VowelTable.size() - 2);
    const size_t i1 = i0 + 1;
    const double frac = pos - static_cast<double>(i0);

    // Map resonance 0..1 smoothly to Q 3.5 .. 16.0
    const double baseQ = 3.5 + m_resonance * m_resonance * 12.5;
    // Scale output gently inversely with sqrt(Q) so resonant formant peaks stay near normal filter levels
    const double qComp = std::sqrt(3.5 / baseQ) * 1.45;
    const double shiftL = 1.0 - m_stereoOffset * 0.15;
    const double shiftR = 1.0 + m_stereoOffset * 0.15;

    for (size_t f = 0; f < FormantCount; f++) {
        // Log-frequency interpolation between adjacent vowels preserves perceived formant spacing
        const double f0 = VowelTable[i0].freqHz[f];
        const double f1 = VowelTable[i1].freqHz[f];
        const double centerHz = f0 * std::pow(f1 / f0, frac);
        const double amp = VowelTable[i0].amp[f] + (VowelTable[i1].amp[f] - VowelTable[i0].amp[f]) * frac;

        const double q = baseQ * (f == 0 ? 1.0 : (f == 1 ? 1.15 : 1.3));
        m_filtersL[f].calculateBandPass(std::clamp(centerHz * shiftL, 80.0, sr * 0.44), sr, q);
        m_filtersR[f].calculateBandPass(std::clamp(centerHz * shiftR, 80.0, sr * 0.44), sr, q);

        const double sign = (f % 2 == 0) ? 1.0 : -1.0;
        m_gainsL[f] = sign * amp * qComp;
        m_gainsR[f] = sign * amp * qComp;
    }
}

void VocalFormantFilter::processSample(double & left, double & right)
{
    if (sampleRate() <= 0.0) {
        return;
    }

    updateFilters();

    m_tiltL += (left - m_tiltL) * m_tiltRate;
    m_tiltR += (right - m_tiltR) * m_tiltRate;
    if (std::abs(m_tiltL) < DenormalFloor) {
        m_tiltL = 0.0;
    }
    if (std::abs(m_tiltR) < DenormalFloor) {
        m_tiltR = 0.0;
    }

    // Gentle glottal warmth keeps both air noise and rich saw waveforms vocal without smothering F2/F3
    const double srcL = 0.65 * left + 0.35 * m_tiltL;
    const double srcR = 0.65 * right + 0.35 * m_tiltR;

    double outL = 0.0;
    double outR = 0.0;
    for (size_t f = 0; f < FormantCount; f++) {
        outL += m_filtersL[f].process(srcL) * m_gainsL[f];
        outR += m_filtersR[f].process(srcR) * m_gainsR[f];
    }

    left = outL;
    right = outR;
}

void VocalFormantFilter::reset()
{
    m_tiltL = 0.0;
    m_tiltR = 0.0;
    for (size_t f = 0; f < FormantCount; f++) {
        m_filtersL[f].reset();
        m_filtersR[f].reset();
    }
    m_lastSampleRate = -1.0;
}

} // namespace noteahead
