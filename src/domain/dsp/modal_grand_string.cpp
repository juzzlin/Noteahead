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

#include "modal_grand_string.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace noteahead {

namespace {

constexpr double Pi = 3.14159265358979323846;

//! C4, where the decay laws are quoted
constexpr double ReferenceHz = 261.63;

// The hammer, the strike point, string mode admittance and the soundboard, fitted jointly to the
// recording's stereo power-averaged attack spectra across all 88 keys
constexpr double HammerHz = 860.0;
constexpr double HammerFcAtC4 = 2154.3;
constexpr double HammerKeyTrack = -0.0591;
constexpr double HammerPoles = 3.658;
constexpr double StrikeBass = 0.1367; //!< Of the string's length, at A0
constexpr double StrikeMid = 0.0934; //!< At F#4
constexpr double StrikeTreble = 0.0500; //!< At C8
//! How shallow the strike point's nulls are: a hammer is wide, and the strings are not quite still
//! where it lands
constexpr double StrikeFill = 0.650;
constexpr double ModeSlopeBass = -0.200;
constexpr double ModeSlopeMid = 0.0927;
constexpr double ModeSlopeTreble = 2.500;
constexpr double RadiationHz = 92.84;
constexpr double RadiationQ = 1.447;
constexpr double RadiationOrder = 3.50;
constexpr double BridgeDipHz = 1543.2;
constexpr double BridgeDipDb = -6.0;
constexpr double BridgeDipQ = 1.071;
constexpr double AirHz = 12000.0;

// The decay, fitted through the partials above to every note's envelope over the 1.8 s it was held,
// and to how much darker each note is after 1.5 s than in its attack
constexpr double SlowDecayAtC4 = 8.87;
constexpr double SlowDecayExponent = 0.482;
constexpr double SlowDecayMin = 2.25;
constexpr double FastDecayAtC4 = 1.50;
constexpr double FastDecayExponent = 0.446;
constexpr double FastDecayMin = 0.10;
//! Where the fast part is half its most, in octaves above C4, how steeply it takes over, and the
//! most it takes: even the top keys keep a slow part of their own
constexpr double FastShareMidpoint = 0.25;
constexpr double FastShareSteepness = 1.65;
constexpr double MaxFastShare = 0.85;
//! How much faster each hertz and harmonic index of an upper partial dies, per second
constexpr double LossPerHz = 4.28e-4;
constexpr double LossPerPartial = 0.085;

//! The velocity the recording was played at, where every law above holds as fitted
constexpr double ReferenceVelocity = 100.0 / 127.0;
//! How the hammer hardens as it is thrown harder: felt stiffens under compression
constexpr double HammerVelocityExponent = 0.85;
//! The soft pedal moves the hammers onto fewer strings and softer felt
constexpr double SoftPedalHammer = 0.7;
constexpr double SoftPedalLevel = 0.78;

constexpr double MaxPartialHz = 18000.0;
//! Partials quieter than this against the strongest are not worth a resonator
constexpr double MinPartialLevel = 1.0e-4;
constexpr double MaxUnisonCents = 4.0;

constexpr double DamperDelaySeconds = 0.008;
constexpr double MinDamperSeconds = 0.04;
constexpr double MaxDamperSeconds = 1.0;
//! A damper's felt takes the upper partials faster
constexpr double DamperHzCorner = 2000.0;

constexpr double ModeSilence = 1.0e-7;
constexpr double Silence = 1.0e-14;
constexpr double EnergyTauSeconds = 0.02;
constexpr int PruneInterval = 512;

void reprojectState(double freq, double sigma, double oldRate, double newRate, double y1, double & y2)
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

struct Anchor
{
    int note;
    double value;
};

// The recording's tuning, in cents from equal temperament with A4 at 0, every third key
constexpr std::array<Anchor, 31> StretchCents { { { 21, -11.0 }, { 22, -10.0 }, { 25, -7.3 }, { 28, -5.5 }, { 31, -4.0 }, { 34, -4.0 }, { 37, -3.8 }, { 40, -3.3 }, { 43, -3.4 }, { 46, -2.6 }, { 49, -2.3 }, { 52, -2.1 }, { 55, -2.0 }, { 58, -1.5 }, { 61, -1.4 }, { 64, -0.5 }, { 67, -0.2 }, { 70, 0.0 }, { 73, 0.0 }, { 76, 0.4 }, { 79, 0.3 }, { 82, 0.9 }, { 85, 2.5 }, { 88, 3.5 }, { 91, 7.6 }, { 94, 14.1 }, { 97, 18.2 }, { 100, 21.1 }, { 103, 25.5 }, { 106, 31.0 }, { 108, 33.8 } } };

// B, measured up to E6 and carried on above it at the rate it rises there
constexpr std::array<Anchor, 31> Inharmonicity { { { 21, 8.9e-5 }, { 22, 8.91e-5 }, { 25, 8.77e-5 }, { 28, 5.78e-5 }, { 31, 5.22e-5 }, { 34, 4.99e-5 }, { 37, 5.2e-5 }, { 40, 6.38e-5 }, { 43, 7.86e-5 }, { 46, 9.24e-5 }, { 49, 1.24e-4 }, { 52, 1.5e-4 }, { 55, 2.18e-4 }, { 58, 2.63e-4 }, { 61, 3.56e-4 }, { 64, 4.4e-4 }, { 67, 5.96e-4 }, { 70, 8.18e-4 }, { 73, 1.03e-3 }, { 76, 1.42e-3 }, { 79, 2.09e-3 }, { 82, 2.73e-3 }, { 85, 3.49e-3 }, { 88, 4.29e-3 }, { 91, 5.3e-3 }, { 94, 6.6e-3 }, { 97, 8.2e-3 }, { 100, 1.0e-2 }, { 103, 1.25e-2 }, { 106, 1.55e-2 }, { 108, 1.8e-2 } } };

// What each key needs, in dB, to peak where the recording has it at velocity 100, at -12 dBFS on
// average: the recording is flat from the bass to C7 and falls by 8 dB over the top octave, where
// the model alone would fall by 9 dB from the bass up. Smoothed over three anchors, so that the
// microphones' key-to-key scatter is not copied
constexpr std::array<Anchor, 30> KeyLevelDb { { { 22, -7.8 }, { 25, -8.5 }, { 28, -9.3 }, { 31, -7.2 }, { 34, -4.8 }, { 37, -6.1 }, { 40, -6.1 }, { 43, -4.4 }, { 46, -3.8 }, { 49, -3.2 }, { 52, -3.2 }, { 55, -1.7 }, { 58, -1.6 }, { 61, -0.1 }, { 64, 0.7 }, { 67, 1.4 }, { 70, 1.6 }, { 73, 1.4 }, { 76, 3.3 }, { 79, 4.0 }, { 82, 4.4 }, { 85, 3.4 }, { 88, 2.8 }, { 91, 2.8 }, { 94, 5.0 }, { 97, 2.8 }, { 100, 0.9 }, { 103, -1.8 }, { 106, -4.5 }, { 108, -4.9 } } };

template<size_t N>
double interpolate(const std::array<Anchor, N> & anchors, int note, bool geometric)
{
    if (note <= anchors.front().note) {
        return anchors.front().value;
    }
    for (size_t i = 1; i < N; i++) {
        if (note <= anchors.at(i).note) {
            const auto & a = anchors.at(i - 1);
            const auto & b = anchors.at(i);
            const double t = static_cast<double>(note - a.note) / static_cast<double>(b.note - a.note);
            return geometric ? a.value * std::pow(b.value / a.value, t) : a.value + (b.value - a.value) * t;
        }
    }
    return anchors.back().value;
}

//! A number in [-1, 1] that is always the same for the same key, partial and string: where the
//! microphones happen to hear each mode, and how a key's strings happen to be tuned
double scatter(int note, int partial, int string)
{
    uint32_t h { (static_cast<uint32_t>(note) * 73856093u) ^ (static_cast<uint32_t>(partial) * 19349663u) ^ (static_cast<uint32_t>(string) * 83492791u) };
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return static_cast<double>(h & 0xffffu) / 32767.5 - 1.0;
}

double strikeHashSigned(uint32_t seed, int salt)
{
    uint32_t h { seed ^ (static_cast<uint32_t>(salt) * 747796405u) };
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return static_cast<double>(h & 0xffffu) / 32767.5 - 1.0;
}

double noteHz(int note)
{
    return 440.0 * std::exp2((note - 69) / 12.0);
}

} // namespace

double ModalGrandString::stretchCents(int note)
{
    return interpolate(StretchCents, note, false);
}

double ModalGrandString::inharmonicity(int note)
{
    return interpolate(Inharmonicity, note, true);
}

int ModalGrandString::stringCount(int note)
{
    if (note < 30) {
        return 1;
    }
    return note < 42 ? 2 : 3;
}

double ModalGrandString::slowDecaySeconds(double frequency)
{
    return std::max(SlowDecayMin, SlowDecayAtC4 * std::pow(frequency / ReferenceHz, -SlowDecayExponent));
}

double ModalGrandString::fastDecaySeconds(double frequency)
{
    // In the bass the fit's fast decay runs past the slow one, where the fast part is nothing anyway
    return std::clamp(FastDecayAtC4 * std::pow(frequency / ReferenceHz, -FastDecayExponent), FastDecayMin, slowDecaySeconds(frequency));
}

double ModalGrandString::fastShare(double frequency)
{
    return MaxFastShare / (1.0 + std::exp(-(std::log2(frequency / ReferenceHz) - FastShareMidpoint) * FastShareSteepness));
}

double ModalGrandString::partialLevel(int note, int partial, double frequency, double hammerHz)
{
    const double span = std::clamp((static_cast<double>(note) - 21.0) / 87.0, 0.0, 1.0);
    const double strike = span < 0.5
      ? StrikeBass + (StrikeMid - StrikeBass) * (span * 2.0)
      : StrikeMid + (StrikeTreble - StrikeMid) * ((span - 0.5) * 2.0);
    const double node = std::sin(static_cast<double>(partial) * Pi * strike);
    const double comb = std::sqrt(node * node + StrikeFill * StrikeFill);

    const double modeSlope = span < 0.5
      ? ModeSlopeBass + (ModeSlopeMid - ModeSlopeBass) * (span * 2.0)
      : ModeSlopeMid + (ModeSlopeTreble - ModeSlopeMid) * ((span - 0.5) * 2.0);
    const double admittance = std::pow(static_cast<double>(partial), -modeSlope);

    const double f0 = noteHz(note);
    const double effectiveHammerHz = HammerFcAtC4 * (hammerHz / HammerHz) * std::pow(f0 / ReferenceHz, HammerKeyTrack);
    const double hRatio = frequency / std::max(50.0, effectiveHammerHz);
    const double hammer = std::pow(1.0 + hRatio * hRatio, -0.5 * HammerPoles);

    const double w = frequency / RadiationHz;
    const double w2 = w * w;
    const double radBase = w2 / std::sqrt((1.0 - w2) * (1.0 - w2) + (w / RadiationQ) * (w / RadiationQ));
    const double radiation = std::pow(radBase, 0.5 * RadiationOrder);

    const double formantDist = std::log2(std::max(20.0, frequency) / BridgeDipHz) * BridgeDipQ;
    const double bridge = std::pow(10.0, (BridgeDipDb * std::exp(-0.5 * formantDist * formantDist)) / 20.0);
    const double air = std::exp(-frequency / AirHz);
    return comb * admittance * hammer * radiation * bridge * air;
}

double ModalGrandString::keyPan(int note, double panSpread)
{
    // As the player hears it. The default, 0.6, puts the treble 8 dB to the right, as the recording has it
    return std::clamp(0.5 + 0.5 * panSpread * std::tanh((note - 60) / 18.0), 0.0, 1.0);
}

void ModalGrandString::setSampleRate(double sampleRate)
{
    if (sampleRate == m_sampleRate || sampleRate <= 0.0) {
        return;
    }
    const double oldRate { m_sampleRate };
    m_sampleRate = sampleRate;
    m_energyAlpha = 1.0 - std::exp(-1.0 / (EnergyTauSeconds * sampleRate));
    m_pitchGlideDecay = std::exp(-64.0 / (0.11 * sampleRate));
    if (oldRate > 0.0) {
        m_attackStep *= oldRate / sampleRate;
        if (m_damperCountdown > 0) {
            m_damperCountdown = std::max(1, static_cast<int>(std::lround(static_cast<double>(m_damperCountdown) * sampleRate / oldRate)));
        }
    }
    for (int i = 0; i < m_modeCount;) {
        const double freq { m_modes.omega.at(i) };
        if (freq >= 0.45 * m_sampleRate) {
            const int last { --m_modeCount };
            m_modes.a1[i] = m_modes.a1[last];
            m_modes.a2[i] = m_modes.a2[last];
            m_modes.y1[i] = m_modes.y1[last];
            m_modes.y2[i] = m_modes.y2[last];
            m_modes.left[i] = m_modes.left[last];
            m_modes.right[i] = m_modes.right[last];
            m_modes.omega[i] = m_modes.omega[last];
            m_modes.sigma[i] = m_modes.sigma[last];
            m_modes.baseSigma[i] = m_modes.baseSigma[last];
            continue;
        }
        const double sigma { m_modes.sigma.at(i) };
        if (oldRate > 0.0) {
            const double glideRatio { m_pitchGlideCents > 0.0 ? std::exp2(m_pitchGlideCents / 1200.0) : 1.0 };
            reprojectState(freq * glideRatio, sigma, oldRate, sampleRate, m_modes.y1.at(i), m_modes.y2.at(i));
        }
        setPole(i, sigma);
        i++;
    }
}

void ModalGrandString::setPole(int mode, double sigma)
{
    const double glideRatio { m_pitchGlideCents > 0.0 ? std::exp2(m_pitchGlideCents / 1200.0) : 1.0 };
    const double omega = 2.0 * Pi * m_modes.omega.at(mode) * glideRatio / m_sampleRate;
    const double r = std::exp(-sigma / m_sampleRate);
    m_modes.sigma.at(mode) = sigma;
    m_modes.a1.at(mode) = 2.0 * r * std::cos(omega);
    m_modes.a2.at(mode) = -r * r;
}

void ModalGrandString::addMode(double frequency, double sigma, double amplitude, double pan, double spread, double phaseOffset)
{
    if (m_modeCount >= MaxModes || frequency >= 0.45 * m_sampleRate) {
        return;
    }
    const int i = m_modeCount++;
    m_modes.omega.at(i) = frequency;
    m_modes.baseSigma.at(i) = sigma;
    setPole(i, sigma);
    // Each mode opens on its own rising zero crossing, as a string set moving by a blow does
    const double glideRatio { m_pitchGlideCents > 0.0 ? std::exp2(m_pitchGlideCents / 1200.0) : 1.0 };
    const double omega = 2.0 * Pi * frequency * glideRatio / m_sampleRate;
    const double r = std::exp(-sigma / m_sampleRate);
    m_modes.y1.at(i) = phaseOffset != 0.0 ? std::sin(phaseOffset) / r : 0.0;
    m_modes.y2.at(i) = std::sin(phaseOffset - omega) / (r * r);
    // Equal power across the microphones, and each mode heard a little more by one than the other
    const double angle = std::clamp(pan, 0.0, 1.0) * 0.5 * Pi;
    m_modes.left.at(i) = amplitude * std::cos(angle) * (1.0 + spread);
    m_modes.right.at(i) = amplitude * std::sin(angle) * (1.0 - spread);
}

void ModalGrandString::strike(uint8_t note, float velocity, const Settings & settings, bool softPedal, uint32_t strikeSeed)
{
    m_note = note;
    m_modeCount = 0;
    m_damped = false;
    m_damperAmount = 0.0;
    m_damperCountdown = 0;
    m_energy = 0.0;

    const double velNorm { std::clamp(static_cast<double>(velocity), 1.0 / 127.0, 1.0) };
    const double v { velNorm / ReferenceVelocity };
    double hammerHz { HammerHz * std::exp2(3.0 * (static_cast<double>(settings.hardness) - 0.5)) * std::pow(v, HammerVelocityExponent) };
    double level { std::pow(v, 2.4 * static_cast<double>(settings.velocitySensitivity)) };
    if (strikeSeed != 0) {
        hammerHz *= std::exp2(0.036 * strikeHashSigned(strikeSeed, 1));
        level *= std::exp2(0.025 * strikeHashSigned(strikeSeed, 2));
    }
    const int n = static_cast<int>(note);
    const int strings = stringCount(n);
    const double cents = stretchCents(n) * static_cast<double>(settings.stretch);
    const double f0 = noteHz(n) * std::exp2(cents / 1200.0);
    double share = fastShare(f0);
    if (softPedal) {
        hammerHz *= SoftPedalHammer;
        level *= SoftPedalLevel;
        if (strings >= 2) {
            share *= 0.48;
        }
    }

    if (n < 60) {
        const double bassWeight { std::clamp((60.0 - static_cast<double>(n)) / 39.0, 0.0, 1.0) };
        m_pitchGlideCents = 14.0 * bassWeight * velNorm * velNorm;
        m_pitchGlideDecay = std::exp(-64.0 / (0.11 * m_sampleRate));
        m_glideCounter = 0;
    } else {
        m_pitchGlideCents = 0.0;
        m_pitchGlideDecay = 0.0;
        m_glideCounter = 0;
    }

    const double b = inharmonicity(n) * 2.0 * static_cast<double>(settings.inharmonicity);
    const double decayScale = std::exp2(2.0 * (static_cast<double>(settings.decay) - 0.5));
    const double lossScale = std::pow(4.0, 1.0 - 2.0 * static_cast<double>(settings.brightness));
    const double slowSigma = 6.91 / (slowDecaySeconds(f0) * decayScale);
    const double fastSigma = 6.91 / (fastDecaySeconds(f0) * decayScale);
    // Squared, so the default is the third of a cent a concert grand's unisons are kept to, which beats
    // too slowly to be heard as anything but life in the tail, and the top of the knob is a bar piano
    const double unisonCents = MaxUnisonCents * static_cast<double>(settings.detune * settings.detune);
    const double det { std::clamp(static_cast<double>(settings.detune), 0.0, 1.0) };
    const double detBlend { det > 0.0 ? std::min(1.0, (det * std::sqrt(det)) / 0.35) : 0.0 };
    std::array<double, MaxStrings> stringWeights { 1.0, 0.0, 0.0 };
    std::array<double, MaxStrings> baseOffsets { 0.0, 0.0, 0.0 };
    if (strings == 2) {
        stringWeights = { 0.56, 0.44, 0.0 };
        const double halfOffset { 0.5 * unisonCents * (0.6 + 0.4 * std::abs(scatter(n, 0, 1))) };
        baseOffsets = { -halfOffset * (stringWeights.at(1) / 0.5), halfOffset * (stringWeights.at(0) / 0.5), 0.0 };
    } else if (strings >= 3) {
        stringWeights = { 0.46, 0.31, 0.23 };
        const double u1 { unisonCents * (0.38 + 0.27 * std::abs(scatter(n, 0, 1))) };
        const double u2 { -unisonCents * (0.72 + 0.28 * std::abs(scatter(n, 0, 2))) };
        baseOffsets = { -(stringWeights.at(1) * u1 + stringWeights.at(2) * u2) / stringWeights.at(0), u1, u2 };
    }

    // Normalise against the reference hammer so softening the hammer or playing softly
    // rolls off upper partials without artificially boosting the fundamental
    const double limit = std::min(MaxPartialHz, 0.45 * m_sampleRate);
    std::array<double, MaxPartials> frequencies {};
    std::array<double, MaxPartials> levels {};
    int partials = 0;
    double strongest = 0.0;
    double refEnergy = 0.0;
    double actualEnergy = 0.0;
    for (int k = 1; k <= MaxPartials; k++) {
        // Stiffness pulls the fundamental sharp too, so the series is divided by its own first term
        const double f = k * f0 * std::sqrt((1.0 + b * k * k) / (1.0 + b));
        if (f >= limit) {
            break;
        }
        frequencies.at(partials) = f;
        const double lvl { partialLevel(n, k, f, hammerHz) };
        const double refLvl { partialLevel(n, k, f, HammerHz) };
        levels.at(partials) = lvl;
        strongest = std::max(strongest, lvl);
        refEnergy += refLvl * refLvl;
        actualEnergy += lvl * lvl;
        partials++;
    }
    if (!partials) {
        m_active = false;
        return;
    }

    const double keyGain { level * std::pow(10.0, interpolate(KeyLevelDb, n, false) / 20.0) };
    const double gain { keyGain / std::sqrt(std::max(1.0e-18, refEnergy)) };
    // Seed initial RMS stereo power so simultaneous chord notes do not look silent during voice stealing
    m_energy = 0.25 * keyGain * keyGain * (actualEnergy / std::max(1.0e-18, refEnergy));
    const double pan = keyPan(n, static_cast<double>(settings.panSpread));
    const double spread = 0.15 * static_cast<double>(settings.panSpread);
    const double span = std::clamp((static_cast<double>(n) - 21.0) / 87.0, 0.0, 1.0);
    const double strike = span < 0.5
      ? StrikeBass + (StrikeMid - StrikeBass) * (span * 2.0)
      : StrikeMid + (StrikeTreble - StrikeMid) * ((span - 0.5) * 2.0);
    for (int i = 0; i < partials; i++) {
        if (levels.at(i) < MinPartialLevel * strongest) {
            continue;
        }
        const int k = i + 1;
        const double f = frequencies.at(i);
        const double polarity = std::sin(static_cast<double>(k) * Pi * strike) >= 0.0 ? 1.0 : -1.0;
        const double amplitude = polarity * levels.at(i) * gain;
        const double loss = lossScale * (LossPerHz * (0.15 * f + 0.85 * std::max(0.0, f - f0)) + LossPerPartial * static_cast<double>(k - 1));
        const double slow = slowSigma + loss;
        const double fast = fastSigma + loss;
        const double phaseOffset { (strikeSeed != 0 && k >= 4) ? 0.08 * strikeHashSigned(strikeSeed, k + 10) : 0.0 };
        if (k <= UnisonPartials) {
            if (strings == 1) {
                addMode(f, slow, amplitude * (1.0 - share), pan, spread * scatter(n, k, 0), phaseOffset);
                if (share > 0.01) {
                    const double polOffset { 0.20 * scatter(n, k, MaxStrings) * (0.3 + 0.7 * det) };
                    addMode(f * std::exp2(polOffset / 1200.0), fast, amplitude * share, pan, spread * scatter(n, k, MaxStrings), phaseOffset);
                }
            } else {
                // Zero-mean per-partial bridge-impedance reactive detune for k >= 2
                std::array<double, MaxStrings> bridgeOffsets {};
                if (k >= 2 && unisonCents > 0.0) {
                    double weightedMean { 0.0 };
                    for (int s = 0; s < strings; s++) {
                        bridgeOffsets.at(s) = 0.45 * unisonCents * scatter(n, k, s + 11);
                        weightedMean += stringWeights.at(s) * bridgeOffsets.at(s);
                    }
                    for (int s = 0; s < strings; s++) {
                        bridgeOffsets.at(s) -= weightedMean;
                    }
                }

                // Weinreich attack-preserving phase dispersion: secondary slow strings decorrelate
                // smoothly with partial index and detune while the prompt/fast mode absorbs the residual
                const double kPhaseBlend { k == 1 ? 0.25 : std::min(1.0, static_cast<double>(k - 1) / 2.0) };
                const double maxPhase { Pi * detBlend * kPhaseBlend };
                double slowRe { 0.0 };
                double slowIm { 0.0 };
                for (int s = 0; s < strings; s++) {
                    const double offset { baseOffsets.at(s) + bridgeOffsets.at(s) };
                    const double relPhase { s == 0 ? 0.0 : maxPhase * scatter(n, k, s + 53) };
                    const double modeSlow { slow * (1.0 + 0.12 * detBlend * scatter(n, k, s + 29)) };
                    const double modeWeight { (1.0 - share) * stringWeights.at(s) };
                    addMode(f * std::exp2(offset / 1200.0), modeSlow, amplitude * modeWeight, pan, spread * scatter(n, k, s), phaseOffset + relPhase);
                    slowRe += modeWeight * std::cos(relPhase);
                    slowIm += modeWeight * std::sin(relPhase);
                }

                const double fastRe { 1.0 - slowRe };
                const double fastIm { -slowIm };
                const double fastWeight { std::hypot(fastRe, fastIm) };
                if (fastWeight > 0.01) {
                    const double fastPhase { std::atan2(fastIm, fastRe) };
                    const double polOffset { 0.20 * scatter(n, k, MaxStrings) * (0.3 + 0.7 * det) };
                    addMode(f * std::exp2(polOffset / 1200.0), fast, amplitude * fastWeight, pan, spread * scatter(n, k, MaxStrings), phaseOffset + fastPhase);
                }
            }
        } else {
            // One mode with the energy-weighted decay, fading smoothly into the incoherent unison tail balance
            const double integral = share * share / (2.0 * fast) + (1.0 - share) * (1.0 - share) / (2.0 * slow) + 2.0 * share * (1.0 - share) / (fast + slow);
            const double tailBalance = (1.0 - share) / std::sqrt(static_cast<double>(strings)) + share;
            const double blend { std::clamp(static_cast<double>(k - UnisonPartials) / 8.0, 0.0, 1.0) };
            const double smoothBalance { (1.0 - blend) * 1.0 + blend * tailBalance };
            addMode(f, 1.0 / (2.0 * integral), amplitude * smoothBalance, pan, spread * scatter(n, k, 0), phaseOffset);
        }
    }

    m_f0 = f0;
    m_strikeRelease = settings.release;
    m_energyAlpha = 1.0 - std::exp(-1.0 / (EnergyTauSeconds * m_sampleRate));
    m_damperSigma = 0.0;
    m_attackPhase = 0.0;
    const double baseContact { 0.0011 * std::clamp(std::pow(ReferenceHz / f0, 0.28), 0.45, 2.4) };
    const double hardnessFactor { std::exp2(-0.65 * (static_cast<double>(settings.hardness) - 0.5)) };
    const double velocityFactor { std::pow(v, -0.25) };
    const double contactSeconds { std::clamp(baseContact * hardnessFactor * velocityFactor, 0.00045, 0.0075) };
    m_attackStep = 1.0 / std::max(1.0, contactSeconds * m_sampleRate);
    m_pruneCounter = 0;
    m_active = m_modeCount > 0;
}

void ModalGrandString::damp()
{
    damp(m_strikeRelease);
}

void ModalGrandString::damp(float release)
{
    setDamper(1.0, release);
}

void ModalGrandString::setDamper(double amount, float release)
{
    if (!m_active || m_note >= LowestUndampedNote) {
        return;
    }
    const double clampedAmount { std::clamp(amount, 0.0, 1.0) };
    if (clampedAmount <= 0.001) {
        if (m_damped || m_damperAmount > 0.0) {
            m_damped = false;
            m_damperCountdown = 0;
            m_damperAmount = 0.0;
            m_damperSigma = 0.0;
            for (int i = 0; i < m_modeCount; i++) {
                setPole(i, m_modes.baseSigma.at(i));
            }
        }
        return;
    }

    // Taper damper authority smoothly across MIDI 84..89 approaching the undamped treble notes
    const double noteTaper { m_note <= 83 ? 1.0 : 1.0 - 0.65 * static_cast<double>(m_note - 83) / 6.0 };
    const double rel { std::clamp(static_cast<double>(release), 0.0, 1.0) };
    const double damperSeconds { MinDamperSeconds * std::pow(MaxDamperSeconds / MinDamperSeconds, rel) * std::pow(ReferenceHz / std::max(20.0, m_f0), 0.3) };
    const double amount3 { clampedAmount * clampedAmount * clampedAmount };
    const double targetSigma { (6.91 / damperSeconds) * noteTaper * amount3 };

    const bool wasDamped { m_damped || m_damperAmount > 0.001 };
    m_damped = true;
    m_damperAmount = clampedAmount;
    m_damperSigma = targetSigma;
    if (!wasDamped) {
        m_damperCountdown = std::max(1, static_cast<int>(DamperDelaySeconds * m_sampleRate));
    } else if (m_damperCountdown == 0) {
        for (int i = 0; i < m_modeCount; i++) {
            setPole(i, m_modes.baseSigma.at(i) + m_damperSigma * (1.0 + m_modes.omega.at(i) / DamperHzCorner));
        }
    }
}

void ModalGrandString::dampGentle(double seconds)
{
    if (!m_active) {
        return;
    }
    const double newSigma { 6.91 / std::max(0.02, seconds) };
    if (!m_damped) {
        m_damped = true;
        m_damperAmount = 1.0;
        m_damperSigma = newSigma;
        m_damperCountdown = std::max(1, static_cast<int>(DamperDelaySeconds * m_sampleRate));
    } else if (newSigma > m_damperSigma) {
        m_damperAmount = 1.0;
        m_damperSigma = newSigma;
        if (m_damperCountdown == 0) {
            for (int i = 0; i < m_modeCount; i++) {
                setPole(i, m_modes.baseSigma.at(i) + m_damperSigma * (1.0 + m_modes.omega.at(i) / DamperHzCorner));
            }
        }
    }
}

void ModalGrandString::process(double & left, double & right)
{
    if (!m_active) {
        return;
    }

    if (m_damperCountdown > 0 && --m_damperCountdown == 0) {
        for (int i = 0; i < m_modeCount; i++) {
            setPole(i, m_modes.baseSigma.at(i) + m_damperSigma * (1.0 + m_modes.omega.at(i) / DamperHzCorner));
        }
    }

    if (m_pitchGlideCents > 0.0 && ++m_glideCounter >= 64) {
        m_glideCounter = 0;
        m_pitchGlideCents *= m_pitchGlideDecay;
        if (m_pitchGlideCents <= 0.05) {
            m_pitchGlideCents = 0.0;
        }
        const double glideRatio { m_pitchGlideCents > 0.0 ? std::exp2(m_pitchGlideCents / 1200.0) : 1.0 };
        for (int i = 0; i < m_modeCount; i++) {
            const double r { std::exp(-m_modes.sigma.at(i) / m_sampleRate) };
            const double omega { 2.0 * Pi * m_modes.omega.at(i) * glideRatio / m_sampleRate };
            m_modes.a1[i] = 2.0 * r * std::cos(omega);
        }
    }

    double l = 0.0;
    double r = 0.0;
    auto & m = m_modes;
    for (int i = 0; i < m_modeCount; i++) {
        const double y = m.a1[i] * m.y1[i] + m.a2[i] * m.y2[i];
        m.y2[i] = m.y1[i];
        m.y1[i] = y;
        l += m.left[i] * y;
        r += m.right[i] * y;
    }

    if (m_attackPhase < 1.0) {
        const double ramp = 0.5 - 0.5 * std::cos(Pi * m_attackPhase);
        l *= ramp;
        r *= ramp;
        m_attackPhase += m_attackStep;
    }

    left += l;
    right += r;
    m_energy += m_energyAlpha * (0.5 * (l * l + r * r) - m_energy);

    if (++m_pruneCounter >= PruneInterval) {
        m_pruneCounter = 0;
        // A mode that has died is swapped out for the last one, so the loop only ever runs the live
        for (int i = 0; i < m_modeCount;) {
            const double size = std::max(std::abs(m.y1[i]), std::abs(m.y2[i])) * std::max(std::abs(m.left[i]), std::abs(m.right[i]));
            if (size < ModeSilence) {
                const int last = --m_modeCount;
                m.a1[i] = m.a1[last];
                m.a2[i] = m.a2[last];
                m.y1[i] = m.y1[last];
                m.y2[i] = m.y2[last];
                m.left[i] = m.left[last];
                m.right[i] = m.right[last];
                m.omega[i] = m.omega[last];
                m.sigma[i] = m.sigma[last];
                m.baseSigma[i] = m.baseSigma[last];
            } else {
                i++;
            }
        }
        m_active = m_modeCount > 0 && (m_energy > Silence || m_attackPhase < 1.0);
    }
}

bool ModalGrandString::isActive() const
{
    return m_active;
}

bool ModalGrandString::isDamped() const
{
    return m_damped;
}

uint8_t ModalGrandString::note() const
{
    return m_note;
}

double ModalGrandString::energy() const
{
    return m_energy;
}

int ModalGrandString::modeCount() const
{
    return m_modeCount;
}

void ModalGrandString::reset()
{
    m_modeCount = 0;
    m_active = false;
    m_damped = false;
    m_damperAmount = 0.0;
    m_damperCountdown = 0;
    m_pitchGlideCents = 0.0;
    m_glideCounter = 0;
    m_energy = 0.0;
    m_attackPhase = 1.0;
}

} // namespace noteahead
