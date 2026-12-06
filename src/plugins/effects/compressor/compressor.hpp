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

#ifndef COMPRESSOR_HPP
#define COMPRESSOR_HPP

#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/compressor_core.hpp"
#include "../../../domain/dsp/reduction_averager.hpp"
#include "../../../domain/effects/effect.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace noteahead {

class Compressor : public Effect
{
public:
    using DetectorMode = CompressorCore::DetectorMode;

    Compressor();

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;

    void setBpm(float bpm) override;
    void processSample(double & left, double & right) override;
    void processBlock(AudioContext & context) override;
    void reset() override;
    void sync() override;
    bool isSettled() const override;

    const EffectPresetList & factoryPresets() const override;

    std::optional<size_t> sidechainSourceDeviceIndex() const override;

    float reductionDb() const;
    //! The average reduction over the last second that was heard, in dB. See ReductionAverager.
    float averageReductionDb() const;
    //! The Makeup position that puts the average reduction back.
    float makeupMatchPosition() const;

private:
    void updateBuffers();
    void filterDetector(double & detectorL, double & detectorR);
    void applyGain(double & left, double & right);
    void syncParameters();

    CompressorCore m_core;
    ReductionAverager m_averageReduction;

    float m_makeup { 0.0f };
    float m_lookaheadMs { 0.0f };
    float m_sideChainHpfCutoff { 0.0f };
    float m_sideChainLpfCutoff { 1.0f };
    std::optional<size_t> m_sidechainSourceDevice;

    CascadedSvf m_sideChainHpfL;
    CascadedSvf m_sideChainHpfR;
    CascadedSvf m_sideChainLpfL;
    CascadedSvf m_sideChainLpfR;

    std::vector<double> m_delayBufferL;
    std::vector<double> m_delayBufferR;
    uint32_t m_writePos { 0 };
    uint32_t m_delaySamples { 0 };

    bool m_shouldSyncParameters { false };
    bool m_shouldUpdateBuffers { false };
    uint32_t m_lastSampleRate { 0 };
};

} // namespace noteahead

#endif // COMPRESSOR_HPP
