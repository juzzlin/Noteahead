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

#ifndef OPTO_COMPRESSOR_CORE_HPP
#define OPTO_COMPRESSOR_CORE_HPP

#include "dsp_component.hpp"
#include "svf_filter.hpp"

#include <array>

namespace noteahead {

//! The side chain of an optical leveling amplifier after the LA-2A: a lamp lit by the signal and a
//! light-dependent resistor that follows it, built from the unit's published behaviour.
//!
//! There is no threshold or ratio to set. Peak Reduction is the side chain's gain into a fixed
//! threshold, so turning it up both lowers where compression starts and deepens it; Limit makes
//! the curve steeper and its knee narrower.
//!
//! What sets it apart is the cell. It pulls down in about 10 ms, and lets go in two stages: about
//! half of the reduction within some 60 ms, the rest over seconds. How much is left for the slow
//! stage depends on how long the cell has been lit, so a short peak is released at once and a long
//! loud passage is let go of slowly -- the program dependence the unit is known for.
class OptoCompressorCore : public DspComponent
{
public:
    //! 0..1. Zero takes the side chain out altogether.
    void setPeakReduction(double position);
    void setLimit(bool limit);
    //! Sidechain high-pass corner in Hz; values <= 0 bypass the filter.
    void setSideChainHpfHz(double hz);
    void setStereoLink(bool linked);
    bool stereoLink() const;

    //! Advances the lamp and the cell by one frame and returns the gain to apply, in dB. Never
    //! positive.
    double processGainDb(double left, double right);
    void processGainDb(double left, double right, double & gainDbL, double & gainDbR);

    //! Gain currently applied, in dB, for metering. Zero when nothing is being held down.
    double reductionDb() const;
    double reductionDbL() const;
    double reductionDbR() const;

    //! The static curve: the reduction, in positive dB, the cell settles to for a side chain at
    //! @p levelDb before Peak Reduction.
    double targetReductionDb(double levelDb) const;

    //! Whether the cell has let go entirely.
    bool isSettled() const;

    void reset();

private:
    struct ChannelState
    {
        double lamp { 0.0 };
        //! The cell's two stages, as reduction in positive dB.
        double fast { 0.0 };
        double slow { 0.0 };
        double reductionDb { 0.0 };
    };

    void updateCoefficients();
    double processChannel(ChannelState & state, double rectified) const;

    double m_peakReduction { 0.0 };
    bool m_limit { false };
    double m_hpfHz { 0.0 };
    bool m_stereoLink { true };

    SvfFilter m_hpfL;
    SvfFilter m_hpfR;

    std::array<ChannelState, 2> m_channels {};

    double m_lampRelease { 0.0 };
    double m_fastAttack { 0.0 };
    double m_fastRelease { 0.0 };
    double m_slowCharge { 0.0 };
    double m_slowRelease { 0.0 };
    double m_lastHpfHz { -1.0 };
    double m_lastSampleRate { -1.0 };
};

} // namespace noteahead

#endif // OPTO_COMPRESSOR_CORE_HPP
