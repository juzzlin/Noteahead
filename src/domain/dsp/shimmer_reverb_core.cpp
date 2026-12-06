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

#include "shimmer_reverb_core.hpp"

#include "../../common/parameter_mapper.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double TwoPi { 2.0 * std::numbers::pi };
constexpr std::array<double, 8> BaseFdnLengths { 1277.0, 1493.0, 1723.0, 1999.0, 2293.0, 2551.0, 2879.0, 3253.0 };
constexpr std::array<double, 8> InputGainsL { 0.78, -0.71, 0.65, -0.58, 0.53, -0.48, 0.44, -0.40 };
constexpr std::array<double, 8> InputGainsR { -0.76, 0.69, -0.63, 0.56, -0.51, 0.46, -0.42, 0.38 };
constexpr std::array<double, 4> DiffuserLengthsL { 197.0, 149.0, 491.0, 367.0 };
constexpr std::array<double, 4> DiffuserLengthsR { 211.0, 163.0, 523.0, 389.0 };

constexpr double MinSizeScale { 0.4 };
constexpr double MaxSizeScale { 2.8 };
constexpr double MaxPreDelayMs { 250.0 };
constexpr double ModExcursionSeconds { 0.008 };
constexpr double ShimmerWindowSeconds { 0.046 };
constexpr double MinDampingHz { 700.0 };
constexpr double MaxDampingHz { 20000.0 };
constexpr double TankHpHz { 75.0 };
constexpr double ShimmerHpHz { 220.0 };
constexpr double ShimmerLpHz { 8500.0 };
constexpr double QuietFloor { 1.0e-6 };
constexpr double DenormalFloor { 1.0e-15 };

double flushDenormal(double value)
{
    return std::abs(value) < DenormalFloor ? 0.0 : value;
}

} // namespace

double ShimmerReverbCore::FdnLine::read(double delaySamples) const
{
    if (maxCapacity < 4) {
        return 0.0;
    }
    double readPos = static_cast<double>(writePos) - delaySamples;
    const double cap = static_cast<double>(maxCapacity);
    while (readPos < 0.0) {
        readPos += cap;
    }
    while (readPos >= cap) {
        readPos -= cap;
    }
    const uint32_t i0 = static_cast<uint32_t>(readPos) % maxCapacity;
    const uint32_t i1 = (i0 + 1) % maxCapacity;
    const double frac = readPos - std::floor(readPos);
    return buffer[i0] * (1.0 - frac) + buffer[i1] * frac;
}

void ShimmerReverbCore::FdnLine::write(double value)
{
    if (buffer.empty()) {
        return;
    }
    buffer[writePos] = value;
    writePos++;
    if (writePos >= maxCapacity) {
        writePos = 0;
    }
}

void ShimmerReverbCore::FdnLine::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0);
    writePos = 0;
    lpState = 0.0;
    hpState = 0.0;
    hpPrevIn = 0.0;
    lfoStepCounter = 0;
}

double ShimmerReverbCore::Diffuser::process(double input)
{
    if (length == 0 || buffer.empty()) {
        return input;
    }
    const double buffered = buffer[writePos];
    const double out = -input + buffered;
    buffer[writePos] = flushDenormal(input + buffered * coeff);
    writePos++;
    if (writePos >= length) {
        writePos = 0;
    }
    return out;
}

void ShimmerReverbCore::Diffuser::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0);
    writePos = 0;
}

void ShimmerReverbCore::OctaveShifter::allocate(double sampleRate, double startPhase)
{
    windowSamples = std::max(64.0, std::round(sampleRate * ShimmerWindowSeconds));
    capacity = static_cast<uint32_t>(windowSamples) + 16;
    buffer.assign(capacity, 0.0);
    initialPhase = startPhase;
    reset();
}

double ShimmerReverbCore::OctaveShifter::process(double input, double hpCoeff, double lpCoeff)
{
    if (capacity < 8 || buffer.empty()) {
        return 0.0;
    }

    // Band-limit what enters the shimmer loop so subs don't muddy and HF stays glassy
    hpState = flushDenormal(hpCoeff * (hpState + input - hpPrevIn));
    hpPrevIn = input;
    lpState = flushDenormal(lpState + lpCoeff * (hpState - lpState));

    buffer[writePos] = lpState;

    const auto readAtDelay = [this](double delay) {
        double pos = static_cast<double>(writePos) - delay;
        const double cap = static_cast<double>(capacity);
        while (pos < 0.0) {
            pos += cap;
        }
        while (pos >= cap) {
            pos -= cap;
        }
        const uint32_t i0 = static_cast<uint32_t>(pos) % capacity;
        const uint32_t i1 = (i0 + 1) % capacity;
        const double frac = pos - std::floor(pos);
        return buffer[i0] * (1.0 - frac) + buffer[i1] * frac;
    };

    // Dual Hann-windowed taps moving backward in delay by 1 sample/sample (+12 semitones)
    const double p0 = phase;
    double p1 = phase + 0.5;
    if (p1 >= 1.0) {
        p1 -= 1.0;
    }

    const double delay0 = 2.0 + (1.0 - p0) * windowSamples;
    const double delay1 = 2.0 + (1.0 - p1) * windowSamples;
    const double win0 = 0.5 * (1.0 - std::cos(TwoPi * p0));
    const double win1 = 0.5 * (1.0 - std::cos(TwoPi * p1));

    const double out = readAtDelay(delay0) * win0 + readAtDelay(delay1) * win1;

    phase += 1.0 / windowSamples;
    if (phase >= 1.0) {
        phase -= 1.0;
    }

    writePos++;
    if (writePos >= capacity) {
        writePos = 0;
    }

    return out;
}

void ShimmerReverbCore::OctaveShifter::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0);
    writePos = 0;
    phase = initialPhase;
    hpState = 0.0;
    hpPrevIn = 0.0;
    lpState = 0.0;
}

ShimmerReverbCore::ShimmerReverbCore()
{
    for (size_t i = 0; i < NumDelays; i++) {
        const double phase = static_cast<double>(i) * TwoPi / static_cast<double>(NumDelays);
        m_delays[i].lfoSin = std::sin(phase);
        m_delays[i].lfoCos = std::cos(phase);
    }
    allocateBuffers();
    updateCoefficients();
}

void ShimmerReverbCore::setSampleRate(double sampleRate)
{
    DspComponent::setSampleRate(sampleRate);
    allocateBuffers();
    updateGeometry();
    updateCoefficients();
}

void ShimmerReverbCore::setSize(double size)
{
    m_size = std::clamp(size, 0.0, 1.0);
    updateGeometry();
}

void ShimmerReverbCore::setDecay(double decay)
{
    m_decay = std::clamp(decay, 0.0, 1.0);
    updateCoefficients();
}

void ShimmerReverbCore::setDamping(double damping)
{
    m_damping = std::clamp(damping, 0.0, 1.0);
    updateCoefficients();
}

void ShimmerReverbCore::setShimmer(double shimmer)
{
    m_shimmer = std::clamp(shimmer, 0.0, 1.0);
    updateCoefficients();
}

void ShimmerReverbCore::setPreDelayMs(double preDelayMs)
{
    m_preDelayMs = std::clamp(preDelayMs, 0.0, MaxPreDelayMs);
    updateGeometry();
}

void ShimmerReverbCore::setModDepth(double modDepth)
{
    m_modDepth = std::clamp(modDepth, 0.0, 1.0);
}

void ShimmerReverbCore::setModRateHz(double modRateHz)
{
    m_modRateHz = std::clamp(modRateHz, 0.05, 5.0);
    updateCoefficients();
}

void ShimmerReverbCore::setWidth(double width)
{
    m_width = std::clamp(width, 0.0, 2.0);
}

void ShimmerReverbCore::setMix(double mix)
{
    m_mix = std::clamp(mix, 0.0, 1.0);
}

void ShimmerReverbCore::setFreeze(bool freeze)
{
    m_freeze = freeze;
}

void ShimmerReverbCore::allocateBuffers()
{
    const double sr = sampleRate();
    if (sr <= 0.0) {
        return;
    }
    if (std::abs(sr - m_allocatedSampleRate) < 1.0 && !m_delays[0].buffer.empty()) {
        return;
    }
    m_allocatedSampleRate = sr;

    const double rateScale = sr / 44100.0;
    const double maxModSamples = std::ceil(ModExcursionSeconds * sr);

    for (size_t i = 0; i < NumDelays; i++) {
        auto & dl = m_delays[i];
        const uint32_t cap = static_cast<uint32_t>(std::ceil(BaseFdnLengths[i] * rateScale * MaxSizeScale + maxModSamples)) + 16;
        dl.maxCapacity = cap;
        dl.buffer.assign(cap, 0.0);
        dl.modDepthSamples = maxModSamples;
        dl.reset();
    }

    for (size_t i = 0; i < NumDiffusers; i++) {
        const uint32_t lenL = std::max(8u, static_cast<uint32_t>(std::round(DiffuserLengthsL[i] * rateScale)));
        const uint32_t lenR = std::max(8u, static_cast<uint32_t>(std::round(DiffuserLengthsR[i] * rateScale)));
        m_diffusersL[i].length = lenL;
        m_diffusersL[i].buffer.assign(lenL, 0.0);
        m_diffusersL[i].reset();
        m_diffusersR[i].length = lenR;
        m_diffusersR[i].buffer.assign(lenR, 0.0);
        m_diffusersR[i].reset();
    }

    const uint32_t maxPreDelayFrames = static_cast<uint32_t>(std::ceil(MaxPreDelayMs * 0.001 * sr)) + 4;
    m_preDelayBufferL.assign(maxPreDelayFrames, 0.0);
    m_preDelayBufferR.assign(maxPreDelayFrames, 0.0);
    m_preDelayWritePos = 0;

    m_shifterL.allocate(sr, 0.0);
    m_shifterR.allocate(sr, 0.25);

    updateGeometry();
}

void ShimmerReverbCore::updateGeometry()
{
    const double sr = sampleRate();
    if (sr <= 0.0) {
        return;
    }
    const double rateScale = sr / 44100.0;
    const double sizeScale = MinSizeScale + m_size * (MaxSizeScale - MinSizeScale);
    for (size_t i = 0; i < NumDelays; i++) {
        m_delays[i].nominalDelay = BaseFdnLengths[i] * rateScale * sizeScale;
    }
    const uint32_t maxFrames = static_cast<uint32_t>(std::max<size_t>(1, m_preDelayBufferL.size()));
    m_preDelayFrames = std::clamp(static_cast<uint32_t>(std::round(m_preDelayMs * 0.001 * sr)), 1u, maxFrames);
}

void ShimmerReverbCore::updateCoefficients()
{
    const double sr = sampleRate();
    if (sr <= 0.0) {
        return;
    }

    // Shaped decay curve keeps small/medium reverbs responsive and high settings lush
    const double shapedDecay = 1.0 - (1.0 - m_decay) * (1.0 - m_decay);
    m_feedback = 0.58 + shapedDecay * 0.39; // 0.58 .. 0.97

    const double dampPos = 1.0 - m_damping;
    const double dampCorner = std::min(ParameterMapper::mapLogFrequency(dampPos, MinDampingHz, MaxDampingHz), sr * 0.48);
    m_dampingCoeff = std::exp(-TwoPi * dampCorner / sr);

    m_tankHpCoeff = std::exp(-TwoPi * TankHpHz / sr);
    m_shimmerHpCoeff = std::exp(-TwoPi * ShimmerHpHz / sr);
    m_shimmerLpCoeff = 1.0 - std::exp(-TwoPi * std::min(ShimmerLpHz, sr * 0.45) / sr);
    m_shimmerGain = m_shimmer * 0.42;

    const double baseInc = TwoPi * m_modRateHz / sr;
    for (size_t i = 0; i < NumDelays; i++) {
        const double inc = baseInc * (1.0 + 0.03 * static_cast<double>(i));
        m_delays[i].lfoStepSin = std::sin(inc);
        m_delays[i].lfoStepCos = std::cos(inc);
    }
}

void ShimmerReverbCore::processSample(double & left, double & right)
{
    if (sampleRate() <= 0.0 || m_delays[0].buffer.empty()) {
        return;
    }

    const double dryL = left;
    const double dryR = right;
    const double dryMag = std::max(std::abs(dryL), std::abs(dryR));

    if (m_mix <= 1.0e-4 && m_quietFrames >= SettledQuietFrames) {
        return;
    }

    // Stereo pre-delay
    double inL = dryL;
    double inR = dryR;
    if (!m_preDelayBufferL.empty()) {
        const uint32_t cap = static_cast<uint32_t>(m_preDelayBufferL.size());
        const uint32_t readPos = (m_preDelayWritePos + cap - (m_preDelayFrames % cap)) % cap;
        inL = m_preDelayBufferL[readPos];
        inR = m_preDelayBufferR[readPos];
        m_preDelayBufferL[m_preDelayWritePos] = dryL;
        m_preDelayBufferR[m_preDelayWritePos] = dryR;
        m_preDelayWritePos = (m_preDelayWritePos + 1) % cap;
    }

    // Mix delayed input + shimmer octave feedback (cross-injected for stereo bloom). Frozen, the
    // tank is lossless, so the octave is kept out too: fed into it, the loop gain went above one
    // and the held tail climbed until the soft ceiling caught it.
    const double effFreezeScale = m_freeze ? 0.0 : 1.0;
    const double effShimmerGain = m_freeze ? 0.0 : m_shimmerGain;
    double diffL = inL * effFreezeScale + m_shimmerFeedR * effShimmerGain;
    double diffR = inR * effFreezeScale + m_shimmerFeedL * effShimmerGain;

    for (size_t i = 0; i < NumDiffusers; i++) {
        diffL = m_diffusersL[i].process(diffL);
        diffR = m_diffusersR[i].process(diffR);
    }

    // Modulated reads from the 8 FDN lines
    std::array<double, NumDelays> outs {};
    for (size_t i = 0; i < NumDelays; i++) {
        auto & dl = m_delays[i];
        const double displacement = m_modDepth * dl.modDepthSamples * dl.lfoSin;
        const double delaySamples = std::clamp(dl.nominalDelay + displacement, 1.0, static_cast<double>(dl.maxCapacity) - 2.0);
        outs[i] = dl.read(delaySamples);

        const double nextSin = dl.lfoSin * dl.lfoStepCos + dl.lfoCos * dl.lfoStepSin;
        const double nextCos = dl.lfoCos * dl.lfoStepCos - dl.lfoSin * dl.lfoStepSin;
        dl.lfoSin = nextSin;
        dl.lfoCos = nextCos;
        if (++dl.lfoStepCounter >= 4096) {
            dl.lfoStepCounter = 0;
            const double invMag = 1.5 - 0.5 * (dl.lfoSin * dl.lfoSin + dl.lfoCos * dl.lfoCos);
            dl.lfoSin *= invMag;
            dl.lfoCos *= invMag;
        }
    }

    // Loop damping, sub-cleanup HPF, and Householder matrix reflection
    const double effFeedback = m_freeze ? 0.999 : m_feedback;
    const double effDamping = m_freeze ? 0.0 : m_dampingCoeff;
    std::array<double, NumDelays> feedbackSignals {};
    double sum = 0.0;
    for (size_t i = 0; i < NumDelays; i++) {
        auto & dl = m_delays[i];
        dl.lpState = flushDenormal(outs[i] + effDamping * (dl.lpState - outs[i]));
        double conditioned = dl.lpState;
        if (!m_freeze) {
            dl.hpState = flushDenormal(m_tankHpCoeff * (dl.hpState + conditioned - dl.hpPrevIn));
            dl.hpPrevIn = conditioned;
            conditioned = dl.hpState;
        }
        // Soft ceiling keeps combined decay + shimmer strictly bounded
        conditioned = 2.5 * std::tanh(conditioned * 0.4);
        feedbackSignals[i] = conditioned;
        sum += conditioned;
    }

    const double average = sum * (2.0 / static_cast<double>(NumDelays));
    for (size_t i = 0; i < NumDelays; i++) {
        const double mixed = feedbackSignals[i] - average;
        const double inject = 0.5 * (diffL * InputGainsL[i] + diffR * InputGainsR[i]);
        m_delays[i].write(flushDenormal(inject + mixed * effFeedback));
    }

    double wetL = (outs[0] - outs[2] + outs[4] - outs[6]) * 0.25;
    double wetR = (outs[1] - outs[3] + outs[5] - outs[7]) * 0.25;

    // Generate +12 semitone shimmer from FDN wet taps for next feedback cycle
    const double tapL = m_shifterL.process(wetL, m_shimmerHpCoeff, m_shimmerLpCoeff);
    const double tapR = m_shifterR.process(wetR, m_shimmerHpCoeff, m_shimmerLpCoeff);
    m_shimmerFeedL = flushDenormal(1.8 * std::tanh(tapL * 0.55));
    m_shimmerFeedR = flushDenormal(1.8 * std::tanh(tapR * 0.55));

    // Stereo width on the wet return
    const double mid = 0.5 * (wetL + wetR);
    const double side = 0.5 * (wetL - wetR) * m_width;
    wetL = mid + side;
    wetR = mid - side;

    const double wetPeak = std::max(std::abs(wetL), std::abs(wetR));
    if (dryMag < QuietFloor && wetPeak < QuietFloor && std::abs(sum) < QuietFloor) {
        if (m_quietFrames < SettledQuietFrames) {
            m_quietFrames++;
        }
    } else {
        m_quietFrames = 0;
    }

    // Additive-friendly mix blend: keeps full dry punch below ~50%, fades dry cleanly near 100%
    const double dryGain = m_mix <= 0.5 ? 1.0 : std::cos((m_mix - 0.5) * std::numbers::pi);
    left = dryL * dryGain + wetL * m_mix;
    right = dryR * dryGain + wetR * m_mix;
}

bool ShimmerReverbCore::isSettled() const
{
    return m_quietFrames >= SettledQuietFrames;
}

void ShimmerReverbCore::reset()
{
    for (size_t i = 0; i < NumDelays; i++) {
        m_delays[i].reset();
        const double phase = static_cast<double>(i) * TwoPi / static_cast<double>(NumDelays);
        m_delays[i].lfoSin = std::sin(phase);
        m_delays[i].lfoCos = std::cos(phase);
    }
    for (size_t i = 0; i < NumDiffusers; i++) {
        m_diffusersL[i].reset();
        m_diffusersR[i].reset();
    }
    std::fill(m_preDelayBufferL.begin(), m_preDelayBufferL.end(), 0.0);
    std::fill(m_preDelayBufferR.begin(), m_preDelayBufferR.end(), 0.0);
    m_preDelayWritePos = 0;
    m_shifterL.reset();
    m_shifterR.reset();
    m_shimmerFeedL = 0.0;
    m_shimmerFeedR = 0.0;
    m_quietFrames = SettledQuietFrames;
}

} // namespace noteahead
