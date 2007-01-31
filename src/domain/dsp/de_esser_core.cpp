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

#include "de_esser_core.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double RmsWindowSeconds { 0.002 };
constexpr double ReferenceHpfHz { 180.0 };
constexpr double DetectorMeterFallSeconds { 0.3 };
constexpr double SoftKneeWidthDb { 6.0 };
constexpr double RelativeFloorPower { 1.0e-7 }; // -70 dBFS floor so room hiss does not hold relative ratio at 0 dB
constexpr double RelativeSilenceDb { -72.0 };
constexpr double SettledEpsilonDb { 1.0e-3 };
constexpr double TailClampDb { 1.0e-6 };
constexpr double BellUpdateEpsilonDb { 0.005 };
constexpr uint32_t BellUpdateInterval { 8 };

} // namespace

DeEsserCore::DeEsserCore()
{
    m_framesSinceBellUpdate.fill(BellUpdateInterval);
}

void DeEsserCore::setSampleRate(double sampleRate)
{
    DspComponent::setSampleRate(sampleRate);
    for (auto && crossover : m_crossover) {
        crossover.setSampleRate(sampleRate);
    }
    m_dirty = true;
}

void DeEsserCore::setFilterType(FilterType type)
{
    if (m_filterType != type) {
        m_filterType = type;
        if (type != FilterType::Bell) {
            for (auto && bell : m_bell) {
                bell.setBypass();
            }
            m_appliedGrDb.fill(0.0);
        }
        m_framesSinceBellUpdate.fill(BellUpdateInterval);
    }
}

DeEsserCore::FilterType DeEsserCore::filterType() const
{
    return m_filterType;
}

void DeEsserCore::setDetectorMode(DetectorMode mode)
{
    m_detectorMode = mode;
}

DeEsserCore::DetectorMode DeEsserCore::detectorMode() const
{
    return m_detectorMode;
}

void DeEsserCore::setStereoMode(StereoMode mode)
{
    m_stereoMode = mode;
}

DeEsserCore::StereoMode DeEsserCore::stereoMode() const
{
    return m_stereoMode;
}

void DeEsserCore::setListenMode(ListenMode mode)
{
    m_listenMode = mode;
}

DeEsserCore::ListenMode DeEsserCore::listenMode() const
{
    return m_listenMode;
}

void DeEsserCore::setFrequencyHz(double frequencyHz)
{
    const double clamped { std::clamp(frequencyHz, MinFrequencyHz, MaxFrequencyHz) };
    if (std::abs(clamped - m_frequencyHz) > 1.0e-6) {
        m_frequencyHz = clamped;
        m_dirty = true;
    }
}

double DeEsserCore::frequencyHz() const
{
    return m_frequencyHz;
}

void DeEsserCore::setQ(double q)
{
    const double clamped { std::clamp(q, MinQ, MaxQ) };
    if (std::abs(clamped - m_q) > 1.0e-6) {
        m_q = clamped;
        m_dirty = true;
    }
}

double DeEsserCore::q() const
{
    return m_q;
}

void DeEsserCore::setThresholdDb(double thresholdDb)
{
    m_thresholdDb = std::clamp(thresholdDb, MinThresholdDb, MaxThresholdDb);
}

double DeEsserCore::thresholdDb() const
{
    return m_thresholdDb;
}

void DeEsserCore::setRangeDb(double rangeDb)
{
    m_rangeDb = std::clamp(rangeDb, MinRangeDb, MaxRangeDb);
}

double DeEsserCore::rangeDb() const
{
    return m_rangeDb;
}

void DeEsserCore::setRatio(double ratio)
{
    m_ratio = std::clamp(ratio, MinRatio, MaxRatio);
}

double DeEsserCore::ratio() const
{
    return m_ratio;
}

void DeEsserCore::setAttackMs(double attackMs)
{
    const double clamped { std::clamp(attackMs, MinAttackMs, MaxAttackMs) };
    if (std::abs(clamped - m_attackMs) > 1.0e-6) {
        m_attackMs = clamped;
        m_dirty = true;
    }
}

double DeEsserCore::attackMs() const
{
    return m_attackMs;
}

void DeEsserCore::setReleaseMs(double releaseMs)
{
    const double clamped { std::clamp(releaseMs, MinReleaseMs, MaxReleaseMs) };
    if (std::abs(clamped - m_releaseMs) > 1.0e-6) {
        m_releaseMs = clamped;
        m_dirty = true;
    }
}

double DeEsserCore::releaseMs() const
{
    return m_releaseMs;
}

void DeEsserCore::updateCoefficients()
{
    const double sr { std::max(1.0, m_sampleRate) };
    const double effectiveFreq { std::clamp(m_frequencyHz, MinFrequencyHz, std::max(MinFrequencyHz, 0.45 * sr)) };

    m_rmsAlpha = 1.0 - std::exp(-1.0 / (RmsWindowSeconds * sr));
    m_refHpfCoeff = std::exp(-2.0 * std::numbers::pi * ReferenceHpfHz / sr);
    m_attackCoeff = 1.0 - std::exp(-1.0 / ((m_attackMs * 0.001) * sr));
    m_releaseCoeff = 1.0 - std::exp(-1.0 / ((m_releaseMs * 0.001) * sr));
    m_detectorPeakDecay = std::exp(-1.0 / (DetectorMeterFallSeconds * sr));

    for (auto && crossover : m_crossover) {
        crossover.setSampleRate(sr);
        crossover.setCutoff(effectiveFreq);
    }

    const double qDetector { std::max(0.5, m_q / std::numbers::sqrt2) };
    for (auto && stages : m_detectorBp) {
        for (auto && bp : stages) {
            bp.calculateBandPass(effectiveFreq, sr, qDetector);
        }
    }

    m_framesSinceBellUpdate.fill(BellUpdateInterval);
    m_dirty = false;
}

double DeEsserCore::computeTargetReductionDb(double detDb) const
{
    if (m_ratio <= 1.0001 || m_rangeDb <= 0.0001) {
        return 0.0;
    }

    constexpr double halfKnee { SoftKneeWidthDb * 0.5 };
    const double slope { 1.0 - 1.0 / m_ratio };
    double target { 0.0 };

    if (detDb <= m_thresholdDb - halfKnee) {
        target = 0.0;
    } else if (detDb < m_thresholdDb + halfKnee) {
        const double excess { detDb - (m_thresholdDb - halfKnee) };
        target = slope * (excess * excess) / (2.0 * SoftKneeWidthDb);
    } else {
        target = slope * (detDb - m_thresholdDb);
    }

    return std::min(target, m_rangeDb);
}

void DeEsserCore::updatePath(size_t path, double targetGrDb)
{
    const double coeff { targetGrDb > m_envGrDb[path] ? m_attackCoeff : m_releaseCoeff };
    m_envGrDb[path] += coeff * (targetGrDb - m_envGrDb[path]);
    if (m_envGrDb[path] < TailClampDb) {
        m_envGrDb[path] = 0.0;
    }
}

void DeEsserCore::processSample(double & left, double & right)
{
    if (m_dirty) {
        updateCoefficients();
    }

    const double sr { std::max(1.0, m_sampleRate) };
    const double effectiveFreq { std::clamp(m_frequencyHz, MinFrequencyHz, std::max(MinFrequencyHz, 0.45 * sr)) };

    const double mid { 0.5 * (left + right) };
    const double side { 0.5 * (left - right) };

    std::array<double, 2> in { left, right };
    if (m_stereoMode == StereoMode::Mid || m_stereoMode == StereoMode::Side) {
        in[0] = mid;
        in[1] = side;
    }

    const bool run0 { m_stereoMode != StereoMode::Side };
    const bool run1 { m_stereoMode != StereoMode::Mid };
    const std::array<bool, 2> active { run0, run1 };

    std::array<double, 2> low {};
    std::array<double, 2> high {};
    std::array<double, 2> detSib {};
    std::array<double, 2> detRef {};

    for (size_t p { 0 }; p < 2; p++) {
        if (!active[p]) {
            continue;
        }
        if (m_filterType == FilterType::SplitBand) {
            m_crossover[p].process(in[p], low[p], high[p]);
            detSib[p] = high[p];
        } else {
            detSib[p] = m_detectorBp[p][1].process(m_detectorBp[p][0].process(in[p]));
        }

        // High-pass the reference so kick/sub-bass energy does not desensitize relative Vocal detection.
        const double hpfOut { m_refHpfCoeff * (m_refHpfPrevOut[p] + in[p] - m_refHpfPrevIn[p]) };
        m_refHpfPrevIn[p] = in[p];
        m_refHpfPrevOut[p] = hpfOut;
        detRef[p] = hpfOut;
    }

    const auto detectorFromPower = [this](double sibPow, double refPow) {
        const double sibDb { 10.0 * std::log10(std::max(sibPow, 1.0e-12)) };
        if (m_detectorMode == DetectorMode::Absolute) {
            return sibDb;
        }
        if (sibDb < RelativeSilenceDb) {
            return -120.0;
        }
        const double effRefPow { std::max({ refPow, sibPow, RelativeFloorPower }) };
        const double refDb { 10.0 * std::log10(effRefPow) };
        return std::clamp(sibDb - refDb, MinThresholdDb, MaxThresholdDb);
    };

    double frameDetDb { -120.0 };

    if (m_stereoMode == StereoMode::Linked) {
        const double sibSq { std::max(detSib[0] * detSib[0], detSib[1] * detSib[1]) };
        const double refSq { std::max(detRef[0] * detRef[0], detRef[1] * detRef[1]) };
        m_sibPower[0] += m_rmsAlpha * (sibSq - m_sibPower[0]);
        m_refPower[0] += m_rmsAlpha * (refSq - m_refPower[0]);
        m_sibPower[1] = m_sibPower[0];
        m_refPower[1] = m_refPower[0];

        frameDetDb = detectorFromPower(m_sibPower[0], m_refPower[0]);
        const double targetGrDb { computeTargetReductionDb(frameDetDb) };
        updatePath(0, targetGrDb);
        m_envGrDb[1] = m_envGrDb[0];
    } else {
        for (size_t p { 0 }; p < 2; p++) {
            if (!active[p]) {
                m_envGrDb[p] = 0.0;
                continue;
            }
            m_sibPower[p] += m_rmsAlpha * (detSib[p] * detSib[p] - m_sibPower[p]);
            m_refPower[p] += m_rmsAlpha * (detRef[p] * detRef[p] - m_refPower[p]);
            const double detDb { detectorFromPower(m_sibPower[p], m_refPower[p]) };
            frameDetDb = std::max(frameDetDb, detDb);
            updatePath(p, computeTargetReductionDb(detDb));
        }
    }

    const double detLin { frameDetDb > -119.9 ? std::pow(10.0, frameDetDb / 20.0) : 0.0 };
    m_detectorLinPeak = std::max(detLin, m_detectorLinPeak * m_detectorPeakDecay);

    std::array<double, 2> wet { in[0], in[1] };
    std::array<double, 2> delta {};

    for (size_t p { 0 }; p < 2; p++) {
        if (!active[p]) {
            continue;
        }
        const double gainLin { std::pow(10.0, -m_envGrDb[p] / 20.0) };
        switch (m_filterType) {
        case FilterType::SplitBand:
            wet[p] = low[p] + high[p] * gainLin;
            delta[p] = high[p] * (1.0 - gainLin);
            break;
        case FilterType::Wideband:
            wet[p] = in[p] * gainLin;
            delta[p] = in[p] * (1.0 - gainLin);
            break;
        case FilterType::Bell:
            if (m_envGrDb[p] < SettledEpsilonDb) {
                if (m_appliedGrDb[p] > 0.0) {
                    m_bell[p].setBypass();
                    m_appliedGrDb[p] = 0.0;
                }
                m_framesSinceBellUpdate[p] = BellUpdateInterval;
                wet[p] = in[p];
                delta[p] = 0.0;
            } else {
                if (++m_framesSinceBellUpdate[p] >= BellUpdateInterval) {
                    m_framesSinceBellUpdate[p] = 0;
                    if (std::abs(m_envGrDb[p] - m_appliedGrDb[p]) > BellUpdateEpsilonDb) {
                        m_bell[p].calculateBell(effectiveFreq, sr, m_q, -m_envGrDb[p]);
                        m_appliedGrDb[p] = m_envGrDb[p];
                    }
                }
                wet[p] = m_bell[p].process(in[p]);
                delta[p] = in[p] - wet[p];
            }
            break;
        }
    }

    if (m_listenMode == ListenMode::Sidechain) {
        switch (m_stereoMode) {
        case StereoMode::Linked:
        case StereoMode::DualMono:
            left = detSib[0];
            right = detSib[1];
            break;
        case StereoMode::Mid:
            left = detSib[0];
            right = detSib[0];
            break;
        case StereoMode::Side:
            left = detSib[1];
            right = -detSib[1];
            break;
        }
        return;
    }

    if (m_listenMode == ListenMode::Delta) {
        switch (m_stereoMode) {
        case StereoMode::Linked:
        case StereoMode::DualMono:
            left = delta[0];
            right = delta[1];
            break;
        case StereoMode::Mid:
            left = delta[0];
            right = delta[0];
            break;
        case StereoMode::Side:
            left = delta[1];
            right = -delta[1];
            break;
        }
        return;
    }

    switch (m_stereoMode) {
    case StereoMode::Linked:
    case StereoMode::DualMono:
        left = wet[0];
        right = wet[1];
        break;
    case StereoMode::Mid:
        left = wet[0] + side;
        right = wet[0] - side;
        break;
    case StereoMode::Side:
        left = mid + wet[1];
        right = mid - wet[1];
        break;
    }
}

double DeEsserCore::reductionDb() const
{
    return std::max(m_envGrDb[0], m_envGrDb[1]);
}

double DeEsserCore::reductionDbL() const
{
    return m_envGrDb[0];
}

double DeEsserCore::reductionDbR() const
{
    return m_envGrDb[1];
}

double DeEsserCore::detectorLevelDb() const
{
    return m_detectorLinPeak > 1.0e-6 ? 20.0 * std::log10(m_detectorLinPeak) : -120.0;
}

bool DeEsserCore::isSettled() const
{
    return reductionDb() < SettledEpsilonDb;
}

void DeEsserCore::reset()
{
    for (auto && crossover : m_crossover) {
        crossover.reset();
    }
    for (auto && bell : m_bell) {
        bell.reset();
        bell.setBypass();
    }
    for (auto && stages : m_detectorBp) {
        for (auto && bp : stages) {
            bp.reset();
        }
    }
    m_refHpfPrevIn.fill(0.0);
    m_refHpfPrevOut.fill(0.0);
    m_sibPower.fill(0.0);
    m_refPower.fill(0.0);
    m_envGrDb.fill(0.0);
    m_appliedGrDb.fill(0.0);
    m_framesSinceBellUpdate.fill(BellUpdateInterval);
    m_detectorLinPeak = 0.0;
    m_dirty = true;
}

} // namespace noteahead
