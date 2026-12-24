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

#include "shimmer_reverb.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "shimmer_reverb_keys.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace noteahead {

namespace {

//! The core's own limits.
constexpr double MaxPreDelayMs = 250.0;
constexpr double MinModRateHz = 0.05;
constexpr double MaxModRateHz = 5.0;
constexpr double MaxWidth = 2.0;
//! CascadedSvf's 0..1 cutoff spans these, three decades on a log scale.
constexpr double MinCutoffHz = 20.0;
constexpr double MaxCutoffHz = 20000.0;

std::string key(const QString & name)
{
    return name.toStdString();
}

int toXml(float position)
{
    return static_cast<int>(std::lround(position * 10000.0f));
}

} // namespace

ShimmerReverb::ShimmerReverb()
{
    namespace C = Constants::NahdXml;
    using Display = ParameterDisplay;

    // The core's defaults, which are what the Space FX device was voiced around
    const auto rate = modRatePosition(0.4);
    addParameter(Parameter { key(C::xmlKeySize()), 0.72f, 0, 10000, 7200, 100 });
    addParameter(Parameter { key(C::xmlKeyDecay()), 0.78f, 0, 10000, 7800, 100 });
    addParameter(Parameter { key(C::xmlKeyDamping()), 0.35f, 0, 10000, 3500, 100 });
    addParameter(Parameter { key(C::xmlKeyShimmer()), 0.45f, 0, 10000, 4500, 100 });
    addParameter(Parameter { key(C::xmlKeyPreDelay()), static_cast<float>(20.0 / MaxPreDelayMs), 0, static_cast<int>(MaxPreDelayMs), 20, 1 });
    addParameter(Parameter { key(C::xmlKeyDepth()), 0.35f, 0, 10000, 3500, 100 });
    addParameter(Parameter { key(C::xmlKeyRate()), rate, 0, 10000, toXml(rate), 100 });
    addParameter(Parameter { key(C::xmlKeyWidth()), 0.625f, 0, 200, 125, 1 });
    addParameter(Parameter { key(C::xmlKeyFreeze()), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    // Open by default, so that a project saved before the filters sounds as it did
    addParameter(Parameter { key(C::xmlKeyLpfCutoff()), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { key(C::xmlKeyHpfCutoff()), 0.0f, 0, 10000, 0, 100 });

    // The dry stays whole and the tail is added on top, as on the other reverbs
    addMixParameter(0.3f, MixLaw::Additive);
    addSoloParameter();

    const auto describe = [this](const QString & name, Display display) {
        setParameterDisplay(key(name), std::move(display));
    };
    describe(C::xmlKeySize(), { .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Size") });
    describe(C::xmlKeyDecay(), { .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Decay") });
    describe(C::xmlKeyDamping(), { .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Damping") });
    describe(C::xmlKeyShimmer(), { .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Shimmer") });
    describe(C::xmlKeyPreDelay(), { .unit = "ms", .min = 0.0, .max = MaxPreDelayMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pre-Delay") });
    describe(C::xmlKeyDepth(), { .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod Depth") });
    describe(C::xmlKeyRate(), { .mapping = Display::Mapping::Exponential, .unit = "Hz", .min = MinModRateHz, .max = MaxModRateHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mod Rate") });
    describe(C::xmlKeyWidth(), { .mapping = Display::Mapping::Value, .unit = "%", .min = 0.0, .max = MaxWidth * 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Width") });
    describe(C::xmlKeyLpfCutoff(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = MinCutoffHz, .max = MaxCutoffHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Cutoff") });
    describe(C::xmlKeyHpfCutoff(), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = MinCutoffHz, .max = MaxCutoffHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "HPF Cutoff") });

    m_lpfL.setMode(CascadedSvf::Mode::LowPass);
    m_lpfR.setMode(CascadedSvf::Mode::LowPass);
    m_hpfL.setMode(CascadedSvf::Mode::HighPass);
    m_hpfR.setMode(CascadedSvf::Mode::HighPass);

    // Wet only: the base class blends the dry back in by Mix, and returns the wet alone on a send
    m_core.setMix(1.0);
    syncParameters();
}

std::string ShimmerReverb::typeIdString()
{
    return Constants::RackEffectType::shimmerReverb().toStdString();
}

std::string ShimmerReverb::type() const
{
    return typeIdString();
}

std::string ShimmerReverb::typeId() const
{
    return typeIdString();
}

std::vector<std::string> ShimmerReverb::modulationPriority() const
{
    namespace C = Constants::NahdXml;
    return {
        key(C::xmlKeyShimmer()),
        key(C::xmlKeyMix()),
        key(C::xmlKeyDecay()),
        key(C::xmlKeySize()),
        key(C::xmlKeyDamping()),
        key(C::xmlKeyLpfCutoff()),
        key(C::xmlKeyRate()),
    };
}

double ShimmerReverb::modRateHz(float position)
{
    return ParameterMapper::mapExponential(static_cast<double>(position), MinModRateHz, MaxModRateHz);
}

float ShimmerReverb::modRatePosition(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(hz, MinModRateHz, MaxModRateHz));
}

void ShimmerReverb::setSampleRate(double sampleRate)
{
    const bool changed = std::abs(sampleRate - m_sampleRate) >= 0.1 || m_core.sampleRate() <= 0.0;
    Effect::setSampleRate(sampleRate);
    if (changed) {
        // Allocates the core's delay memory, so only when the rate really changes
        m_core.setSampleRate(sampleRate);
        for (auto && filter : { &m_lpfL, &m_lpfR, &m_hpfL, &m_hpfR }) {
            filter->setSampleRate(sampleRate);
            filter->reset();
        }
        m_shouldSyncParameters = true;
    }
}

void ShimmerReverb::syncParameters()
{
    namespace C = Constants::NahdXml;
    const auto valueOf = [this](const QString & name) {
        const auto p = parameter(key(name));
        return p ? static_cast<double>(p->get().value()) : 0.0;
    };
    m_core.setSize(valueOf(C::xmlKeySize()));
    m_core.setDecay(valueOf(C::xmlKeyDecay()));
    m_core.setDamping(valueOf(C::xmlKeyDamping()));
    m_core.setShimmer(valueOf(C::xmlKeyShimmer()));
    m_core.setPreDelayMs(valueOf(C::xmlKeyPreDelay()) * MaxPreDelayMs);
    m_core.setModDepth(valueOf(C::xmlKeyDepth()));
    m_core.setModRateHz(modRateHz(static_cast<float>(valueOf(C::xmlKeyRate()))));
    m_core.setWidth(valueOf(C::xmlKeyWidth()) * MaxWidth);
    m_core.setFreeze(valueOf(C::xmlKeyFreeze()) > 0.5);

    const auto lpf = valueOf(C::xmlKeyLpfCutoff());
    const auto hpf = valueOf(C::xmlKeyHpfCutoff());
    m_lpfL.setCutoff(lpf);
    m_lpfR.setCutoff(lpf);
    m_hpfL.setCutoff(hpf);
    m_hpfR.setCutoff(hpf);
}

void ShimmerReverb::processSample(double & left, double & right)
{
    if (m_shouldSyncParameters.exchange(false)) {
        syncParameters();
    }
    m_core.processSample(left, right);
    left = m_lpfL.process(m_hpfL.process(left));
    right = m_lpfR.process(m_hpfR.process(right));
}

void ShimmerReverb::reset()
{
    Effect::reset();
    m_core.reset();
    for (auto && filter : { &m_lpfL, &m_lpfR, &m_hpfL, &m_hpfR }) {
        filter->reset();
    }
}

void ShimmerReverb::sync()
{
    m_shouldSyncParameters = true;
}

bool ShimmerReverb::isSettled() const
{
    return m_core.isSettled();
}

const EffectPresetList & ShimmerReverb::factoryPresets() const
{
    namespace C = Constants::NahdXml;
    // In the units the knobs show, put back into the positions syncParameters() maps them from
    const auto shimmer = [](float size, float decay, float damping, float amount, double preDelayMs, float depth, double rateHz, float width, float mix) {
        return std::map<std::string, float> {
            { key(C::xmlKeySize()), size },
            { key(C::xmlKeyDecay()), decay },
            { key(C::xmlKeyDamping()), damping },
            { key(C::xmlKeyShimmer()), amount },
            { key(C::xmlKeyPreDelay()), static_cast<float>(preDelayMs / MaxPreDelayMs) },
            { key(C::xmlKeyDepth()), depth },
            { key(C::xmlKeyRate()), modRatePosition(rateHz) },
            { key(C::xmlKeyWidth()), static_cast<float>(width / MaxWidth) },
            { key(C::xmlKeyMix()), mix },
        };
    };
    // Init first, as the way back; the rest alphabetical
    static const EffectPresetList presets {
        { "Init", {} },
        // Huge and slow, the octave rising steadily out of the tail: under pads and drones
        { "Heavenly Pad", shimmer(0.9f, 0.9f, 0.3f, 0.6f, 40.0, 0.4f, 0.3, 1.4f, 0.4f) },
        // The octave strong and the decay long, so a single chord keeps climbing
        { "Octave Bloom", shimmer(0.8f, 0.85f, 0.25f, 0.8f, 30.0, 0.35f, 0.4, 1.3f, 0.35f) },
        // A held-back tail with a long pre-delay, so the part stays in front of its own halo
        { "Behind the Lead", shimmer(0.65f, 0.75f, 0.4f, 0.45f, 120.0, 0.3f, 0.5, 1.2f, 0.25f) },
        // Dark and slowly moving: the shimmer rises from a warm, damped space
        { "Dark Choir", shimmer(0.85f, 0.85f, 0.65f, 0.55f, 25.0, 0.5f, 0.25, 1.3f, 0.35f) },
        // Small and quick, a glint above the part rather than a space around it
        { "Short Sparkle", shimmer(0.3f, 0.5f, 0.2f, 0.35f, 10.0, 0.25f, 0.6, 1.2f, 0.25f) },
        // Barely there: a touch of air and octave on a vocal or a lead
        { "Subtle Air", shimmer(0.55f, 0.6f, 0.35f, 0.2f, 20.0, 0.3f, 0.4, 1.1f, 0.15f) },
        // As wide and long as it goes, with the modulation up: a wash for builds
        { "Wide Wash", shimmer(1.0f, 0.95f, 0.3f, 0.5f, 60.0, 0.6f, 0.2, 2.0f, 0.4f) },
    };
    return presets;
}

} // namespace noteahead
