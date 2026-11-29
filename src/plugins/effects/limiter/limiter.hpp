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

#ifndef LIMITER_HPP
#define LIMITER_HPP

#include "../../../domain/effects/effect.hpp"
#include "../../../domain/effects/effect_presets.hpp"

#include <atomic>
#include <cstdint>
#include <limits>
#include <vector>

namespace noteahead {

class Limiter : public Effect
{
public:
    Limiter();

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;
    const EffectPresetList & factoryPresets() const override;

    void processSample(double & left, double & right) override;
    void processBlock(AudioContext & context) override;
    void reset() override;
    void sync() override;
    size_t latencyFrames(double sampleRate) const override;
    bool isSettled() const override;

    float reductionDb() const;

    static float thresholdPosition(double db);
    static float ceilingPosition(double db);
    static float releasePosition(double ms);
    static float lookaheadPosition(double ms);

private:
    //! The delay the lookahead puts the audio through, in frames.
    static uint32_t lookaheadFramesFor(float lookaheadMs, double sampleRate);

    void updateBuffers();
    void updateCoefficients();
    void applyLimiter(double & left, double & right);
    void syncParameters();

    float m_thresholdDb { 0.0f };
    float m_ceilingDb { -0.3f };
    double m_threshold { 1.0 };
    double m_ceiling { 1.0 };
    double m_targetLevel { 1.0 };
    double m_postGain { 1.0 };
    float m_releaseMs { 100.0f };
    float m_lastReleaseMs { -1.0f };
    uint32_t m_lastCoeffSampleRate { 0 };
    float m_lookaheadMs { 5.0f };
    bool m_boost { false };

    double m_releaseCoeff { 0.0 };

    double m_envGain { 1.0 };
    //! The gain the audio gets: m_envGain through two boxcars spanning the lookahead, so that it
    //! ramps down over the lookahead in an S-curve instead of stepping down in one sample.
    double m_smoothedGain { 1.0 };
    std::vector<double> m_boxcar1;
    std::vector<double> m_boxcar2;
    uint32_t m_boxcar1Pos { 0 };
    uint32_t m_boxcar2Pos { 0 };
    double m_boxcar1Sum { 0.0 };
    double m_boxcar2Sum { 0.0 };
    uint32_t m_boxcarDriftCounter { 0 };
    //! Frames since the input last had signal in it, saturating.
    uint32_t m_quietFrames { std::numeric_limits<uint32_t>::max() };
    std::atomic<double> m_meterEnvGain { 1.0 };

    std::vector<double> m_delayBufferL;
    std::vector<double> m_delayBufferR;
    std::vector<double> m_peakBuffer;
    // Monotonic decreasing deque for the sliding-window peak maximum, as a fixed-capacity ring.
    // A std::deque frees a node on pop_front and allocates one on push_back as the window crosses
    // its chunk boundaries, which here would mean allocating on the audio thread while limiting.
    // The window holds at most one entry per delay-buffer slot, so m_peakBuffer's size is capacity.
    std::vector<uint32_t> m_maxIndices;
    uint32_t m_maxHead { 0 };
    uint32_t m_maxCount { 0 };

    void maxIndicesClear();
    bool maxIndicesEmpty() const;
    uint32_t maxIndicesFront() const;
    uint32_t maxIndicesBack() const;
    void maxIndicesPopFront();
    void maxIndicesPopBack();
    void maxIndicesPushBack(uint32_t value);

    uint32_t m_writePos { 0 };
    uint32_t m_delaySamples { 0 };

    bool m_shouldUpdateBuffers { false };
    uint32_t m_lastSampleRate { 0 };
};

} // namespace noteahead

#endif // LIMITER_HPP
