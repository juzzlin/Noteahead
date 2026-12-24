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

#ifndef ACB_CONTROL_CIRCUIT_HPP
#define ACB_CONTROL_CIRCUIT_HPP

#include <cstdint>

namespace noteahead {

//! Component-level RC + diode CV, Accent, MEG, VCA, and Slide circuit for the TB-303 / TD-3-MO.
//! Keeps capacitor voltages continuous across note retriggers, stacks consecutive accents on the
//! C42 "wow" capacitor, applies the 303 EnvMod baseline shift, and slews pitch in CV (octave) domain.
class AcbControlCircuit
{
public:
    struct StepResult
    {
        double pitchFreqHz { 440.0 };
        double cutoffMod { 0.0 };
        double ampEnv { 0.0 };
        double resonanceBoost { 0.0 };
        bool isSilent { true };
    };

    void setSampleRate(double sampleRate);
    void setParameters(double decayNorm, double envModNorm, double accentNorm, double slideNorm, double resonanceNorm, bool ampDecayLink = true, double ampDecayNorm = 0.5);

    void triggerNote(uint8_t note, bool accented, bool legatoSlide);
    void releaseGate();
    void reset();

    StepResult process();

    static constexpr double AmpDecayMinSeconds { 0.03 };
    static constexpr double AmpDecayMaxSeconds { 10.0 };
    static constexpr double AttackPulseSeconds { 0.0025 };
    static constexpr double MegAttackTauSeconds { 0.0007 };
    static constexpr double AmpAttackTauSeconds { 0.0007 };
    static constexpr double ReleaseTauSeconds { 0.005 };
    static constexpr double AccentDecayTauSeconds { 0.055 };
    static constexpr double WowChargeTauSeconds { 0.065 };
    static constexpr double WowDischargeTauSeconds { 0.200 };
    static constexpr double WowCeiling { 1.45 };

    static constexpr double EnvModDownBias { 0.12 };
    static constexpr double EnvModUpScale { 1.05 };
    static constexpr double AccentWowScale { 0.65 };

private:
    double m_sampleRate { 48000.0 };
    double m_lastSampleRate { -1.0 };

    double m_decayNorm { 0.5 };
    double m_envModNorm { 0.5 };
    double m_accentNorm { 0.5 };
    double m_slideNorm { 0.0 };
    double m_resonanceNorm { 0.0 };
    bool m_ampDecayLink { true };
    double m_ampDecayNorm { 0.5 };

    // Cached RC step coefficients
    double m_megAttackAlpha { 1.0 };
    double m_ampAttackAlpha { 1.0 };
    double m_releaseAlpha { 1.0 };
    double m_filterDecayAlpha { 1.0 };
    double m_ampDecayAlpha { 1.0 };
    double m_wowChargeAlpha { 1.0 };
    double m_wowDecayFactor { 1.0 };
    double m_slideAlpha { 1.0 };

    double m_lastDecayNorm { -1.0 };
    double m_lastAccentNorm { -1.0 };
    double m_lastSlideNorm { -1.0 };
    bool m_lastAccentActive { false };
    bool m_lastAmpDecayLink { false };
    double m_lastAmpDecayNorm { -1.0 };

    // Continuous capacitor states
    double m_vPitch { 0.0 };
    double m_targetPitchCv { 0.0 };
    double m_lastEvaluatedPitchCv { -1000.0 };
    double m_cachedPitchFreqHz { 440.0 };
    bool m_hasPitchInitialized { false };

    double m_vMeg { 0.0 };
    double m_vWow { 0.0 };
    double m_vAmp { 0.0 };

    double m_attackPulseRemainingSeconds { 0.0 };
    bool m_gateHeld { false };
    bool m_accentActive { false };

    void updateCoefficients();
};

} // namespace noteahead

#endif // ACB_CONTROL_CIRCUIT_HPP
