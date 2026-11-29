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

#include "kick_edm_layer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double TwoPi = 2.0 * std::numbers::pi;

//! ln(1000): a T60 in seconds over this is the time constant of an exponential decay
constexpr double T60ToTau { 6.907755 };

constexpr double SilenceThreshold { 1.0e-7 };
constexpr double ReferenceSampleRate { 44100.0 };
constexpr double FilterTailSeconds { 0.025 };
constexpr double ButterworthResonance { 1.0 - 1.0 / std::numbers::sqrt2 };

//! Pitch Curve at the top of its travel, as DrumAmpEnvelope bends its own segments
constexpr double MaxPitchCurvature { 10.0 };

//! Shape at the top of its travel: tanh at this gain is all but a square
constexpr double MaxShapeGain { 20.0 };

//! Drive at the top of its travel. The shaper is normalised to its own full-scale output, so a hit
//! peaking at full scale peaks there at any drive, and only gets denser.
constexpr double MaxDriveGain { 30.0 };

//! Below this, Shape and Drive are a straight line and are left out rather than computed
constexpr double MinShaperGain { 1.0e-3 };

//! The second beater mode is up to two octaves above the first
constexpr double MaxBeaterSpreadOctaves { 2.0 };
constexpr double MaxBeaterSecondLevel { 0.7 };

//! The beater's pitch drop is over in a quarter of its decay: the knock lands on its pitch
constexpr double BeaterGlideShare { 0.25 };

//! Band-passed white noise is far quieter than a tick of the same amplitude
constexpr double NoiseGain { 2.5 };
constexpr double NoiseBandPassQ { 0.7 };

double perSampleDecay(double t60Seconds, double sampleRate)
{
    return t60Seconds > 0.0 ? std::exp(-T60ToTau / (t60Seconds * sampleRate)) : 0.0;
}

//! tanh normalised to pass full scale at full scale: a soft clipper for gain > 0, a wire below
double shaper(double input, double gain, double normalisation)
{
    return gain < MinShaperGain ? input : std::tanh(gain * input) * normalisation;
}

} // namespace

KickEdmLayer::KickEdmLayer()
{
    m_lpf.setMode(CascadedSvf::Mode::LowPass);
    m_lpf.setOrder(2);
    m_lpf.setResonance(ButterworthResonance);
    m_hpf.setMode(CascadedSvf::Mode::HighPass);
    m_hpf.setOrder(2);
    m_hpf.setResonance(ButterworthResonance);
    updateCoefficients();
}

void KickEdmLayer::setSampleRate(double sampleRate)
{
    if (sampleRate <= 0.0 || std::abs(sampleRate - m_sampleRate) < 0.1) {
        return;
    }
    const double rateScale { m_sampleRate > 0.0 ? sampleRate / m_sampleRate : 1.0 };
    m_sampleRate = sampleRate;
    m_lpf.setSampleRate(sampleRate);
    m_hpf.setSampleRate(sampleRate);
    for (auto && voice : m_voices) {
        voice.envelope.setSampleRate(sampleRate);
        if (voice.active && voice.pendingSamples > 0) {
            voice.pendingSamples = std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(static_cast<double>(voice.pendingSamples) * rateScale)));
        }
    }
    if (m_filterTailSamples > 0) {
        m_filterTailSamples = std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(static_cast<double>(m_filterTailSamples) * rateScale)));
    }
    updateCoefficients();
}

void KickEdmLayer::setSettings(const Settings & settings)
{
    m_settings = settings;
    updateCoefficients();
}

const KickEdmLayer::Settings & KickEdmLayer::settings() const
{
    return m_settings;
}

void KickEdmLayer::configureEnvelope(DrumAmpEnvelope & envelope) const
{
    envelope.setSampleRate(m_sampleRate);
    envelope.setAttackTime(m_settings.attackSeconds);
    envelope.setHoldTime(m_settings.holdSeconds);
    envelope.setDecayTime(m_settings.decaySeconds);
    envelope.setSustainLevel(0.0);
    envelope.setReleaseTime(0.0);
    envelope.setCurve(m_settings.decayCurve);
}

void KickEdmLayer::updateCoefficients()
{
    const double sr { m_sampleRate };
    const bool rateChanged { std::abs(sr - m_lastSampleRate) >= 0.1 };

    if (rateChanged) {
        m_fadeStep = 1.0 / (RetriggerFadeSeconds * sr);
        m_noiseGain = NoiseGain * std::sqrt(sr / ReferenceSampleRate);
    }

    if (rateChanged || m_settings.pitchTimeSeconds != m_lastPitchTimeSeconds) {
        m_pitchStep = 1.0 / (std::max(1.0e-4, m_settings.pitchTimeSeconds) * sr);
        m_lastPitchTimeSeconds = m_settings.pitchTimeSeconds;
    }
    if (m_settings.pitchCurve != m_lastPitchCurve) {
        m_pitchCurvature = std::clamp(m_settings.pitchCurve, 0.0, 1.0) * MaxPitchCurvature;
        m_lastPitchCurve = m_settings.pitchCurve;
    }

    if (m_settings.shape != m_lastShape) {
        m_shapeGain = MaxShapeGain * m_settings.shape * m_settings.shape;
        m_shapeNormalisation = m_shapeGain >= MinShaperGain ? 1.0 / std::tanh(m_shapeGain) : 1.0;
        m_lastShape = m_settings.shape;
    }

    if (rateChanged || m_settings.beaterDecaySeconds != m_lastBeaterDecaySeconds) {
        m_beaterDecayPerSample = perSampleDecay(m_settings.beaterDecaySeconds, sr);
        m_beaterGlidePerSample = perSampleDecay(m_settings.beaterDecaySeconds * BeaterGlideShare, sr);
        m_lastBeaterDecaySeconds = m_settings.beaterDecaySeconds;
    }
    if (m_settings.beaterSpread != m_lastBeaterSpread) {
        const double spread { std::clamp(m_settings.beaterSpread, 0.0, 1.0) };
        m_beaterRatio = std::exp2(MaxBeaterSpreadOctaves * spread);
        m_beaterSecondLevel = MaxBeaterSecondLevel * std::min(1.0, spread * 3.0);
        m_lastBeaterSpread = m_settings.beaterSpread;
    }

    if (rateChanged || m_settings.clickLengthSeconds != m_lastClickLengthSeconds) {
        m_clickDecayPerSample = perSampleDecay(m_settings.clickLengthSeconds, sr);
        m_lastClickLengthSeconds = m_settings.clickLengthSeconds;
    }

    if (m_settings.drive != m_lastDrive) {
        m_driveGain = MaxDriveGain * m_settings.drive * m_settings.drive;
        m_driveNormalisation = m_driveGain >= MinShaperGain ? 1.0 / std::tanh(m_driveGain) : 1.0;
        m_lastDrive = m_settings.drive;
    }

    m_lpf.setCutoff(m_settings.lpfCutoff);
    m_hpf.setCutoff(m_settings.hpfCutoff);

    const bool envChanged {
        rateChanged
        || m_settings.attackSeconds != m_lastAttackSeconds
        || m_settings.holdSeconds != m_lastHoldSeconds
        || m_settings.decaySeconds != m_lastDecaySeconds
        || m_settings.decayCurve != m_lastDecayCurve
    };
    const bool clickToneChanged { rateChanged || m_settings.clickToneHz != m_lastClickToneHz };
    if (envChanged || clickToneChanged) {
        for (auto && voice : m_voices) {
            if (envChanged) {
                configureEnvelope(voice.envelope);
            }
            if (clickToneChanged) {
                voice.noiseBandPass.calculateBandPass(std::min(m_settings.clickToneHz, sr * 0.45), sr, NoiseBandPassQ);
            }
        }
        m_lastAttackSeconds = m_settings.attackSeconds;
        m_lastHoldSeconds = m_settings.holdSeconds;
        m_lastDecaySeconds = m_settings.decaySeconds;
        m_lastDecayCurve = m_settings.decayCurve;
        m_lastClickToneHz = m_settings.clickToneHz;
    }

    m_lastSampleRate = sr;
}

void KickEdmLayer::trigger(double velocity, double transposeSemitones)
{
    if (!m_settings.enabled) {
        return;
    }
    m_currentVoice = 1 - m_currentVoice;
    auto && voice = m_voices.at(m_currentVoice);
    voice.active = true;
    voice.fade = 1.0;
    voice.fadingOut = false;
    voice.velocity = std::clamp(velocity, 0.0, 1.0);
    voice.transposeRatio = std::exp2(transposeSemitones / 12.0);
    voice.pendingSamples = static_cast<uint32_t>(std::clamp(m_settings.offsetSeconds, 0.0, MaxOffsetSeconds) * m_sampleRate);
    voice.envelope.reset();
    // Silent until its offset is over: nextSample() starts it then
    voice.beaterAmplitude = 0.0;
    voice.clickAmplitude = 0.0;
    if (voice.pendingSamples == 0) {
        startVoice(voice);
    }
}

void KickEdmLayer::startVoice(Voice & voice)
{
    voice.bodyPhase = m_settings.startPhaseDegrees / 360.0;
    voice.pitchProgress = 0.0;
    configureEnvelope(voice.envelope);
    voice.envelope.reset();
    voice.envelope.trigger();
    voice.beaterPhases = {};
    voice.beaterAmplitude = 1.0;
    voice.beaterGlide = 1.0;
    // A quarter cycle in, the tick starts at its peak: the click is the step
    voice.tickPhase = 0.25;
    voice.clickAmplitude = 1.0;
    voice.noiseBandPass.reset();

    // The hit it takes over from is faded out under it rather than cut
    auto && other = m_voices.at(&voice == &m_voices.at(0) ? 1 : 0);
    if (other.active) {
        other.fadingOut = true;
    }
}

double KickEdmLayer::nextNoise()
{
    // xorshift32: cheap, and the same every time, which the tests and the preview rely on
    m_noiseState ^= m_noiseState << 13;
    m_noiseState ^= m_noiseState >> 17;
    m_noiseState ^= m_noiseState << 5;
    return static_cast<double>(m_noiseState) / 2147483648.0 - 1.0;
}

double KickEdmLayer::renderVoice(Voice & voice)
{
    if (voice.pendingSamples > 0) {
        voice.pendingSamples--;
        if (voice.pendingSamples == 0) {
            startVoice(voice);
        }
        return 0.0;
    }

    const double sr { m_sampleRate };

    double body { 0.0 };
    if (m_settings.bodyLevel > 0.0) {
        // Body: the sweep falls from Pitch Depth to nothing over Pitch Time, bent as the envelope bends
        double sweep { 0.0 };
        if (voice.pitchProgress < 1.0) {
            const double progress { voice.pitchProgress };
            sweep = m_pitchCurvature < 1.0e-6 ? 1.0 - progress : 1.0 - std::expm1(-m_pitchCurvature * progress) / std::expm1(-m_pitchCurvature);
            voice.pitchProgress += m_pitchStep;
        }
        const double bodyHz { std::min(m_settings.tuneHz * voice.transposeRatio * std::exp2(m_settings.pitchDepthSemitones * sweep / 12.0), sr * 0.45) };
        voice.bodyPhase += bodyHz / sr;
        voice.bodyPhase -= std::floor(voice.bodyPhase);
        body = shaper(std::sin(TwoPi * voice.bodyPhase), m_shapeGain, m_shapeNormalisation) * voice.envelope.nextSample();
    }

    // Beater: two damped modes that land on their pitch from Drop above it
    double beater { 0.0 };
    if (voice.beaterAmplitude > SilenceThreshold) {
        const double beaterHz { m_settings.beaterTuneHz * std::exp2(m_settings.beaterDropSemitones * voice.beaterGlide / 12.0) };
        voice.beaterPhases.at(0) += std::min(beaterHz, sr * 0.45) / sr;
        voice.beaterPhases.at(1) += std::min(beaterHz * m_beaterRatio, sr * 0.45) / sr;
        for (auto && phase : voice.beaterPhases) {
            phase -= std::floor(phase);
        }
        beater = (std::sin(TwoPi * voice.beaterPhases.at(0)) + m_beaterSecondLevel * std::sin(TwoPi * voice.beaterPhases.at(1))) / (1.0 + m_beaterSecondLevel) * voice.beaterAmplitude;
        voice.beaterAmplitude *= m_beaterDecayPerSample;
        voice.beaterGlide *= m_beaterGlidePerSample;
    }

    // Click: a tick and a noise burst at the same tone, mixed by Noise
    double click { 0.0 };
    if (voice.clickAmplitude > SilenceThreshold) {
        voice.tickPhase += std::min(m_settings.clickToneHz, sr * 0.45) / sr;
        voice.tickPhase -= std::floor(voice.tickPhase);
        const double tick { std::sin(TwoPi * voice.tickPhase) };
        const double noise { voice.noiseBandPass.process(nextNoise()) * m_noiseGain };
        const double mix { std::clamp(m_settings.clickNoise, 0.0, 1.0) };
        click = ((1.0 - mix) * tick + mix * noise) * voice.clickAmplitude;
        voice.clickAmplitude *= m_clickDecayPerSample;
    }

    double out { (body * m_settings.bodyLevel + beater * m_settings.beaterLevel + click * m_settings.clickLevel) * voice.velocity };

    if (voice.fadingOut) {
        voice.fade -= m_fadeStep;
        if (voice.fade <= 0.0) {
            voice.fade = 0.0;
            voice.active = false;
        }
        out *= voice.fade;
    }

    const bool bodyActive { m_settings.bodyLevel > 0.0 && voice.envelope.isActive() };
    if (!bodyActive && voice.beaterAmplitude <= SilenceThreshold && voice.clickAmplitude <= SilenceThreshold) {
        voice.active = false;
    }
    return out;
}

double KickEdmLayer::nextSample()
{
    if (!isActive()) {
        const bool filtersBypassed {
            m_settings.lpfCutoff >= CascadedSvf::BypassThresholdLowPass
            && m_settings.hpfCutoff <= CascadedSvf::BypassThresholdHighPass
        };
        if (filtersBypassed || m_filterTailSamples == 0) {
            m_filterTailSamples = 0;
            return 0.0;
        }
        m_filterTailSamples--;
        const double filtered { m_hpf.process(m_lpf.process(0.0)) };
        if (m_filterTailSamples == 0) {
            m_lpf.reset();
            m_hpf.reset();
        }
        return filtered * m_settings.level * (m_settings.polarityInverted ? -1.0 : 1.0);
    }

    double sum { 0.0 };
    for (auto && voice : m_voices) {
        if (voice.active) {
            sum += renderVoice(voice);
        }
    }
    m_filterTailSamples = static_cast<uint32_t>(std::ceil(FilterTailSeconds * m_sampleRate));
    const double driven { shaper(sum, m_driveGain, m_driveNormalisation) };
    const double filtered { m_hpf.process(m_lpf.process(driven)) };
    return filtered * m_settings.level * (m_settings.polarityInverted ? -1.0 : 1.0);
}

bool KickEdmLayer::isActive() const
{
    return std::ranges::any_of(m_voices, &Voice::active);
}

void KickEdmLayer::reset()
{
    for (auto && voice : m_voices) {
        voice.active = false;
        voice.pendingSamples = 0;
        voice.envelope.reset();
        voice.beaterAmplitude = 0.0;
        voice.clickAmplitude = 0.0;
        voice.noiseBandPass.reset();
    }
    m_lpf.reset();
    m_hpf.reset();
    m_filterTailSamples = 0;
    m_noiseState = 0x12345678u;
}

double KickEdmLayer::envelopeSeconds() const
{
    return m_settings.attackSeconds + m_settings.holdSeconds + m_settings.decaySeconds;
}

} // namespace noteahead
