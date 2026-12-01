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

#include "stereo_percussion_hit.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

//! How far apart the two sides' resonators are tuned at full Decorrelation, as a ratio either way.
//! Enough to beat audibly within a short hit, too little to read as two pitches.
constexpr double MaxSideDetune = 0.008;

//! The excitation noise burst of the modal engines and the Tick's click, to -60 dB: a tenth of the
//! hit's decay, held between a sharp tick and a short scrape
constexpr double MinBurstSeconds = 0.0005;
constexpr double MaxBurstSeconds = 0.005;
constexpr double BurstShareOfDecay = 0.1;

//! The level the hit stops at, after its attack
constexpr double SilenceLevel = 1.0e-4;

//! The highest a resonance may sit, as a share of the sample rate, before it is left out
constexpr double MaxModeShareOfRate = 0.45;

constexpr std::array<double, 3> WoodRatios { 1.0, 2.57, 4.36 };
constexpr std::array<double, StereoPercussionHit::MaxModes> MetalHarmonicRatios { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0 };
//! Bell-like: clustered, not on the harmonic series, so the ping has no single clear pitch
constexpr std::array<double, StereoPercussionHit::MaxModes> MetalInharmonicRatios { 1.0, 1.483, 1.932, 2.546, 2.630, 3.762 };

//! Beads per second of the Shaker at full Color
constexpr double ShakerBeadRate = 800.0;
constexpr double ShakerQ = 1.2;
//! Beads at the power of the noise peak 4 dB above it: brought down to peak alike
constexpr double ShakerBeadBalance = 0.63;
//! The Tick's ring at full Color is 10 dB louder than its click alone: brought down to match
constexpr double TickRingBalance = 0.335;
constexpr double FoleyQ = 0.8;
//! A Foley grain's length at the two ends of Color: long and smooth, short and crackly
constexpr double FoleyLongGrainSeconds = 0.02;
constexpr double FoleyShortGrainSeconds = 0.002;
constexpr double FoleyGateSmoothingSeconds = 0.001;

//! How many octaves above its pitch the Blip starts at full Color, and how much of the decay the
//! fall takes
constexpr double BlipMaxChirpOctaves = 2.0;
constexpr double BlipChirpShareOfDecay = 0.15;
constexpr double BlipMinChirpSeconds = 0.002;

//! Brings each engine's peak to that of the others with the default settings, so switching engine
//! does not jump in level: a hit at full level then peaks near -10 dBFS, mixed in under the rest.
//! Measured as the mean peak of 16 hits.
constexpr std::array<double, static_cast<size_t>(StereoPercussionHit::Engine::Count)> EngineGains { 0.647, 1.122, 0.1158, 0.0698, 0.4357, 1.115 };

//! The pitch the noise engines are calibrated at, and the default Tune
constexpr double NoiseReferenceHz = 2000.0;

//! Rougher Foley grains are more often near silent, which is what makes them crackle
double foleyGateExponent(double color)
{
    return 1.0 + 3.0 * color;
}

double coefficientFor(double t60Seconds, double sampleRate)
{
    return std::pow(10.0, -3.0 / (std::max(t60Seconds, 1.0e-4) * sampleRate));
}

} // namespace

void StereoPercussionHit::Resonator::set(double frequencyHz, double t60Seconds, double modeGain, double sampleRate)
{
    const double w = 2.0 * std::numbers::pi * frequencyHz / sampleRate;
    const double r = coefficientFor(t60Seconds, sampleRate);
    b1 = 2.0 * r * std::cos(w);
    b2 = -r * r;
    y1 = 0.0;
    y2 = 0.0;
    // An impulse rings at 1 / sin(w) without this, which would make high modes the quiet ones
    gain = modeGain * std::sin(w);
}

double StereoPercussionHit::Resonator::process(double input)
{
    const double y = input * gain + b1 * y1 + b2 * y2;
    y2 = y1;
    y1 = y;
    return y;
}

void StereoPercussionHit::start(const Settings & settings, double sampleRate)
{
    m_settings = settings;
    m_settings.color = std::clamp(settings.color, 0.0, 1.0);
    m_settings.decorrelation = std::clamp(settings.decorrelation, 0.0, 1.0);
    m_settings.frequencyHz = std::clamp(settings.frequencyHz, 20.0, sampleRate * MaxModeShareOfRate);
    m_sampleRate = sampleRate;
    m_random = settings.seed != 0 ? settings.seed : 1;
    m_delay = static_cast<uint32_t>(std::max(0.0, settings.startDelaySeconds) * sampleRate);
    m_age = 0;
    m_attackFrames = static_cast<uint32_t>(std::max(0.0, settings.attackSeconds) * sampleRate);
    m_amplitude = 1.0;
    m_decayCoefficient = coefficientFor(settings.decaySeconds, sampleRate);
    m_burst = 1.0;
    m_burstCoefficient = coefficientFor(std::clamp(settings.decaySeconds * BurstShareOfDecay, MinBurstSeconds, MaxBurstSeconds), sampleRate);
    m_chirp = 1.0;
    m_chirpCoefficient = std::exp(-1.0 / (std::max(settings.decaySeconds * BlipChirpShareOfDecay, BlipMinChirpSeconds) * sampleRate));
    m_grainCountdown = 0;
    m_sharedGate = 0.0;
    m_sharedGateTarget = 0.0;
    m_gateCoefficient = 1.0 - std::exp(-1.0 / (FoleyGateSmoothingSeconds * sampleRate));
    m_engineGain = EngineGains.at(static_cast<size_t>(settings.engine));

    if (settings.engine == Engine::Shaker || settings.engine == Engine::Foley) {
        // A band-pass of constant Q lets through noise in proportion to its centre frequency, so
        // without this the noise engines would get louder the higher they are tuned
        m_engineGain *= std::sqrt(NoiseReferenceHz / m_settings.frequencyHz);
    }
    // A Foley gate drawn as u^e has a mean square of 1 / (2e + 1): divided out, Color changes how
    // the rustle sounds rather than how loud it is
    m_gateNormalization = std::sqrt(2.0 * foleyGateExponent(m_settings.color) + 1.0);

    // Constant power, with the centre at unity so that a hit in the middle is as loud as before
    // panning. Both from the cosine, so that a hit in the centre is exactly the same on both sides.
    const double pan = std::clamp(settings.pan, 0.0, 1.0);
    m_gainLeft = std::numbers::sqrt2 * std::cos(pan * std::numbers::pi * 0.5) * settings.level * m_engineGain;
    m_gainRight = std::numbers::sqrt2 * std::cos((1.0 - pan) * std::numbers::pi * 0.5) * settings.level * m_engineGain;

    m_sides.at(0).detune = 1.0 - m_settings.decorrelation * MaxSideDetune;
    m_sides.at(1).detune = 1.0 + m_settings.decorrelation * MaxSideDetune;
    for (auto && side : m_sides) {
        side.phase = 0.0;
        side.gate = 0.0;
        side.gateTarget = 0.0;
        side.bandPass.reset();
    }

    const double color = m_settings.color;
    m_modeCount = 0;
    switch (settings.engine) {
    case Engine::Tick: {
        const std::array<double, 1> ratios { 1.0 };
        const std::array<double, 1> gains { color * TickRingBalance };
        setUpModes(ratios.data(), gains.data(), ratios.size(), 0.0);
        break;
    }
    case Engine::Wood: {
        const std::array<double, 3> gains { 1.0, 0.15 + 0.6 * color, 0.05 + 0.45 * color };
        setUpModes(WoodRatios.data(), gains.data(), WoodRatios.size(), 0.7);
        break;
    }
    case Engine::Metal: {
        std::array<double, MaxModes> ratios {};
        std::array<double, MaxModes> gains {};
        for (size_t k = 0; k < MaxModes; k++) {
            ratios.at(k) = std::lerp(MetalHarmonicRatios.at(k), MetalInharmonicRatios.at(k), color);
            gains.at(k) = 1.0 / std::sqrt(static_cast<double>(k + 1));
        }
        setUpModes(ratios.data(), gains.data(), ratios.size(), 0.5);
        break;
    }
    case Engine::Shaker:
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(m_settings.frequencyHz * side.detune, sampleRate, ShakerQ);
        }
        break;
    case Engine::Foley:
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(m_settings.frequencyHz * side.detune, sampleRate, FoleyQ);
        }
        break;
    case Engine::Blip:
    case Engine::Count:
        break;
    }

    m_active = true;
}

void StereoPercussionHit::setUpModes(const double * ratios, const double * gains, size_t count, double decayExponent)
{
    const double topHz = m_sampleRate * MaxModeShareOfRate;
    for (auto && side : m_sides) {
        size_t used = 0;
        for (size_t k = 0; k < count; k++) {
            const double frequencyHz = m_settings.frequencyHz * ratios[k] * side.detune;
            if (frequencyHz >= topHz) {
                continue;
            }
            // Higher modes die out sooner, as they do in anything struck
            const double t60 = m_settings.decaySeconds / std::pow(ratios[k], decayExponent);
            side.modes.at(used).set(frequencyHz, t60, gains[k], m_sampleRate);
            used++;
        }
        m_modeCount = used;
    }
}

double StereoPercussionHit::noise()
{
    // xorshift32: cheap, and the same hit from the same seed on every render
    m_random ^= m_random << 13;
    m_random ^= m_random >> 17;
    m_random ^= m_random << 5;
    return static_cast<double>(m_random) / 2147483648.0 - 1.0;
}

double StereoPercussionHit::mix(double shared, double own) const
{
    const double d = m_settings.decorrelation;
    // Kept at the same power however the two are mixed
    return (shared * (1.0 - d) + own * d) / std::sqrt((1.0 - d) * (1.0 - d) + d * d);
}

double StereoPercussionHit::sideNoise(double shared)
{
    return mix(shared, noise());
}

double StereoPercussionHit::nextBead()
{
    // An impulse at the power of the white noise it replaces
    const double probability = ShakerBeadRate / m_sampleRate;
    const double chance = std::abs(noise());
    const double sign = noise() >= 0.0 ? 1.0 : -1.0;
    return chance < probability ? sign * std::sqrt(1.0 / (3.0 * probability)) : 0.0;
}

double StereoPercussionHit::renderSide(Side & side, double sharedNoise, double sharedBead, double excitation, double sharedGate)
{
    const double color = m_settings.color;
    switch (m_settings.engine) {
    case Engine::Tick: {
        const double click = sideNoise(sharedNoise) * m_burst;
        return (1.0 - color) * click + side.modes.at(0).process(click + excitation);
    }
    case Engine::Wood:
    case Engine::Metal: {
        const double input = sideNoise(sharedNoise) * m_burst + excitation;
        double sum = 0.0;
        for (size_t k = 0; k < m_modeCount; k++) {
            sum += side.modes.at(k).process(input);
        }
        return sum;
    }
    case Engine::Shaker: {
        const double white = sideNoise(sharedNoise);
        const double bead = mix(sharedBead, nextBead()) * ShakerBeadBalance;
        // Equal power: the noise and the beads are unrelated, so a straight crossfade would dip
        // 3 dB in the middle
        const double angle = color * std::numbers::pi * 0.5;
        return side.bandPass.process(white * std::cos(angle) + bead * std::sin(angle)) * m_amplitude;
    }
    case Engine::Foley: {
        side.gate += (side.gateTarget - side.gate) * m_gateCoefficient;
        const double gate = std::lerp(sharedGate, side.gate, m_settings.decorrelation);
        return side.bandPass.process(sideNoise(sharedNoise)) * gate * m_gateNormalization * m_amplitude;
    }
    case Engine::Blip: {
        const double frequencyHz = m_settings.frequencyHz * side.detune * std::exp2(BlipMaxChirpOctaves * color * m_chirp);
        side.phase += std::min(frequencyHz, m_sampleRate * MaxModeShareOfRate) / m_sampleRate;
        side.phase -= std::floor(side.phase);
        return std::sin(2.0 * std::numbers::pi * side.phase) * m_amplitude;
    }
    case Engine::Count:
        break;
    }
    return 0.0;
}

void StereoPercussionHit::process(double & left, double & right)
{
    if (!m_active) {
        return;
    }
    if (m_delay > 0) {
        m_delay--;
        return;
    }

    if (m_settings.engine == Engine::Foley) {
        if (m_grainCountdown == 0) {
            // Rougher grains are shorter, too
            const double exponent = foleyGateExponent(m_settings.color);
            const double grainSeconds = std::lerp(FoleyLongGrainSeconds, FoleyShortGrainSeconds, m_settings.color) * (1.0 + 0.5 * noise());
            m_grainCountdown = std::max<uint32_t>(1, static_cast<uint32_t>(grainSeconds * m_sampleRate));
            m_sharedGateTarget = std::pow(std::abs(noise()), exponent);
            for (auto && side : m_sides) {
                side.gateTarget = std::pow(std::abs(noise()), exponent);
            }
        }
        m_grainCountdown--;
        m_sharedGate += (m_sharedGateTarget - m_sharedGate) * m_gateCoefficient;
    }

    const double attack = (m_attackFrames > 0 && m_age < m_attackFrames) ? static_cast<double>(m_age + 1) / static_cast<double>(m_attackFrames) : 1.0;
    const double sharedNoise = noise();
    const double sharedBead = m_settings.engine == Engine::Shaker ? nextBead() : 0.0;
    const double excitation = m_age == 0 ? 1.0 : 0.0;
    const double outLeft = renderSide(m_sides.at(0), sharedNoise, sharedBead, excitation, m_sharedGate);
    const double outRight = renderSide(m_sides.at(1), sharedNoise, sharedBead, excitation, m_sharedGate);

    left += outLeft * attack * m_gainLeft;
    right += outRight * attack * m_gainRight;

    m_amplitude *= m_decayCoefficient;
    m_burst *= m_burstCoefficient;
    m_chirp *= m_chirpCoefficient;
    m_age++;

    if (m_amplitude < SilenceLevel && m_age > m_attackFrames) {
        m_active = false;
    }
}

void StereoPercussionHit::reset()
{
    m_active = false;
    m_delay = 0;
    m_amplitude = 0.0;
    for (auto && side : m_sides) {
        side.bandPass.reset();
        for (auto && mode : side.modes) {
            mode.y1 = 0.0;
            mode.y2 = 0.0;
        }
    }
}

bool StereoPercussionHit::isActive() const
{
    return m_active;
}

double StereoPercussionHit::loudness() const
{
    return m_active ? m_amplitude : 0.0;
}

} // namespace noteahead
