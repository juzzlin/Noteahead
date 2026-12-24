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

#include "limiter.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "limiter_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/utils.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace noteahead {

namespace {

//! The sums of the boxcars are worked out again this often, so that rounding cannot build up in them.
constexpr uint32_t BoxcarDriftResetInterval { 4096 };
//! A gain this close to 1 is no gain reduction.
constexpr double SettledGain { 0.9999 };
//! Input below this is silence.
constexpr double QuietLevel { 1.0e-9 };

} // namespace

Limiter::Limiter()
{
    addParameter(Parameter { Constants::NahdXml::xmlKeyThreshold().toStdString(), 1.0f, -2400, 0, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyCeiling().toStdString(), 0.9f, -300, 0, -30, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyRelease().toStdString(), 0.667f, 1, 1000, 667 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLookahead().toStdString(), 0.5f, 0, 10, 5 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyBoost().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    syncParameters();
}

void Limiter::processSample(double & left, double & right)
{
    if (m_sampleRate <= 0) {
        return;
    }

    updateBuffers();
    updateCoefficients();
    applyLimiter(left, right);
    m_meterEnvGain.store(m_smoothedGain, std::memory_order_relaxed);
}

void Limiter::processBlock(AudioContext & context)
{
    if (m_sampleRate <= 0) {
        return;
    }

    updateBuffers();
    updateCoefficients();

    for (uint32_t i = 0; i < context.frameCount; i++) {
        applyLimiter(context.buffer[i * 2], context.buffer[i * 2 + 1]);
    }
    m_meterEnvGain.store(m_smoothedGain, std::memory_order_relaxed);
}

void Limiter::updateBuffers()
{
    const bool shouldUpdate { m_shouldUpdateBuffers.exchange(false, std::memory_order_acquire) };
    if (static_cast<uint32_t>(m_sampleRate) != m_lastSampleRate || shouldUpdate || m_delayBufferL.empty()) {
        syncParameters();
        const uint32_t lookaheadSamples = lookaheadFramesFor(m_lookaheadMs, m_sampleRate);
        const uint32_t bufferSize = std::max(1u, lookaheadSamples + 1);
        if (bufferSize != m_delayBufferL.size()) {
            m_delayBufferL.assign(bufferSize, 0.0);
            m_delayBufferR.assign(bufferSize, 0.0);
            m_peakBuffer.assign(bufferSize, 0.0);
            m_maxIndices.assign(bufferSize, 0);
            maxIndicesClear();
            m_writePos = 0;
            // The two boxcars together are lookahead + 1 frames long: a peak's gain is fully down by
            // the time the peak leaves the delay
            const uint32_t boxcar1Length = (lookaheadSamples + 2) / 2;
            const uint32_t boxcar2Length = lookaheadSamples + 2 - boxcar1Length;
            m_boxcar1.assign(boxcar1Length, m_envGain);
            m_boxcar2.assign(boxcar2Length, m_envGain);
            m_boxcar1Pos = 0;
            m_boxcar2Pos = 0;
            m_boxcar1Sum = m_envGain * boxcar1Length;
            m_boxcar2Sum = m_envGain * boxcar2Length;
            m_boxcarDriftCounter = 0;
            m_smoothedGain = m_envGain;
        }
        m_lastSampleRate = static_cast<uint32_t>(m_sampleRate);
    }
}

void Limiter::updateCoefficients()
{
    if (m_sampleRate > 0 && (m_releaseMs != m_lastReleaseMs || static_cast<uint32_t>(m_sampleRate) != m_lastCoeffSampleRate)) {
        m_releaseCoeff = std::exp(-1.0 / (static_cast<double>(m_releaseMs) * m_sampleRate / 1000.0));
        m_lastReleaseMs = m_releaseMs;
        m_lastCoeffSampleRate = static_cast<uint32_t>(m_sampleRate);
    }
}

void Limiter::applyLimiter(double & left, double & right)
{
    if (m_delayBufferL.empty()) {
        updateBuffers();
    }

    const double ceilingLin = m_ceiling;
    const double targetLevel = m_targetLevel;
    const double postGain = m_postGain;

    const uint32_t size = static_cast<uint32_t>(m_delayBufferL.size());
    const double peak = std::max(std::abs(left), std::abs(right));

    // Maintain a sliding-window maximum of the peak over the whole lookahead buffer using a monotonic
    // decreasing deque. The slot at m_writePos currently holds the sample that is leaving the window.
    if (!maxIndicesEmpty() && maxIndicesFront() == m_writePos) {
        maxIndicesPopFront();
    }
    while (!maxIndicesEmpty() && m_peakBuffer[maxIndicesBack()] <= peak) {
        maxIndicesPopBack();
    }
    m_peakBuffer[m_writePos] = peak;
    m_delayBufferL[m_writePos] = left;
    m_delayBufferR[m_writePos] = right;
    maxIndicesPushBack(m_writePos);

    // The gain is derived from the loudest sample within the lookahead window, so full reduction is reached
    // before the peak reaches the output (instant attack); the gain only eases back up via the release.
    const double windowMax = m_peakBuffer[maxIndicesFront()];
    const double targetGain = windowMax > targetLevel ? targetLevel / windowMax : 1.0;
    if (targetGain < m_envGain) {
        m_envGain = targetGain;
    } else {
        m_envGain = m_releaseCoeff * m_envGain + (1.0 - m_releaseCoeff) * targetGain;
    }
    m_envGain = std::min(1.0, m_envGain);

    // The window holds a peak's gain for lookahead + 1 frames, which is just what the boxcars span,
    // so their average is at that gain by the frame the peak is read out
    m_boxcar1Sum += m_envGain - m_boxcar1[m_boxcar1Pos];
    m_boxcar1[m_boxcar1Pos] = m_envGain;
    m_boxcar1Pos = m_boxcar1Pos + 1 < m_boxcar1.size() ? m_boxcar1Pos + 1 : 0;
    const double boxcar1Out = std::min(1.0, m_boxcar1Sum / static_cast<double>(m_boxcar1.size()));
    m_boxcar2Sum += boxcar1Out - m_boxcar2[m_boxcar2Pos];
    m_boxcar2[m_boxcar2Pos] = boxcar1Out;
    m_boxcar2Pos = m_boxcar2Pos + 1 < m_boxcar2.size() ? m_boxcar2Pos + 1 : 0;
    m_boxcarDriftCounter++;
    if (m_boxcarDriftCounter >= BoxcarDriftResetInterval) {
        m_boxcarDriftCounter = 0;
        m_boxcar1Sum = std::accumulate(m_boxcar1.begin(), m_boxcar1.end(), 0.0);
        m_boxcar2Sum = std::accumulate(m_boxcar2.begin(), m_boxcar2.end(), 0.0);
    }
    m_smoothedGain = std::clamp(m_boxcar2Sum / static_cast<double>(m_boxcar2.size()), 0.0, 1.0);

    if (peak > QuietLevel) {
        m_quietFrames = 0;
    } else if (m_quietFrames < std::numeric_limits<uint32_t>::max()) {
        m_quietFrames++;
    }

    const uint32_t readPos = m_writePos + 1 < size ? m_writePos + 1 : 0;
    double outL = m_delayBufferL[readPos] * m_smoothedGain * postGain;
    double outR = m_delayBufferR[readPos] * m_smoothedGain * postGain;

    m_writePos = readPos;

    // Brickwall backstop: guarantee the output never exceeds the ceiling.
    left = std::clamp(outL, -ceilingLin, ceilingLin);
    right = std::clamp(outR, -ceilingLin, ceilingLin);
}

void Limiter::reset()
{
    m_envGain = 1.0;
    m_smoothedGain = 1.0;
    std::fill(m_boxcar1.begin(), m_boxcar1.end(), 1.0);
    std::fill(m_boxcar2.begin(), m_boxcar2.end(), 1.0);
    m_boxcar1Pos = 0;
    m_boxcar2Pos = 0;
    m_boxcar1Sum = static_cast<double>(m_boxcar1.size());
    m_boxcar2Sum = static_cast<double>(m_boxcar2.size());
    m_boxcarDriftCounter = 0;
    m_quietFrames = std::numeric_limits<uint32_t>::max();
    m_meterEnvGain.store(1.0, std::memory_order_relaxed);
    std::fill(m_delayBufferL.begin(), m_delayBufferL.end(), 0.0);
    std::fill(m_delayBufferR.begin(), m_delayBufferR.end(), 0.0);
    std::fill(m_peakBuffer.begin(), m_peakBuffer.end(), 0.0);
    maxIndicesClear();
    m_writePos = 0;
}

void Limiter::sync()
{
    m_shouldUpdateBuffers.store(true, std::memory_order_release);
}

uint32_t Limiter::lookaheadFramesFor(float lookaheadMs, double sampleRate)
{
    if (sampleRate <= 0.0 || lookaheadMs <= 0.0f) {
        return 0;
    }
    return static_cast<uint32_t>(static_cast<double>(lookaheadMs) * sampleRate / 1000.0);
}

size_t Limiter::latencyFrames(double sampleRate) const
{
    // From the parameter rather than the buffers, so that a render knows it before the first block
    const auto p = parameter(Constants::NahdXml::xmlKeyLookahead().toStdString());
    return lookaheadFramesFor(p ? p->get().value() * 10.0f : m_lookaheadMs, sampleRate);
}

bool Limiter::isSettled() const
{
    // Not while the delay still holds audio, or the gain is still coming back up
    return m_smoothedGain >= SettledGain && m_quietFrames >= m_delayBufferL.size();
}

float Limiter::thresholdPosition(double db)
{
    return static_cast<float>(std::clamp((db + 24.0) / 24.0, 0.0, 1.0));
}

float Limiter::ceilingPosition(double db)
{
    return static_cast<float>(std::clamp((db + 3.0) / 3.0, 0.0, 1.0));
}

float Limiter::releasePosition(double ms)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapExponential(ms, 1.0, 1000.0), 0.0, 1.0));
}

float Limiter::lookaheadPosition(double ms)
{
    return static_cast<float>(std::clamp(ms / 10.0, 0.0, 1.0));
}

const EffectPresetList & Limiter::factoryPresets() const
{
    return LimiterPresets::presets();
}

float Limiter::reductionDb() const
{
    const double envGain = m_meterEnvGain.load(std::memory_order_relaxed);
    if (envGain >= 1.0) {
        return 0.0f;
    }
    const double db = Utils::Dsp::linearToDb(static_cast<float>(envGain));
    return std::abs(db) < 1.0e-15 ? 0.0f : static_cast<float>(db);
}

void Limiter::syncParameters()
{
    if (const auto p = parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        m_thresholdDb = -24.0f + p->get().value() * 24.0f;
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyCeiling().toStdString()); p) {
        m_ceilingDb = -3.0f + p->get().value() * 3.0f;
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyRelease().toStdString()); p) {
        m_releaseMs = static_cast<float>(ParameterMapper::mapExponential(p->get().value(), 1.0, 1000.0));
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLookahead().toStdString()); p) {
        m_lookaheadMs = p->get().value() * 10.0f;
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyBoost().toStdString()); p) {
        m_boost = p->get().value() > 0.5f;
    }
    // The levels follow the parameters alone, so they are worked out here rather than once a sample
    m_threshold = std::max(1.0e-6, static_cast<double>(Utils::Dsp::dbToLinear(m_thresholdDb)));
    m_ceiling = std::max(1.0e-6, static_cast<double>(Utils::Dsp::dbToLinear(m_ceilingDb)));
    m_targetLevel = m_boost ? m_threshold : std::min(m_threshold, m_ceiling);
    m_postGain = m_boost ? m_ceiling / m_threshold : 1.0;
}

std::string Limiter::typeIdString()
{
    return "3f8c1a2e-6b7d-4e9a-8f0c-2d3e4f5a6b7c";
}

std::string Limiter::type() const
{
    return Constants::RackEffectType::limiter().toStdString();
}

std::string Limiter::typeId() const
{
    return typeIdString();
}

void Limiter::maxIndicesClear()
{
    m_maxHead = 0;
    m_maxCount = 0;
}

bool Limiter::maxIndicesEmpty() const
{
    return !m_maxCount;
}

uint32_t Limiter::maxIndicesFront() const
{
    return m_maxIndices[m_maxHead];
}

uint32_t Limiter::maxIndicesBack() const
{
    const uint32_t capacity = static_cast<uint32_t>(m_maxIndices.size());
    uint32_t index = m_maxHead + m_maxCount - 1;
    if (index >= capacity) {
        index -= capacity;
    }
    return m_maxIndices[index];
}

void Limiter::maxIndicesPopFront()
{
    m_maxHead++;
    if (m_maxHead >= m_maxIndices.size()) {
        m_maxHead = 0;
    }
    m_maxCount--;
}

void Limiter::maxIndicesPopBack()
{
    m_maxCount--;
}

void Limiter::maxIndicesPushBack(uint32_t value)
{
    const uint32_t capacity = static_cast<uint32_t>(m_maxIndices.size());
    if (!capacity || m_maxCount >= capacity) {
        return;
    }
    uint32_t index = m_maxHead + m_maxCount;
    if (index >= capacity) {
        index -= capacity;
    }
    m_maxIndices[index] = value;
    m_maxCount++;
}

std::vector<std::string> Limiter::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyThreshold().toStdString(),
        NahdXml::xmlKeyRelease().toStdString(),
        NahdXml::xmlKeyCeiling().toStdString()
    };
}

} // namespace noteahead
