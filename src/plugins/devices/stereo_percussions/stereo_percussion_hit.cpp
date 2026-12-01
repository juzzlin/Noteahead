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

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

using Engine = StereoPercussionHit::Engine;
using EngineSpec = StereoPercussionHit::EngineSpec;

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

constexpr std::array<double, 3> RimRatios { 1.0, 1.78, 3.15 };
constexpr double RimNoiseRatio { 2.2 };
constexpr double RimNoiseQ { 1.1 };

constexpr std::array<double, 5> TambourineRatios { 1.0, 1.37, 1.71, 2.18, 2.74 };
constexpr std::array<double, 5> TambourineGains { 0.7, 1.0, 0.9, 0.75, 0.6 };
constexpr double TambourineNoiseRatio { 1.5 };
constexpr double TambourineNoiseQ { 1.0 };
constexpr double TambourineMinBeadRate { 220.0 };
constexpr double TambourineMaxBeadRate { 900.0 };

//! Circular membrane Bessel zeros relative to f01
constexpr std::array<double, 3> MembraneUpperRatios { 1.594, 2.136, 2.296 };
constexpr double MembraneSlapRatio { 2.5 };
constexpr double MembraneSlapQ { 1.0 };

constexpr double FmModMinRatio { 1.41421356 };
constexpr double FmModMaxRatio { 3.7320508 };

constexpr std::array<double, 2> ScrapeRatios { 1.0, 2.34 };
constexpr double ScrapeNoiseRatio { 1.4 };
constexpr double ScrapeNoiseQ { 1.4 };
constexpr double ScrapeMinRidgeRate { 55.0 };
constexpr double ScrapeMaxRidgeRate { 280.0 };

//! Shaker onset swell and micro-granular shell-resonance constants
constexpr double ShakerRiseShareOfDecay { 0.22 };
constexpr double ShakerMinRiseSeconds { 0.004 };
constexpr double ShakerMaxRiseSeconds { 0.028 };
constexpr double ShakerFineBeadRate { 1600.0 };
constexpr double ShakerCoarseBeadRate { 420.0 };
constexpr double ShakerFineBeadTauSeconds { 0.0008 };
constexpr double ShakerCoarseBeadTauSeconds { 0.0015 };
constexpr double ShakerBeadSmoothSeconds { 0.0005 };
constexpr double ShakerBeadMax { 2.4 };
constexpr double ShakerMaxBeadDepth { 0.72 };
constexpr double ShakerHighPassRatio { 0.55 };
constexpr double ShakerMinQ { 1.8 };
constexpr double ShakerQRange { 0.8 };
constexpr double ShakerRefQ { 2.2 };
constexpr double ShakerUpperRatio { 1.62 };
constexpr double ShakerUpperQ { 1.6 };
constexpr double ShakerUpperWeight { 0.65 };
constexpr double ShakerHighFreqCompHz { 14000.0 };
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

//! The pitch the noise engines are calibrated at, and the default Tune
constexpr double NoiseReferenceHz = 2000.0;

constexpr std::array<EngineSpec, static_cast<size_t>(Engine::Count)> Specs { {
  { Engine::Tick, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Tick"), QT_TRANSLATE_NOOP("StereoPercussions", "Tick: click to ring."), 0.647 },
  { Engine::Shaker, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Shaker"), QT_TRANSLATE_NOOP("StereoPercussions", "Shaker: silky fine sand to textured maraca beads."), 0.870 },
  { Engine::Wood, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Wood"), QT_TRANSLATE_NOOP("StereoPercussions", "Wood: claves to hollow wood block."), 0.1158 },
  { Engine::Metal, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Metal"), QT_TRANSLATE_NOOP("StereoPercussions", "Metal: harmonic ring to inharmonic bell."), 0.0698 },
  { Engine::Blip, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Blip"), QT_TRANSLATE_NOOP("StereoPercussions", "Blip: how far the pitch falls at onset."), 0.4357 },
  { Engine::Foley, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Foley"), QT_TRANSLATE_NOOP("StereoPercussions", "Foley: smooth rustle to sparse crackle."), 1.115 },
  { Engine::Rim, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Rim"), QT_TRANSLATE_NOOP("StereoPercussions", "Rim: dry wooden sidestick to snappy rim crack."), 0.518 },
  { Engine::Clap, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Clap"), QT_TRANSLATE_NOOP("StereoPercussions", "Clap: crisp finger snap to loose multi-tap micro-clap."), 1.163 },
  { Engine::Tambourine, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Tambourine"), QT_TRANSLATE_NOOP("StereoPercussions", "Tambourine: dry cabasa tap to shimmering metallic jingles."), 0.285 },
  { Engine::Membrane, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Membrane"), QT_TRANSLATE_NOOP("StereoPercussions", "Membrane: warm open hand tone to tight pitched slap."), 0.426 },
  { Engine::Fm, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "FM"), QT_TRANSLATE_NOOP("StereoPercussions", "FM: rubbery woody knock to glassy inharmonic clang."), 0.456 },
  { Engine::Scrape, QT_TRANSLATE_NOOP("noteahead::StereoPercussionsDialogModel", "Scrape"), QT_TRANSLATE_NOOP("StereoPercussions", "Scrape: slow coarse guiro ribs to fast fine brush scrape."), 0.508 },
} };

constexpr bool engineOrderValid()
{
    for (size_t i { 0 }; i < Specs.size(); i++) {
        if (Specs[i].engine != static_cast<Engine>(i)) {
            return false;
        }
    }
    return true;
}

static_assert(engineOrderValid(), "Specs must stay aligned with StereoPercussionHit::Engine");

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

const std::array<EngineSpec, static_cast<size_t>(Engine::Count)> & StereoPercussionHit::engineSpecs()
{
    return Specs;
}

const EngineSpec & StereoPercussionHit::engineSpec(Engine engine)
{
    const size_t maxIndex { Specs.size() - 1 };
    const size_t index { std::clamp(static_cast<size_t>(engine), size_t { 0 }, maxIndex) };
    return Specs.at(index);
}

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
    const double topHz { sampleRate * MaxModeShareOfRate };
    const double maxPitchHz { topHz / (1.0 + MaxSideDetune) };

    m_settings = settings;
    m_settings.color = std::clamp(settings.color, 0.0, 1.0);
    m_settings.decorrelation = std::clamp(settings.decorrelation, 0.0, 1.0);
    m_settings.frequencyHz = std::clamp(settings.frequencyHz, 20.0, maxPitchHz);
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
    const double chirpTau { settings.engine == Engine::Membrane
                              ? std::clamp(settings.decaySeconds * 0.14, 0.004, 0.022)
                              : std::max(settings.decaySeconds * BlipChirpShareOfDecay, BlipMinChirpSeconds) };
    m_chirpCoefficient = std::exp(-1.0 / (chirpTau * sampleRate));
    m_modEnv = 1.0;
    m_modEnvCoefficient = coefficientFor(std::max(settings.decaySeconds * 0.35, 0.004), sampleRate);
    m_grainCountdown = 0;
    m_sharedGate = 0.0;
    m_sharedGateTarget = 0.0;
    m_gateCoefficient = 1.0 - std::exp(-1.0 / (FoleyGateSmoothingSeconds * sampleRate));
    m_clapTapCount = 0;
    m_clapNextTap = 0;
    m_clapBurst = 0.0;
    m_clapBurstCoefficient = m_burstCoefficient;
    m_clapTail = 0.0;
    m_clapTapFrames.fill(0);
    m_ridgeCountdown = 0;
    m_shakerRiseFrames = 0;
    m_shakerBeadProbability = 0.0;
    m_shakerBeadDecay = 0.0;
    m_shakerBeadSmoothCoeff = 0.0;
    m_shakerBeadInvMean = 1.0;
    m_shakerBeadDepth = 0.0;
    m_shakerSharedBeadRaw = 0.0;
    m_shakerSharedBeadSmooth = 0.0;
    m_shakerHasUpperBand = false;
    m_noiseCompensation = 1.0;
    m_engineGain = engineSpec(settings.engine).gain;

    if (settings.engine == Engine::Foley) {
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
        side.modPhase = 0.0;
        side.gate = 0.0;
        side.gateTarget = 0.0;
        side.grainCountdown = 0;
        side.shakerBeadRaw = 0.0;
        side.shakerBeadSmooth = 0.0;
        side.bandPass.reset();
        side.shakerHighPass.reset();
        side.shakerUpperBandPass.reset();
        for (auto && mode : side.modes) {
            mode = {};
        }
    }

    const double color = m_settings.color;
    m_modeCount = 0;
    switch (settings.engine) {
    case Engine::Tick: {
        const std::array<double, 1> ratios { 1.0 };
        const std::array<double, 1> gains { color * TickRingBalance };
        setUpModes(ratios.data(), gains.data(), ratios.size(), 0.0, m_settings.decaySeconds);
        break;
    }
    case Engine::Wood: {
        const std::array<double, 3> gains { 1.0, 0.15 + 0.6 * color, 0.05 + 0.45 * color };
        setUpModes(WoodRatios.data(), gains.data(), WoodRatios.size(), 0.7, m_settings.decaySeconds);
        break;
    }
    case Engine::Metal: {
        std::array<double, MaxModes> ratios {};
        std::array<double, MaxModes> gains {};
        for (size_t k = 0; k < MaxModes; k++) {
            ratios.at(k) = std::lerp(MetalHarmonicRatios.at(k), MetalInharmonicRatios.at(k), color);
            gains.at(k) = 1.0 / std::sqrt(static_cast<double>(k + 1));
        }
        setUpModes(ratios.data(), gains.data(), ratios.size(), 0.5, m_settings.decaySeconds);
        break;
    }
    case Engine::Shaker:
        startShaker();
        break;
    case Engine::Foley:
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(m_settings.frequencyHz * side.detune, sampleRate, FoleyQ);
        }
        break;
    case Engine::Rim: {
        const std::array<double, 3> gains { 1.0, 0.25 + 0.55 * color, 0.05 + 0.40 * color };
        setUpModes(RimRatios.data(), gains.data(), RimRatios.size(), 0.9, m_settings.decaySeconds);
        const double rimNoiseHz { std::min(m_settings.frequencyHz * RimNoiseRatio, maxPitchHz) };
        m_noiseCompensation = std::sqrt(NoiseReferenceHz / rimNoiseHz);
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(rimNoiseHz * side.detune, sampleRate, RimNoiseQ);
        }
        break;
    }
    case Engine::Clap:
        startClap();
        break;
    case Engine::Tambourine: {
        const double modeDecay { m_settings.decaySeconds * std::lerp(0.30, 1.0, color) };
        setUpModes(TambourineRatios.data(), TambourineGains.data(), TambourineRatios.size(), 0.45, modeDecay);
        const double airHz { std::min(m_settings.frequencyHz * TambourineNoiseRatio, maxPitchHz) };
        m_noiseCompensation = std::sqrt(NoiseReferenceHz / airHz);
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(airHz * side.detune, sampleRate, TambourineNoiseQ);
        }
        break;
    }
    case Engine::Membrane: {
        const std::array<double, 3> gains { 0.15 + 0.55 * color, 0.08 + 0.42 * color, 0.05 + 0.35 * color };
        setUpModes(MembraneUpperRatios.data(), gains.data(), MembraneUpperRatios.size(), 1.2, m_settings.decaySeconds);
        const double slapHz { std::min(m_settings.frequencyHz * MembraneSlapRatio, maxPitchHz) };
        m_noiseCompensation = std::sqrt(NoiseReferenceHz / slapHz);
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(slapHz * side.detune, sampleRate, MembraneSlapQ);
        }
        break;
    }
    case Engine::Scrape: {
        const std::array<double, 2> gains { 1.0, 0.35 + 0.50 * color };
        const double bodyDecay { std::clamp(m_settings.decaySeconds * 0.22, 0.008, 0.045) };
        setUpModes(ScrapeRatios.data(), gains.data(), ScrapeRatios.size(), 0.6, bodyDecay);
        const double scrapeHz { std::min(m_settings.frequencyHz * ScrapeNoiseRatio, maxPitchHz) };
        m_noiseCompensation = std::sqrt(NoiseReferenceHz / scrapeHz);
        for (auto && side : m_sides) {
            side.bandPass.calculateBandPass(scrapeHz * side.detune, sampleRate, ScrapeNoiseQ);
        }
        break;
    }
    case Engine::Blip:
    case Engine::Fm:
    case Engine::Count:
        break;
    }

    m_active = true;
}

void StereoPercussionHit::startClap()
{
    const double color { m_settings.color };
    if (color > 0.05) {
        m_clapTapCount = m_clapTapFrames.size();
        const double baseSpacing { std::min(0.011, m_settings.decaySeconds * 0.14) * color };
        m_clapBurstCoefficient = coefficientFor(std::clamp(baseSpacing * 0.9, 0.002, 0.012), m_sampleRate);
        double tapSeconds { 0.0 };
        for (size_t tap { 1 }; tap < m_clapTapCount; tap++) {
            const double jitter { 1.0 + 0.15 * noise() };
            tapSeconds += baseSpacing * jitter;
            m_clapTapFrames.at(tap) = std::max<uint32_t>(
              m_clapTapFrames.at(tap - 1) + 1,
              static_cast<uint32_t>(tapSeconds * m_sampleRate));
        }
    } else {
        m_clapTapCount = 1;
        m_clapBurstCoefficient = coefficientFor(0.004, m_sampleRate);
    }

    const double q { std::lerp(3.2, 1.35, color) };
    m_noiseCompensation = std::sqrt((NoiseReferenceHz / m_settings.frequencyHz) * (q / 2.0));
    for (auto && side : m_sides) {
        side.bandPass.calculateBandPass(m_settings.frequencyHz * side.detune, m_sampleRate, q);
    }

    const std::array<double, 1> ratios { 1.0 };
    const std::array<double, 1> gains { (1.0 - color) * 0.35 };
    setUpModes(ratios.data(), gains.data(), ratios.size(), 0.0, std::min(m_settings.decaySeconds * 0.35, 0.025));
}

void StereoPercussionHit::startShaker()
{
    const double color { m_settings.color };
    const double riseSeconds { std::clamp(m_settings.decaySeconds * ShakerRiseShareOfDecay, ShakerMinRiseSeconds, ShakerMaxRiseSeconds) };
    m_shakerRiseFrames = std::max<uint32_t>(1, static_cast<uint32_t>(riseSeconds * m_sampleRate));

    const double beadRate { std::lerp(ShakerFineBeadRate, ShakerCoarseBeadRate, color) };
    m_shakerBeadProbability = beadRate / m_sampleRate;
    const double beadTau { std::lerp(ShakerFineBeadTauSeconds, ShakerCoarseBeadTauSeconds, color) };
    m_shakerBeadDecay = std::exp(-1.0 / (beadTau * m_sampleRate));
    m_shakerBeadSmoothCoeff = 1.0 - std::exp(-1.0 / (ShakerBeadSmoothSeconds * m_sampleRate));
    const double beadMean { 0.75 * m_shakerBeadProbability / std::max(1.0 - m_shakerBeadDecay, 1.0e-9) };
    m_shakerBeadInvMean = 1.0 / std::max(beadMean, 1.0e-9);
    m_shakerBeadDepth = ShakerMaxBeadDepth * std::pow(color, 1.1);
    m_shakerSharedBeadRaw = beadMean;
    m_shakerSharedBeadSmooth = beadMean;

    const double qPrimary { ShakerMinQ + ShakerQRange * color };
    const double topHz { m_sampleRate * MaxModeShareOfRate };
    m_shakerHasUpperBand = (m_settings.frequencyHz * ShakerUpperRatio * (1.0 + MaxSideDetune)) < topHz;

    const double bwComp { std::sqrt((NoiseReferenceHz / m_settings.frequencyHz) * (1.0 + m_settings.frequencyHz / ShakerHighFreqCompHz)) };
    const double qComp { std::sqrt(qPrimary / ShakerRefQ) };
    const double upperComp { m_shakerHasUpperBand ? 1.0 / std::sqrt(1.0 + ShakerUpperWeight * ShakerUpperWeight * ShakerUpperRatio) : 1.0 };
    const double beadComp { 1.0 / (1.0 + 0.30 * m_shakerBeadDepth) };
    m_noiseCompensation = bwComp * qComp * upperComp * beadComp;

    for (auto && side : m_sides) {
        side.shakerBeadRaw = beadMean;
        side.shakerBeadSmooth = beadMean;
        side.shakerHighPass.calculateLowCut(std::max(20.0, m_settings.frequencyHz * ShakerHighPassRatio * side.detune), m_sampleRate, 1.0 / std::numbers::sqrt2);
        side.bandPass.calculateBandPass(m_settings.frequencyHz * side.detune, m_sampleRate, qPrimary);
        if (m_shakerHasUpperBand) {
            side.shakerUpperBandPass.calculateBandPass(m_settings.frequencyHz * ShakerUpperRatio * side.detune, m_sampleRate, ShakerUpperQ);
        }
    }
}

void StereoPercussionHit::setUpModes(const double * ratios, const double * gains, size_t count, double decayExponent, double baseDecaySeconds)
{
    const double topHz = m_sampleRate * MaxModeShareOfRate;
    const double safeBaseDecay { std::max(baseDecaySeconds, 1.0e-4) };
    for (auto && side : m_sides) {
        size_t used = 0;
        for (size_t k = 0; k < count; k++) {
            // Gate both detuned sides identically against Nyquist so left and right never diverge
            if (m_settings.frequencyHz * ratios[k] * (1.0 + MaxSideDetune) >= topHz) {
                continue;
            }
            const double frequencyHz = m_settings.frequencyHz * ratios[k] * side.detune;
            // Higher modes die out sooner, as they do in anything struck
            const double t60 = safeBaseDecay / std::pow(ratios[k], decayExponent);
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

double StereoPercussionHit::nextBead(double rateHz)
{
    // An impulse at the power of the white noise it replaces
    const double probability = rateHz / m_sampleRate;
    const double chance = std::abs(noise());
    const double sign = noise() >= 0.0 ? 1.0 : -1.0;
    return chance < probability ? sign * std::sqrt(1.0 / (3.0 * probability)) : 0.0;
}

void StereoPercussionHit::updateFoleyGrains()
{
    const double exponent { foleyGateExponent(m_settings.color) };
    const double baseGrainSeconds { std::lerp(FoleyLongGrainSeconds, FoleyShortGrainSeconds, m_settings.color) };
    if (m_grainCountdown == 0) {
        // Rougher grains are shorter, too
        const double grainSeconds { baseGrainSeconds * (1.0 + 0.5 * noise()) };
        m_grainCountdown = std::max<uint32_t>(1, static_cast<uint32_t>(grainSeconds * m_sampleRate));
        m_sharedGateTarget = std::pow(std::abs(noise()), exponent);
    }
    m_grainCountdown--;
    m_sharedGate += (m_sharedGateTarget - m_sharedGate) * m_gateCoefficient;

    for (auto && side : m_sides) {
        if (side.grainCountdown == 0) {
            const double grainSeconds { baseGrainSeconds * (1.0 + 0.5 * noise()) };
            side.grainCountdown = std::max<uint32_t>(1, static_cast<uint32_t>(grainSeconds * m_sampleRate));
            side.gateTarget = std::pow(std::abs(noise()), exponent);
        }
        side.grainCountdown--;
        side.gate += (side.gateTarget - side.gate) * m_gateCoefficient;
    }
}

void StereoPercussionHit::updateClapTaps()
{
    if (m_clapNextTap < m_clapTapCount && m_age == m_clapTapFrames.at(m_clapNextTap)) {
        m_clapBurst = 1.0;
        if (m_clapNextTap == m_clapTapCount - 1) {
            m_clapTail = 1.0;
        }
        m_clapNextTap++;
    }
}

void StereoPercussionHit::updateShakerBeads()
{
    const auto stepBead = [this](double & raw, double & smooth) {
        raw *= m_shakerBeadDecay;
        if (std::abs(noise()) < m_shakerBeadProbability) {
            raw += 0.5 + 0.5 * std::abs(noise());
        }
        smooth += (raw - smooth) * m_shakerBeadSmoothCoeff;
    };
    stepBead(m_shakerSharedBeadRaw, m_shakerSharedBeadSmooth);
    for (auto && side : m_sides) {
        stepBead(side.shakerBeadRaw, side.shakerBeadSmooth);
    }
}

double StereoPercussionHit::renderShaker(Side & side, const FrameInput & frame)
{
    const double ownBead { std::min(side.shakerBeadSmooth * m_shakerBeadInvMean, ShakerBeadMax) };
    const double beadEnv { std::lerp(frame.sharedShakerBead, ownBead, m_settings.decorrelation) };
    const double modulation { (1.0 - m_shakerBeadDepth) + m_shakerBeadDepth * beadEnv };
    const double highPassed { side.shakerHighPass.process(sideNoise(frame.sharedNoise) * modulation) };
    double sum { side.bandPass.process(highPassed) };
    if (m_shakerHasUpperBand) {
        sum += side.shakerUpperBandPass.process(highPassed) * ShakerUpperWeight;
    }
    const double swell { m_shakerRiseFrames > 0 && m_age < m_shakerRiseFrames
                           ? 0.5 - 0.5 * std::cos(std::numbers::pi * static_cast<double>(m_age + 1) / static_cast<double>(m_shakerRiseFrames))
                           : 1.0 };
    return sum * m_noiseCompensation * m_amplitude * swell;
}

double StereoPercussionHit::renderRim(Side & side, const FrameInput & frame)
{
    const double color { m_settings.color };
    const double click { side.bandPass.process(sideNoise(frame.sharedNoise)) * m_burst * m_noiseCompensation };
    const double input { frame.excitation + click * (0.45 + 0.55 * color) };
    double sum { 0.0 };
    for (size_t k { 0 }; k < m_modeCount; k++) {
        sum += side.modes.at(k).process(input);
    }
    const double norm { 1.0 / std::sqrt(static_cast<double>(std::max<size_t>(1, m_modeCount))) };
    const double body { sum * norm };
    constexpr double preGain { 0.35 };
    const double drive { 0.8 + 1.6 * color };
    const double driven { std::tanh(body * preGain * drive) / (preGain * drive) };
    return (driven + click * (0.18 + 0.28 * color)) / (1.0 + 0.15 * color);
}

double StereoPercussionHit::renderClap(Side & side, const FrameInput & frame)
{
    const double color { m_settings.color };
    const double sideNoiseSample { sideNoise(frame.sharedNoise) };
    const double envelope { m_clapBurst * (0.50 + 0.50 * color) + m_clapTail * (0.35 + 0.55 * color) };
    const double filtered { side.bandPass.process(sideNoiseSample) * m_noiseCompensation * envelope };
    const double snapInput { frame.excitation + sideNoiseSample * m_burst * 0.25 };
    const double snap { m_modeCount > 0 ? side.modes.at(0).process(snapInput) : 0.0 };
    return filtered + snap;
}

double StereoPercussionHit::renderTambourine(Side & side, const FrameInput & frame)
{
    const double color { m_settings.color };
    const double beadRate { std::lerp(TambourineMinBeadRate, TambourineMaxBeadRate, color) };
    // Compensate constant-T60 resonator bandwidth (Q ~ f) so rattle stays balanced across Tune
    const double rattle { mix(frame.sharedBead, nextBead(beadRate)) * m_noiseCompensation * m_amplitude * m_amplitude * (0.06 + 0.16 * color) };
    const double sideNoiseSample { sideNoise(frame.sharedNoise) };
    const double input { frame.excitation + sideNoiseSample * m_burst * 0.35 + rattle };
    double sum { 0.0 };
    for (size_t k { 0 }; k < m_modeCount; k++) {
        sum += side.modes.at(k).process(input);
    }
    const double norm { 1.0 / std::sqrt(static_cast<double>(std::max<size_t>(1, m_modeCount))) };
    const double air { side.bandPass.process(sideNoiseSample) * m_noiseCompensation * m_amplitude * (0.35 + 0.35 * color) };
    return (sum * norm + air) / (1.0 + 0.25 * color);
}

double StereoPercussionHit::renderMembrane(Side & side, const FrameInput & frame)
{
    const double color { m_settings.color };
    const double topHz { m_sampleRate * MaxModeShareOfRate };
    const double chirpOctaves { std::lerp(0.25, 0.85, color) };
    const double fundHz { std::min(m_settings.frequencyHz * side.detune * std::exp2(chirpOctaves * m_chirp), topHz) };
    side.phase += fundHz / m_sampleRate;
    side.phase -= std::floor(side.phase);
    const double fundamental { std::sin(2.0 * std::numbers::pi * side.phase) * m_amplitude };

    const double slap { side.bandPass.process(sideNoise(frame.sharedNoise)) * m_burst * m_noiseCompensation };
    const double upperInput { frame.excitation + slap * 0.5 };
    double upperSum { 0.0 };
    for (size_t k { 0 }; k < m_modeCount; k++) {
        upperSum += side.modes.at(k).process(upperInput);
    }
    const double norm { m_modeCount > 0 ? 1.0 / std::sqrt(static_cast<double>(m_modeCount)) : 1.0 };
    const double body { fundamental + upperSum * norm * 0.45 };
    return (body + slap * (0.12 + 0.35 * color)) / (1.0 + 0.25 * color);
}

double StereoPercussionHit::renderFm(Side & side) const
{
    const double color { m_settings.color };
    const double topHz { m_sampleRate * MaxModeShareOfRate };
    const double ratio { std::lerp(FmModMinRatio, FmModMaxRatio, color) };
    const double nyquistScale { std::clamp(1.0 - (m_settings.frequencyHz - 4000.0) / (m_sampleRate * 0.35), 0.25, 1.0) };
    const double modIndex { std::lerp(1.2, 5.5, color) * nyquistScale * m_modEnv };
    const double carrierHz { std::min(m_settings.frequencyHz * side.detune * std::exp2(0.4 * color * m_chirp), topHz) };
    const double modHz { std::min(m_settings.frequencyHz * ratio, topHz) };
    side.phase += carrierHz / m_sampleRate;
    side.phase -= std::floor(side.phase);
    side.modPhase += modHz / m_sampleRate;
    side.modPhase -= std::floor(side.modPhase);
    return std::sin(2.0 * std::numbers::pi * side.phase + modIndex * std::sin(2.0 * std::numbers::pi * side.modPhase)) * m_amplitude;
}

double StereoPercussionHit::renderScrape(Side & side, const FrameInput & frame)
{
    const double color { m_settings.color };
    const double sideNoiseSample { sideNoise(frame.sharedNoise) };
    const double input { frame.sharedRidge + sideNoiseSample * 0.12 * m_amplitude };
    double sum { 0.0 };
    for (size_t k { 0 }; k < m_modeCount; k++) {
        sum += side.modes.at(k).process(input);
    }
    const double norm { 1.0 / std::sqrt(static_cast<double>(std::max<size_t>(1, m_modeCount))) };
    const double friction { side.bandPass.process(sideNoiseSample) * m_noiseCompensation * m_amplitude * (0.18 + 0.32 * color) };
    return (sum * norm + friction) / (1.0 + 0.25 * color);
}

double StereoPercussionHit::renderSide(Side & side, const FrameInput & frame)
{
    const double color = m_settings.color;
    switch (m_settings.engine) {
    case Engine::Tick: {
        const double click = sideNoise(frame.sharedNoise) * m_burst;
        const double ring { m_modeCount > 0 ? side.modes.at(0).process(click + frame.excitation) : 0.0 };
        return (1.0 - color) * click + ring;
    }
    case Engine::Wood:
    case Engine::Metal: {
        const double input = sideNoise(frame.sharedNoise) * m_burst + frame.excitation;
        double sum = 0.0;
        for (size_t k = 0; k < m_modeCount; k++) {
            sum += side.modes.at(k).process(input);
        }
        return sum;
    }
    case Engine::Shaker:
        return renderShaker(side, frame);
    case Engine::Foley: {
        const double gate = std::lerp(frame.sharedGate, side.gate, m_settings.decorrelation);
        return side.bandPass.process(sideNoise(frame.sharedNoise)) * gate * m_gateNormalization * m_amplitude;
    }
    case Engine::Blip: {
        const double frequencyHz = m_settings.frequencyHz * side.detune * std::exp2(BlipMaxChirpOctaves * color * m_chirp);
        side.phase += std::min(frequencyHz, m_sampleRate * MaxModeShareOfRate) / m_sampleRate;
        side.phase -= std::floor(side.phase);
        return std::sin(2.0 * std::numbers::pi * side.phase) * m_amplitude;
    }
    case Engine::Rim:
        return renderRim(side, frame);
    case Engine::Clap:
        return renderClap(side, frame);
    case Engine::Tambourine:
        return renderTambourine(side, frame);
    case Engine::Membrane:
        return renderMembrane(side, frame);
    case Engine::Fm:
        return renderFm(side);
    case Engine::Scrape:
        return renderScrape(side, frame);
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
        updateFoleyGrains();
    } else if (m_settings.engine == Engine::Clap) {
        updateClapTaps();
    } else if (m_settings.engine == Engine::Shaker) {
        updateShakerBeads();
    }

    double sharedRidge { 0.0 };
    if (m_settings.engine == Engine::Scrape) {
        if (m_ridgeCountdown == 0) {
            const double ridgeRateHz { std::lerp(ScrapeMinRidgeRate, ScrapeMaxRidgeRate, m_settings.color) };
            const double jitter { 1.0 + 0.2 * noise() };
            m_ridgeCountdown = std::max<uint32_t>(1, static_cast<uint32_t>(m_sampleRate * jitter / ridgeRateHz));
            sharedRidge = (0.75 + 0.25 * std::abs(noise())) * m_amplitude;
        }
        m_ridgeCountdown--;
    }

    double sharedBead { 0.0 };
    if (m_settings.engine == Engine::Tambourine) {
        sharedBead = nextBead(std::lerp(TambourineMinBeadRate, TambourineMaxBeadRate, m_settings.color));
    }

    const double sharedShakerBead { m_settings.engine == Engine::Shaker
                                      ? std::min(m_shakerSharedBeadSmooth * m_shakerBeadInvMean, ShakerBeadMax)
                                      : 0.0 };

    const double attack = (m_attackFrames > 0 && m_age < m_attackFrames) ? static_cast<double>(m_age + 1) / static_cast<double>(m_attackFrames) : 1.0;
    const FrameInput frame {
        .sharedNoise = noise(),
        .sharedBead = sharedBead,
        .sharedShakerBead = sharedShakerBead,
        .excitation = m_age == 0 ? 1.0 : 0.0,
        .sharedGate = m_sharedGate,
        .sharedRidge = sharedRidge,
    };
    const double outLeft = renderSide(m_sides.at(0), frame);
    const double outRight = m_settings.decorrelation > 0.0 ? renderSide(m_sides.at(1), frame) : outLeft;

    left += outLeft * attack * m_gainLeft;
    right += outRight * attack * m_gainRight;

    const bool holdClapAmplitude { m_settings.engine == Engine::Clap && m_clapNextTap < m_clapTapCount };
    const bool holdShakerAmplitude { m_settings.engine == Engine::Shaker && m_age < m_shakerRiseFrames };
    if (!holdClapAmplitude && !holdShakerAmplitude) {
        m_amplitude *= m_decayCoefficient;
    }
    m_burst *= m_burstCoefficient;
    m_chirp *= m_chirpCoefficient;
    m_modEnv *= m_modEnvCoefficient;
    m_clapBurst *= m_clapBurstCoefficient;
    m_clapTail *= m_decayCoefficient;
    m_age++;

    if ((m_amplitude < SilenceLevel && m_age > m_attackFrames)
        || (m_settings.engine == Engine::Tick && m_settings.color <= 1.0e-6 && m_burst < SilenceLevel && m_age > m_attackFrames)) {
        m_active = false;
    }
}

void StereoPercussionHit::reset()
{
    m_active = false;
    m_delay = 0;
    m_amplitude = 0.0;
    m_clapBurst = 0.0;
    m_clapTail = 0.0;
    m_shakerSharedBeadRaw = 0.0;
    m_shakerSharedBeadSmooth = 0.0;
    for (auto && side : m_sides) {
        side.bandPass.reset();
        side.shakerHighPass.reset();
        side.shakerUpperBandPass.reset();
        side.shakerBeadRaw = 0.0;
        side.shakerBeadSmooth = 0.0;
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
    return m_active ? m_amplitude * m_settings.level : 0.0;
}

} // namespace noteahead
