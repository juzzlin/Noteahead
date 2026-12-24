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

#include "reverb_random_hall.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "reverb_random_hall_keys.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double MinSizeMeters { 15.0 };
constexpr double MaxSizeMeters { 60.0 };
constexpr double RefSizeMeters { 32.0 };
constexpr double MinDecaySeconds { 0.3 };
constexpr double MaxDecaySeconds { 25.0 };
constexpr double MinBassMultiply { 0.2 };
constexpr double MaxBassMultiply { 2.0 };
constexpr double MinCrossoverHz { 100.0 };
constexpr double MaxCrossoverHz { 2000.0 };
constexpr double MinDampingHz { 1000.0 };
constexpr double MaxDampingHz { 20000.0 };
constexpr double MaxPreDelayMs { 250.0 };
constexpr double MinSpreadMs { 15.0 };
constexpr double MaxSpreadMs { 160.0 };
constexpr double MinSpinHz { 0.15 };
constexpr double MaxSpinHz { 4.0 };
constexpr double MaxWanderMs { 1.4 };
constexpr double MinLowCutHz { 20.0 };
constexpr double MaxLowCutHz { 1000.0 };
constexpr double MinHighCutHz { 1000.0 };
constexpr double MaxHighCutHz { 20000.0 };
constexpr double FilterQ { 0.70710678 };
constexpr double VintageCutoffHz { 14500.0 };
constexpr double SettledLevel { 1e-5 };

constexpr std::array<double, 4> InDiffuserMsL { 4.13, 6.31, 9.71, 13.93 };
constexpr std::array<double, 4> InDiffuserMsR { 4.71, 7.13, 10.91, 15.17 };
constexpr std::array<double, 4> TankAllpassMs { 17.3, 21.1, 25.7, 30.7 };
constexpr std::array<double, 4> TankDelayMs { 43.1, 53.7, 67.3, 82.9 };

constexpr std::array<double, 6> EarlyTapMsL { 11.2, 23.7, 38.4, 54.1, 71.8, 88.3 };
constexpr std::array<double, 6> EarlyTapMsR { 14.6, 28.9, 43.2, 59.6, 77.1, 93.4 };

std::string key(const QString & name)
{
    return name.toStdString();
}

double hermite(double xm1, double x0, double x1, double x2, double t)
{
    const double c1 { 0.5 * (x1 - xm1) };
    const double c2 { xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2 };
    const double c3 { 0.5 * (x2 - xm1) + 1.5 * (x0 - x1) };
    return ((c3 * t + c2) * t + c1) * t + x0;
}

//! Subtle 16-bit gain-ranging quantization reminiscent of classic 480L converters.
double gainRange16Bit(double value)
{
    const double mag { std::abs(value) };
    if (mag < 1e-9) {
        return 0.0;
    }
    const double shift { std::clamp(std::floor(-std::log2(mag)), 0.0, 4.0) };
    const double step { 1.0 / (32768.0 * std::pow(2.0, shift)) };
    return std::round(value / step) * step;
}

} // namespace

void ReverbRandomHall::CircularDelay::allocate(size_t samples)
{
    const size_t len { std::max<size_t>(16, samples + 8) };
    buffer.assign(len, 0.0);
    writePos = 0;
}

void ReverbRandomHall::CircularDelay::write(double sample)
{
    if (buffer.empty()) {
        return;
    }
    buffer[writePos] = sample;
    writePos++;
    if (writePos >= buffer.size()) {
        writePos = 0;
    }
}

double ReverbRandomHall::CircularDelay::readLinear(double delaySamples) const
{
    if (buffer.empty()) {
        return 0.0;
    }
    const double n { static_cast<double>(buffer.size()) };
    const double clampedDelay { std::clamp(delaySamples, 1.0, n - 4.0) };
    double pos { static_cast<double>(writePos) - clampedDelay };
    while (pos < 0.0) {
        pos += n;
    }
    while (pos >= n) {
        pos -= n;
    }
    const auto i0 { static_cast<size_t>(pos) };
    const size_t i1 { (i0 + 1 < buffer.size()) ? i0 + 1 : 0 };
    const double frac { pos - static_cast<double>(i0) };
    return buffer[i0] + (buffer[i1] - buffer[i0]) * frac;
}

double ReverbRandomHall::CircularDelay::readHermite(double delaySamples) const
{
    if (buffer.empty()) {
        return 0.0;
    }
    const size_t size { buffer.size() };
    const double n { static_cast<double>(size) };
    const double clampedDelay { std::clamp(delaySamples, 1.0, n - 4.0) };
    double pos { static_cast<double>(writePos) - clampedDelay };
    while (pos < 0.0) {
        pos += n;
    }
    while (pos >= n) {
        pos -= n;
    }
    const auto i0 { static_cast<size_t>(pos) };
    const size_t im1 { (i0 + size - 1) % size };
    const size_t i1 { (i0 + 1) % size };
    const size_t i2 { (i0 + 2) % size };
    const double frac { pos - static_cast<double>(i0) };
    return hermite(buffer[im1], buffer[i0], buffer[i1], buffer[i2], frac);
}

void ReverbRandomHall::CircularDelay::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0);
    writePos = 0;
}

double ReverbRandomHall::AllpassStage::process(double input, double modSamples)
{
    const double targetDelay { std::max(2.0, lengthSamples + modSamples) };
    const double delayed { delay.readHermite(targetDelay) };
    const double v { input + coeff * delayed };
    delay.write(v);
    return delayed - coeff * v;
}

void ReverbRandomHall::AllpassStage::reset()
{
    delay.reset();
}

void ReverbRandomHall::RandomModulator::configure(double rateHz, double sampleRate)
{
    const double clampedRate { std::clamp(rateHz, 0.05, 10.0) };
    const double sr { std::max(1.0, sampleRate) };
    alpha = std::clamp(1.0 - std::exp(-2.0 * std::numbers::pi * clampedRate / sr), 1e-6, 0.5);
    normGain = std::min(120.0, 2.0 / std::sqrt(alpha));
}

double ReverbRandomHall::RandomModulator::next()
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    const double white { (static_cast<double>(state) / 4294967295.0 * 2.0 - 1.0) * 1.7320508 };
    lp1 += alpha * (white - lp1);
    lp2 += alpha * (lp1 - lp2);
    return std::tanh(lp2 * normGain * 0.75);
}

void ReverbRandomHall::RandomModulator::reset()
{
    state = (seed != 0u) ? seed : 1u;
    lp1 = 0.0;
    lp2 = 0.0;
}

void ReverbRandomHall::TankBranch::reset()
{
    diffuser.reset();
    delay.reset();
    bassSplit.reset();
    hfDamp.reset();
    modAllpass.reset();
    modDelay.reset();
    state = 0.0;
}

ReverbRandomHall::ReverbRandomHall()
{
    namespace C = Constants::NahdXml;
    using Display = ParameterDisplay;

    const auto continuous { [this](const QString & name, float position) {
        addParameter(Parameter { key(name), position, 0, 10000, static_cast<int>(std::lround(position * 10000.0f)), 100 });
    } };

    continuous(C::xmlKeySize(), sizePosition(32.0));
    continuous(C::xmlKeyPreDelay(), preDelayPosition(24.0));
    continuous(C::xmlKeyShape(), 0.35f);
    continuous(C::xmlKeySpread(), 0.50f);
    continuous(C::xmlKeyDecay(), decayPosition(2.4));
    continuous(C::xmlKeyBassMultiply(), bassMultiplyPosition(1.25));
    continuous(C::xmlKeyCrossoverFreq(0), crossoverPosition(450.0));
    continuous(C::xmlKeyDamping(), dampingPosition(6500.0));
    continuous(C::xmlKeyDiffusion(), 0.78f);
    continuous(C::xmlKeySpin(), 0.45f);
    continuous(C::xmlKeyWander(), 0.50f);
    continuous(C::xmlKeyDepth(), 0.65f);
    continuous(C::xmlKeyWidth(), 1.0f);
    continuous(C::xmlKeyHpfCutoff(), 0.0f);
    continuous(C::xmlKeyLpfCutoff(), 1.0f);
    addParameter(Parameter { key(C::xmlKeyVintage()), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addMixParameter(0.28f, MixLaw::Additive, 0, 10000, 100);
    addSoloParameter();

    const auto describe { [this](const QString & name, Display display) {
        setParameterDisplay(key(name), std::move(display));
    } };
    describe(C::xmlKeySize(), { .mapping = Display::Mapping::Value, .unit = "m", .min = MinSizeMeters, .max = MaxSizeMeters, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Size") });
    describe(C::xmlKeyPreDelay(), { .mapping = Display::Mapping::Value, .unit = "ms", .min = 0.0, .max = MaxPreDelayMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pre-Delay") });
    describe(C::xmlKeyShape(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Shape") });
    describe(C::xmlKeySpread(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Spread") });
    describe(C::xmlKeyDecay(), { .mapping = Display::Mapping::Exponential, .unit = "s", .min = MinDecaySeconds, .max = MaxDecaySeconds, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Decay") });
    describe(C::xmlKeyBassMultiply(), { .mapping = Display::Mapping::Value, .unit = "x", .min = MinBassMultiply, .max = MaxBassMultiply, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Bass Multiply") });
    describe(C::xmlKeyCrossoverFreq(0), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = MinCrossoverHz, .max = MaxCrossoverHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Crossover") });
    describe(C::xmlKeyDamping(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = MinDampingHz, .max = MaxDampingHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "HF Damping") });
    describe(C::xmlKeyDiffusion(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Diffusion") });
    describe(C::xmlKeySpin(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Spin") });
    describe(C::xmlKeyWander(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Wander") });
    describe(C::xmlKeyDepth(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Depth") });
    describe(C::xmlKeyWidth(), { .unit = "%", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Width") });
    describe(C::xmlKeyHpfCutoff(), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = MinLowCutHz, .max = MaxLowCutHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Low Cut") });
    describe(C::xmlKeyLpfCutoff(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = MinHighCutHz, .max = MaxHighCutHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "High Cut") });
    describe(C::xmlKeyVintage(), { .unit = {}, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Vintage") });

    // Distinct prime PRNG seeds per branch & modulator for full stereo/modal decorrelation
    static constexpr std::array<uint32_t, NumBranches> AllpassSeeds { 0x9e3779b1u, 0x85ebca77u, 0xc2b2ae3du, 0x27d4eb2fu };
    static constexpr std::array<uint32_t, NumBranches> DelaySeeds { 0x165667b1u, 0xd6e8feb9u, 0xa24baed5u, 0x4fb8e639u };
    for (size_t i = 0; i < NumBranches; i++) {
        m_branches[i].modAllpass.seed = AllpassSeeds[i];
        m_branches[i].modDelay.seed = DelaySeeds[i];
    }

    updateSampleRate();
    syncParameters();
    reset();
}

std::string ReverbRandomHall::typeIdString()
{
    return Constants::RackEffectType::reverbRandomHall().toStdString();
}

std::string ReverbRandomHall::type() const
{
    return typeIdString();
}

std::string ReverbRandomHall::typeId() const
{
    return typeIdString();
}

std::vector<std::string> ReverbRandomHall::modulationPriority() const
{
    namespace C = Constants::NahdXml;
    return {
        key(C::xmlKeyMix()),
        key(C::xmlKeyDecay()),
        key(C::xmlKeySize()),
        key(C::xmlKeyDamping()),
        key(C::xmlKeyPreDelay()),
        key(C::xmlKeyWander()),
        key(C::xmlKeySpin()),
        key(C::xmlKeyDepth()),
        key(C::xmlKeyWidth()),
    };
}

double ReverbRandomHall::sizeMeters(float position)
{
    return MinSizeMeters + std::clamp(static_cast<double>(position), 0.0, 1.0) * (MaxSizeMeters - MinSizeMeters);
}

float ReverbRandomHall::sizePosition(double meters)
{
    return static_cast<float>(std::clamp((meters - MinSizeMeters) / (MaxSizeMeters - MinSizeMeters), 0.0, 1.0));
}

double ReverbRandomHall::decaySeconds(float position)
{
    return ParameterMapper::mapExponential(std::clamp(static_cast<double>(position), 0.0, 1.0), MinDecaySeconds, MaxDecaySeconds);
}

float ReverbRandomHall::decayPosition(double seconds)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapExponential(seconds, MinDecaySeconds, MaxDecaySeconds), 0.0, 1.0));
}

double ReverbRandomHall::bassMultiplyFactor(float position)
{
    return MinBassMultiply + std::clamp(static_cast<double>(position), 0.0, 1.0) * (MaxBassMultiply - MinBassMultiply);
}

float ReverbRandomHall::bassMultiplyPosition(double factor)
{
    return static_cast<float>(std::clamp((factor - MinBassMultiply) / (MaxBassMultiply - MinBassMultiply), 0.0, 1.0));
}

double ReverbRandomHall::crossoverHz(float position)
{
    return ParameterMapper::mapLogFrequency(std::clamp(static_cast<double>(position), 0.0, 1.0), MinCrossoverHz, MaxCrossoverHz);
}

float ReverbRandomHall::crossoverPosition(double hz)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapLogFrequency(hz, MinCrossoverHz, MaxCrossoverHz), 0.0, 1.0));
}

double ReverbRandomHall::dampingHz(float position)
{
    return ParameterMapper::mapLogFrequency(std::clamp(static_cast<double>(position), 0.0, 1.0), MinDampingHz, MaxDampingHz);
}

float ReverbRandomHall::dampingPosition(double hz)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapLogFrequency(hz, MinDampingHz, MaxDampingHz), 0.0, 1.0));
}

double ReverbRandomHall::preDelayMs(float position)
{
    return std::clamp(static_cast<double>(position), 0.0, 1.0) * MaxPreDelayMs;
}

float ReverbRandomHall::preDelayPosition(double ms)
{
    return static_cast<float>(std::clamp(ms / MaxPreDelayMs, 0.0, 1.0));
}

double ReverbRandomHall::lowCutHz(float position)
{
    return ParameterMapper::mapLogFrequency(std::clamp(static_cast<double>(position), 0.0, 1.0), MinLowCutHz, MaxLowCutHz);
}

float ReverbRandomHall::lowCutPosition(double hz)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapLogFrequency(hz, MinLowCutHz, MaxLowCutHz), 0.0, 1.0));
}

double ReverbRandomHall::highCutHz(float position)
{
    return ParameterMapper::mapLogFrequency(std::clamp(static_cast<double>(position), 0.0, 1.0), MinHighCutHz, MaxHighCutHz);
}

float ReverbRandomHall::highCutPosition(double hz)
{
    return static_cast<float>(std::clamp(ParameterMapper::unmapLogFrequency(hz, MinHighCutHz, MaxHighCutHz), 0.0, 1.0));
}

void ReverbRandomHall::updateSampleRate()
{
    const double sr { std::max(8000.0, sampleRate()) };
    m_lastSampleRate = static_cast<uint32_t>(std::lround(sr));

    const double maxScale { MaxSizeMeters / RefSizeMeters };
    const size_t maxPreSamples { static_cast<size_t>(std::ceil((MaxPreDelayMs + 120.0 * maxScale) * 0.001 * sr)) };
    const size_t maxSpreadSamples { static_cast<size_t>(std::ceil(MaxSpreadMs * 0.001 * sr)) };
    m_preDelayL.allocate(maxPreSamples);
    m_preDelayR.allocate(maxPreSamples);
    m_spreadDelayL.allocate(maxSpreadSamples);
    m_spreadDelayR.allocate(maxSpreadSamples);

    const size_t maxInDiff { static_cast<size_t>(std::ceil(20.0 * maxScale * 0.001 * sr)) };
    for (size_t i = 0; i < NumInputDiffusers; i++) {
        m_inDiffusersL[i].delay.allocate(maxInDiff);
        m_inDiffusersR[i].delay.allocate(maxInDiff);
    }

    const double maxModSamples { MaxWanderMs * 0.001 * sr };
    for (size_t i = 0; i < NumBranches; i++) {
        const size_t apLen { static_cast<size_t>(std::ceil(TankAllpassMs[i] * maxScale * 0.001 * sr + maxModSamples)) };
        const size_t dlLen { static_cast<size_t>(std::ceil(TankDelayMs[i] * maxScale * 0.001 * sr + maxModSamples)) };
        m_branches[i].diffuser.delay.allocate(apLen);
        m_branches[i].delay.allocate(dlLen);
    }

    m_tailEnvDecay = std::exp(-1.0 / (0.05 * sr));
    m_dcBlockerL.setSampleRate(sr);
    m_dcBlockerR.setSampleRate(sr);
    m_vintageLpfL1.calculate(VintageCutoffHz, sr);
    m_vintageLpfL2.calculate(VintageCutoffHz, sr);
    m_vintageLpfR1.calculate(VintageCutoffHz, sr);
    m_vintageLpfR2.calculate(VintageCutoffHz, sr);

    syncParameters();
}

void ReverbRandomHall::updateFilters()
{
    const double sr { std::max(8000.0, static_cast<double>(sampleRate())) };
    if (m_lowCutActive) {
        m_inLowCutL.calculateLowCut(m_lowCutHz, sr, FilterQ);
        m_inLowCutR.calculateLowCut(m_lowCutHz, sr, FilterQ);
    } else {
        m_inLowCutL.setBypass();
        m_inLowCutR.setBypass();
    }

    if (m_highCutActive) {
        m_inHighCutL.calculateHighCut(m_highCutHz, sr, FilterQ);
        m_inHighCutR.calculateHighCut(m_highCutHz, sr, FilterQ);
    } else {
        m_inHighCutL.setBypass();
        m_inHighCutR.setBypass();
    }

    for (auto & branch : m_branches) {
        branch.bassSplit.calculate(m_crossoverHz, sr);
        branch.hfDamp.calculate(m_dampingHz, sr);
        branch.modAllpass.configure(m_spinHz, sr);
        branch.modDelay.configure(m_spinHz * 0.83, sr);
    }
}

void ReverbRandomHall::syncParameters()
{
    namespace C = Constants::NahdXml;
    const auto valueOf { [this](const QString & paramKey) {
        const auto p { parameter(key(paramKey)) };
        return p ? p->get().value() : 0.0f;
    } };

    const double sr { std::max(8000.0, static_cast<double>(sampleRate())) };
    const double meters { sizeMeters(valueOf(C::xmlKeySize())) };
    m_sizeScale = meters / RefSizeMeters;
    m_preDelaySamples = preDelayMs(valueOf(C::xmlKeyPreDelay())) * 0.001 * sr;
    m_shape = std::clamp(static_cast<double>(valueOf(C::xmlKeyShape())), 0.0, 1.0);
    m_spreadMs = MinSpreadMs + std::clamp(static_cast<double>(valueOf(C::xmlKeySpread())), 0.0, 1.0) * (MaxSpreadMs - MinSpreadMs);
    m_midDecaySeconds = decaySeconds(valueOf(C::xmlKeyDecay()));
    m_bassMultiply = bassMultiplyFactor(valueOf(C::xmlKeyBassMultiply()));
    m_crossoverHz = crossoverHz(valueOf(C::xmlKeyCrossoverFreq(0)));
    m_dampingHz = dampingHz(valueOf(C::xmlKeyDamping()));
    m_diffusion = std::clamp(static_cast<double>(valueOf(C::xmlKeyDiffusion())), 0.0, 1.0);
    const double spin { std::clamp(static_cast<double>(valueOf(C::xmlKeySpin())), 0.0, 1.0) };
    m_spinHz = MinSpinHz + spin * spin * (MaxSpinHz - MinSpinHz);
    const double wander { std::clamp(static_cast<double>(valueOf(C::xmlKeyWander())), 0.0, 1.0) };
    m_wanderSamples = wander * MaxWanderMs * 0.001 * sr;

    const double depth { std::clamp(static_cast<double>(valueOf(C::xmlKeyDepth())), 0.0, 1.0) };
    const double depthAngle { depth * std::numbers::pi * 0.5 };
    m_earlyGain = std::cos(depthAngle);
    m_lateGain = std::sin(depthAngle);
    m_width = std::clamp(static_cast<double>(valueOf(C::xmlKeyWidth())), 0.0, 1.0);

    const float hpfPos { valueOf(C::xmlKeyHpfCutoff()) };
    const float lpfPos { valueOf(C::xmlKeyLpfCutoff()) };
    m_lowCutActive = hpfPos > 0.001f;
    m_highCutActive = lpfPos < 0.999f;
    m_lowCutHz = lowCutHz(hpfPos);
    m_highCutHz = highCutHz(lpfPos);
    m_vintage = valueOf(C::xmlKeyVintage()) > 0.5f;

    const double inDiffCoeff { m_diffusion * 0.65 };
    for (size_t i = 0; i < NumInputDiffusers; i++) {
        m_inDiffusersL[i].lengthSamples = std::max(2.0, InDiffuserMsL[i] * (0.65 + 0.35 * m_sizeScale) * 0.001 * sr);
        m_inDiffusersR[i].lengthSamples = std::max(2.0, InDiffuserMsR[i] * (0.65 + 0.35 * m_sizeScale) * 0.001 * sr);
        m_inDiffusersL[i].coeff = inDiffCoeff;
        m_inDiffusersR[i].coeff = inDiffCoeff;
    }

    const double apCoeff { 0.30 + m_diffusion * 0.32 };
    for (size_t i = 0; i < NumBranches; i++) {
        m_branches[i].allpassBaseSamples = std::max(4.0, TankAllpassMs[i] * m_sizeScale * 0.001 * sr);
        m_branches[i].delayBaseSamples = std::max(8.0, TankDelayMs[i] * m_sizeScale * 0.001 * sr);
        m_branches[i].diffuser.lengthSamples = m_branches[i].allpassBaseSamples;
        m_branches[i].diffuser.coeff = apCoeff;
    }

    updateFilters();
}

void ReverbRandomHall::renderFrame(double & left, double & right)
{
    const double sr { std::max(8000.0, static_cast<double>(sampleRate())) };

    double inL { m_inHighCutL.process(m_inLowCutL.process(left)) };
    double inR { m_inHighCutR.process(m_inLowCutR.process(right)) };
    if (m_vintage) {
        inL = std::tanh(inL * 1.15) / 1.15;
        inR = std::tanh(inR * 1.15) / 1.15;
    }

    // Read pre-delayed early reflections + diffused stereo feed into spread line
    m_preDelayL.write(inL);
    m_preDelayR.write(inR);

    double earlyL { 0.0 };
    double earlyR { 0.0 };
    double earlyWeightSum { 0.0 };
    for (size_t i = 0; i < NumEarlyTaps; i++) {
        const double tNorm { static_cast<double>(i + 1) / static_cast<double>(NumEarlyTaps) };
        const double decayEnv { 1.0 - 0.55 * tNorm };
        const double bloomEnv { std::pow(tNorm, 0.4 + 2.4 * m_shape) };
        const double w { (1.0 - m_shape) * decayEnv + m_shape * bloomEnv };
        const double sign { (i % 2 == 0) ? 1.0 : -1.0 };
        const double tapL { m_preDelaySamples + EarlyTapMsL[i] * m_sizeScale * 0.001 * sr };
        const double tapR { m_preDelaySamples + EarlyTapMsR[i] * m_sizeScale * 0.001 * sr };
        earlyL += sign * w * m_preDelayL.readLinear(tapL);
        earlyR += -sign * w * m_preDelayR.readLinear(tapR);
        earlyWeightSum += w * w;
    }
    const double earlyNorm { 0.85 / std::sqrt(std::max(1.0, earlyWeightSum)) };
    earlyL *= earlyNorm;
    earlyR *= earlyNorm;

    // Diffuse pre-delayed signal and write into spread buffer for bloom injection
    double diffL { m_preDelayL.readLinear(std::max(1.0, m_preDelaySamples)) };
    double diffR { m_preDelayR.readLinear(std::max(1.0, m_preDelaySamples)) };
    for (size_t i = 0; i < NumInputDiffusers; i++) {
        diffL = m_inDiffusersL[i].process(diffL);
        diffR = m_inDiffusersR[i].process(diffR);
    }
    m_spreadDelayL.write(diffL);
    m_spreadDelayR.write(diffR);

    // Shape / Spread onset contour weights across the 4 branches
    std::array<double, NumBranches> inject {};
    std::array<double, NumBranches> branchWeights {};
    double injectEnergy { 0.0 };
    for (size_t i = 0; i < NumBranches; i++) {
        const double frac { static_cast<double>(i) / static_cast<double>(NumBranches - 1) };
        const double immediate { 1.0 - 0.72 * frac };
        const double bloom { 0.12 + 0.88 * std::pow(frac, 0.75 + 1.5 * m_shape) };
        branchWeights[i] = (1.0 - m_shape) * immediate + m_shape * bloom;
        injectEnergy += branchWeights[i] * branchWeights[i];
    }
    const double injectScale { 0.65 / std::sqrt(std::max(1.0, injectEnergy)) };
    for (size_t i = 0; i < NumBranches; i++) {
        const double offsetSamples { (static_cast<double>(i) / static_cast<double>(NumBranches - 1)) * m_spreadMs * 0.001 * sr };
        const double src { (i % 2 == 0) ? m_spreadDelayL.readLinear(std::max(1.0, offsetSamples)) : m_spreadDelayR.readLinear(std::max(1.0, offsetSamples)) };
        inject[i] = src * branchWeights[i] * injectScale;
    }

    // 4x4 Hadamard unitary feedback coupling matrix
    const double s0 { m_branches[0].state };
    const double s1 { m_branches[1].state };
    const double s2 { m_branches[2].state };
    const double s3 { m_branches[3].state };
    const std::array<double, NumBranches> coupled {
        0.5 * (s0 + s1 + s2 + s3),
        0.5 * (s0 - s1 + s2 - s3),
        0.5 * (s0 + s1 - s2 - s3),
        0.5 * (s0 - s1 - s2 + s3),
    };

    const double bassSeconds { std::max(0.08, m_midDecaySeconds * m_bassMultiply) };
    std::array<double, NumBranches> tankOut {};
    for (size_t i = 0; i < NumBranches; i++) {
        auto & branch { m_branches[i] };
        const double modAp { branch.modAllpass.next() * m_wanderSamples };
        const double modDl { branch.modDelay.next() * (m_wanderSamples * 0.65) };

        const double mixed { coupled[i] + inject[i] };
        const double diffused { branch.diffuser.process(mixed, modAp) };

        const double readDelay { std::max(4.0, branch.delayBaseSamples + modDl) };
        const double delayed { branch.delay.readHermite(readDelay) };
        branch.delay.write(diffused);

        const double loopSec { (branch.allpassBaseSamples + branch.delayBaseSamples) / sr };
        const double gMid { std::clamp(std::pow(10.0, -3.0 * loopSec / std::max(0.08, m_midDecaySeconds)), 0.0, 0.9992) };
        const double gBass { std::clamp(std::pow(10.0, -3.0 * loopSec / bassSeconds), 0.0, 0.9992) };

        branch.bassSplit.process(delayed);
        const double lowBand { branch.bassSplit.lowPass() };
        const double highBand { delayed - lowBand };
        const double decayed { lowBand * gBass + highBand * gMid };

        branch.hfDamp.process(decayed);
        branch.state = branch.hfDamp.lowPass();
        tankOut[i] = branch.state;
    }

    // Decorrelated multi-tap stereo tank extraction
    double lateL { 0.55 * (tankOut[0] + tankOut[2] - 0.72 * tankOut[1] + 0.58 * tankOut[3]) };
    double lateR { 0.55 * (tankOut[1] + tankOut[3] + 0.72 * tankOut[0] - 0.58 * tankOut[2]) };

    double wetL { earlyL * m_earlyGain + lateL * m_lateGain };
    double wetR { earlyR * m_earlyGain + lateR * m_lateGain };

    // Apply stereo width via Mid/Side scaling
    const double mid { 0.5 * (wetL + wetR) };
    const double side { 0.5 * (wetL - wetR) * m_width };
    wetL = mid + side;
    wetR = mid - side;

    if (m_vintage) {
        m_vintageLpfL1.process(wetL);
        m_vintageLpfL2.process(m_vintageLpfL1.lowPass());
        m_vintageLpfR1.process(wetR);
        m_vintageLpfR2.process(m_vintageLpfR1.lowPass());
        wetL = gainRange16Bit(m_vintageLpfL2.lowPass());
        wetR = gainRange16Bit(m_vintageLpfR2.lowPass());
    }

    wetL = m_dcBlockerL.process(wetL);
    wetR = m_dcBlockerR.process(wetR);

    const double framePeak { std::max(std::abs(wetL), std::abs(wetR)) };
    m_tailEnvelope = std::max(m_tailEnvelope * m_tailEnvDecay, framePeak);

    left = wetL;
    right = wetR;
}

void ReverbRandomHall::processSample(double & left, double & right)
{
    if (static_cast<uint32_t>(std::lround(sampleRate())) != m_lastSampleRate) {
        updateSampleRate();
    }
    if (m_shouldSyncParameters) {
        syncParameters();
        m_shouldSyncParameters = false;
    }
    renderFrame(left, right);
}

void ReverbRandomHall::processBlock(AudioContext & context)
{
    if (context.sampleRate > 0 && static_cast<uint32_t>(std::lround(sampleRate())) != context.sampleRate) {
        setSampleRate(static_cast<double>(context.sampleRate));
    }
    if (static_cast<uint32_t>(std::lround(sampleRate())) != m_lastSampleRate) {
        updateSampleRate();
    }
    if (m_shouldSyncParameters) {
        syncParameters();
        m_shouldSyncParameters = false;
    }
    for (uint32_t i = 0; i < context.frameCount; i++) {
        renderFrame(context.buffer[i * 2], context.buffer[i * 2 + 1]);
    }
}

void ReverbRandomHall::reset()
{
    m_preDelayL.reset();
    m_preDelayR.reset();
    m_spreadDelayL.reset();
    m_spreadDelayR.reset();
    m_inLowCutL.reset();
    m_inLowCutR.reset();
    m_inHighCutL.reset();
    m_inHighCutR.reset();
    for (size_t i = 0; i < NumInputDiffusers; i++) {
        m_inDiffusersL[i].reset();
        m_inDiffusersR[i].reset();
    }
    for (auto & branch : m_branches) {
        branch.reset();
    }
    m_vintageLpfL1.reset();
    m_vintageLpfL2.reset();
    m_vintageLpfR1.reset();
    m_vintageLpfR2.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
    m_tailEnvelope = 0.0;
}

void ReverbRandomHall::sync()
{
    m_shouldSyncParameters = true;
}

bool ReverbRandomHall::isSettled() const
{
    return m_tailEnvelope < SettledLevel;
}

const EffectPresetList & ReverbRandomHall::factoryPresets() const
{
    namespace C = Constants::NahdXml;
    const auto patch { [](double sizeM, double decayS, double bassMult, double xoverHz, double dampHz, double preMs,
                          float diffusion, float shape, float spread, float spin, float wander, float depth,
                          float width, double lowHz, double highHz, bool vintage, float mix) {
        return std::map<std::string, float> {
            { key(C::xmlKeySize()), sizePosition(sizeM) },
            { key(C::xmlKeyDecay()), decayPosition(decayS) },
            { key(C::xmlKeyBassMultiply()), bassMultiplyPosition(bassMult) },
            { key(C::xmlKeyCrossoverFreq(0)), crossoverPosition(xoverHz) },
            { key(C::xmlKeyDamping()), dampingPosition(dampHz) },
            { key(C::xmlKeyPreDelay()), preDelayPosition(preMs) },
            { key(C::xmlKeyDiffusion()), diffusion },
            { key(C::xmlKeyShape()), shape },
            { key(C::xmlKeySpread()), spread },
            { key(C::xmlKeySpin()), spin },
            { key(C::xmlKeyWander()), wander },
            { key(C::xmlKeyDepth()), depth },
            { key(C::xmlKeyWidth()), width },
            { key(C::xmlKeyHpfCutoff()), lowHz <= MinLowCutHz ? 0.0f : lowCutPosition(lowHz) },
            { key(C::xmlKeyLpfCutoff()), highHz >= MaxHighCutHz ? 1.0f : highCutPosition(highHz) },
            { key(C::xmlKeyVintage()), vintage ? 1.0f : 0.0f },
            { key(C::xmlKeyMix()), mix },
        };
    } };

    static const EffectPresetList presets {
        { "Init", {} },
        { "480 Classic Hall", patch(34.0, 2.8, 1.30, 500.0, 6200.0, 28.0, 0.80f, 0.35f, 0.55f, 0.48f, 0.55f, 0.68f, 1.00f, 90.0, 20000.0, true, 0.30f) },
        { "Bright Vocal Hall", patch(26.0, 2.1, 0.85, 420.0, 10500.0, 42.0, 0.82f, 0.25f, 0.45f, 0.42f, 0.40f, 0.72f, 0.95f, 160.0, 18000.0, false, 0.25f) },
        { "Cathedral Tail", patch(56.0, 9.5, 1.40, 380.0, 4200.0, 55.0, 0.88f, 0.60f, 0.75f, 0.38f, 0.65f, 0.82f, 1.00f, 80.0, 14000.0, false, 0.38f) },
        { "Dark Lush Hall", patch(40.0, 4.2, 1.55, 550.0, 3200.0, 32.0, 0.85f, 0.50f, 0.65f, 0.50f, 0.62f, 0.75f, 1.00f, 60.0, 9500.0, true, 0.34f) },
        { "Drum Hall", patch(22.0, 1.2, 0.95, 360.0, 7800.0, 12.0, 0.72f, 0.15f, 0.30f, 0.40f, 0.35f, 0.52f, 0.85f, 120.0, 16000.0, false, 0.22f) },
        { "Large Concert Hall", patch(46.0, 3.4, 1.25, 450.0, 5800.0, 36.0, 0.84f, 0.42f, 0.60f, 0.45f, 0.55f, 0.74f, 1.00f, 80.0, 20000.0, false, 0.30f) },
        { "Medium Hall", patch(30.0, 1.9, 1.15, 450.0, 7000.0, 20.0, 0.78f, 0.30f, 0.45f, 0.45f, 0.45f, 0.62f, 0.95f, 90.0, 20000.0, false, 0.26f) },
        { "Piano Hall", patch(36.0, 2.6, 1.10, 400.0, 6800.0, 22.0, 0.80f, 0.32f, 0.50f, 0.35f, 0.32f, 0.66f, 0.92f, 70.0, 17500.0, false, 0.28f) },
        { "Small Hall", patch(19.0, 1.1, 1.05, 500.0, 7600.0, 10.0, 0.74f, 0.20f, 0.32f, 0.42f, 0.40f, 0.54f, 0.88f, 100.0, 20000.0, false, 0.24f) },
        { "Synth Bloom", patch(44.0, 5.5, 1.20, 420.0, 7500.0, 35.0, 0.90f, 0.88f, 0.85f, 0.55f, 0.70f, 0.85f, 1.00f, 110.0, 16000.0, false, 0.36f) },
        { "Tight Chamber", patch(16.0, 0.8, 1.00, 550.0, 8200.0, 6.0, 0.82f, 0.10f, 0.20f, 0.38f, 0.30f, 0.48f, 0.80f, 130.0, 18000.0, true, 0.22f) },
        { "Wide Pad Hall", patch(50.0, 6.8, 1.35, 380.0, 6400.0, 45.0, 0.88f, 0.72f, 0.80f, 0.58f, 0.78f, 0.80f, 1.00f, 130.0, 15000.0, false, 0.38f) },
    };
    return presets;
}

} // namespace noteahead
