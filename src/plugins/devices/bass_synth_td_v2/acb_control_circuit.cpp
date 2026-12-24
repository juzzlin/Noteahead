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

#include "acb_control_circuit.hpp"

#include "../../../common/parameter_mapper.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

inline double rcAlpha(double tauSeconds, double sampleRate)
{
    if (tauSeconds <= 0.0 || sampleRate <= 0.0) {
        return 1.0;
    }
    return 1.0 - std::exp(-1.0 / (tauSeconds * sampleRate));
}

} // namespace

void AcbControlCircuit::setSampleRate(double sampleRate)
{
    m_sampleRate = std::max(sampleRate, 1.0);
}

void AcbControlCircuit::setParameters(double decayNorm, double envModNorm, double accentNorm, double slideNorm, double resonanceNorm, bool ampDecayLink, double ampDecayNorm)
{
    m_decayNorm = std::clamp(decayNorm, 0.0, 1.0);
    m_envModNorm = std::clamp(envModNorm, 0.0, 1.0);
    m_accentNorm = std::clamp(accentNorm, 0.0, 1.0);
    m_slideNorm = std::clamp(slideNorm, 0.0, 1.0);
    m_resonanceNorm = std::clamp(resonanceNorm, 0.0, 1.0);
    m_ampDecayLink = ampDecayLink;
    m_ampDecayNorm = std::clamp(ampDecayNorm, 0.0, 1.0);
}

void AcbControlCircuit::triggerNote(uint8_t note, bool accented, bool legatoSlide)
{
    m_targetPitchCv = (static_cast<double>(note) - 69.0) / 12.0;
    m_accentActive = accented;
    m_gateHeld = true;

    if (legatoSlide) {
        if (!m_hasPitchInitialized) {
            m_vPitch = m_targetPitchCv;
            m_hasPitchInitialized = true;
        }
        return;
    }

    if (m_slideNorm <= 0.0 || !m_hasPitchInitialized) {
        m_vPitch = m_targetPitchCv;
        m_hasPitchInitialized = true;
    }

    // Continuous RC capacitor recharge: do not zero m_vMeg, m_vAmp, or m_vWow
    m_attackPulseRemainingSeconds = AttackPulseSeconds;
}

void AcbControlCircuit::releaseGate()
{
    m_gateHeld = false;
    m_attackPulseRemainingSeconds = 0.0;
}

void AcbControlCircuit::reset()
{
    m_vPitch = 0.0;
    m_targetPitchCv = 0.0;
    m_lastEvaluatedPitchCv = -1000.0;
    m_cachedPitchFreqHz = 440.0;
    m_hasPitchInitialized = false;
    m_vMeg = 0.0;
    m_vWow = 0.0;
    m_vAmp = 0.0;
    m_attackPulseRemainingSeconds = 0.0;
    m_gateHeld = false;
    m_accentActive = false;
}

AcbControlCircuit::StepResult AcbControlCircuit::process()
{
    updateCoefficients();

    // 1. CV-domain pitch slide (exponential in Hz / linear in octaves)
    m_vPitch += (m_targetPitchCv - m_vPitch) * m_slideAlpha;
    if (std::abs(m_vPitch - m_lastEvaluatedPitchCv) > 1.0e-7) {
        m_cachedPitchFreqHz = 440.0 * std::exp2(m_vPitch);
        m_lastEvaluatedPitchCv = m_vPitch;
    }
    const double pitchFreqHz { m_cachedPitchFreqHz };

    // 2. Main filter envelope capacitor (C62) and decoupled VCA capacitor (C43)
    if (m_attackPulseRemainingSeconds > 0.0) {
        m_vMeg += (1.0 - m_vMeg) * m_megAttackAlpha;
        m_vAmp += (1.0 - m_vAmp) * m_ampAttackAlpha;
        m_attackPulseRemainingSeconds = std::max(0.0, m_attackPulseRemainingSeconds - 1.0 / m_sampleRate);
    } else if (m_gateHeld) {
        m_vMeg -= m_vMeg * m_filterDecayAlpha;
        m_vAmp -= m_vAmp * m_ampDecayAlpha;
    } else {
        m_vMeg -= m_vMeg * m_releaseAlpha;
        m_vAmp -= m_vAmp * m_releaseAlpha;
    }

    // 3. Accent "wow" capacitor (C42) with diode-coupled charge pump (stacks consecutive accents)
    const double wowDriveTarget { m_accentActive
                                    ? (WowCeiling * m_accentNorm * (0.35 + 0.65 * m_resonanceNorm) * m_vMeg)
                                    : 0.0 };
    if (wowDriveTarget > m_vWow) {
        m_vWow += (wowDriveTarget - m_vWow) * m_wowChargeAlpha;
    } else {
        m_vWow *= m_wowDecayFactor;
    }

    // 4. Cutoff CV summing node with real 303 EnvMod baseline shift
    const double envModBaselineShift { -EnvModDownBias * m_envModNorm };
    const double cutoffMod { envModBaselineShift + (EnvModUpScale * m_envModNorm) * m_vMeg + AccentWowScale * m_vWow };

    // 5. Decoupled VCA output with accent punch
    const double ampEnv { m_vAmp * (1.0 + 0.35 * m_accentNorm * (m_accentActive ? 1.0 : 0.0) + 0.25 * m_vWow) };
    const double resonanceBoost { (m_accentActive ? m_accentNorm * 0.12 : 0.0) + m_vWow * 0.08 };
    const bool isSilent { (!m_gateHeld && m_vAmp < 1.0e-5) || (m_vAmp < 1.0e-6 && m_attackPulseRemainingSeconds <= 0.0) };

    return StepResult {
        .pitchFreqHz = pitchFreqHz,
        .cutoffMod = cutoffMod,
        .ampEnv = ampEnv,
        .resonanceBoost = resonanceBoost,
        .isSilent = isSilent,
    };
}

void AcbControlCircuit::updateCoefficients()
{
    const bool rateChanged { std::abs(m_sampleRate - m_lastSampleRate) >= 0.1 };
    if (rateChanged) {
        m_megAttackAlpha = rcAlpha(MegAttackTauSeconds, m_sampleRate);
        m_ampAttackAlpha = rcAlpha(AmpAttackTauSeconds, m_sampleRate);
        m_releaseAlpha = rcAlpha(ReleaseTauSeconds, m_sampleRate);
        m_wowChargeAlpha = rcAlpha(WowChargeTauSeconds, m_sampleRate);
        m_wowDecayFactor = std::exp(-1.0 / (WowDischargeTauSeconds * m_sampleRate));
    }

    if (rateChanged || std::abs(m_decayNorm - m_lastDecayNorm) >= 1.0e-6 || std::abs(m_accentNorm - m_lastAccentNorm) >= 1.0e-6 || m_accentActive != m_lastAccentActive || m_ampDecayLink != m_lastAmpDecayLink || std::abs(m_ampDecayNorm - m_lastAmpDecayNorm) >= 1.0e-6) {
        const double baseDecay { ParameterMapper::mapExponential(m_decayNorm, 0.1, 10.0) };
        const double tauBase { baseDecay / 4.6 };
        const double tauFilter { m_accentActive
                                   ? std::lerp(tauBase, std::min(tauBase, AccentDecayTauSeconds), m_accentNorm)
                                   : tauBase };
        const double tauAmp { m_ampDecayLink
                                ? std::max(tauBase * 1.6, 0.12)
                                : ParameterMapper::mapExponential(m_ampDecayNorm, AmpDecayMinSeconds, AmpDecayMaxSeconds) / 4.6 };
        m_filterDecayAlpha = rcAlpha(tauFilter, m_sampleRate);
        m_ampDecayAlpha = rcAlpha(tauAmp, m_sampleRate);

        m_lastDecayNorm = m_decayNorm;
        m_lastAccentNorm = m_accentNorm;
        m_lastAccentActive = m_accentActive;
        m_lastAmpDecayLink = m_ampDecayLink;
        m_lastAmpDecayNorm = m_ampDecayNorm;
    }

    if (rateChanged || std::abs(m_slideNorm - m_lastSlideNorm) >= 1.0e-6) {
        m_slideAlpha = m_slideNorm > 0.0 ? rcAlpha(ParameterMapper::mapExponential(m_slideNorm, 0.01, 2.0) / 4.6, m_sampleRate) : 1.0;
        m_lastSlideNorm = m_slideNorm;
    }

    m_lastSampleRate = m_sampleRate;
}

} // namespace noteahead
