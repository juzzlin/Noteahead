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

#include "opto_compressor_core.hpp"

#include "../../common/constants/audio_keys.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

//! Where the side chain starts to pull down, after Peak Reduction's gain.
constexpr double thresholdDb { -20.0 };
//! Peak Reduction's side chain gain across its travel. Devices play at around -26 dBFS, where the
//! middle of the travel holds down 6 to 8 dB.
constexpr double minSideChainGainDb { -12.0 };
constexpr double maxSideChainGainDb { 48.0 };

constexpr double compressRatio { 3.0 };
constexpr double compressKneeDb { 10.0 };
constexpr double limitRatio { 10.0 };
constexpr double limitKneeDb { 6.0 };

//! The lamp lights at once and dims over a few cycles of the bass.
constexpr double lampReleaseSeconds { 0.010 };
//! The cell's first stage: about 10 ms to pull down, and half of the reduction gone in about
//! 60 ms when it lets go.
constexpr double fastAttackSeconds { 0.010 };
constexpr double fastReleaseSeconds { 0.040 };
//! The second stage charges while the cell is lit and holds the reduction it has stored for
//! seconds. Its share of the reduction is what the first stage cannot let go of.
constexpr double slowChargeSeconds { 1.5 };
constexpr double slowReleaseSeconds { 2.5 };
constexpr double slowShare { 0.4 };
constexpr double ButterworthQ { 0.7071067811865476 };

constexpr double settledDb { 0.001 };
constexpr double silenceDb { -200.0 };

double coefficient(double seconds, double sampleRate)
{
    return 1.0 - std::exp(-1.0 / (seconds * sampleRate));
}

} // namespace

void OptoCompressorCore::setPeakReduction(double position)
{
    m_peakReduction = std::clamp(position, 0.0, 1.0);
}

void OptoCompressorCore::setLimit(bool limit)
{
    m_limit = limit;
}

void OptoCompressorCore::setSideChainHpfHz(double hz)
{
    m_hpfHz = hz > 0.0 ? hz : 0.0;
}

void OptoCompressorCore::setStereoLink(bool linked)
{
    if (linked && !m_stereoLink) {
        const auto & deeper { m_channels[0].reductionDb <= m_channels[1].reductionDb ? m_channels[0] : m_channels[1] };
        m_channels[0] = deeper;
        m_channels[1] = deeper;
    }
    m_stereoLink = linked;
}

bool OptoCompressorCore::stereoLink() const
{
    return m_stereoLink;
}

void OptoCompressorCore::updateCoefficients()
{
    const double rate = m_sampleRate > 0.0 ? m_sampleRate : Constants::defaultSampleRate();
    const bool rateChanged { rate != m_lastSampleRate };
    if (rateChanged) {
        m_lampRelease = coefficient(lampReleaseSeconds, rate);
        m_fastAttack = coefficient(fastAttackSeconds, rate);
        m_fastRelease = coefficient(fastReleaseSeconds, rate);
        m_slowCharge = coefficient(slowChargeSeconds, rate);
        m_slowRelease = coefficient(slowReleaseSeconds, rate);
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

double OptoCompressorCore::targetReductionDb(double levelDb) const
{
    if (m_peakReduction <= 0.0) {
        return 0.0;
    }
    const double ratio = m_limit ? limitRatio : compressRatio;
    const double knee = m_limit ? limitKneeDb : compressKneeDb;
    const double sideChainDb = levelDb + minSideChainGainDb + m_peakReduction * (maxSideChainGainDb - minSideChainGainDb);
    const double over = sideChainDb - thresholdDb;
    const double slope = 1.0 - 1.0 / ratio;
    if (over <= -knee * 0.5) {
        return 0.0;
    }
    if (over < knee * 0.5) {
        const double into = over + knee * 0.5;
        return slope * into * into / (2.0 * knee);
    }
    return slope * over;
}

double OptoCompressorCore::processChannel(ChannelState & state, double rectified) const
{
    state.lamp = rectified > state.lamp ? rectified : state.lamp + (rectified - state.lamp) * m_lampRelease;
    const double levelDb = state.lamp > 0.0 ? 20.0 * std::log10(state.lamp) : silenceDb;
    const double target = targetReductionDb(levelDb);

    state.fast += (target - state.fast) * (target > state.fast ? m_fastAttack : m_fastRelease);
    state.slow += (target - state.slow) * (target > state.slow ? m_slowCharge : m_slowRelease);

    // While pulling down the first stage leads. Letting go, the second holds back its share of
    // what it has stored.
    const double reduction = std::max(state.fast, (1.0 - slowShare) * state.fast + slowShare * state.slow);
    state.reductionDb = reduction < 1.0e-9 ? 0.0 : -reduction;
    if (state.fast < 1.0e-12) {
        state.fast = 0.0;
    }
    if (state.slow < 1.0e-12) {
        state.slow = 0.0;
    }
    if (state.lamp < 1.0e-12) {
        state.lamp = 0.0;
    }
    return state.reductionDb;
}

void OptoCompressorCore::processGainDb(double left, double right, double & gainDbL, double & gainDbR)
{
    updateCoefficients();

    const double scL { m_hpfL.process(left) };
    const double scR { m_hpfR.process(right) };
    if (m_stereoLink) {
        const double rectified { std::max(std::abs(scL), std::abs(scR)) };
        gainDbL = processChannel(m_channels[0], rectified);
        m_channels[1] = m_channels[0];
        gainDbR = gainDbL;
    } else {
        gainDbL = processChannel(m_channels[0], std::abs(scL));
        gainDbR = processChannel(m_channels[1], std::abs(scR));
    }
}

double OptoCompressorCore::processGainDb(double left, double right)
{
    double gainDbL { 0.0 };
    double gainDbR { 0.0 };
    processGainDb(left, right, gainDbL, gainDbR);
    return std::min(gainDbL, gainDbR);
}

double OptoCompressorCore::reductionDb() const
{
    return std::min(m_channels[0].reductionDb, m_channels[1].reductionDb);
}

double OptoCompressorCore::reductionDbL() const
{
    return m_channels[0].reductionDb;
}

double OptoCompressorCore::reductionDbR() const
{
    return m_channels[1].reductionDb;
}

bool OptoCompressorCore::isSettled() const
{
    for (const auto & ch : m_channels) {
        if (std::abs(ch.reductionDb) >= settledDb || ch.slow >= settledDb || ch.fast >= settledDb) {
            return false;
        }
    }
    return true;
}

void OptoCompressorCore::reset()
{
    for (auto & ch : m_channels) {
        ch = ChannelState {};
    }
    m_hpfL.reset();
    m_hpfR.reset();
}

} // namespace noteahead
