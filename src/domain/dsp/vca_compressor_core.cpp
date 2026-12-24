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

#include "vca_compressor_core.hpp"

#include "../../common/constants/audio_keys.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr double RmsWindowSeconds { 0.005 };
constexpr double AutoClassicFastReleaseSeconds { 0.100 };
constexpr double AutoSlowChargeSeconds { 0.300 };
constexpr double AutoClassicSlowReleaseSeconds { 1.000 };
constexpr double AutoSlowShare { 0.65 };
constexpr double ButterworthQ { 0.7071067811865476 };
constexpr double SettledDb { 0.001 };
constexpr double SilenceDb { -200.0 };

double attackReleaseCoeff(double seconds, double sampleRate)
{
    return 1.0 - std::exp(-1.0 / (std::max(1.0e-7, seconds) * sampleRate));
}

} // namespace

VcaCompressorCore::RatioSpec VcaCompressorCore::specFor(Ratio ratio)
{
    switch (ratio) {
    case Ratio::TwoToOne:
        return { 2.0, 6.0 };
    case Ratio::FourToOne:
        return { 4.0, 4.0 };
    case Ratio::TenToOne:
        return { 10.0, 2.0 };
    }
    return { 4.0, 4.0 };
}

double VcaCompressorCore::attackSecondsFor(Attack attack)
{
    switch (attack) {
    case Attack::Ms0_1:
        return 0.0001;
    case Attack::Ms0_3:
        return 0.0003;
    case Attack::Ms1:
        return 0.001;
    case Attack::Ms3:
        return 0.003;
    case Attack::Ms10:
        return 0.010;
    case Attack::Ms30:
        return 0.030;
    }
    return 0.010;
}

double VcaCompressorCore::releaseSecondsFor(Release release)
{
    switch (release) {
    case Release::Ms100:
        return 0.100;
    case Release::Ms300:
        return 0.300;
    case Release::Ms600:
        return 0.600;
    case Release::Ms1200:
        return 1.200;
    }
    return 0.300;
}

void VcaCompressorCore::setThresholdDb(double thresholdDb)
{
    m_thresholdDb = std::clamp(thresholdDb, -40.0, 0.0);
}

void VcaCompressorCore::setRatio(Ratio ratio)
{
    m_ratio = ratio;
}

void VcaCompressorCore::setAttack(Attack attack)
{
    m_attack = attack;
}

void VcaCompressorCore::setRelease(Release release)
{
    m_release = release;
}

void VcaCompressorCore::setReleaseMode(ReleaseMode mode)
{
    m_releaseMode = mode;
}

VcaCompressorCore::ReleaseMode VcaCompressorCore::releaseMode() const
{
    return m_releaseMode;
}

void VcaCompressorCore::setBpm(double bpm)
{
    m_bpm = std::clamp(bpm, 40.0, 300.0);
}

double VcaCompressorCore::bpm() const
{
    return m_bpm;
}

void VcaCompressorCore::setSideChainHpfHz(double hz)
{
    m_hpfHz = hz > 0.0 ? hz : 0.0;
}

void VcaCompressorCore::setStereoLink(bool linked)
{
    if (linked && !m_stereoLink) {
        const auto & deeper { m_channels[0].reductionDb <= m_channels[1].reductionDb ? m_channels[0] : m_channels[1] };
        m_channels[0] = deeper;
        m_channels[1] = deeper;
    }
    m_stereoLink = linked;
}

bool VcaCompressorCore::stereoLink() const
{
    return m_stereoLink;
}

void VcaCompressorCore::updateCoefficients()
{
    const double rate { m_sampleRate > 0.0 ? m_sampleRate : Constants::defaultSampleRate() };
    const bool rateChanged { rate != m_lastSampleRate };

    if (rateChanged) {
        m_rmsCoeff = std::exp(-1.0 / (RmsWindowSeconds * rate));
        m_autoSlowChargeCoeff = attackReleaseCoeff(AutoSlowChargeSeconds, rate);
    }

    if (rateChanged || m_attack != m_lastAttack) {
        m_attackCoeff = attackReleaseCoeff(attackSecondsFor(m_attack), rate);
        m_lastAttack = m_attack;
    }

    if (rateChanged || m_release != m_lastRelease) {
        m_manualReleaseCoeff = attackReleaseCoeff(releaseSecondsFor(m_release), rate);
        m_lastRelease = m_release;
    }

    if (rateChanged || m_releaseMode != m_lastReleaseMode || std::abs(m_bpm - m_lastBpm) > 1.0e-9) {
        double fastRelSeconds { AutoClassicFastReleaseSeconds };
        double slowRelSeconds { AutoClassicSlowReleaseSeconds };
        if (m_releaseMode == ReleaseMode::BpmAuto) {
            const double beatSeconds { 60.0 / m_bpm };
            fastRelSeconds = std::clamp(0.15 * beatSeconds, 0.040, 0.120);
            slowRelSeconds = std::clamp(0.50 * beatSeconds, 0.150, 0.450);
        }
        m_autoFastReleaseCoeff = attackReleaseCoeff(fastRelSeconds, rate);
        m_autoSlowReleaseCoeff = attackReleaseCoeff(slowRelSeconds, rate);
        m_lastReleaseMode = m_releaseMode;
        m_lastBpm = m_bpm;
    }

    if (rateChanged || m_hpfHz != m_lastHpfHz) {
        if (m_hpfHz > 0.0) {
            m_hpfL.calculateLowCut(m_hpfHz, rate, ButterworthQ);
            m_hpfR.calculateLowCut(m_hpfHz, rate, ButterworthQ);
        } else {
            m_hpfL.setBypass();
            m_hpfR.setBypass();
            m_hpfL.reset();
            m_hpfR.reset();
        }
        m_lastHpfHz = m_hpfHz;
    }

    m_lastSampleRate = rate;
}

double VcaCompressorCore::targetReductionDb(double levelDb) const
{
    const auto spec { specFor(m_ratio) };
    const double slope { 1.0 - 1.0 / spec.ratio };
    const double halfKnee { spec.kneeDb * 0.5 };
    const double over { levelDb - m_thresholdDb };
    if (over <= -halfKnee) {
        return 0.0;
    }
    if (over < halfKnee && spec.kneeDb > 0.0) {
        const double into { over + halfKnee };
        return slope * into * into / (2.0 * spec.kneeDb);
    }
    return slope * over;
}

double VcaCompressorCore::processChannel(ChannelState & state, double meanSquare) const
{
    state.rmsSquare = m_rmsCoeff * state.rmsSquare + (1.0 - m_rmsCoeff) * meanSquare;
    if (state.rmsSquare < 1.0e-30) {
        state.rmsSquare = 0.0;
    }
    const double levelDb { state.rmsSquare > 0.0 ? 10.0 * std::log10(state.rmsSquare) : SilenceDb };
    const double target { targetReductionDb(levelDb) };

    if (m_releaseMode == ReleaseMode::Manual) {
        state.fast += (target - state.fast) * (target > state.fast ? m_attackCoeff : m_manualReleaseCoeff);
        state.slow = state.fast;
        state.reductionDb = state.fast < 1.0e-9 ? 0.0 : -state.fast;
    } else {
        state.fast += (target - state.fast) * (target > state.fast ? m_attackCoeff : m_autoFastReleaseCoeff);
        state.slow += (state.fast - state.slow) * (state.fast > state.slow ? m_autoSlowChargeCoeff : m_autoSlowReleaseCoeff);
        const double reduction { std::max(state.fast, (1.0 - AutoSlowShare) * state.fast + AutoSlowShare * state.slow) };
        state.reductionDb = reduction < 1.0e-9 ? 0.0 : -reduction;
    }

    if (state.fast < 1.0e-12) {
        state.fast = 0.0;
    }
    if (state.slow < 1.0e-12) {
        state.slow = 0.0;
    }
    return state.reductionDb;
}

void VcaCompressorCore::processGainDb(double left, double right, double & gainDbL, double & gainDbR)
{
    updateCoefficients();

    const double scL { m_hpfL.process(left) };
    const double scR { m_hpfR.process(right) };
    if (m_stereoLink) {
        const double meanSquare { 0.5 * (scL * scL + scR * scR) };
        gainDbL = processChannel(m_channels[0], meanSquare);
        m_channels[1] = m_channels[0];
        gainDbR = gainDbL;
    } else {
        gainDbL = processChannel(m_channels[0], scL * scL);
        gainDbR = processChannel(m_channels[1], scR * scR);
    }
}

double VcaCompressorCore::processGainDb(double left, double right)
{
    double gainDbL { 0.0 };
    double gainDbR { 0.0 };
    processGainDb(left, right, gainDbL, gainDbR);
    return std::min(gainDbL, gainDbR);
}

double VcaCompressorCore::reductionDb() const
{
    return std::min(m_channels[0].reductionDb, m_channels[1].reductionDb);
}

double VcaCompressorCore::reductionDbL() const
{
    return m_channels[0].reductionDb;
}

double VcaCompressorCore::reductionDbR() const
{
    return m_channels[1].reductionDb;
}

bool VcaCompressorCore::isSettled() const
{
    for (const auto & ch : m_channels) {
        if (std::abs(ch.reductionDb) >= SettledDb || ch.fast >= SettledDb || ch.slow >= SettledDb) {
            return false;
        }
    }
    return true;
}

void VcaCompressorCore::reset()
{
    for (auto & ch : m_channels) {
        ch = ChannelState {};
    }
    m_hpfL.reset();
    m_hpfR.reset();
}

} // namespace noteahead
