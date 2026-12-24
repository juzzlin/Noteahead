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

#include "synth_5_voice.hpp"

#include "../../common/constants/audio_keys.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr uint8_t MaxOversampling { 4 };

constexpr double ReferenceNoteC4 { 60.0 };
constexpr double LowFreqCenterHz { 2.0 };
constexpr double LowFreqSpreadSemitones { 40.0 };

constexpr double MaxFilterEnvOctaves { 5.0 };
constexpr double MaxPolyModPitchOctaves { 4.0 };
constexpr double MaxPolyModPw { 0.45 };
constexpr double MaxPolyModFilterOctaves { 4.0 };
constexpr double MaxWheelPitchSemitones { 7.0 };
constexpr double MaxWheelPw { 0.4 };
constexpr double MaxWheelFilterOctaves { 3.5 };

constexpr double MaxVintageTolerancePitchCents { 12.0 };
constexpr double MaxVintageToleranceCutoffOctaves { 0.25 };
constexpr double MaxVintageEnvScale { 0.15 };
constexpr double MaxVintageDriftCents { 8.0 };

constexpr size_t TolerancePitchA { 0 };
constexpr size_t TolerancePitchB { 1 };
constexpr size_t ToleranceCutoff { 2 };
constexpr size_t ToleranceEnv { 3 };

constexpr double polyBlep(double t, double dt)
{
    if (dt <= 0.0) {
        return 0.0;
    }
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

double sawSample(double phase, double increment)
{
    return (2.0 * phase - 1.0) - polyBlep(phase, increment);
}

double pulseSample(double phase, double width, double increment)
{
    const double pw { std::clamp(width, 0.02, 0.98) };
    double value { phase < pw ? 1.0 : -1.0 };
    value += polyBlep(phase, increment);
    value -= polyBlep(std::fmod(phase + 1.0 - pw, 1.0), increment);
    return value - (2.0 * pw - 1.0);
}

double triangleSample(double phase)
{
    return 1.0 - 4.0 * std::abs(phase - 0.5);
}

double noteToHz(double midiNote)
{
    return 440.0 * std::exp2((midiNote - 69.0) / 12.0);
}

double onePoleCoefficient(double seconds, double sampleRate)
{
    return seconds > 0.0 && sampleRate > 0.0 ? 1.0 - std::exp(-1.0 / (seconds * sampleRate)) : 1.0;
}

double sampleOscA(const Synth5Voice::Settings & s, double phaseA, double pwA, double incA, double normA)
{
    double rawA { 0.0 };
    if (s.oscASaw) {
        rawA += sawSample(phaseA, incA);
    }
    if (s.oscAPulse) {
        rawA += pulseSample(phaseA, pwA, incA);
    }
    return rawA * normA;
}

double sampleOscB(const Synth5Voice::Settings & s, double phaseB, double pwB, double incB, double normB)
{
    double rawB { 0.0 };
    if (s.oscBSaw) {
        rawB += sawSample(phaseB, incB);
    }
    if (s.oscBTriangle) {
        rawB += triangleSample(phaseB);
    }
    if (s.oscBPulse) {
        rawB += pulseSample(phaseB, pwB, incB);
    }
    return rawB * normB;
}

} // namespace

Synth5Voice::Synth5Voice(size_t voiceIndex)
  : m_voiceIndex { voiceIndex }
  , m_noise { static_cast<uint32_t>(0x5E5D0001u + voiceIndex * 7919u) }
{
    m_filterEnv.setCurve(0.55);
    m_filterEnv.setAttackCurve(0.15);
    m_ampEnv.setCurve(0.55);
    m_ampEnv.setAttackCurve(0.15);
    reset();
}

void Synth5Voice::setSampleRate(double sampleRate)
{
    if (sampleRate <= 0.0) {
        return;
    }
    const double clampedRate { std::max(sampleRate, 1000.0) };
    if (clampedRate == m_sampleRate) {
        return;
    }
    m_sampleRate = clampedRate;
    m_filterEnv.setSampleRate(m_sampleRate);
    m_ampEnv.setSampleRate(m_sampleRate);
    m_noise.setSampleRate(m_sampleRate);
    const uint8_t effectiveFactor { std::max<uint8_t>(2, clampOversampleFactor(m_oversampleFactor)) };
    m_cem3320.setSampleRate(m_sampleRate * static_cast<double>(effectiveFactor));
    m_ssm2040.setSampleRate(m_sampleRate * static_cast<double>(effectiveFactor));
    applyEnvelopes();
    m_glideCoefficient = onePoleCoefficient(glideSeconds(m_settings.glide), m_sampleRate);
}

double Synth5Voice::sampleRate() const
{
    return m_sampleRate;
}

void Synth5Voice::setOversampleFactor(uint8_t factor)
{
    const uint8_t clamped { clampOversampleFactor(factor) };
    if (clamped == m_oversampleFactor) {
        return;
    }
    m_oversampleFactor = clamped;
    const uint8_t effectiveFactor { std::max<uint8_t>(2, clamped) };
    m_cem3320.setSampleRate(m_sampleRate * static_cast<double>(effectiveFactor));
    m_ssm2040.setSampleRate(m_sampleRate * static_cast<double>(effectiveFactor));
    m_noiseUpsampler.reset();
    m_decimator.reset();
}

uint8_t Synth5Voice::oversampleFactor() const
{
    return m_oversampleFactor;
}

void Synth5Voice::setSettings(const Settings & settings)
{
    m_settings = settings;
    m_baseCutoffHz = cutoffHz(settings.cutoff);
    m_glideCoefficient = onePoleCoefficient(glideSeconds(settings.glide), m_sampleRate);
    applyEnvelopes();
    applyFilters();
}

const Synth5Voice::Settings & Synth5Voice::settings() const
{
    return m_settings;
}

void Synth5Voice::applyEnvelopes()
{
    const double vintageEnvOffset { 1.0 + m_settings.vintage * MaxVintageEnvScale * AnalogDrift::tolerance(m_voiceIndex, ToleranceEnv) };
    const double timeScale { std::max(0.5, vintageEnvOffset) };

    m_filterEnv.setSampleRate(m_sampleRate);
    m_filterEnv.setAttackTime(attackSeconds(m_settings.filterEnv.attack) * timeScale);
    m_filterEnv.setDecayTime(decayReleaseSeconds(m_settings.filterEnv.decay) * timeScale);
    m_filterEnv.setSustainLevel(std::clamp(m_settings.filterEnv.sustain, 0.0, 1.0));
    m_filterEnv.setReleaseTime(decayReleaseSeconds(m_settings.filterEnv.release) * timeScale);

    m_ampEnv.setSampleRate(m_sampleRate);
    m_ampEnv.setAttackTime(attackSeconds(m_settings.ampEnv.attack) * timeScale);
    m_ampEnv.setDecayTime(decayReleaseSeconds(m_settings.ampEnv.decay) * timeScale);
    m_ampEnv.setSustainLevel(std::clamp(m_settings.ampEnv.sustain, 0.0, 1.0));
    m_ampEnv.setReleaseTime(decayReleaseSeconds(m_settings.ampEnv.release) * timeScale);
}

void Synth5Voice::applyFilters()
{
    if (m_settings.filterRevision != m_lastFilterRevision) {
        m_cem3320.reset();
        m_ssm2040.reset();
        m_lastFilterRevision = m_settings.filterRevision;
    }
    const double effectiveFactor { static_cast<double>(std::max<uint8_t>(2, clampOversampleFactor(m_oversampleFactor))) };
    m_cem3320.setSampleRate(m_sampleRate * effectiveFactor);
    m_ssm2040.setSampleRate(m_sampleRate * effectiveFactor);
    m_cem3320.setResonance(m_settings.resonance);
    m_ssm2040.setResonance(m_settings.resonance);
}

void Synth5Voice::trigger(uint8_t note, double targetFrequencyHz, double velocity, double startNote, bool retriggerEnvelopes)
{
    (void)targetFrequencyHz;
    m_note = note;
    m_targetNote = static_cast<double>(note);
    if (m_settings.glide <= 0.0) {
        m_currentNote = m_targetNote;
    } else {
        m_currentNote = startNote;
    }
    m_velocity = std::clamp(velocity, 0.0, 1.0);
    m_gated = true;
    m_active = true;
    if (retriggerEnvelopes) {
        m_filterEnv.trigger();
        m_ampEnv.trigger();
    }
}

void Synth5Voice::release()
{
    m_gated = false;
    m_filterEnv.release();
    m_ampEnv.release();
}

void Synth5Voice::reset()
{
    m_phaseA = 0.0;
    m_phaseB = 0.0;
    m_oscBOut = 0.0;
    m_currentNote = m_targetNote;
    m_gated = false;
    m_active = false;
    m_startedAt = 0;
    m_filterEnv.reset();
    m_ampEnv.reset();
    m_cem3320.reset();
    m_ssm2040.reset();
    m_noise.reset();
    m_noiseUpsampler.reset();
    m_decimator.reset();
    m_driftA.initialize(m_voiceIndex * 2 + 1);
    m_driftB.initialize(m_voiceIndex * 2 + 2);
}

void Synth5Voice::setPhases(double phaseA, double phaseB)
{
    m_phaseA = phaseA - std::floor(phaseA);
    m_phaseB = phaseB - std::floor(phaseB);
}

double Synth5Voice::process(const SharedModulation & sharedMod)
{
    if (!m_active) {
        return 0.0;
    }

    const auto & s = m_settings;
    const uint8_t factor { std::max<uint8_t>(2, clampOversampleFactor(m_oversampleFactor)) };
    const double highSampleRate { m_sampleRate * static_cast<double>(factor) };

    // Portamento smooths note pitch at base sample rate
    m_currentNote += m_glideCoefficient * (m_targetNote - m_currentNote);

    const double filterEnvVal { m_filterEnv.nextSample() };
    const double ampEnvVal { m_ampEnv.nextSample() };
    if (m_ampEnv.isSilent()) {
        m_active = false;
        m_gated = false;
        return 0.0;
    }

    const double vca { ampEnvVal * m_velocity };

    // Deterministic per-voice Vintage offsets & slow VCO wander
    const double vintage { std::clamp(s.vintage, 0.0, 1.0) };
    const double driftA { vintage > 0.0 ? vintage * (MaxVintageTolerancePitchCents * AnalogDrift::tolerance(m_voiceIndex, TolerancePitchA) + MaxVintageDriftCents * m_driftA.next(m_sampleRate)) / 100.0 : 0.0 };
    const double driftB { vintage > 0.0 ? vintage * (MaxVintageTolerancePitchCents * AnalogDrift::tolerance(m_voiceIndex, TolerancePitchB) + MaxVintageDriftCents * m_driftB.next(m_sampleRate)) / 100.0 : 0.0 };
    const double cutoffVintageOct { vintage * MaxVintageToleranceCutoffOctaves * AnalogDrift::tolerance(m_voiceIndex, ToleranceCutoff) };

    const double unisonSemitones { m_detuneCents / 100.0 };
    const double baseNote { m_currentNote + s.pitchBendSemitones + unisonSemitones };

    const double wheelMix { std::clamp(s.wheelModMix, 0.0, 1.0) };
    const double wheelScale { s.wheelModDepth * s.wheelModDepth };
    const double wheelMod { wheelScale * ((1.0 - wheelMix) * sharedMod.lfoValue + wheelMix * sharedMod.noiseValue) };

    const double baseNoteA { baseNote + s.oscACoarseSemitones + driftA + (s.wheelModFreqA ? wheelMod * MaxWheelPitchSemitones : 0.0) };
    const double oscBPitchBase { (s.oscBKeyboardControl ? baseNote : ReferenceNoteC4) + s.oscBCoarseSemitones + s.oscBFineSemitones + driftB + (s.wheelModFreqB ? wheelMod * MaxWheelPitchSemitones : 0.0) };

    const double keyTrackOctaves { s.keyTrack * (m_currentNote + s.pitchBendSemitones - ReferenceNoteC4) / 12.0 };
    const double baseFilterOctaves { s.envAmount * MaxFilterEnvOctaves * filterEnvVal + keyTrackOctaves + cutoffVintageOct + (s.wheelModFilter ? wheelMod * MaxWheelFilterOctaves : 0.0) };

    const double basePwA { std::clamp(s.oscAPulseWidth + (s.wheelModPwA ? wheelMod * MaxWheelPw : 0.0), 0.02, 0.98) };
    const double pwB { std::clamp(s.oscBPulseWidth + (s.wheelModPwB ? wheelMod * MaxWheelPw : 0.0), 0.02, 0.98) };

    const double normA { (s.oscASaw && s.oscAPulse) ? 1.0 / std::numbers::sqrt2 : 1.0 };
    const int oscBWaves { (s.oscBSaw ? 1 : 0) + (s.oscBTriangle ? 1 : 0) + (s.oscBPulse ? 1 : 0) };
    const double normB { oscBWaves > 1 ? 1.0 / std::sqrt(static_cast<double>(oscBWaves)) : 1.0 };

    double freqB { 0.0 };
    if (s.oscBLowFreq) {
        const double lfoSemis { (s.oscBCoarseSemitones / 24.0) * LowFreqSpreadSemitones + s.oscBFineSemitones + (s.oscBKeyboardControl ? (m_currentNote - ReferenceNoteC4) : 0.0) + (s.wheelModFreqB ? wheelMod * MaxWheelPitchSemitones : 0.0) };
        freqB = LowFreqCenterHz * std::exp2(lfoSemis / 12.0);
    } else {
        freqB = noteToHz(oscBPitchBase);
    }
    const double incB { std::clamp(freqB / highSampleRate, 0.0, 0.45) };

    const bool audioRatePolyMod {
        (std::abs(s.polyModFilterEnv) > 0.0 || std::abs(s.polyModOscB) > 0.0)
        && (s.polyModFreqA || s.polyModPwA || s.polyModFilter)
    };

    if (!s.polyModFilter || !audioRatePolyMod) {
        const double staticFilterOct { baseFilterOctaves + (s.polyModFilter ? s.polyModFilterEnv * MaxPolyModFilterOctaves * filterEnvVal : 0.0) };
        const double cutoff { m_baseCutoffHz * std::exp2(staticFilterOct) };
        if (s.filterRevision == FilterRevision::Rev3) {
            m_cem3320.setCutoff(cutoff);
        } else {
            m_ssm2040.setCutoff(cutoff);
        }
    }

    std::array<float, MaxOversampling> noiseHighRate {};
    m_noiseUpsampler.process(static_cast<float>(m_noise.nextSample()), noiseHighRate.data(), factor);

    std::array<float, MaxOversampling> highRateOut {};
    for (uint8_t step { 0 }; step < factor; step++) {
        // Osc B always advances first (Poly-Mod audio source + hard-sync master)
        const double nextPhaseB { m_phaseB + incB };
        bool bWrapped { false };
        double syncFrac { 0.0 };
        if (nextPhaseB >= 1.0) {
            bWrapped = true;
            m_phaseB = nextPhaseB - std::floor(nextPhaseB);
            syncFrac = incB > 0.0 ? m_phaseB / incB : 0.0;
        } else {
            m_phaseB = nextPhaseB;
        }

        m_oscBOut = sampleOscB(s, m_phaseB, pwB, incB, normB);

        const double polyMod { s.polyModFilterEnv * filterEnvVal + s.polyModOscB * m_oscBOut };
        const double noteA { baseNoteA + (s.polyModFreqA ? polyMod * MaxPolyModPitchOctaves * 12.0 : 0.0) };
        const double incA { std::clamp(noteToHz(noteA) / highSampleRate, 0.0, 0.45) };
        const double pwA { std::clamp(basePwA + (s.polyModPwA ? polyMod * MaxPolyModPw : 0.0), 0.02, 0.98) };

        if (s.oscASync && bWrapped) {
            m_phaseA = std::clamp(syncFrac * incA, 0.0, 0.999999);
        } else {
            m_phaseA += incA;
            if (m_phaseA >= 1.0) {
                m_phaseA -= std::floor(m_phaseA);
            }
        }

        const double oscAOut { sampleOscA(s, m_phaseA, pwA, incA, normA) };

        const double mix { s.oscALevel * oscAOut + s.oscBLevel * m_oscBOut + s.noiseLevel * static_cast<double>(noiseHighRate[step]) };
        const double driven { std::tanh(mix * 0.65) / 0.65 };

        if (s.polyModFilter && audioRatePolyMod) {
            const double cutoff { m_baseCutoffHz * std::exp2(baseFilterOctaves + polyMod * MaxPolyModFilterOctaves) };
            if (s.filterRevision == FilterRevision::Rev3) {
                m_cem3320.setCutoff(cutoff);
            } else {
                m_ssm2040.setCutoff(cutoff);
            }
        }

        const double filtered { s.filterRevision == FilterRevision::Rev3 ? m_cem3320.process(driven) : m_ssm2040.process(driven) };
        highRateOut[step] = static_cast<float>(filtered * vca);
    }

    return static_cast<double>(m_decimator.process(highRateOut.data(), factor));
}

bool Synth5Voice::isActive() const
{
    return m_active;
}

bool Synth5Voice::isGated() const
{
    return m_gated;
}

uint8_t Synth5Voice::note() const
{
    return m_note;
}

double Synth5Voice::currentNote() const
{
    return m_currentNote;
}

double Synth5Voice::detuneCents() const
{
    return m_detuneCents;
}

void Synth5Voice::setDetuneCents(double cents)
{
    m_detuneCents = cents;
}

double Synth5Voice::panPosition() const
{
    return m_panPosition;
}

void Synth5Voice::setPanPosition(double pan)
{
    m_panPosition = pan;
}

uint64_t Synth5Voice::startedAt() const
{
    return m_startedAt;
}

void Synth5Voice::setStartedAt(uint64_t order)
{
    m_startedAt = order;
}

double Synth5Voice::cutoffHz(double knob)
{
    const double clamped { std::clamp(knob, 0.0, 1.0) };
    return LowestCutoffHz * std::pow(HighestCutoffHz / LowestCutoffHz, clamped);
}

double Synth5Voice::attackSeconds(double knob)
{
    return 0.001 * std::pow(8000.0, std::clamp(knob, 0.0, 1.0));
}

double Synth5Voice::decayReleaseSeconds(double knob)
{
    return 0.005 * std::pow(2400.0, std::clamp(knob, 0.0, 1.0));
}

double Synth5Voice::glideSeconds(double knob)
{
    const double clamped { std::clamp(knob, 0.0, 1.0) };
    return clamped > 0.0 ? 0.002 * std::pow(1000.0, clamped) : 0.0;
}

std::vector<float> Synth5Voice::oscillatorPreview(const Settings & s, size_t oscillatorIndex, size_t points)
{
    if (oscillatorIndex > 1 || points < 2) {
        return {};
    }

    const int oscBWaves { (s.oscBSaw ? 1 : 0) + (s.oscBTriangle ? 1 : 0) + (s.oscBPulse ? 1 : 0) };
    if ((oscillatorIndex == 0 && !s.oscASaw && !s.oscAPulse) || (oscillatorIndex == 1 && oscBWaves == 0)) {
        return std::vector<float>(points, 0.0f);
    }

    constexpr double PreviewNoteHz { 130.81278265 }; // C3
    const double previewSampleRate { static_cast<double>(Constants::defaultSampleRate()) * 4.0 };
    const double normA { (s.oscASaw && s.oscAPulse) ? 1.0 / std::numbers::sqrt2 : 1.0 };
    const double normB { oscBWaves > 1 ? 1.0 / std::sqrt(static_cast<double>(oscBWaves)) : 1.0 };

    const bool coupledSync { oscillatorIndex == 0 && s.oscASync && !s.oscBLowFreq };
    const bool coupledPolyMod { oscillatorIndex == 0 && !s.oscBLowFreq && oscBWaves > 0 && std::abs(s.polyModOscB) >= 0.001 && (s.polyModFreqA || s.polyModPwA) };
    const double relSemitones { s.oscACoarseSemitones - (s.oscBCoarseSemitones + s.oscBFineSemitones) };

    bool periodIsB { oscillatorIndex == 1 };
    double freqA { PreviewNoteHz };
    double freqB { PreviewNoteHz };
    if (oscillatorIndex == 0) {
        if (coupledSync) {
            periodIsB = true;
            freqB = PreviewNoteHz;
            freqA = PreviewNoteHz * std::exp2(relSemitones / 12.0);
        } else if (coupledPolyMod) {
            if (relSemitones >= 0.0) {
                periodIsB = true;
                freqB = PreviewNoteHz;
                freqA = PreviewNoteHz * std::exp2(relSemitones / 12.0);
            } else {
                periodIsB = false;
                freqA = PreviewNoteHz;
                freqB = PreviewNoteHz * std::exp2(-relSemitones / 12.0);
            }
        }
    }

    const double exactPeriodSamples { previewSampleRate / PreviewNoteHz };
    const size_t cycleSamples { static_cast<size_t>(std::ceil(exactPeriodSamples)) };
    const double incB { std::clamp(freqB / previewSampleRate, 0.0, 0.45) };

    double phaseA { 0.0 };
    double phaseB { 0.0 };

    struct StepResult
    {
        double value;
        bool periodWrapped;
    };

    const auto step = [&]() -> StepResult {
        const double nextPhaseB { phaseB + incB };
        bool bWrapped { false };
        double syncFrac { 0.0 };
        if (nextPhaseB >= 1.0) {
            bWrapped = true;
            phaseB = nextPhaseB - std::floor(nextPhaseB);
            syncFrac = incB > 0.0 ? phaseB / incB : 0.0;
        } else {
            phaseB = nextPhaseB;
        }

        const double oscBOut { sampleOscB(s, phaseB, s.oscBPulseWidth, incB, normB) };
        if (oscillatorIndex == 1) {
            return { oscBOut, bWrapped };
        }

        const double polyMod { coupledPolyMod ? s.polyModOscB * oscBOut : 0.0 };
        const double instFreqA { freqA * std::exp2(coupledPolyMod && s.polyModFreqA ? polyMod * MaxPolyModPitchOctaves : 0.0) };
        const double incA { std::clamp(instFreqA / previewSampleRate, 0.0, 0.45) };
        const double pwA { std::clamp(s.oscAPulseWidth + (coupledPolyMod && s.polyModPwA ? polyMod * MaxPolyModPw : 0.0), 0.02, 0.98) };

        bool aWrapped { false };
        if (coupledSync && bWrapped) {
            phaseA = std::clamp(syncFrac * incA, 0.0, 0.999999);
            aWrapped = true;
        } else {
            phaseA += incA;
            if (phaseA >= 1.0) {
                phaseA -= std::floor(phaseA);
                aWrapped = true;
            }
        }

        const double oscAOut { sampleOscA(s, phaseA, pwA, incA, normA) };
        return { oscAOut, periodIsB ? bWrapped : aWrapped };
    };

    for (size_t i { 0 }; i < cycleSamples; i++) {
        step();
    }

    const double exactWindowSamples { 2.0 * exactPeriodSamples };
    const size_t windowSamples { static_cast<size_t>(std::ceil(exactWindowSamples)) + 2 };
    std::vector<double> window;
    window.reserve(windowSamples);
    double lastValue { 0.0 };
    for (size_t i { 0 }; i < windowSamples; i++) {
        const auto [value, wrapped] = step();
        lastValue = value;
        if (wrapped) {
            window.push_back(value);
            break;
        }
    }
    if (window.empty()) {
        window.push_back(lastValue);
    }
    while (window.size() < windowSamples) {
        window.push_back(step().value);
    }

    std::vector<float> preview(points);
    double maxAbs { 0.0 };
    for (size_t i { 0 }; i < points; i++) {
        const double position { static_cast<double>(i) / static_cast<double>(points - 1) * exactWindowSamples };
        const size_t index { std::min(static_cast<size_t>(position), window.size() - 1) };
        const double fraction { position - static_cast<double>(index) };
        const double next { window.at(std::min(index + 1, window.size() - 1)) };
        const double sample { window.at(index) + (next - window.at(index)) * fraction };
        maxAbs = std::max(maxAbs, std::abs(sample));
        preview.at(i) = static_cast<float>(sample);
    }

    if (maxAbs > 1.0) {
        const double scale { 1.0 / maxAbs };
        for (float & sample : preview) {
            sample = static_cast<float>(static_cast<double>(sample) * scale);
        }
    } else {
        for (float & sample : preview) {
            sample = std::clamp(sample, -1.0f, 1.0f);
        }
    }
    return preview;
}

} // namespace noteahead
