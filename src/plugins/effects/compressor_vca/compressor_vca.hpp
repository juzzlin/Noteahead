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

#ifndef COMPRESSOR_VCA_HPP
#define COMPRESSOR_VCA_HPP

#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/reduction_averager.hpp"
#include "../../../domain/dsp/vca_compressor_core.hpp"
#include "../../../domain/effects/effect.hpp"

#include <memory>
#include <string>
#include <vector>

namespace noteahead {

//! An SSL 4000 G-Bus style feed-forward VCA bus compressor: stepped Ratio (2:1, 4:1, 10:1), stepped
//! Attack (0.1 to 30 ms), 3-mode Release (Classic Auto dual-RC, BPM-synced Auto dual-RC, or Manual
//! stepped 0.1 to 1.2 s), internal sidechain Low Cut, Stereo Link switch, explicit VCA/output
//! saturation Drive, and parallel Mix.
//!
//! Nonlinear VCA and output stages run oversampled when requested under MixLaw::Internal, with a
//! latency-matched dry decimator so parallel Mix remains phase-coherent at 1x, 2x, and 4x.
class CompressorVca : public Effect
{
public:
    using Ratio = VcaCompressorCore::Ratio;
    using Attack = VcaCompressorCore::Attack;
    using Release = VcaCompressorCore::Release;
    using ReleaseMode = VcaCompressorCore::ReleaseMode;

    CompressorVca();
    ~CompressorVca() override;

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;

    void setBpm(float bpm) override;
    void processSample(double & left, double & right) override;
    void reset() override;
    void sync() override;
    bool isSettled() const override;

    const EffectPresetList & factoryPresets() const override;

    float reductionDb() const;
    float reductionDbL() const;
    float reductionDbR() const;
    //! The average reduction over the last second that was heard, in dB. See ReductionAverager.
    float averageReductionDb() const;
    //! The Makeup position that puts the average reduction back.
    float makeupMatchPosition() const;

    // Parameter conversions and display labels, shared with presets, summary, dialog, and tests
    static double thresholdDb(float position);
    static float thresholdPosition(double db);
    static double makeupDb(float position);
    static float makeupPosition(double db);
    static double lowCutHz(float position);
    static float lowCutPosition(double hz);
    static std::string ratioLabel(Ratio ratio);
    static std::string attackLabel(Attack attack);
    static std::string releaseLabel(Release release);
    static std::string releaseModeLabel(ReleaseMode mode);

    static double vcaShape(double value, double drive, double grNorm);
    static double outputShape(double value, double drive);

private:
    void syncParameters();

    VcaCompressorCore m_core;
    ReductionAverager m_averageReduction;
    DcBlocker m_dcBlockerL;
    DcBlocker m_dcBlockerR;

    double m_makeupGain { 1.0 };
    double m_drive { 0.2 };
    bool m_shouldSyncParameters { true };

    struct Oversampling;
    std::unique_ptr<Oversampling> m_oversampling;
};

} // namespace noteahead

#endif // COMPRESSOR_VCA_HPP
