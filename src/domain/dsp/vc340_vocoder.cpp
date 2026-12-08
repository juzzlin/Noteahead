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

#include "vc340_vocoder.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr std::array<double, Vc340Vocoder::BandCount> BandFrequenciesHz {
    130.0, 210.0, 330.0, 510.0, 780.0, 1180.0, 1750.0, 2550.0, 3650.0, 5200.0
};

constexpr double BandQ { 5.5 };
constexpr double InvBandQ { 1.0 / BandQ };
constexpr double AttackSeconds { 0.010 };
constexpr double ReleaseSeconds { 0.040 };
constexpr double SibilanceHpfHz { 4500.0 };
constexpr double MakeupGain { 3.5 };
constexpr double SibilanceBlendGain { 0.25 };

} // namespace

Vc340Vocoder::Vc340Vocoder()
{
    for (size_t i = 0; i < BandCount; i++) {
        m_analysisL[i].setMode(CascadedSvf::Mode::BandPass);
        m_analysisL[i].setOrder(2);
        m_analysisR[i].setMode(CascadedSvf::Mode::BandPass);
        m_analysisR[i].setOrder(2);

        m_synthesisL[i].setMode(CascadedSvf::Mode::BandPass);
        m_synthesisL[i].setOrder(2);
        m_synthesisR[i].setMode(CascadedSvf::Mode::BandPass);
        m_synthesisR[i].setOrder(2);
    }

    m_sibHpfL.setMode(CascadedSvf::Mode::HighPass);
    m_sibHpfL.setOrder(2);
    m_sibHpfR.setMode(CascadedSvf::Mode::HighPass);
    m_sibHpfR.setOrder(2);
}

void Vc340Vocoder::setSampleRate(double sampleRate)
{
    if (sampleRate <= 0.0 || std::abs(m_sampleRate - sampleRate) < 0.1) {
        return;
    }
    DspComponent::setSampleRate(sampleRate);
    updateFilters();
}

void Vc340Vocoder::setSibilance(double sibilance)
{
    m_sibilance = std::clamp(sibilance, 0.0, 1.0);
}

double Vc340Vocoder::sibilance() const
{
    return m_sibilance;
}

void Vc340Vocoder::process(double carrierL, double carrierR, double modulatorL, double modulatorR, double & outL, double & outR)
{
    if (m_sampleRate <= 0.0) {
        outL = carrierL;
        outR = carrierR;
        return;
    }

    double sumL = 0.0;
    double sumR = 0.0;

    for (size_t i = 0; i < BandCount; i++) {
        const double modBandL = std::abs(m_analysisL[i].process(modulatorL)) * InvBandQ;
        const double modBandR = std::abs(m_analysisR[i].process(modulatorR)) * InvBandQ;

        const double coeffL = modBandL > m_envL[i] ? m_attackCoeff : m_releaseCoeff;
        const double coeffR = modBandR > m_envR[i] ? m_attackCoeff : m_releaseCoeff;
        m_envL[i] += (modBandL - m_envL[i]) * coeffL;
        m_envR[i] += (modBandR - m_envR[i]) * coeffR;

        const double synBandL = m_synthesisL[i].process(carrierL) * InvBandQ;
        const double synBandR = m_synthesisR[i].process(carrierR) * InvBandQ;

        const double polarity = (i % 2 == 0) ? 1.0 : -1.0;
        sumL += polarity * synBandL * m_envL[i];
        sumR += polarity * synBandR * m_envR[i];
    }

    const double sibL = m_sibHpfL.process(modulatorL) * (m_sibilance * SibilanceBlendGain);
    const double sibR = m_sibHpfR.process(modulatorR) * (m_sibilance * SibilanceBlendGain);

    outL = sumL * MakeupGain + sibL;
    outR = sumR * MakeupGain + sibR;
}

void Vc340Vocoder::reset()
{
    for (size_t i = 0; i < BandCount; i++) {
        m_analysisL[i].reset();
        m_analysisR[i].reset();
        m_synthesisL[i].reset();
        m_synthesisR[i].reset();
        m_envL[i] = 0.0;
        m_envR[i] = 0.0;
    }
    m_sibHpfL.reset();
    m_sibHpfR.reset();
}

void Vc340Vocoder::setFilterFrequency(CascadedSvf & filter, double freqHz) const
{
    const double maxFreq = std::min(20000.0, m_sampleRate * 0.49);
    const double cutoff = std::log2(freqHz / 20.0) / std::log2(maxFreq / 20.0);
    filter.setCutoff(cutoff);
}

void Vc340Vocoder::setFilterQ(CascadedSvf & filter, double q) const
{
    const double resonance = std::clamp(1.0 - 1.0 / (2.0 * q), 0.0, 0.99);
    filter.setResonance(resonance);
}

void Vc340Vocoder::updateFilters()
{
    if (m_sampleRate <= 0.0) {
        return;
    }

    m_attackCoeff = 1.0 - std::exp(-1.0 / (AttackSeconds * m_sampleRate));
    m_releaseCoeff = 1.0 - std::exp(-1.0 / (ReleaseSeconds * m_sampleRate));

    for (size_t i = 0; i < BandCount; i++) {
        m_analysisL[i].setSampleRate(m_sampleRate);
        m_analysisR[i].setSampleRate(m_sampleRate);
        m_synthesisL[i].setSampleRate(m_sampleRate);
        m_synthesisR[i].setSampleRate(m_sampleRate);

        setFilterFrequency(m_analysisL[i], BandFrequenciesHz[i]);
        setFilterFrequency(m_analysisR[i], BandFrequenciesHz[i]);
        setFilterFrequency(m_synthesisL[i], BandFrequenciesHz[i]);
        setFilterFrequency(m_synthesisR[i], BandFrequenciesHz[i]);

        setFilterQ(m_analysisL[i], BandQ);
        setFilterQ(m_analysisR[i], BandQ);
        setFilterQ(m_synthesisL[i], BandQ);
        setFilterQ(m_synthesisR[i], BandQ);
    }

    m_sibHpfL.setSampleRate(m_sampleRate);
    m_sibHpfR.setSampleRate(m_sampleRate);
    setFilterFrequency(m_sibHpfL, SibilanceHpfHz);
    setFilterFrequency(m_sibHpfR, SibilanceHpfHz);
    setFilterQ(m_sibHpfL, 0.707);
    setFilterQ(m_sibHpfR, 0.707);
}

} // namespace noteahead
