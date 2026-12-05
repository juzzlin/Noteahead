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

#include "piano_soundboard.hpp"

#include "modal_grand_string.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr double Pi = 3.14159265358979323846;
constexpr double Sqrt2 = 1.41421356237309504880;

//! The soundboard's and the rim's lowest resonances, how long each rings and how strongly it speaks
struct BodyMode
{
    double hz;
    double t60;
    double level;
};

constexpr std::array<BodyMode, 12> Body { { { 58.0, 0.065, 1.0 }, { 92.0, 0.055, 0.9 }, { 138.0, 0.048, 0.85 }, { 186.0, 0.042, 0.7 }, { 245.0, 0.036, 0.6 }, { 330.0, 0.030, 0.5 }, { 440.0, 0.025, 0.4 }, { 600.0, 0.022, 0.32 }, { 820.0, 0.018, 0.25 }, { 1150.0, 0.016, 0.2 }, { 1600.0, 0.014, 0.15 }, { 2300.0, 0.012, 0.1 } } };

//! How much of the soundboard's motion reaches a free string, and how much of the strings is heard
constexpr double Coupling = 0.0015;
constexpr double ResonanceGain = 2.0;
constexpr double KnockGain = 0.52;
constexpr double Silence = 1.0e-14;
constexpr double BodyEnergyTauSeconds = 0.015;
constexpr double CombEnergyTauSeconds = 0.02;

void reprojectBodyState(double freq, double sigma, double oldRate, double newRate, double y1, double & y2)
{
    const double oldOmega { 2.0 * Pi * freq / oldRate };
    const double newOmega { 2.0 * Pi * freq / newRate };
    const double oldR { std::exp(-sigma / oldRate) };
    const double newR { std::exp(-sigma / newRate) };
    const double sinOld { std::sin(oldOmega) };
    if (std::abs(sinOld) > 1.0e-12) {
        const double aCosTheta { (y1 * std::cos(oldOmega) - oldR * y2) / sinOld };
        y2 = (y1 * std::cos(newOmega) - aCosTheta * std::sin(newOmega)) / std::max(1.0e-12, newR);
    } else {
        y2 = y1;
    }
}

} // namespace

void PianoSoundboard::setSampleRate(double sampleRate)
{
    if (sampleRate == m_sampleRate || sampleRate <= 0.0) {
        return;
    }
    const double oldRate { m_sampleRate };
    m_sampleRate = sampleRate;
    m_bodyEnergyAlpha = 1.0 - std::exp(-1.0 / (BodyEnergyTauSeconds * sampleRate));
    m_energyAlpha = 1.0 - std::exp(-1.0 / (CombEnergyTauSeconds * sampleRate));
    for (size_t i = 0; i < Body.size(); i++) {
        const double sigma { 6.91 / Body.at(i).t60 };
        if (oldRate > 0.0) {
            reprojectBodyState(Body.at(i).hz, sigma, oldRate, sampleRate, m_bodyY1L.at(i), m_bodyY2L.at(i));
            reprojectBodyState(Body.at(i).hz, sigma, oldRate, sampleRate, m_bodyY1R.at(i), m_bodyY2R.at(i));
        }
        const double r = std::exp(-sigma / sampleRate);
        m_bodyA1.at(i) = 2.0 * r * std::cos(2.0 * Pi * Body.at(i).hz / sampleRate);
        m_bodyA2.at(i) = -r * r;
    }
    if (oldRate <= 0.0) {
        m_bodyY1L.fill(0.0);
        m_bodyY2L.fill(0.0);
        m_bodyY1R.fill(0.0);
        m_bodyY2R.fill(0.0);
        m_bodyEnergy = 0.0;
    }
    for (int i = 0; i < StringCount; i++) {
        const int note { LowestNote + i };
        const double minStretch { std::min(0.0, ModalGrandString::stretchCents(note)) };
        const double minHz { 440.0 * std::exp2((note - 69) / 12.0 + minStretch / 1200.0) };
        const auto maxLength { static_cast<size_t>(std::ceil(sampleRate / minHz)) + 8 };
        auto & comb = m_combs.at(i);
        comb.line.assign(maxLength, 0.0);
        comb.write = 0;
        comb.apX1 = 0.0;
        comb.apY1 = 0.0;
        comb.dispX1 = 0.0;
        comb.dispY1 = 0.0;
        comb.lowpass = 0.0;
        comb.energy = 0.0;
    }
    const auto reflLength { static_cast<size_t>(std::ceil(0.020 * sampleRate)) + 8 };
    m_reflL.assign(reflLength, 0.0);
    m_reflR.assign(reflLength, 0.0);
    m_reflWrite = 0;
    m_reflLpCoeff = 1.0 - std::exp(-2.0 * Pi * 3200.0 / sampleRate);
    m_reflLpL = 0.0;
    m_reflLpR = 0.0;
    m_reflectionTailSamples = 0;
    m_combsActive = false;
    tune();
}

void PianoSoundboard::setTuning(double stretch, double decayScale, double panSpread, double release, double brightness, double inharmonicity)
{
    if (stretch != m_stretch || decayScale != m_decayScale || panSpread != m_panSpread || release != m_release || brightness != m_brightness || inharmonicity != m_inharmonicity) {
        m_stretch = stretch;
        m_decayScale = decayScale;
        m_panSpread = panSpread;
        m_release = release;
        m_brightness = brightness;
        m_inharmonicity = inharmonicity;
        tune();
    }
}

void PianoSoundboard::tune()
{
    if (m_sampleRate <= 0.0) {
        return;
    }
    const double dampedSeconds { 0.04 * std::pow(0.50 / 0.04, std::clamp(m_release, 0.0, 1.0)) };
    const double lossScale { std::pow(4.0, 1.0 - 2.0 * std::clamp(m_brightness, 0.0, 1.0)) };
    const double lpScale { std::exp2(0.8 * (std::clamp(m_brightness, 0.0, 1.0) - 0.5)) };
    const double fracOfBudget { std::clamp(0.15 * lossScale, 0.02, 0.45) };

    for (int i = 0; i < StringCount; i++) {
        const int note = LowestNote + i;
        const double hz = 440.0 * std::exp2((note - 69) / 12.0 + ModalGrandString::stretchCents(note) * m_stretch / 1200.0);
        const double w0 { 2.0 * Pi * hz / m_sampleRate };
        auto & comb = m_combs.at(i);

        const double seconds { ModalGrandString::slowDecaySeconds(hz) * m_decayScale };
        const double rawOpenGain { std::pow(10.0, -3.0 / (hz * seconds)) };
        const double rawClosedGain { std::pow(10.0, -3.0 / (hz * dampedSeconds)) };

        const double lpHz { std::clamp(2.2 * hz * lpScale, 80.0, 0.42 * m_sampleRate) };
        const double a { 1.0 - std::exp(-2.0 * Pi * lpHz / m_sampleRate) };
        comb.lpCoeff = a;
        const double dr { 1.0 - (1.0 - a) * std::cos(w0) };
        const double di { (1.0 - a) * std::sin(w0) };
        const double den2 { std::max(1.0e-12, dr * dr + di * di) };
        const double reLp { a * dr / den2 };
        const double imLp { -a * di / den2 };
        const double baseLpMag { std::hypot(reLp, imLp) };
        const double baseLossAtF0 { std::max(1.0e-6, 1.0 - baseLpMag) };
        comb.lpBlend = std::clamp(fracOfBudget * (1.0 - rawOpenGain) / baseLossAtF0, 0.0, 1.0);
        const double reS { (1.0 - comb.lpBlend) + comb.lpBlend * reLp };
        const double imS { comb.lpBlend * imLp };
        const double lpMag { std::hypot(reS, imS) };
        const double lpDelay { -std::atan2(imS, reS) / w0 };

        double dispDelay { 0.0 };
        if (note < 72 && m_inharmonicity > 0.0) {
            const double b { ModalGrandString::inharmonicity(note) * 2.0 * m_inharmonicity };
            comb.dispCoeff = -std::clamp(4.0 * std::sqrt(b), 0.0, 0.30);
            const double d { comb.dispCoeff };
            dispDelay = std::atan2((1.0 - d * d) * std::sin(w0), 2.0 * d + (1.0 + d * d) * std::cos(w0)) / w0;
        } else {
            comb.dispCoeff = 0.0;
        }

        const double totalPeriod { m_sampleRate / hz };
        const double maxRemDelay { static_cast<double>(std::max<size_t>(comb.line.size(), 4) - 3) };
        const double remDelay { std::clamp(totalPeriod - lpDelay - dispDelay, 1.2, maxRemDelay) };
        comb.intDelay = std::clamp(static_cast<int>(std::floor(remDelay - 0.5)), 1, static_cast<int>(comb.line.size()) - 2);
        const double frac { std::clamp(remDelay - static_cast<double>(comb.intDelay), 0.15, 1.85) };
        comb.apCoeff = (1.0 - frac) / (1.0 + frac);

        comb.openGain = std::min(0.99995, rawOpenGain / std::max(0.5, lpMag));
        comb.closedGain = std::min(0.99, rawClosedGain / std::max(0.5, lpMag));
        comb.coupling = Coupling * std::min(1.5, std::pow(261.63 / hz, 0.75));

        const double pan { ModalGrandString::keyPan(note, m_panSpread) };
        comb.panL = std::cos(0.5 * Pi * pan);
        comb.panR = std::sin(0.5 * Pi * pan);
    }

    constexpr std::array<double, 4> tapSec { 0.0019, 0.0033, 0.0057, 0.0091 };
    const int maxTap { std::max(1, static_cast<int>(m_reflL.size()) - 2) };
    for (size_t t = 0; t < tapSec.size(); t++) {
        const double skew { ((t % 2) == 0 ? 1.0 : -1.0) * 0.00018 * m_panSpread };
        m_reflTapL.at(t) = std::clamp(static_cast<int>(std::lround((tapSec.at(t) + skew) * m_sampleRate)), 1, maxTap);
        m_reflTapR.at(t) = std::clamp(static_cast<int>(std::lround((tapSec.at(t) - skew) * m_sampleRate)), 1, maxTap);
    }
}

double PianoSoundboard::nextNoise()
{
    uint32_t x { m_rngState };
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    m_rngState = x;
    return static_cast<double>(static_cast<int32_t>(x)) / 2147483648.0;
}

void PianoSoundboard::knock(uint8_t note, double strength, double hardness)
{
    if (m_sampleRate <= 0.0) {
        return;
    }
    const double noteHz = 440.0 * std::exp2((static_cast<int>(note) - 69) / 12.0);
    const double keyPan { ModalGrandString::keyPan(note, m_panSpread) };
    const double knockPan { 0.5 + 0.55 * (keyPan - 0.5) };
    const double panL { std::cos(0.5 * Pi * knockPan) };
    const double panR { std::sin(0.5 * Pi * knockPan) };
    const double baseL { panL * Sqrt2 };
    const double baseR { panR * Sqrt2 };
    for (size_t i = 0; i < Body.size(); i++) {
        // A key nearer a resonance in pitch is struck nearer where that resonance moves the board,
        // while every strike also shakes the low woody plate modes
        const double distance = std::log2(Body.at(i).hz / noteHz) / 2.2;
        const double weight = Body.at(i).level * (0.42 + 0.85 * std::exp(-0.5 * distance * distance));
        const double omega = 2.0 * Pi * Body.at(i).hz / m_sampleRate;
        const double polarity = (i % 2 == 0) ? 1.0 : -1.0;
        const double sideSign { ((i / 2) % 2 == 0) ? 1.0 : -1.0 };
        const double width { 0.12 * m_panSpread * sideSign };
        const double impulse { polarity * strength * weight * std::sin(omega) / -m_bodyA2.at(i) };
        // Added to whatever is ringing: the board is one, however many keys strike it
        m_bodyY2L.at(i) -= impulse * std::max(0.0, baseL + width);
        m_bodyY2R.at(i) -= impulse * std::max(0.0, baseR - width);
    }
    m_bodyEnergy = std::max(m_bodyEnergy, strength * strength);

    // Broadband hammer-felt impact chiff tracked by key register and hammer hardness
    const double keySpan { std::clamp((static_cast<double>(note) - 21.0) / 87.0, 0.0, 1.0) };
    const double h { std::clamp(hardness, 0.0, 1.0) };
    const double centerHz { std::clamp(450.0 * std::pow(3200.0 / 450.0, keySpan) * std::exp2(0.8 * (h - 0.5)), 250.0, 0.40 * m_sampleRate) };
    m_feltG = std::tan(Pi * centerHz / m_sampleRate);
    const double feltSeconds { std::clamp(0.009 - 0.004 * keySpan - 0.002 * (h - 0.5), 0.004, 0.011) };
    m_feltDecay = std::exp(-1.0 / (feltSeconds * m_sampleRate));
    m_feltPanL = baseL;
    m_feltPanR = baseR;
    m_feltLevel = std::min(0.18, m_feltLevel + 0.055 * strength * (0.35 + 1.3 * h));
}

void PianoSoundboard::dampNoise(uint8_t note, double energy)
{
    if (m_sampleRate <= 0.0 || note >= 72 || energy <= 1.0e-5) {
        return;
    }
    const double keyPan { ModalGrandString::keyPan(note, m_panSpread) };
    const double knockPan { 0.5 + 0.55 * (keyPan - 0.5) };
    m_mechPanL = std::cos(0.5 * Pi * knockPan) * Sqrt2;
    m_mechPanR = std::sin(0.5 * Pi * knockPan) * Sqrt2;
    m_mechLpCoeff = 1.0 - std::exp(-2.0 * Pi * 260.0 / m_sampleRate);
    m_mechDecay = std::exp(-1.0 / (0.020 * m_sampleRate));
    m_mechResScale = 0.0;
    m_mechLevel = std::min(0.025, m_mechLevel + 0.008 * std::min(1.0, std::sqrt(energy)));
}

void PianoSoundboard::pedalNoise(bool down)
{
    if (m_sampleRate <= 0.0) {
        return;
    }
    m_mechPanL = 1.0;
    m_mechPanR = 1.0;
    m_mechLpCoeff = 1.0 - std::exp(-2.0 * Pi * (down ? 220.0 : 160.0) / m_sampleRate);
    m_mechDecay = std::exp(-1.0 / (0.035 * m_sampleRate));
    m_mechResScale = 0.7;
    m_mechLevel = std::min(0.025, m_mechLevel + 0.006);
}

void PianoSoundboard::setOpenStrings(const std::bitset<128> & fullOpen, double pedalLevel, const std::bitset<128> & occupied)
{
    m_open = fullOpen;
    m_pedalLevel = std::clamp(pedalLevel, 0.0, 1.0);
    m_occupied = occupied;
}

void PianoSoundboard::process(double strings, double knockLevel, double resonance, double & left, double & right)
{
    if (m_sampleRate <= 0.0) {
        return;
    }

    const double dryL { left };
    const double dryR { right };
    if (std::abs(dryL) + std::abs(dryR) > 1.0e-12) {
        m_reflectionTailSamples = static_cast<int>(m_reflL.size());
    }
    if (m_reflectionTailSamples > 0 && !m_reflL.empty()) {
        const int rSize { static_cast<int>(m_reflL.size()) };
        m_reflL.at(static_cast<size_t>(m_reflWrite)) = dryL;
        m_reflR.at(static_cast<size_t>(m_reflWrite)) = dryR;

        constexpr std::array<double, 4> tapWeights { 0.40, -0.28, 0.20, -0.14 };
        double sumL { 0.0 };
        double sumR { 0.0 };
        for (size_t t = 0; t < tapWeights.size(); t++) {
            int idxL { m_reflWrite - m_reflTapL.at(t) };
            if (idxL < 0) {
                idxL += rSize;
            }
            int idxR { m_reflWrite - m_reflTapR.at(t) };
            if (idxR < 0) {
                idxR += rSize;
            }
            sumL += tapWeights.at(t) * m_reflL.at(static_cast<size_t>(idxL));
            sumR += tapWeights.at(t) * m_reflR.at(static_cast<size_t>(idxR));
        }
        m_reflWrite = (m_reflWrite + 1) % rSize;

        m_reflLpL += m_reflLpCoeff * (sumL - m_reflLpL);
        m_reflLpR += m_reflLpCoeff * (sumR - m_reflLpR);
        const double bleed { 0.15 * m_panSpread };
        left += 0.08 * (m_reflLpL * (1.0 - bleed) + m_reflLpR * bleed);
        right += 0.08 * (m_reflLpR * (1.0 - bleed) + m_reflLpL * bleed);

        if (std::abs(dryL) + std::abs(dryR) <= 1.0e-12) {
            --m_reflectionTailSamples;
        }
    }

    if (m_bodyEnergy > Silence) {
        double rawL { 0.0 };
        double rawR { 0.0 };
        for (size_t i = 0; i < Body.size(); i++) {
            const double yL { m_bodyA1.at(i) * m_bodyY1L.at(i) + m_bodyA2.at(i) * m_bodyY2L.at(i) };
            m_bodyY2L.at(i) = m_bodyY1L.at(i);
            m_bodyY1L.at(i) = yL;
            rawL += yL;

            const double yR { m_bodyA1.at(i) * m_bodyY1R.at(i) + m_bodyA2.at(i) * m_bodyY2R.at(i) };
            m_bodyY2R.at(i) = m_bodyY1R.at(i);
            m_bodyY1R.at(i) = yR;
            rawR += yR;
        }
        const double scaledKnock { KnockGain * knockLevel };
        left += rawL * scaledKnock;
        right += rawR * scaledKnock;
        const double rawPower { 0.5 * (rawL * rawL + rawR * rawR) };
        m_bodyEnergy += m_bodyEnergyAlpha * (rawPower - m_bodyEnergy);
        if (m_bodyEnergy <= Silence) {
            m_bodyY1L.fill(0.0);
            m_bodyY2L.fill(0.0);
            m_bodyY1R.fill(0.0);
            m_bodyY2R.fill(0.0);
            m_bodyEnergy = 0.0;
        }
    }

    if (m_feltLevel > Silence) {
        const double n { nextNoise() };
        constexpr double FeltK { 1.2 };
        const double a1 { 1.0 / (1.0 + m_feltG * (m_feltG + FeltK)) };
        const double a2 { m_feltG * a1 };
        const double a3 { m_feltG * a2 };
        const double v3 { n - m_feltIc2 };
        const double v1 { a1 * m_feltIc1 + a2 * v3 };
        const double v2 { m_feltIc2 + a2 * m_feltIc1 + a3 * v3 };
        m_feltIc1 = 2.0 * v1 - m_feltIc1;
        m_feltIc2 = 2.0 * v2 - m_feltIc2;

        const double felt { v1 * m_feltLevel * knockLevel };
        left += felt * m_feltPanL;
        right += felt * m_feltPanR;
        m_feltLevel *= m_feltDecay;
        if (m_feltLevel <= Silence) {
            m_feltLevel = 0.0;
            m_feltIc1 = 0.0;
            m_feltIc2 = 0.0;
        }
    }

    if (m_mechLevel > Silence) {
        const double n { nextNoise() };
        m_mechLp += m_mechLpCoeff * (n - m_mechLp);
        const double mechGain { m_mechLevel * knockLevel * ((1.0 - m_mechResScale) + m_mechResScale * (0.3 + 0.7 * resonance)) };
        const double mech { m_mechLp * mechGain };
        left += mech * m_mechPanL;
        right += mech * m_mechPanR;
        m_mechLevel *= m_mechDecay;
        if (m_mechLevel <= Silence) {
            m_mechLevel = 0.0;
            m_mechLp = 0.0;
        }
    }

    const bool hasInput { std::abs(strings) > 1.0e-12 };
    const bool anyOpen { m_open.any() || m_pedalLevel > 0.001 };
    if (!m_combsActive && (!hasInput || !anyOpen)) {
        return;
    }
    bool any { false };
    double l = 0.0;
    double r = 0.0;
    for (int i = 0; i < StringCount; i++) {
        auto & comb = m_combs.at(i);
        const auto noteIndex { static_cast<size_t>(LowestNote + i) };
        const double openAmount { m_occupied.test(noteIndex) ? 0.0 : (m_open.test(noteIndex) ? 1.0 : m_pedalLevel) };
        const bool open { openAmount > 0.001 };
        if ((!open || !hasInput) && comb.energy < Silence) {
            continue;
        }
        any = true;
        const auto size = static_cast<int>(comb.line.size());
        int readIdx { comb.write - comb.intDelay };
        if (readIdx < 0) {
            readIdx += size;
        }
        const double delayed { comb.line.at(static_cast<size_t>(readIdx)) };
        double stage { comb.apCoeff * (delayed - comb.apY1) + comb.apX1 };
        comb.apX1 = delayed;
        comb.apY1 = stage;
        if (comb.dispCoeff != 0.0) {
            const double dispOut { comb.dispCoeff * (stage - comb.dispY1) + comb.dispX1 };
            comb.dispX1 = stage;
            comb.dispY1 = dispOut;
            stage = dispOut;
        }
        comb.lowpass += comb.lpCoeff * (stage - comb.lowpass);
        const double damped { (1.0 - comb.lpBlend) * stage + comb.lpBlend * comb.lowpass };
        const double damperWeight { (1.0 - openAmount) * (1.0 - openAmount) * (1.0 - openAmount) };
        const double gain { openAmount >= 0.999
                              ? comb.openGain
                              : (openAmount <= 0.001 ? comb.closedGain : comb.openGain * std::pow(comb.closedGain / std::max(1.0e-12, comb.openGain), damperWeight)) };
        const double y { (open ? strings * comb.coupling * openAmount : 0.0) + gain * damped };
        comb.line.at(comb.write) = y;
        comb.write = (comb.write + 1) % size;
        comb.energy += m_energyAlpha * (y * y - comb.energy);
        l += y * comb.panL;
        r += y * comb.panR;
    }
    left += l * ResonanceGain * resonance;
    right += r * ResonanceGain * resonance;
    m_combsActive = any;
}

bool PianoSoundboard::isActive() const
{
    return m_bodyEnergy > Silence || m_feltLevel > Silence || m_mechLevel > Silence || m_reflectionTailSamples > 0 || m_combsActive;
}

void PianoSoundboard::reset()
{
    m_bodyY1L.fill(0.0);
    m_bodyY2L.fill(0.0);
    m_bodyY1R.fill(0.0);
    m_bodyY2R.fill(0.0);
    m_bodyEnergy = 0.0;
    m_rngState = 0x9e3779b9u;
    m_feltLevel = 0.0;
    m_feltIc1 = 0.0;
    m_feltIc2 = 0.0;
    m_mechLevel = 0.0;
    m_mechLp = 0.0;
    std::ranges::fill(m_reflL, 0.0);
    std::ranges::fill(m_reflR, 0.0);
    m_reflWrite = 0;
    m_reflLpL = 0.0;
    m_reflLpR = 0.0;
    m_reflectionTailSamples = 0;
    for (auto && comb : m_combs) {
        std::ranges::fill(comb.line, 0.0);
        comb.write = 0;
        comb.apX1 = 0.0;
        comb.apY1 = 0.0;
        comb.dispX1 = 0.0;
        comb.dispY1 = 0.0;
        comb.lowpass = 0.0;
        comb.energy = 0.0;
    }
    m_combsActive = false;
}

} // namespace noteahead
