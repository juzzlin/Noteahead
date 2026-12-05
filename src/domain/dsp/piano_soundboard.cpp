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
}

void PianoSoundboard::knock(uint8_t note, double strength)
{
    if (m_sampleRate <= 0.0) {
        return;
    }
    const double noteHz = 440.0 * std::exp2((static_cast<int>(note) - 69) / 12.0);
    const double keyPan { ModalGrandString::keyPan(note, m_panSpread) };
    const double knockPan { 0.5 + 0.55 * (keyPan - 0.5) };
    const double baseL { std::cos(0.5 * Pi * knockPan) * Sqrt2 };
    const double baseR { std::sin(0.5 * Pi * knockPan) * Sqrt2 };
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
    return m_bodyEnergy > Silence || m_combsActive;
}

void PianoSoundboard::reset()
{
    m_bodyY1L.fill(0.0);
    m_bodyY2L.fill(0.0);
    m_bodyY1R.fill(0.0);
    m_bodyY2R.fill(0.0);
    m_bodyEnergy = 0.0;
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
