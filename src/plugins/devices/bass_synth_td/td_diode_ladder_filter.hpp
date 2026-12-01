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

#ifndef TD_DIODE_LADDER_FILTER_HPP
#define TD_DIODE_LADDER_FILTER_HPP

#include "../../../domain/dsp/dsp_component.hpp"

namespace noteahead {

//! Zero-Delay Feedback coupled 4-pole TB-303 / TD-3-MO diode ladder filter (18 dB/oct character
//! with C1 = 0.5 * C, passive inter-stage coupling, AC-coupled feedback HPF, and natural headroom).
class TdDiodeLadderFilter : public DspComponent
{
public:
    void setCutoff(double cutoff); // 0.0 to 1.0
    void setResonance(double resonance); // 0.0 to 1.0
    void setDrive(double drive); // 0.0 to 1.0

    float process(float input);
    void reset();

    //! Cutoff at or past which the undriven ladder is "off" and the signal passes through
    //! untouched, the resonance below which that applies, and the width of the crossfade into it.
    static constexpr double BypassThresholdCutoff { 0.999 };
    static constexpr double BypassMaxResonance { 0.001 };
    static constexpr double BypassBlendWidth { 0.009 };

    static constexpr double MaxResonanceFeedback { 9.05 };
    static constexpr double OscillationFrequencyRatio { 1.2677 };
    static constexpr double PassbandCompensationExponent { 0.56 };
    static constexpr double ResonanceCutoffShift { 0.22 };
    static constexpr double StageCoupling { 0.5 };
    static constexpr double FeedbackHighPassHz { 25.0 };
    static constexpr double SaturationHeadroom { 1.6 };

private:
    double m_cutoff { 1.0 };
    double m_resonance { 0.0 };
    double m_drive { 0.0 };

    double m_lastCutoff { -1.0 };
    double m_lastResonance { -1.0 };
    double m_lastSampleRate { -1.0 };

    double m_k { 0.0 };
    double m_gainCompensation { 1.0 };

    double m_a1 { 0.0 };
    double m_a2 { 0.0 };
    double m_a3 { 0.0 };
    double m_a4 { 0.0 };
    double m_c1 { 0.0 };
    double m_c2 { 0.0 };
    double m_c3 { 0.0 };
    double m_d4 { 1.0 };
    double m_inv1 { 1.0 };
    double m_inv2 { 1.0 };
    double m_inv3 { 1.0 };
    double m_gTotal { 0.0 };
    double m_hGain { 1.0 };
    double m_hLpG { 0.0 };

    // State variables
    double m_s1 { 0.0 };
    double m_s2 { 0.0 };
    double m_s3 { 0.0 };
    double m_s4 { 0.0 };
    double m_sHp { 0.0 };

    void updateCoefficients();
};

} // namespace noteahead

#endif // TD_DIODE_LADDER_FILTER_HPP
