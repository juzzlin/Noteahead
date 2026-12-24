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

#include "delay.hpp"

#include "delay_presets.hpp"

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/dsp/audio_context.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

Delay::Delay()
{
    m_fbLpfL.setMode(CascadedSvf::Mode::LowPass);
    m_fbLpfR.setMode(CascadedSvf::Mode::LowPass);
    m_fbHpfL.setMode(CascadedSvf::Mode::HighPass);
    m_fbHpfR.setMode(CascadedSvf::Mode::HighPass);

    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayType().toStdString(), 0.0f, 0, 3, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayTime().toStdString(), 0.05f, 0, 10000, 500 }); // 500 ms of ten seconds
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayFeedback().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayDepth().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayMix().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelaySync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString(), 0.25f, 0, 10000, 2500, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString(), 0.0f, 0, 10000, 0, 100 });
}

std::string Delay::mixParameterKey() const
{
    return Constants::NahdXml::xmlKeyDelayMix().toStdString();
}

const EffectPresetList & Delay::factoryPresets() const
{
    return DelayPresets::presets();
}

void Delay::sync()
{
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayType().toStdString()); p) {
        m_type = static_cast<Type>(p->get().xmlValue());
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()); p) {
        m_time = p->get().value() * 10.0;
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayFeedback().toStdString()); p) {
        m_feedback = p->get().value();
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayDepth().toStdString()); p) {
        m_depth = p->get().value();
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayMix().toStdString()); p) {
        m_mix = p->get().value();
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelaySync().toStdString()); p) {
        m_sync = p->get().value() > 0.5;
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString()); p) {
        m_syncDivision = p->get().value();
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString()); p) {
        m_feedbackLpfCutoff = p->get().value();
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString()); p) {
        m_feedbackHpfCutoff = p->get().value();
    }

    updateFilters();
}

void Delay::processSample(double & left, double & right)
{
    if (m_bufferL.empty()) {
        return;
    }

    // Ensure filters are updated even if process(AudioContext&) wasn't called (e.g. per-sample usage)
    updateFilters();

    const double delaySamples = calculateDelaySamples();

    // 1. Read from buffers (this is our WET signal)
    double outL = readFromBuffer(m_bufferL, delaySamples);
    double outR = readFromBuffer(m_bufferR, delaySamples);

    // 2. Feedback and Character Processing
    double fbL = outL;
    double fbR = outR;

    // 3. Routing and Write-back
    updateWriteBuffer(left, right, fbL, fbR, outL, outR);

    // 4. Mix
    applyMix(left, right, outL, outR);
}

void Delay::updateFilters()
{
    m_fbLpfL.setCutoff(effectiveFeedbackLpf());
    m_fbLpfR.setCutoff(effectiveFeedbackLpf());
    m_fbHpfL.setCutoff(std::max(0.001, effectiveFeedbackHpf()));
    m_fbHpfR.setCutoff(std::max(0.001, effectiveFeedbackHpf()));
}

void Delay::updateWriteBuffer(double inputL, double inputR, double fbL, double fbR, double & outL, double & outR)
{
    const size_t bufSize = m_bufferL.size();
    double writeL = inputL;
    double writeR = inputR;

    // Feedback scales the recirculated signal only. Scaling the input along with it, as this used
    // to, put the first echo at feedback times the input instead of at the input: the delay was
    // quietest exactly where it was shortest, and a loud single repeat could not be set at all.
    if (m_type == Type::PingPong) {
        // Ping-Pong: Depth controls stereo width/bounce amount.
        const double inL = inputL + inputR * (1.0 - m_depth);
        const double inR = inputR * (1.0 - m_depth);
        writeL = inL + fbR * m_feedback;
        writeR = inR + fbL * m_feedback;
    } else if (m_type == Type::Mono) {
        // Sum input and feedback to mono delay line
        const double monoInput = (inputL + inputR) * 0.5;
        const double monoFb = (fbL + fbR) * 0.5;
        writeL = writeR = monoInput + monoFb * m_feedback;
        outL = outR = (outL + outR) * 0.5;
    } else {
        // Normal Stereo
        writeL = inputL + fbL * m_feedback;
        writeR = inputR + fbR * m_feedback;
    }

    applyTapeSaturation(writeL, writeR);
    applyFeedbackFilters(writeL, writeR);

    // Whatever goes into the line, feedback included, keeps it alive. Counted rather than scanned:
    // the line is long enough that reading it through on every block would cost more than the delay
    // itself.
    constexpr double silenceThreshold = 1.0e-9;
    if (std::abs(writeL) > silenceThreshold || std::abs(writeR) > silenceThreshold) {
        m_silentWriteFrames = 0;
    } else if (m_silentWriteFrames < bufSize) {
        m_silentWriteFrames++;
    }

    m_bufferL[m_writePos] = writeL;
    m_bufferR[m_writePos] = writeR;

    m_writePos = (m_writePos + 1) % bufSize;
}

double Delay::calculateDelaySamples() const
{
    const size_t bufSize = m_bufferL.size();
    if (bufSize < 2) {
        return 0.0;
    }
    const double delayTime = m_sync ? (60.0 / static_cast<double>(bpm())) * m_syncDivision * 4.0 : m_time;
    const uint32_t sampleRate = static_cast<uint32_t>(m_sampleRate);
    return std::clamp(delayTime * sampleRate, 1.0, static_cast<double>(bufSize - 2));
}

double Delay::readFromBuffer(const std::vector<double> & buffer, double delay) const
{
    const size_t bufSize = buffer.size();
    const double bufSizeD = static_cast<double>(bufSize);
    double readPos = static_cast<double>(m_writePos) - delay;
    while (readPos < 0.0) {
        readPos += bufSizeD;
    }
    while (readPos >= bufSizeD) {
        readPos -= bufSizeD;
    }

    const size_t i0 = static_cast<size_t>(readPos) % bufSize;
    const size_t i1 = (i0 + 1) % bufSize;
    const double frac = readPos - static_cast<double>(i0);

    return buffer[i0] * (1.0 - frac) + buffer[i1] * frac;
}

void Delay::applyFeedbackFilters(double & fbL, double & fbR)
{
    // Kept running while modulated even at the stops, so a sweep across them does not switch a
    // filter in with whatever it was left holding.
    if (effectiveFeedbackLpf() < 0.999 || m_feedbackLpfModulation != 0.0) {
        fbL = m_fbLpfL.process(fbL);
        fbR = m_fbLpfR.process(fbR);
    }
    if (effectiveFeedbackHpf() > 0.001 || m_feedbackHpfModulation != 0.0) {
        fbL = m_fbHpfL.process(fbL);
        fbR = m_fbHpfR.process(fbR);
    }
}

std::string Delay::typeIdString()
{
    return "7c2e3d0a-4f6b-4b2a-8c1d-1a2b3c4d5e6f";
}

std::string Delay::type() const
{
    return Constants::RackEffectType::delay().toStdString();
}

std::string Delay::typeId() const
{
    return typeIdString();
}

void Delay::applyTapeSaturation(double & fbL, double & fbR)
{
    if (m_type != Type::Tape) {
        return;
    }

    // Tape: Dark, saturated, slightly compressed. Depth controls saturation.
    m_lpStateL += 0.2 * (fbL - m_lpStateL);
    m_lpStateR += 0.2 * (fbR - m_lpStateR);

    const double saturation = 1.0 + (m_depth * 2.0);
    fbL = std::tanh(m_lpStateL * saturation);
    fbR = std::tanh(m_lpStateR * saturation);

    // Denormal protection for feedback states
    if (std::abs(m_lpStateL) < 1.0e-15) {
        m_lpStateL = 0.0;
    }
    if (std::abs(m_lpStateR) < 1.0e-15) {
        m_lpStateR = 0.0;
    }
}

void Delay::applyMix(double & left, double & right, double outL, double outR) const
{
    if (m_mix <= Constants::minEffectLevel()) {
        return;
    }

    // On a send bus the dry has to survive whole, so that the difference the bus takes back is the
    // echoes alone. The wet then spans the whole control instead of reaching its maximum halfway up
    // it, which is what left the top half of the travel doing nothing but cancelling the source.
    if (sendMode()) {
        left += outL * m_mix;
        right += outR * m_mix;
        return;
    }

    // Mix: Use a unity-dry crossfade strategy (0% to 50% Dry is 100%, Wet fades in)
    const double dry = std::clamp(2.0 * (1.0 - m_mix), 0.0, 1.0);
    const double wet = std::clamp(2.0 * m_mix, 0.0, 1.0);
    left = left * dry + outL * wet;
    right = right * dry + outR * wet;
}

void Delay::processBlock(AudioContext & context)
{
    const auto sampleRate = static_cast<uint32_t>(m_sampleRate);
    if ((sampleRate != m_lastSampleRate || m_bufferL.empty()) && sampleRate > 0) {
        updateBuffers(sampleRate);
        m_lastSampleRate = sampleRate;
        m_fbLpfL.setSampleRate(m_sampleRate);
        m_fbLpfR.setSampleRate(m_sampleRate);
        m_fbHpfL.setSampleRate(m_sampleRate);
        m_fbHpfR.setSampleRate(m_sampleRate);
    }

    updateFilters();

    for (uint32_t i = 0; i < context.frameCount; i++) {
        processSample(context.buffer[i * 2], context.buffer[i * 2 + 1]);
    }
}

void Delay::setSampleRate(double sampleRate)
{
    if (std::abs(m_sampleRate - sampleRate) > 0.1 || m_bufferL.empty()) {
        DspComponent::setSampleRate(sampleRate);
        const auto rate = static_cast<uint32_t>(m_sampleRate);
        updateBuffers(rate);
        m_lastSampleRate = rate;
        m_fbLpfL.setSampleRate(m_sampleRate);
        m_fbLpfR.setSampleRate(m_sampleRate);
        m_fbHpfL.setSampleRate(m_sampleRate);
        m_fbHpfR.setSampleRate(m_sampleRate);

        updateFilters();
    }
}

void Delay::reset()
{
    std::fill(m_bufferL.begin(), m_bufferL.end(), 0.0);
    std::fill(m_bufferR.begin(), m_bufferR.end(), 0.0);
    m_lpStateL = m_lpStateR = 0.0;
    m_hpStateL = m_hpStateR = 0.0;
    m_fbLpfL.reset();
    m_fbLpfR.reset();
    m_fbHpfL.reset();
    m_fbHpfR.reset();
    m_silentWriteFrames = m_bufferL.size();
}

bool Delay::isSettled() const
{
    return m_silentWriteFrames >= m_bufferL.size();
}

void Delay::setType(Type type)
{
    m_type = type;
}

void Delay::setTime(double seconds)
{
    m_time = std::clamp(seconds, 0.001, 10.0);
}

void Delay::setFeedback(double feedback)
{
    m_feedback = std::clamp(feedback, 0.0, 1.0);
}

void Delay::setDepth(double depth)
{
    m_depth = std::clamp(depth, 0.0, 1.0);
}

void Delay::setMix(double mix)
{
    m_mix = std::clamp(mix, 0.0, 1.0);
}

void Delay::setSync(bool sync)
{
    m_sync = sync;
}

void Delay::setSyncDivision(double division)
{
    m_syncDivision = division;
}

void Delay::setFeedbackLpf(double cutoff)
{
    m_feedbackLpfCutoff = std::clamp(cutoff, 0.0, 1.0);
}

double Delay::feedbackLpf() const
{
    return m_feedbackLpfCutoff;
}

void Delay::setFeedbackHpf(double cutoff)
{
    m_feedbackHpfCutoff = std::clamp(cutoff, 0.0, 1.0);
}

double Delay::feedbackHpf() const
{
    return m_feedbackHpfCutoff;
}

void Delay::setFeedbackLpfModulation(double offset)
{
    m_feedbackLpfModulation = offset;
}

void Delay::setFeedbackHpfModulation(double offset)
{
    m_feedbackHpfModulation = offset;
}

double Delay::effectiveFeedbackLpf() const
{
    return std::clamp(m_feedbackLpfCutoff + m_feedbackLpfModulation, 0.0, 1.0);
}

double Delay::effectiveFeedbackHpf() const
{
    return std::clamp(m_feedbackHpfCutoff + m_feedbackHpfModulation, 0.0, 1.0);
}

void Delay::updateBuffers(uint32_t sampleRate)
{
    size_t size = static_cast<size_t>(sampleRate * 10); // 10 seconds max
    m_bufferL.assign(size, 0.0);
    m_bufferR.assign(size, 0.0);
    m_writePos = 0;
}

std::vector<std::string> Delay::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyDelayFeedback().toStdString(),
        NahdXml::xmlKeyDelayMix().toStdString(),
        NahdXml::xmlKeyDelayTime().toStdString(),
        NahdXml::xmlKeyDelayFeedbackLpf().toStdString(),
        NahdXml::xmlKeyDelayFeedbackHpf().toStdString(),
        NahdXml::xmlKeyDelayDepth().toStdString()
    };
}

} // namespace noteahead
