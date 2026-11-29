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

#ifndef SHIMMER_REVERB_CORE_HPP
#define SHIMMER_REVERB_CORE_HPP

#include "dsp_component.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace noteahead {

//! Shareable 8-line modulated Householder FDN reverb with a +1 octave granular shimmer feedback loop.
//!
//! Preallocates maximum delay memory inside setSampleRate() so size, pre-delay and parameter
//! changes during playback never allocate and reset() restores deterministic silence.
class ShimmerReverbCore : public DspComponent
{
public:
    ShimmerReverbCore();

    void setSampleRate(double sampleRate) override;

    void setSize(double size);
    void setDecay(double decay);
    void setDamping(double damping);
    void setShimmer(double shimmer);
    void setPreDelayMs(double preDelayMs);
    void setModDepth(double modDepth);
    void setModRateHz(double modRateHz);
    void setWidth(double width);
    void setMix(double mix);
    void setFreeze(bool freeze);

    void processSample(double & left, double & right);
    bool isSettled() const;
    void reset();

private:
    static constexpr size_t NumDelays { 8 };
    static constexpr size_t NumDiffusers { 4 };
    static constexpr size_t SettledQuietFrames { 256 };

    struct FdnLine
    {
        std::vector<double> buffer;
        uint32_t writePos { 0 };
        uint32_t maxCapacity { 0 };
        double nominalDelay { 0.0 };
        double modDepthSamples { 0.0 };
        double lpState { 0.0 };
        double hpState { 0.0 };
        double hpPrevIn { 0.0 };
        double lfoSin { 0.0 };
        double lfoCos { 1.0 };
        double lfoStepSin { 0.0 };
        double lfoStepCos { 1.0 };
        uint32_t lfoStepCounter { 0 };

        double read(double delaySamples) const;
        void write(double value);
        void reset();
    };

    struct Diffuser
    {
        std::vector<double> buffer;
        uint32_t writePos { 0 };
        uint32_t length { 0 };
        double coeff { 0.68 };

        double process(double input);
        void reset();
    };

    struct OctaveShifter
    {
        std::vector<double> buffer;
        uint32_t writePos { 0 };
        uint32_t capacity { 0 };
        double windowSamples { 0.0 };
        double phase { 0.0 };
        double initialPhase { 0.0 };
        double hpState { 0.0 };
        double hpPrevIn { 0.0 };
        double lpState { 0.0 };

        void allocate(double sampleRate, double startPhase);
        double process(double input, double hpCoeff, double lpCoeff);
        void reset();
    };

    void allocateBuffers();
    void updateGeometry();
    void updateCoefficients();

    double m_size { 0.72 };
    double m_decay { 0.78 };
    double m_damping { 0.35 };
    double m_shimmer { 0.45 };
    double m_preDelayMs { 20.0 };
    double m_modDepth { 0.35 };
    double m_modRateHz { 0.4 };
    double m_width { 1.25 };
    double m_mix { 0.35 };
    bool m_freeze { false };

    double m_feedback { 0.88 };
    double m_dampingCoeff { 0.2 };
    double m_tankHpCoeff { 0.99 };
    double m_shimmerHpCoeff { 0.97 };
    double m_shimmerLpCoeff { 0.4 };
    double m_shimmerGain { 0.0 };
    double m_shimmerFeedL { 0.0 };
    double m_shimmerFeedR { 0.0 };

    std::array<FdnLine, NumDelays> m_delays;
    std::array<Diffuser, NumDiffusers> m_diffusersL;
    std::array<Diffuser, NumDiffusers> m_diffusersR;
    std::vector<double> m_preDelayBufferL;
    std::vector<double> m_preDelayBufferR;
    uint32_t m_preDelayWritePos { 0 };
    uint32_t m_preDelayFrames { 1 };

    OctaveShifter m_shifterL;
    OctaveShifter m_shifterR;

    double m_allocatedSampleRate { 0.0 };
    size_t m_quietFrames { SettledQuietFrames };
};

} // namespace noteahead

#endif // SHIMMER_REVERB_CORE_HPP
