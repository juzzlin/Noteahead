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

#include "synth_saw_voice.hpp"

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/parameter_mapper.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

double attackSeconds(double v)
{
    return ParameterMapper::mapCubic(v, SynthSawVoice::MinAttackMs, SynthSawVoice::MaxAttackMs) * 0.001;
}

double decayReleaseSeconds(double v)
{
    return ParameterMapper::mapCubic(v, SynthSawVoice::MinDecayReleaseMs, SynthSawVoice::MaxDecayReleaseMs) * 0.001;
}

double modEnvDecaySeconds(double v)
{
    return ParameterMapper::mapCubic(v, SynthSawVoice::MinModEnvDecayMs, SynthSawVoice::MaxModEnvDecayMs) * 0.001;
}

struct UnisonLayer
{
    double detuneNorm { 0.0 };
    double panNorm { 0.0 };
    double weight { 1.0 };
};

UnisonLayer unisonLayerAt(size_t index, size_t count, double blend)
{
    if (count <= 1) {
        return { 0.0, 0.0, 1.0 };
    }
    const double outerWeight { std::clamp(blend, 0.0, 1.0) };
    if (count % 2 == 1) {
        if (index == 0) {
            return { 0.0, 0.0, 1.0 };
        }
        const size_t pair { (index - 1) / 2 };
        const double side { (index % 2 == 1) ? -1.0 : 1.0 };
        const double norm { static_cast<double>(pair + 1) / static_cast<double>(count / 2) };
        const double panSign { ((pair % 2 == 0) ? 1.0 : -1.0) * side };
        return { side * std::pow(norm, 1.35), panSign * norm, outerWeight };
    }

    const size_t pair { index / 2 };
    const double side { (index % 2 == 0) ? -1.0 : 1.0 };
    const double norm { static_cast<double>(2 * pair + 1) / static_cast<double>(count - 1) };
    const double weight { (pair == 0) ? 1.0 : outerWeight };
    const double panSign { ((pair % 2 == 0) ? 1.0 : -1.0) * side };
    return { side * std::pow(norm, 1.35), panSign * norm, weight };
}

double wrapPhase01(double phase)
{
    double wrapped { phase - std::floor(phase) };
    if (wrapped >= 1.0) {
        wrapped -= 1.0;
    }
    return wrapped;
}

} // namespace

void SynthSawVoice::initialize(size_t voiceIndex)
{
    m_voiceIndex = voiceIndex;
    m_rng.seed(static_cast<uint32_t>(1013u + voiceIndex * 7919u));
    for (size_t i = 0; i < MaxUnison; i++) {
        m_drifts[i].initialize(voiceIndex * MaxUnison + i + 1);
    }
    m_ladderL.setMode(TransistorLadderFilter::Mode::LowPass);
    m_ladderR.setMode(TransistorLadderFilter::Mode::LowPass);
    reset();
}

void SynthSawVoice::setSampleRate(double sampleRate)
{
    m_sampleRate = std::max(1.0, sampleRate);
    m_subOsc.setSampleRate(m_sampleRate);
    m_ladderL.setSampleRate(m_sampleRate);
    m_ladderR.setSampleRate(m_sampleRate);
    m_msL.setSampleRate(m_sampleRate);
    m_msR.setSampleRate(m_sampleRate);
    m_svfL.setSampleRate(m_sampleRate);
    m_svfR.setSampleRate(m_sampleRate);
    m_ampEnv.setSampleRate(m_sampleRate);
    m_filterEnv.setSampleRate(m_sampleRate);
    for (size_t s = 0; s < ModSlotCount; s++) {
        m_modLfos[s].setSampleRate(m_sampleRate);
        m_modEnvs[s].setSampleRate(m_sampleRate);
    }
    applyModSlotParameters();
}

void SynthSawVoice::setSettings(const Settings & settings)
{
    m_settings = settings;
    applyEnvelopeParameters();
    applyModSlotParameters();
}

void SynthSawVoice::applyEnvelopeParameters()
{
    m_ampEnv.setAttackTime(attackSeconds(m_settings.ampAttack));
    m_ampEnv.setDecayTime(decayReleaseSeconds(m_settings.ampDecay));
    m_ampEnv.setSustainLevel(std::clamp(m_settings.ampSustain, 0.0, 1.0));
    m_ampEnv.setReleaseTime(decayReleaseSeconds(m_settings.ampRelease));
    m_ampEnv.setCurve(std::clamp(m_settings.ampCurve, 0.0, 1.0));

    m_filterEnv.setAttackTime(attackSeconds(m_settings.filterAttack));
    m_filterEnv.setDecayTime(decayReleaseSeconds(m_settings.filterDecay));
    m_filterEnv.setSustainLevel(std::clamp(m_settings.filterSustain, 0.0, 1.0));
    m_filterEnv.setReleaseTime(decayReleaseSeconds(m_settings.filterRelease));
    m_filterEnv.setCurve(std::clamp(m_settings.filterCurve, 0.0, 1.0));
}

void SynthSawVoice::applyModSlotParameters()
{
    for (size_t s = 0; s < ModSlotCount; s++) {
        const auto & slot { m_settings.modSlots[s] };
        if (slot.source == ModSource::Envelope) {
            m_modEnvs[s].setAttackTime(0.002);
            m_modEnvs[s].setDecayTime(modEnvDecaySeconds(slot.rate));
            m_modEnvs[s].setSustainLevel(0.0);
            m_modEnvs[s].setReleaseTime(0.02);
            m_modEnvs[s].setCurve(0.5);
        } else {
            m_modLfos[s].setWaveform(slot.lfoWaveform);
            if (slot.source == ModSource::LfoSync) {
                m_modLfos[s].setMode(Lfo::Mode::BPM);
                m_modLfos[s].setFrequency(std::max(20.0, m_settings.bpm), slot.rate);
            } else {
                m_modLfos[s].setMode(slot.source == ModSource::LfoOneShot ? Lfo::Mode::OneShot : Lfo::Mode::Normal);
                m_modLfos[s].setFrequency(ParameterMapper::mapLfoFrequency(slot.rate, 0.05, 20.0));
            }
            m_modLfos[s].setDelayTime(ParameterMapper::mapCubic(slot.delay, 0.0, Constants::maxLfoEnvelopeTimeSeconds()));
            m_modLfos[s].setFadeTime(ParameterMapper::mapCubic(slot.fade, 0.0, Constants::maxLfoEnvelopeTimeSeconds()));
        }
    }
}

void SynthSawVoice::trigger(uint8_t note, double velocity, uint64_t age, double startNote)
{
    const bool wasActive { m_active };
    m_active = true;
    m_released = false;
    m_note = note;
    m_age = age;
    m_velocity = std::clamp(velocity, 0.0, 1.0);
    m_targetNote = static_cast<double>(note);
    m_currentNote = m_settings.glide <= 1e-4 ? m_targetNote : startNote;

    if (!wasActive) {
        m_ladderL.reset();
        m_ladderR.reset();
        m_msL.reset();
        m_msR.reset();
        m_svfL.reset();
        m_svfR.reset();
    }

    if (m_settings.phaseMode == PhaseMode::Retrigger || !wasActive) {
        std::uniform_real_distribution<double> dist { 0.0, 1.0 };
        const double rndAmount { std::clamp(m_settings.phaseRandom, 0.0, 1.0) };
        for (size_t i = 0; i < MaxUnison; i++) {
            m_phases[i] = i == 0 ? 0.0 : dist(m_rng) * rndAmount;
        }
        m_subOsc.reset();
    }

    m_ampEnv.trigger();
    m_filterEnv.trigger();
    for (size_t s = 0; s < ModSlotCount; s++) {
        if (m_settings.modSlots[s].source == ModSource::Envelope) {
            m_modEnvs[s].trigger();
        } else {
            m_modLfos[s].trigger();
        }
    }
}

void SynthSawVoice::glideToNote(uint8_t note, double velocity, uint64_t age)
{
    m_note = note;
    m_age = age;
    m_velocity = std::clamp(velocity, 0.0, 1.0);
    m_targetNote = static_cast<double>(note);
    m_released = false;
    if (m_settings.glide <= 1e-4) {
        m_currentNote = m_targetNote;
    }
}

void SynthSawVoice::release()
{
    if (!m_active || m_released) {
        return;
    }
    m_released = true;
    m_ampEnv.release();
    m_filterEnv.release();
    for (size_t s = 0; s < ModSlotCount; s++) {
        if (m_settings.modSlots[s].source == ModSource::Envelope) {
            m_modEnvs[s].release();
        }
    }
}

void SynthSawVoice::reset()
{
    m_active = false;
    m_released = false;
    m_note = 0;
    m_age = 0;
    m_velocity = 0.0;
    m_currentNote = 60.0;
    m_targetNote = 60.0;
    m_rng.seed(static_cast<uint32_t>(1013u + m_voiceIndex * 7919u));
    for (size_t i = 0; i < MaxUnison; i++) {
        m_drifts[i].initialize(m_voiceIndex * MaxUnison + i + 1);
    }
    m_phases.fill(0.0);
    m_subOsc.reset();
    m_ladderL.reset();
    m_ladderR.reset();
    m_msL.reset();
    m_msR.reset();
    m_svfL.reset();
    m_svfR.reset();
    m_ampEnv.reset();
    m_filterEnv.reset();
    for (size_t s = 0; s < ModSlotCount; s++) {
        m_modLfos[s].reset();
        m_modEnvs[s].reset();
    }
}

bool SynthSawVoice::isActive() const
{
    return m_active;
}

bool SynthSawVoice::isReleased() const
{
    return m_released;
}

uint8_t SynthSawVoice::note() const
{
    return m_note;
}

uint64_t SynthSawVoice::age() const
{
    return m_age;
}

double SynthSawVoice::currentNote() const
{
    return m_currentNote;
}

double SynthSawVoice::applySelectedFilter(double input, double cutoffHz, bool rightChannel)
{
    const double res { std::clamp(m_settings.resonance, 0.0, 1.0) };
    const double drive { std::clamp(m_settings.filterDrive, 0.0, 1.0) };
    switch (m_settings.filterModel) {
    case FilterModel::Ladder: {
        auto & filter { rightChannel ? m_ladderR : m_ladderL };
        const double driveGain { 1.0 + drive * 3.0 };
        filter.setCutoff(cutoffHz);
        filter.setResonance(res * 0.92);
        const double shaped { drive > 1e-4 ? std::tanh(input * driveGain) / (1.0 + drive * 0.35) : input };
        return filter.process(shaped) * (1.0 + res * 0.65);
    }
    case FilterModel::Ms: {
        auto & filter { rightChannel ? m_msR : m_msL };
        filter.setCutoff(cutoffHz);
        filter.setResonance(res * 0.96);
        filter.setDrive(drive);
        return filter.process(input) / (1.0 + res * 0.25);
    }
    case FilterModel::Svf: {
        auto & filter { rightChannel ? m_svfR : m_svfL };
        filter.setCutoff(cutoffHz);
        filter.setResonance(res * 0.95);
        filter.setSaturation(0.15 + drive * 2.5);
        return filter.process(input);
    }
    }
    return input;
}

void SynthSawVoice::process(const SynthSawTableBank & tables, double & outL, double & outR)
{
    if (!m_active) {
        return;
    }

    // Smooth exponential portamento toward target MIDI note
    if (m_currentNote != m_targetNote) {
        if (m_settings.glide <= 1e-4) {
            m_currentNote = m_targetNote;
        } else {
            const double glideSeconds { 0.002 + std::pow(m_settings.glide, 2.2) * 1.5 };
            const double alpha { 1.0 - std::exp(-1.0 / (glideSeconds * m_sampleRate)) };
            m_currentNote += (m_targetNote - m_currentNote) * alpha;
            if (std::abs(m_targetNote - m_currentNote) < 1e-4) {
                m_currentNote = m_targetNote;
            }
        }
    }

    const double ampEnv { m_ampEnv.nextSample() };
    const double filterEnv { m_filterEnv.nextSample() };
    if (m_ampEnv.isSilent()) {
        m_active = false;
        return;
    }

    // Evaluate modulation slots
    double cutoffMod { 0.0 };
    double resonanceMod { 0.0 };
    double morphMod { 0.0 };
    double curveMod { 0.0 };
    double characterMod { 0.0 };
    double oddEvenMod { 0.0 };
    double pitchMod { 0.0 };
    double detuneMod { 0.0 };
    double widthMod { 0.0 };
    double ampMod { 0.0 };

    for (size_t s = 0; s < ModSlotCount; s++) {
        const auto & slot { m_settings.modSlots[s] };
        if (slot.dest == ModDest::Off || std::abs(slot.amount) < 1e-5) {
            if (slot.source == ModSource::Envelope) {
                m_modEnvs[s].nextSample();
            } else {
                m_modLfos[s].nextSample();
            }
            continue;
        }
        const double raw { slot.source == ModSource::Envelope ? m_modEnvs[s].nextSample() : m_modLfos[s].nextSample() };
        const double mod { raw * slot.amount };
        switch (slot.dest) {
        case ModDest::Cutoff:
            cutoffMod += mod;
            break;
        case ModDest::Resonance:
            resonanceMod += mod;
            break;
        case ModDest::ModelMorph:
            morphMod += mod * 1.5;
            break;
        case ModDest::Curve:
            curveMod += mod * 0.5;
            break;
        case ModDest::Character:
            characterMod += mod * 0.5;
            break;
        case ModDest::OddEven:
            oddEvenMod += mod * 0.5;
            break;
        case ModDest::Pitch:
            pitchMod += mod * 12.0;
            break;
        case ModDest::UnisonDetune:
            detuneMod += mod * 0.5;
            break;
        case ModDest::UnisonWidth:
            widthMod += mod * 0.5;
            break;
        case ModDest::Amp:
            ampMod += mod * 0.5;
            break;
        case ModDest::Off:
            break;
        }
    }

    const double pitchSemis {
        m_currentNote
        + static_cast<double>(m_settings.octave) * 12.0
        + m_settings.tuneSemitones
        + m_settings.pitchBendSemitones
        + pitchMod
    };
    const double baseFreq { 440.0 * std::pow(2.0, (pitchSemis - 69.0) / 12.0) };

    const auto unisonCount { static_cast<size_t>(std::clamp(m_settings.unisonVoices, 1, static_cast<int>(MaxUnison))) };
    const double detuneAmount { std::clamp(m_settings.unisonDetune + detuneMod, 0.0, 1.0) };
    const double maxDetuneSemis { 0.02 + std::pow(detuneAmount, 1.8) * 1.05 };
    const double widthAmount { std::clamp(m_settings.unisonWidth + widthMod, 0.0, 1.0) };
    const double driftCents { std::clamp(m_settings.analogDrift, 0.0, 1.0) * 0.25 };

    const double modelMorph { std::clamp(m_settings.modelMorph + morphMod, 0.0, 3.0) };
    const double curve { std::clamp(m_settings.curve + curveMod, 0.0, 1.0) };
    const double character { std::clamp(m_settings.character + characterMod, 0.0, 1.0) };
    const double oddEven { std::clamp(m_settings.oddEven + oddEvenMod, 0.0, 1.0) };

    double oscL { 0.0 };
    double oscR { 0.0 };
    double weightSqSum { 0.0 };

    for (size_t i = 0; i < unisonCount; i++) {
        const auto layer { unisonLayerAt(i, unisonCount, m_settings.unisonBlend) };
        const double drift { m_settings.analogDrift > 1e-4 ? m_drifts[i].next(m_sampleRate) * driftCents : 0.0 };
        const double layerSemis { layer.detuneNorm * maxDetuneSemis + drift };
        const double freq { baseFreq * std::pow(2.0, layerSemis / 12.0) };
        const double phaseStep { std::clamp(freq / m_sampleRate, 1e-6, 0.45) };

        const double s { tables.sampleMorphed(m_phases[i], phaseStep, modelMorph, curve, oddEven, character) };
        m_phases[i] = wrapPhase01(m_phases[i] + phaseStep);

        const double panAngle { (layer.panNorm * widthAmount * 0.5 + 0.5) * (std::numbers::pi * 0.5) };
        const double gainL { layer.weight * std::cos(panAngle) };
        const double gainR { layer.weight * std::sin(panAngle) };
        oscL += s * gainL;
        oscR += s * gainR;
        weightSqSum += layer.weight * layer.weight;
    }

    const double invNorm { 1.0 / std::sqrt(std::max(1.0, weightSqSum)) };
    oscL *= invNorm;
    oscR *= invNorm;

    if (m_settings.subLevel > 1e-4) {
        PolyBlepOscillator::Waveform subWave { PolyBlepOscillator::Waveform::Sine };
        if (m_settings.subWaveform == SubWaveform::Triangle) {
            subWave = PolyBlepOscillator::Waveform::Triangle;
        } else if (m_settings.subWaveform == SubWaveform::Saw) {
            subWave = PolyBlepOscillator::Waveform::Saw;
        }
        m_subOsc.setWaveform(subWave);
        m_subOsc.setFrequency(std::clamp(baseFreq * 0.5, 10.0, 0.45 * m_sampleRate));
        const double sub { m_subOsc.nextSample() * m_settings.subLevel * 0.70710678 };
        oscL += sub;
        oscR += sub;
    }

    // Temporarily offset resonance if modulated
    const double savedResonance { m_settings.resonance };
    m_settings.resonance = std::clamp(savedResonance + resonanceMod, 0.0, 1.0);

    const double baseCutoffHz { LowestCutoffHz * std::pow(HighestCutoffHz / LowestCutoffHz, std::clamp(m_settings.cutoff, 0.0, 1.0)) };
    const double envSemis { filterEnv * m_settings.filterEnvAmount * 48.0 };
    const double keySemis { m_settings.keyTracking * (m_currentNote - 60.0) };
    const double velSemis { m_settings.velocityToFilter * (m_velocity - 1.0) * 36.0 };
    const double totalFilterSemis { envSemis + keySemis + velSemis + cutoffMod * 48.0 };
    const double widthSemis { m_settings.filterWidth * 18.0 };

    const double cutoffL { std::clamp(baseCutoffHz * std::pow(2.0, (totalFilterSemis - widthSemis) / 12.0), 10.0, 0.45 * m_sampleRate) };
    const double cutoffR { std::clamp(baseCutoffHz * std::pow(2.0, (totalFilterSemis + widthSemis) / 12.0), 10.0, 0.45 * m_sampleRate) };

    const double filtL { applySelectedFilter(oscL, cutoffL, false) };
    const double filtR { applySelectedFilter(oscR, cutoffR, true) };

    m_settings.resonance = savedResonance;

    const double velGain { 1.0 - m_settings.velocitySensitivity * (1.0 - m_velocity) };
    const double envGain { std::max(0.0, ampEnv * velGain * std::max(0.0, 1.0 + ampMod)) };

    outL += filtL * envGain;
    outR += filtR * envGain;
}

} // namespace noteahead
