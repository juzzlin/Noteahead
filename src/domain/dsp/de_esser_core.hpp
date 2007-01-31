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

#ifndef DE_ESSER_CORE_HPP
#define DE_ESSER_CORE_HPP

#include "dsp_component.hpp"
#include "linkwitz_riley_crossover.hpp"
#include "svf_filter.hpp"

#include <array>
#include <cstdint>

namespace noteahead {

//! Zero-latency stereo de-esser DSP core supporting Split-Band (LR4), Bell, and Wideband attenuation
//! with Relative (level-independent vocal) and Absolute sibilance detection, Linked / Dual Mono /
//! Mid / Side stereo handling, and Sidechain / Delta auditioning.
class DeEsserCore : public DspComponent
{
public:
    //! Persisted by index: append only.
    enum class FilterType
    {
        SplitBand,
        Bell,
        Wideband
    };

    //! Persisted by index: append only.
    enum class DetectorMode
    {
        Relative,
        Absolute
    };

    //! Persisted by index: append only.
    enum class StereoMode
    {
        Linked,
        DualMono,
        Mid,
        Side
    };

    //! Persisted by index: append only.
    enum class ListenMode
    {
        Off,
        Sidechain,
        Delta
    };

    static constexpr double MinFrequencyHz { 1500.0 };
    static constexpr double MaxFrequencyHz { 16000.0 };
    static constexpr double MinQ { 0.5 };
    static constexpr double MaxQ { 8.0 };
    static constexpr double MinThresholdDb { -60.0 };
    static constexpr double MaxThresholdDb { 0.0 };
    static constexpr double MinRangeDb { 0.0 };
    static constexpr double MaxRangeDb { 24.0 };
    static constexpr double MinRatio { 1.0 };
    static constexpr double MaxRatio { 20.0 };
    static constexpr double MinAttackMs { 0.1 };
    static constexpr double MaxAttackMs { 20.0 };
    static constexpr double MinReleaseMs { 5.0 };
    static constexpr double MaxReleaseMs { 300.0 };

    DeEsserCore();

    void setSampleRate(double sampleRate) override;

    void setFilterType(FilterType type);
    FilterType filterType() const;

    void setDetectorMode(DetectorMode mode);
    DetectorMode detectorMode() const;

    void setStereoMode(StereoMode mode);
    StereoMode stereoMode() const;

    void setListenMode(ListenMode mode);
    ListenMode listenMode() const;

    void setFrequencyHz(double frequencyHz);
    double frequencyHz() const;

    void setQ(double q);
    double q() const;

    void setThresholdDb(double thresholdDb);
    double thresholdDb() const;

    void setRangeDb(double rangeDb);
    double rangeDb() const;

    void setRatio(double ratio);
    double ratio() const;

    void setAttackMs(double attackMs);
    double attackMs() const;

    void setReleaseMs(double releaseMs);
    double releaseMs() const;

    void processSample(double & left, double & right);

    //! Current gain reduction in dB (>= 0), peak across active paths.
    double reductionDb() const;
    double reductionDbL() const;
    double reductionDbR() const;

    //! Smoothed peak-hold level of what the detector sees in dB, or -120 for silence.
    double detectorLevelDb() const;

    bool isSettled() const;
    void reset();

private:
    void updateCoefficients();
    double computeTargetReductionDb(double detDb) const;
    void updatePath(size_t path, double targetGrDb);

    FilterType m_filterType { FilterType::SplitBand };
    DetectorMode m_detectorMode { DetectorMode::Relative };
    StereoMode m_stereoMode { StereoMode::Linked };
    ListenMode m_listenMode { ListenMode::Off };

    double m_frequencyHz { 6000.0 };
    double m_q { 2.0 };
    double m_thresholdDb { -18.0 };
    double m_rangeDb { 8.0 };
    double m_ratio { 4.0 };
    double m_attackMs { 0.5 };
    double m_releaseMs { 40.0 };

    bool m_dirty { true };

    double m_rmsAlpha { 0.0 };
    double m_refHpfCoeff { 0.0 };
    double m_attackCoeff { 0.0 };
    double m_releaseCoeff { 0.0 };
    double m_detectorPeakDecay { 0.0 };

    std::array<LinkwitzRileyCrossover, 2> m_crossover;
    std::array<SvfFilter, 2> m_bell;
    std::array<std::array<SvfFilter, 2>, 2> m_detectorBp;

    std::array<double, 2> m_refHpfPrevIn {};
    std::array<double, 2> m_refHpfPrevOut {};
    std::array<double, 2> m_sibPower {};
    std::array<double, 2> m_refPower {};
    std::array<double, 2> m_envGrDb {};
    std::array<double, 2> m_appliedGrDb {};
    std::array<uint32_t, 2> m_framesSinceBellUpdate {};
    double m_detectorLinPeak { 0.0 };
};

} // namespace noteahead

#endif // DE_ESSER_CORE_HPP
