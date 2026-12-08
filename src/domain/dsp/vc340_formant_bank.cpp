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

#include "vc340_formant_bank.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr double TiltFrequencyHz { 200.0 };
constexpr double MaleOutputGain { 9.0 };
constexpr double FemaleOutputGain { 16.5 };

struct FormantSpec
{
    double frequency;
    double bandwidth;
    double gain;
};

constexpr std::array<FormantSpec, 4> MaleFormantSpecs { {
  { 290.0, 110.0, 0.35 },
  { 700.0, 95.0, 1.0 },
  { 900.0, 95.0, 1.4 },
  { 2530.0, 220.0, 1.6 },
} };

constexpr std::array<FormantSpec, 4> FemaleFormantSpecs { {
  { 380.0, 120.0, 0.20 },
  { 850.0, 85.0, 1.0 },
  { 1220.0, 120.0, 0.9 },
  { 2810.0, 240.0, 1.25 },
} };

} // namespace

Vc340FormantBank::Vc340FormantBank()
{
    for (auto & f : m_filtersMale) {
        f.setMode(CascadedSvf::Mode::BandPass);
        f.setOrder(2);
    }
    for (auto & f : m_filtersFemale) {
        f.setMode(CascadedSvf::Mode::BandPass);
        f.setOrder(2);
    }
}

void Vc340FormantBank::setSampleRate(double sampleRate)
{
    if (sampleRate <= 0.0 || std::abs(m_sampleRate - sampleRate) < 0.1) {
        return;
    }
    m_sampleRate = sampleRate;
    updateFilters();
}

void Vc340FormantBank::process(double maleIn, double femaleIn, double & maleOut, double & femaleOut)
{
    if (m_sampleRate <= 0.0) {
        maleOut = maleIn;
        femaleOut = femaleIn;
        return;
    }

    m_maleTilt.process(maleIn);
    m_femaleTilt.process(femaleIn);

    constexpr FormantList maleFormants { {
      { MaleFormantSpecs[0].frequency, MaleFormantSpecs[0].bandwidth, MaleFormantSpecs[0].gain },
      { MaleFormantSpecs[1].frequency, MaleFormantSpecs[1].bandwidth, MaleFormantSpecs[1].gain },
      { MaleFormantSpecs[2].frequency, MaleFormantSpecs[2].bandwidth, MaleFormantSpecs[2].gain },
      { MaleFormantSpecs[3].frequency, MaleFormantSpecs[3].bandwidth, MaleFormantSpecs[3].gain },
    } };
    constexpr FormantList femaleFormants { {
      { FemaleFormantSpecs[0].frequency, FemaleFormantSpecs[0].bandwidth, FemaleFormantSpecs[0].gain },
      { FemaleFormantSpecs[1].frequency, FemaleFormantSpecs[1].bandwidth, FemaleFormantSpecs[1].gain },
      { FemaleFormantSpecs[2].frequency, FemaleFormantSpecs[2].bandwidth, FemaleFormantSpecs[2].gain },
      { FemaleFormantSpecs[3].frequency, FemaleFormantSpecs[3].bandwidth, FemaleFormantSpecs[3].gain },
    } };

    maleOut = filterRegister(m_filtersMale, maleFormants, m_maleTilt.lowPass(), MaleOutputGain);
    femaleOut = filterRegister(m_filtersFemale, femaleFormants, m_femaleTilt.lowPass(), FemaleOutputGain);
}

void Vc340FormantBank::reset()
{
    for (auto & f : m_filtersMale) {
        f.reset();
    }
    for (auto & f : m_filtersFemale) {
        f.reset();
    }
    m_maleTilt.reset();
    m_femaleTilt.reset();
}

double Vc340FormantBank::filterRegister(std::array<CascadedSvf, FormantCount> & filters, const FormantList & formants, double input, double outputGain)
{
    double sum = 0.0;
    for (size_t i = 0; i < filters.size(); i++) {
        const double polarity = (i % 2 == 0) ? 1.0 : -1.0;
        const double normalization = formants[i].bandwidth / formants[i].frequency;
        sum += polarity * formants[i].gain * normalization * filters[i].process(input);
    }
    return sum * outputGain;
}

void Vc340FormantBank::setFilterFrequency(CascadedSvf & filter, double freqHz) const
{
    const double maxFreq = std::min(20000.0, m_sampleRate * 0.49);
    const double cutoff = std::log2(freqHz / 20.0) / std::log2(maxFreq / 20.0);
    filter.setCutoff(cutoff);
}

void Vc340FormantBank::setFilterQ(CascadedSvf & filter, double q) const
{
    const double resonance = std::clamp(1.0 - 1.0 / (2.0 * q), 0.0, 0.99);
    filter.setResonance(resonance);
}

void Vc340FormantBank::updateFilters()
{
    if (m_sampleRate <= 0.0) {
        return;
    }

    m_maleTilt.calculate(TiltFrequencyHz, m_sampleRate);
    m_femaleTilt.calculate(TiltFrequencyHz, m_sampleRate);

    for (size_t i = 0; i < FormantCount; i++) {
        m_filtersMale[i].setSampleRate(m_sampleRate);
        setFilterFrequency(m_filtersMale[i], MaleFormantSpecs[i].frequency);
        setFilterQ(m_filtersMale[i], MaleFormantSpecs[i].frequency / MaleFormantSpecs[i].bandwidth);

        m_filtersFemale[i].setSampleRate(m_sampleRate);
        setFilterFrequency(m_filtersFemale[i], FemaleFormantSpecs[i].frequency);
        setFilterQ(m_filtersFemale[i], FemaleFormantSpecs[i].frequency / FemaleFormantSpecs[i].bandwidth);
    }
}

} // namespace noteahead
