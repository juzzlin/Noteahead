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

#ifndef REVERB_RANDOM_HALL_HPP
#define REVERB_RANDOM_HALL_HPP

#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/one_pole_filter.hpp"
#include "../../../domain/dsp/svf_filter.hpp"
#include "../../../domain/effects/effect.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace noteahead {

//! A Lexicon 480L-inspired studio concert hall reverb with non-periodic random tank modulation
//! (Spin & Wander), Shape/Spread onset bloom, two-band RT60 decay, HF damping, and an optional
//! Vintage converter stage.
class ReverbRandomHall : public Effect
{
public:
    ReverbRandomHall();

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;

    void processSample(double & left, double & right) override;
    void processBlock(AudioContext & context) override;
    void reset() override;
    void sync() override;

    bool isSettled() const override;

    const EffectPresetList & factoryPresets() const override;

    // Parameter mapping helpers shared with presets, view summary, and tests
    static double sizeMeters(float position);
    static float sizePosition(double meters);
    static double decaySeconds(float position);
    static float decayPosition(double seconds);
    static double bassMultiplyFactor(float position);
    static float bassMultiplyPosition(double factor);
    static double crossoverHz(float position);
    static float crossoverPosition(double hz);
    static double dampingHz(float position);
    static float dampingPosition(double hz);
    static double preDelayMs(float position);
    static float preDelayPosition(double ms);
    static double lowCutHz(float position);
    static float lowCutPosition(double hz);
    static double highCutHz(float position);
    static float highCutPosition(double hz);

private:
    static constexpr size_t NumBranches { 4 };
    static constexpr size_t NumInputDiffusers { 4 };
    static constexpr size_t NumEarlyTaps { 6 };

    struct CircularDelay
    {
        std::vector<double> buffer;
        uint32_t writePos { 0 };

        void allocate(size_t samples);
        void write(double sample);
        double readLinear(double delaySamples) const;
        double readHermite(double delaySamples) const;
        void reset();
    };

    struct AllpassStage
    {
        CircularDelay delay;
        double lengthSamples { 1.0 };
        double coeff { 0.5 };

        double process(double input, double modSamples = 0.0);
        void reset();
    };

    struct RandomModulator
    {
        uint32_t seed { 1 };
        uint32_t state { 1 };
        double lp1 { 0.0 };
        double lp2 { 0.0 };
        double alpha { 0.001 };
        double normGain { 1.0 };

        void configure(double rateHz, double sampleRate);
        double next();
        void reset();
    };

    struct TankBranch
    {
        AllpassStage diffuser {};
        CircularDelay delay {};
        double allpassBaseSamples { 1.0 };
        double delayBaseSamples { 1.0 };
        OnePoleFilter bassSplit {};
        OnePoleFilter hfDamp {};
        RandomModulator modAllpass {};
        RandomModulator modDelay {};
        double state { 0.0 };

        void reset();
    };

    void syncParameters();
    void updateSampleRate();
    void updateFilters();
    void renderFrame(double & left, double & right);

    uint32_t m_lastSampleRate { 0 };
    bool m_shouldSyncParameters { false };

    // Cached DSP settings
    double m_sizeScale { 1.0 };
    double m_midDecaySeconds { 2.4 };
    double m_bassMultiply { 1.25 };
    double m_crossoverHz { 450.0 };
    double m_dampingHz { 6500.0 };
    double m_preDelaySamples { 0.0 };
    double m_diffusion { 0.78 };
    double m_shape { 0.35 };
    double m_spreadMs { 87.5 };
    double m_spinHz { 1.2 };
    double m_wanderSamples { 0.0 };
    double m_earlyGain { 0.52 };
    double m_lateGain { 0.85 };
    double m_width { 1.0 };
    double m_lowCutHz { 20.0 };
    double m_highCutHz { 20000.0 };
    bool m_lowCutActive { false };
    bool m_highCutActive { false };
    bool m_vintage { false };

    double m_tailEnvelope { 0.0 };
    double m_tailEnvDecay { 0.9995 };

    // Pre-delay + spread delay lines
    CircularDelay m_preDelayL {};
    CircularDelay m_preDelayR {};
    CircularDelay m_spreadDelayL {};
    CircularDelay m_spreadDelayR {};

    // Input filters & diffusion
    SvfFilter m_inLowCutL {};
    SvfFilter m_inLowCutR {};
    SvfFilter m_inHighCutL {};
    SvfFilter m_inHighCutR {};
    std::array<AllpassStage, NumInputDiffusers> m_inDiffusersL {};
    std::array<AllpassStage, NumInputDiffusers> m_inDiffusersR {};

    // 4-branch random-modulated feedback tank
    std::array<TankBranch, NumBranches> m_branches {};

    // Output conditioning & optional vintage converters
    OnePoleFilter m_vintageLpfL1 {};
    OnePoleFilter m_vintageLpfL2 {};
    OnePoleFilter m_vintageLpfR1 {};
    OnePoleFilter m_vintageLpfR2 {};
    DcBlocker m_dcBlockerL {};
    DcBlocker m_dcBlockerR {};
};

} // namespace noteahead

#endif // REVERB_RANDOM_HALL_HPP
