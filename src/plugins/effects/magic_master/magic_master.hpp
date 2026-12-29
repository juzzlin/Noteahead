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

#ifndef MAGIC_MASTER_HPP
#define MAGIC_MASTER_HPP

#include "../../../domain/dsp/auto_gain.hpp"
#include "../../../domain/dsp/compressor_core.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/linkwitz_riley_crossover.hpp"
#include "../../../domain/dsp/spectral_peak_detector.hpp"
#include "../../../domain/dsp/svf_filter.hpp"
#include "../../../domain/dsp/tracking_bell_bank.hpp"
#include "../../../domain/dsp/true_peak_limiter_core.hpp"
#include "../../../domain/dsp/upsampler.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../domain/effects/effect_presets.hpp"
#include "../../../domain/effects/loudness_meter_resettable.hpp"
#include "../../../domain/effects/master_calibration.hpp"
#include "../../../domain/effects/master_profile.hpp"
#include "../../../domain/effects/song_context_consumer.hpp"
#include "../../../domain/utility/dbtp_meter.hpp"
#include "../../../domain/utility/loudness_meter.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace noteahead {

//! Zero-fiddling, EDM-focused automatic 6-stage mastering rack effect.
class MagicMaster : public Effect,
                    public SongContextConsumer,
                    public LoudnessMeterResettable,
                    public MasterCalibrationConsumer,
                    public MasterProfileConsumer
{
public:
    enum class EqProfile
    {
        Edm = 0,
        ClubBass,
        Festival,
        HouseWarm,
        TechnoPunch,
        TranceAir,
        Synthwave,
        FlatPink,
        PopVocal,
        AcousticAmbient,
        HipHopTrap,
        LoFiVintage,
        Custom
    };
    enum class TameMode
    {
        Off = 0,
        Full = 1,
        Highs = 2
    };
    //! How the Auto EQ corrects. The ordinals are saved in project files.
    enum class EqMode
    {
        Default = 0,
        Gentle = 1, //!< Half the correction, up to half the caps
        Wide = 2 //!< The default correction, up to wider caps
    };
    static constexpr size_t EqBandCount { 7 };
    static constexpr std::array<double, EqBandCount> EqCenterHz { 40.0, 85.0, 200.0, 500.0, 1400.0, 4800.0, 13000.0 };
    static constexpr size_t BuiltInProfileCount = 12;
    static constexpr size_t EqProfileCount = 13;
    //! How much of the full correction the Auto EQ makes when Gentle is on: of the share of each
    //! difference it corrects, and of the most it moves a band
    static constexpr double GentleEqStrength { 0.5 };
    static constexpr double MaxInputGainDb { 18.0 };
    static constexpr double TargetCalibratedInputLufs { -16.0 };
    static constexpr double CalibratedInputPeakCapDb { -1.0 };
    static constexpr double MaxToneGainDb { 6.0 };
    //! Upward boost cap on the 40 Hz Sub band (full strength); downward cuts keep full range
    static constexpr double SubMaxBoostDb { 3.0 };
    //! Downward cut cap on the 200 Hz LowMid band (full strength); upward boosts keep full range
    static constexpr double LowMidMaxCutDb = 3.0;
    //! Upward boost cap on the 13 kHz Air band (full strength); downward cuts keep full range
    static constexpr double AirMaxBoostDb { 2.5 };
    //! The most the Auto EQ moves a band at full strength
    struct EqCaps
    {
        double moveDb;
        double sparseMoveDb; //!< Instead of moveDb in a sparse arrangement
        double subBoostDb;
        double lowMidCutDb;
        double airBoostDb;
    };
    static constexpr EqCaps DefaultEqCaps { .moveDb = 6.0, .sparseMoveDb = 4.5, .subBoostDb = SubMaxBoostDb, .lowMidCutDb = LowMidMaxCutDb, .airBoostDb = AirMaxBoostDb };
    static constexpr EqCaps WideEqCaps { .moveDb = 9.0, .sparseMoveDb = 6.0, .subBoostDb = 5.0, .lowMidCutDb = 5.0, .airBoostDb = 4.0 };
    //! Minimum shortfall (dB) beyond a band cap before the UI flags the band as limited
    static constexpr double AutoEqLimitWarningThresholdDb { 0.5 };
    static constexpr double CalibratedEqSlope { 0.85 };
    static constexpr double LiveEqSlope { 0.75 };

    struct AutoEqBandLimit
    {
        double desiredDb { 0.0 };
        double appliedDb { 0.0 };
        double limitDb { 0.0 };
        bool limited { false };
        bool bassExcessHeld { false };
    };

    struct InputTrimLimit
    {
        enum class Reason
        {
            None = 0,
            RangeLimit = 1,
            PeakHeadroom = 2
        };

        Reason reason { Reason::None };
        double desiredDb { 0.0 };
        double appliedDb { 0.0 };
    };

    //! 4x Upsampler(119+43) + 1-sample 4x alignment delay + Decimator(43+119) == 276 4x-samples == 69 base frames.
    static constexpr size_t ClipperOversampleLatencyFrames { 69 };

    MagicMaster();
    ~MagicMaster() override;

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;
    const EffectPresetList & factoryPresets() const override;
    PresetExemptValues presetExemptValues() const override;

    void setSampleRate(double sampleRate) override;
    void setBpm(float bpm) override;
    size_t latencyFrames(double sampleRate) const override;
    bool isSettled() const override;
    bool isIdle() const override;

    void processSample(double & left, double & right) override;
    void processBlock(AudioContext & context) override;
    void reset() override;
    void sync() override;

    void setSongContext(const SongContext & context) override;
    SongContext songContext() const;

    void requestResetMeters() override;

    void setCalibration(const MasterCalibration & calibration) override;
    void clearCalibration() override;
    MasterCalibration calibration() const override;
    void setCalibrationBypass(bool bypass) override;
    void applyCalibratedInputTrim(double trimDb) override;

    void setCustomProfile(const MasterProfile & profile) override;
    void clearCustomProfile() override;
    MasterProfile customProfile() const override;
    double inputGainDb() const;
    double thresholdDb() const override;
    double ceilingDb() const override;
    EqProfile eqProfile() const;
    //! 1 normally, GentleEqStrength with Gentle on
    double eqStrength() const;
    EqMode eqMode() const;
    const EqCaps & eqCaps() const;
    double lowGainDb() const;
    double midGainDb() const;
    double highGainDb() const;
    TameMode tameMode() const;
    bool resonanceEnabled() const;
    bool truePeakEnabled() const;
    MasterCalibration calibrateFromStereo(std::span<const float> interleavedStereo, uint32_t sampleRate) const override;

    // Telemetry getters for UI & tests
    float shortTermLufs() const;
    float integratedLufs() const;
    float truePeakDb() const;
    float truePeakHoldDb() const;
    float limiterBoostDb() const;
    bool isCalibrated() const;
    std::string songContextSummary() const;

    float subHpfHz() const;
    float monoBassHz() const;
    float autoEqBandDb(int band) const;
    float autoEqMaxMoveDb() const;
    bool autoEqBandLimited(int band) const;
    float autoEqBandDesiredDb(int band) const;
    float autoEqBandLimitDb(int band) const;
    bool autoEqBandBassExcessHeld(int band) const;
    bool anyAutoEqBandLimited() const;
    InputTrimLimit inputTrimLimit() const;
    float resonanceCutDb() const;
    float multibandReductionDb(int band) const;
    float stereoCorrelation() const;
    float stereoWidthPercent() const;
    float clipperReductionDb() const;
    float limiterReductionDb() const;

    static float thresholdPosition(double db);
    static float ceilingPosition(double db);
    static float inputGainPosition(double db);
    static double inputGainDb(float position);
    static float toneGainPosition(double db);
    static double toneGainDb(float position);
    static std::array<double, EqBandCount> eqProfileContour(EqProfile profile, const SongContext & context, const MasterProfile * customProfile = nullptr);
    //! @p strength scales both the share of each difference corrected (@p slope) and the most a band
    //! is moved, so that a gentler EQ is gentler on large differences too rather than only on small.
    //! Wide raises @p caps instead: more strength would overshoot the target.
    static std::array<AutoEqBandLimit, EqBandCount> computeAutoEqEvaluation(const std::array<double, EqBandCount> & measuredRelDb, EqProfile profile, const SongContext & context, double slope, double strength, const MasterProfile * customProfile = nullptr, const EqCaps & caps = DefaultEqCaps);
    static std::array<double, EqBandCount> computeAutoEqGains(const std::array<double, EqBandCount> & measuredRelDb, EqProfile profile, const SongContext & context, double slope, double strength, const MasterProfile * customProfile = nullptr, const EqCaps & caps = DefaultEqCaps);
    static double computeSubHpfHz(const SongContext & context);
    static double guardStereoWidth(double desiredWidth, double correlation);

private:
    static constexpr size_t MbBandCount { 3 };

    struct EqBandFilters
    {
        SvfFilter filterL;
        SvfFilter filterR;
        SvfFilter detector;
        SvfFilter detector2;
    };

    struct CorrelationTracker
    {
        double lr { 0.0 };
        double ll { 0.0 };
        double rr { 0.0 };
        double lastCorrelation { 1.0 };

        void update(double left, double right, double coeff);
        void reset();
    };

    void syncParameters();
    void updateClipperLevels();
    void pullPendingSnapshots();
    void updateStageConfigurations(bool force);
    void updateAutoEqCoefficients();
    void updateToneEqCoefficients();
    //! The calibrated gains worked out again from the measured spectrum, for a profile or EQ mode
    //! that changed after the scan, and shown on the meters
    void recalculateCalibratedEq();
    void publishAutoEqMeters();
    void publishInputTrimLimit();
    void publishResonanceMeter();
    void updateMultibandThresholds();
    void processSingleFrame(double & left, double & right);
    void processSubCleanStage(double & left, double & right);
    void processAutoEqStage(double & left, double & right);
    void processMultibandStage(double & left, double & right);
    void processToneEqStage(double & left, double & right);
    void processStereoAirStage(double & left, double & right);
    void processClipperStage(double & left, double & right);
    void processClipperStageBlock(std::span<double> interleavedStereo, uint32_t frameCount, bool updateMeter);
    double softClip4xSample(double x) const;
    void updateClipperMeter(double peakPre, double peakPost);
    void publishTelemetry();
    bool isDspIdle() const;

    // Parameters mirrored locally
    double m_inputGainDb { 0.0 };
    double m_thresholdDb { -6.0 };
    double m_ceilingDb { -1.2 };
    EqProfile m_eqProfile { EqProfile::Edm };
    double m_toneLowDb { 0.0 };
    double m_toneMidDb { 0.0 };
    double m_toneHighDb { 0.0 };
    bool m_toneActive { false };
    bool m_subCleanEnabled { true };
    bool m_eqEnabled { true };
    std::atomic<EqMode> m_eqMode { EqMode::Default };
    TameMode m_tameMode = TameMode::Full;
    bool m_multibandEnabled { true };
    bool m_stereoEnabled { true };
    bool m_clipperEnabled { true };
    bool m_limiterEnabled { true };
    bool m_truePeakEnabled { true };

    // Thread-safe context & calibration state (preserved across reset())
    mutable std::mutex m_stateMutex;
    SongContext m_pendingSongContext {};
    SongContext m_activeSongContext {};
    std::atomic<bool> m_contextDirty { false };

    MasterCalibration m_pendingCalibration {};
    MasterCalibration m_activeCalibration {};
    std::atomic<bool> m_calibrationDirty { false };
    std::atomic<bool> m_calibrationBypass { false };

    MasterProfile m_pendingCustomProfile {};
    MasterProfile m_activeCustomProfile {};
    std::atomic<bool> m_customProfileDirty { false };
    uint64_t m_customProfileVersion = 0;
    uint64_t m_configuredCustomProfileVersion = 0;

    std::atomic<bool> m_resetMetersRequested { false };

    double m_configuredSampleRate { 0.0 };
    double m_configuredSubHpfHz { 0.0 };
    double m_configuredMonoBassHz { 0.0 };
    double m_configuredLowMidHz { 0.0 };
    double m_configuredMidHighHz { 0.0 };
    double m_configuredBpm { 0.0 };
    bool m_configuredBright { false };
    double m_configuredEqStrength { 1.0 };
    bool m_configuredSub808 { false };
    bool m_configuredSidechain { false };
    EqProfile m_configuredEqProfile { EqProfile::Edm };

    // Stage 1: Sub & Phase
    DcBlocker m_dcBlockerL;
    DcBlocker m_dcBlockerR;
    SvfFilter m_subHpf1L;
    SvfFilter m_subHpf2L;
    SvfFilter m_subHpf1R;
    SvfFilter m_subHpf2R;
    LinkwitzRileyCrossover m_monoBassL;
    LinkwitzRileyCrossover m_monoBassR;
    double m_subHpfHz { 28.0 };
    double m_monoBassHz { 125.0 };

    AutoGain m_inputTrimGain;

    // Stage 2: Multiband Glue
    LinkwitzRileyCrossover m_mbLowSplitL;
    LinkwitzRileyCrossover m_mbHighSplitL;
    LinkwitzRileyCrossover m_mbLowAllPassL;
    LinkwitzRileyCrossover m_mbLowSplitR;
    LinkwitzRileyCrossover m_mbHighSplitR;
    LinkwitzRileyCrossover m_mbLowAllPassR;
    std::array<CompressorCore, MbBandCount> m_mbComps {};
    std::array<double, MbBandCount> m_mbBandPower {};
    std::array<double, MbBandCount> m_mbThresholdsDb { -18.0, -18.0, -20.0 };
    std::array<double, MbBandCount> m_mbMakeupsLin { 1.0, 1.0, 1.0 };
    std::array<double, MbBandCount> m_mbLastAppliedGrDb {};
    double m_mbRmsRiseCoeff { 0.0 };
    double m_mbRmsFallCoeff { 0.0 };
    double m_mbMaxRangeDb { 2.5 };
    size_t m_mbThresholdCounter { 0 };

    // Stage 3: Auto EQ & Dynamic Resonance Tamer
    std::array<EqBandFilters, EqBandCount> m_eqBands {};
    std::array<double, EqBandCount> m_eqGainDb {};
    std::array<AutoEqBandLimit, EqBandCount> m_eqBandLimits {};
    std::array<double, EqBandCount> m_eqBandFastPower {};
    std::array<double, EqBandCount> m_eqEnvPower {};
    std::array<double, EqBandCount> m_eqPresence {};
    std::array<double, EqBandCount> m_eqDetectorPinkNorm { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };
    double m_eqBandFastCoeff { 0.0 };
    double m_eqEnvFallCoeff { 0.0 };
    double m_eqPresenceUpCoeff { 0.0 };
    double m_eqPresenceDownCoeff { 0.0 };
    double m_eqSmoothUpCoeff { 0.0 };
    double m_eqSmoothDownCoeff { 0.0 };
    double m_eqFastPower { 0.0 };
    double m_eqFastCoeff { 0.0 };
    size_t m_eqUpdateCounter { 0 };
    AutoGain m_eqAutoGain;
    SpectralPeakDetector m_peakDetector;
    TrackingBellBank m_resonanceBank;
    std::array<SvfFilter, MasterCalibration::MaxPeakNotches> m_peakNotchL {};
    std::array<SvfFilter, MasterCalibration::MaxPeakNotches> m_peakNotchR {};
    size_t m_activePeakNotchCount = 0;
    double m_calibratedNotchMaxCutDb = 0.0;

    // Stage 3b: Post-EQ 3-Band Tone EQ
    SvfFilter m_toneLowL;
    SvfFilter m_toneLowR;
    SvfFilter m_toneLowDipL;
    SvfFilter m_toneLowDipR;
    SvfFilter m_toneMidL;
    SvfFilter m_toneMidR;
    SvfFilter m_toneHighL;
    SvfFilter m_toneHighR;
    AutoGain m_toneAutoGain;

    // Stage 4: Stereo & Air
    LinkwitzRileyCrossover m_stLowSplitL;
    LinkwitzRileyCrossover m_stHighSplitL;
    LinkwitzRileyCrossover m_stLowAllPassL;
    LinkwitzRileyCrossover m_stLowSplitR;
    LinkwitzRileyCrossover m_stHighSplitR;
    LinkwitzRileyCrossover m_stLowAllPassR;
    CorrelationTracker m_corrMid;
    CorrelationTracker m_corrHigh;
    double m_corrCoeff { 0.0 };
    double m_currentMidWidth { 1.0 };
    double m_currentHighWidth { 1.0 };
    double m_widthSmoothCoeff { 0.0 };

    SvfFilter m_sheenPreHpfL;
    SvfFilter m_sheenPreHpfR;
    SvfFilter m_sheenPostHpfL;
    SvfFilter m_sheenPostHpfR;
    Upsampler2x m_sheenUpL;
    Upsampler2x m_sheenUpR;
    Decimator2x m_sheenDownL;
    Decimator2x m_sheenDownR;
    double m_sheenHfEnv { 0.0 };
    double m_sheenEnvCoeff { 0.0 };
    double m_sheenMixLin { 0.1 };

    // Stage 5: Fixed 4x Soft Clipper (with 1-sample 4x alignment -> 69 base frames latency)
    Upsampler m_clipUpL;
    Upsampler m_clipUpR;
    Decimator m_clipDownL;
    Decimator m_clipDownR;
    float m_clipPrevL { 0.0f };
    float m_clipPrevR { 0.0f };
    double m_clipReductionDb { 0.0 };
    double m_clipMeterReleaseCoeff { 0.0 };
    double m_clipCeilingLin { 1.0 };
    double m_clipKneeLin { 0.7 };
    double m_clipHeadroom { 0.3 };
    double m_clipInvHeadroom { 1.0 / 0.3 };

    // Stage 6: True-Peak Limiter Core
    TruePeakLimiterCore m_limiter;

    // Output metering & settle tracking
    LoudnessMeter m_outputLoudness;
    DbTpMeter m_outputTruePeak;
    size_t m_quietFrames { 0 };

    // Lock-free UI telemetry
    std::atomic<float> m_meterShortTermLufs { -70.0f };
    std::atomic<float> m_meterIntegratedLufs { -70.0f };
    std::atomic<float> m_meterTruePeakDb { -70.0f };
    std::atomic<float> m_meterTruePeakHoldDb { -70.0f };
    std::atomic<float> m_meterLimiterBoostDb { 4.8f };
    std::atomic<bool> m_meterIsCalibrated { false };

    std::atomic<float> m_meterSubHpfHz { 28.0f };
    std::atomic<float> m_meterMonoBassHz { 125.0f };
    std::atomic<float> m_meterAutoEqMaxMoveDb { 0.0f };
    std::array<std::atomic<float>, EqBandCount> m_meterAutoEqBandDb {};
    std::array<std::atomic<bool>, EqBandCount> m_meterAutoEqBandLimited {};
    std::array<std::atomic<float>, EqBandCount> m_meterAutoEqBandDesiredDb {};
    std::array<std::atomic<float>, EqBandCount> m_meterAutoEqBandLimitDb {};
    std::array<std::atomic<bool>, EqBandCount> m_meterAutoEqBandBassExcessHeld {};
    std::atomic<int> m_meterInputTrimLimitReason { 0 };
    std::atomic<float> m_meterInputTrimDesiredDb { 0.0f };
    std::atomic<float> m_meterInputTrimAppliedDb { 0.0f };
    std::atomic<float> m_meterResonanceCutDb { 0.0f };
    std::array<std::atomic<float>, MbBandCount> m_meterMbReductionDb {};
    std::atomic<float> m_meterStereoCorr { 1.0f };
    std::atomic<float> m_meterStereoWidthPct { 100.0f };
    std::atomic<float> m_meterClipperReductionDb { 0.0f };
    std::atomic<float> m_meterLimiterReductionDb { 0.0f };
};

} // namespace noteahead

#endif // MAGIC_MASTER_HPP
