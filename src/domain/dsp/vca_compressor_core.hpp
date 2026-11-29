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

#ifndef VCA_COMPRESSOR_CORE_HPP
#define VCA_COMPRESSOR_CORE_HPP

#include "dsp_component.hpp"
#include "svf_filter.hpp"

#include <array>

namespace noteahead {

//! Stereo-linked or dual-mono feed-forward VCA bus compressor core in the style of an SSL 4000 G-Bus.
//!
//! Uses a short RMS-summed sidechain detector with optional 2nd-order Butterworth high-pass filtering,
//! ratio-dependent soft knees, stepped VCA attack/release ballistics, and three selectable release
//! behaviours: hardware Classic Auto dual-RC, BPM-synced Auto dual-RC, and stepped Manual release.
class VcaCompressorCore : public DspComponent
{
public:
    //! Persisted by index: append only.
    enum class Ratio
    {
        TwoToOne,
        FourToOne,
        TenToOne
    };

    //! Persisted by index: append only.
    enum class Attack
    {
        Ms0_1,
        Ms0_3,
        Ms1,
        Ms3,
        Ms10,
        Ms30
    };

    //! Persisted by index: append only.
    enum class Release
    {
        Ms100,
        Ms300,
        Ms600,
        Ms1200
    };

    //! Persisted by index: append only.
    enum class ReleaseMode
    {
        ClassicAuto,
        BpmAuto,
        Manual
    };

    void setThresholdDb(double thresholdDb);
    void setRatio(Ratio ratio);
    void setAttack(Attack attack);
    void setRelease(Release release);
    void setReleaseMode(ReleaseMode mode);
    ReleaseMode releaseMode() const;
    void setBpm(double bpm);
    double bpm() const;
    //! Sidechain high-pass corner in Hz; values <= 0 bypass the filter.
    void setSideChainHpfHz(double hz);
    void setStereoLink(bool linked);
    bool stereoLink() const;

    //! Advances the sidechain filter, detector, and envelope by one frame and returns the gain
    //! reduction to apply, in dB. Never positive.
    double processGainDb(double left, double right);
    void processGainDb(double left, double right, double & gainDbL, double & gainDbR);

    //! Static feed-forward curve reduction in positive dB for a detector RMS level at @p levelDb.
    double targetReductionDb(double levelDb) const;

    double reductionDb() const;
    double reductionDbL() const;
    double reductionDbR() const;
    bool isSettled() const;
    void reset();

private:
    struct RatioSpec
    {
        double ratio;
        double kneeDb;
    };

    struct ChannelState
    {
        double rmsSquare { 0.0 };
        double fast { 0.0 };
        double slow { 0.0 };
        double reductionDb { 0.0 };
    };

    static RatioSpec specFor(Ratio ratio);
    static double attackSecondsFor(Attack attack);
    static double releaseSecondsFor(Release release);
    void updateCoefficients();
    double processChannel(ChannelState & state, double meanSquare) const;

    double m_thresholdDb { -18.0 };
    Ratio m_ratio { Ratio::FourToOne };
    Attack m_attack { Attack::Ms10 };
    Release m_release { Release::Ms300 };
    ReleaseMode m_releaseMode { ReleaseMode::ClassicAuto };
    double m_bpm { 120.0 };
    double m_hpfHz { 0.0 };
    bool m_stereoLink { true };

    SvfFilter m_hpfL;
    SvfFilter m_hpfR;
    std::array<ChannelState, 2> m_channels {};

    double m_rmsCoeff { 0.0 };
    double m_attackCoeff { 0.0 };
    double m_manualReleaseCoeff { 0.0 };
    double m_autoFastReleaseCoeff { 0.0 };
    double m_autoSlowChargeCoeff { 0.0 };
    double m_autoSlowReleaseCoeff { 0.0 };

    Attack m_lastAttack { Attack::Ms10 };
    Release m_lastRelease { Release::Ms300 };
    ReleaseMode m_lastReleaseMode { ReleaseMode::ClassicAuto };
    double m_lastBpm { -1.0 };
    double m_lastHpfHz { -1.0 };
    double m_lastSampleRate { -1.0 };
};

} // namespace noteahead

#endif // VCA_COMPRESSOR_CORE_HPP
