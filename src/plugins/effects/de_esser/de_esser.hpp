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

#ifndef DE_ESSER_HPP
#define DE_ESSER_HPP

#include "../../../domain/dsp/de_esser_core.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../domain/effects/spectrum_source.hpp"
#include "../../../domain/utility/spectrum_taps.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace noteahead {

//! Zero-latency vocal and mix de-esser with Split-Band (LR4), Bell, and Wideband processing modes,
//! Relative (level-independent) and Absolute sibilance detectors, Linked / Dual Mono / Mid / Side
//! stereo routing, and Sidechain / Delta auditioning.
class DeEsser : public Effect, public SpectrumSource
{
public:
    using FilterType = DeEsserCore::FilterType;
    using DetectorMode = DeEsserCore::DetectorMode;
    using StereoMode = DeEsserCore::StereoMode;
    using ListenMode = DeEsserCore::ListenMode;

    DeEsser();

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;

    void processSample(double & left, double & right) override;
    void processBlock(AudioContext & context) override;
    void reset() override;
    void sync() override;
    bool isSettled() const override;

    //! Pre is the input, Post the output: Pre - Post shows what is attenuated.
    SpectrumTaps & spectrumTaps() override;

    const EffectPresetList & factoryPresets() const override;

    float reductionDb() const;
    float reductionDbL() const;
    float reductionDbR() const;
    float detectorLevelDb() const;
    double rangeDb() const;
    //! Current attenuation at each of @p frequencies in dB (0 or negative), for @p reductionDb >= 0.
    std::vector<double> magnitudesDbAt(std::span<const double> frequencies, double reductionDb) const;
    //! Non-negative gain reduction (in dB) over the last ~2.5 seconds, oldest first.
    std::vector<float> reductionHistory() const;
    void setAnalysisEnabled(bool enabled);

    // Parameter conversions shared with presets, summary, dialog, and tests
    static double frequencyHz(float position);
    static float frequencyPosition(double hz);
    static double qValue(float position);
    static float qPosition(double q);
    static double thresholdDb(float position);
    static float thresholdPosition(double db);
    static double rangeDb(float position);
    static float rangePosition(double db);
    static double ratioValue(float position);
    static float ratioPosition(double ratio);
    static double attackMs(float position);
    static float attackPosition(double ms);
    static double releaseMs(float position);
    static float releasePosition(double ms);

private:
    void updateBuffers();
    void syncParameters();

    DeEsserCore m_core;

    FilterType m_filterType { FilterType::SplitBand };
    double m_frequencyHz { 6000.0 };
    double m_q { 2.0 };
    double m_rangeDb { 8.0 };

    std::atomic<float> m_publishedReductionDb { 0.0f };
    std::atomic<float> m_publishedReductionDbL { 0.0f };
    std::atomic<float> m_publishedReductionDbR { 0.0f };
    std::atomic<float> m_publishedDetectorDb { -120.0f };

    std::atomic<bool> m_analysisEnabled { false };
    std::vector<float> m_history;
    size_t m_historyIndex { 0 };
    uint32_t m_historyCountdown { 0 };
    uint32_t m_historyInterval { 1 };
    mutable std::mutex m_historyMutex;
    std::vector<float> m_publishedHistory;

    uint32_t m_lastSampleRate { 0 };
    bool m_shouldUpdateBuffers { true };

    SpectrumTaps m_spectrumTaps;
};

} // namespace noteahead

#endif // DE_ESSER_HPP
