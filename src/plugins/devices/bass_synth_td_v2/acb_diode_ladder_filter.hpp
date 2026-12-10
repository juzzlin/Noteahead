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

#ifndef ACB_DIODE_LADDER_FILTER_HPP
#define ACB_DIODE_LADDER_FILTER_HPP

#include "../../../domain/dsp/dsp_component.hpp"

namespace noteahead {

//! Component-level nonlinear 4-pole TB-303 / TD-3-MO diode ladder filter.
//! Models C1 = 0.5 * C, passive inter-stage coupling, AC-coupled feedback HPF, feedback OTA
//! clipping, asymmetric input differential pair, and per-stage diode saturation solved via
//! trapezoidal discretization and warm-started Newton-Raphson with exact tridiagonal + rank-1
//! Sherman-Morrison Jacobian steps.
class AcbDiodeLadderFilter : public DspComponent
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

    static constexpr int MaxNewtonIterations { 8 };
    static constexpr double NewtonTolerance { 1.0e-5 };

    static constexpr double MaxResonanceFeedback { 8.4 };
    static constexpr double OscillationFrequencyRatio { 1.2677 };
    static constexpr double PassbandCompensationExponent { 0.50 };
    static constexpr double ResonanceCutoffShift { 0.22 };
    static constexpr double StageCoupling { 0.5 };
    static constexpr double FeedbackHighPassHz { 6.0 };

    static constexpr double InputThermalVoltage { 1.15 };
    static constexpr double DiodeThermalVoltage { 0.90 };
    static constexpr double FeedbackOtaHeadroom { 1.30 };
    static constexpr double InputAsymmetryBias { 0.08 };

private:
    double m_cutoff { 1.0 };
    double m_resonance { 0.0 };
    double m_drive { 0.0 };

    double m_lastCutoff { -1.0 };
    double m_lastResonance { -1.0 };
    double m_lastSampleRate { -1.0 };

    double m_k { 0.0 };
    double m_gainCompensation { 1.0 };
    double m_resFreqScale { 1.0 };
    double m_log2CutoffRange { 10.0 };
    double m_g { 0.0 };
    double m_g1 { 0.0 };
    double m_hGain { 1.0 };
    double m_hLpG { 0.0 };
    double m_tanhBias { 0.0 };

    // Integrator and feedback HPF state variables
    double m_s1 { 0.0 };
    double m_s2 { 0.0 };
    double m_s3 { 0.0 };
    double m_s4 { 0.0 };
    double m_sHp { 0.0 };

    // Warm-start guesses from previous sample
    double m_y1 { 0.0 };
    double m_y2 { 0.0 };
    double m_y3 { 0.0 };
    double m_y4 { 0.0 };

    void updateCoefficients();
};

} // namespace noteahead

#endif // ACB_DIODE_LADDER_FILTER_HPP
