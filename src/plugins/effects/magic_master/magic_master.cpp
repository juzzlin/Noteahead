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

#include "magic_master.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/utils.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "magic_master_calibrator.hpp"
#include "magic_master_keys.hpp"
#include "magic_master_presets.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>

namespace noteahead {

namespace {

constexpr double ButterworthQ1 { 0.54119610 };
constexpr double ButterworthQ2 { 1.30656296 };
constexpr size_t InitialQuietFrames { std::numeric_limits<size_t>::max() / 4 };
constexpr double SilenceFloor { 1.0e-9 };

constexpr double MinThresholdDb { -24.0 };
constexpr double MaxThresholdDb { 0.0 };
constexpr double MinCeilingDb { -6.0 };
constexpr double MaxCeilingDb { 0.0 };

constexpr std::array<double, 7> EqQ { 0.707, 1.1, 1.0, 1.0, 1.0, 1.0, 0.707 };
constexpr std::array<double, 7> EqDetectorQ { 1.0, 1.0, 0.95, 0.95, 0.95, 0.95, 1.0 };
constexpr double LiveEqPresenceFullDeficitDb { 11.0 };
constexpr double LiveEqPresenceAbsentDeficitDb { 16.0 };
constexpr double LiveEqPresenceAbsFullDb { -44.0 };
constexpr double LiveEqPresenceAbsFloorDb { -54.0 };

constexpr double ToneLowHz { 75.0 };
constexpr double ToneLowQ { 0.72 };
constexpr double ToneLowDipHz { 220.0 };
constexpr double ToneLowDipQ { 1.05 };
constexpr double ToneLowDipRatio { -0.28 };
constexpr double ToneMidHz { 1100.0 };
constexpr double ToneMidQ { 0.60 };
constexpr double ToneHighHz { 6500.0 };
constexpr double ToneHighQ { 0.65 };

struct ProfileVoicing
{
    std::array<double, MagicMaster::EqBandCount> contour;

    struct
    {
        double lowAttackMs;
        double lowRatioScale;
        double lowPushScale;
        double thresholdTrimDb;
    } mb;

    struct
    {
        double midWidthTrim;
        double highWidthTrim;
        double sheenLevelOffsetDb;
    } stereo;

    struct
    {
        double clipCeilingOffsetDb;
        double clipKneeDb;
    } clipper;
};

constexpr std::array<ProfileVoicing, MagicMaster::BuiltInProfileCount> ProfileVoicings { {
  // Edm
  { { 4.0, 3.5, 1.6, 0.2, -0.3, -1.7, -5.5 },
    { 22.0, 1.0, 1.0, 0.0 },
    { 0.0, 0.0, 0.0 },
    { 2.0, 3.0 } },
  // ClubBass
  { { 6.5, 5.0, 1.2, -0.8, -0.8, -2.5, -7.0 },
    { 28.0, 1.0, 0.72, -0.8 },
    { -0.04, -0.04, -3.0 },
    { 1.5, 3.5 } },
  // Festival
  { { 5.5, 4.5, 0.6, -1.2, 0.2, 0.0, -3.5 },
    { 36.0, 0.85, 1.05, 0.6 },
    { 0.06, 0.14, 3.0 },
    { 0.8, 2.5 } },
  // HouseWarm
  { { 3.5, 4.5, 2.0, 1.0, -0.8, -3.2, -8.5 },
    { 16.0, 1.15, 0.90, 0.3 },
    { 0.03, -0.03, -4.0 },
    { 2.5, 4.0 } },
  // TechnoPunch
  { { 4.5, 5.5, 1.2, 0.8, 1.2, -1.0, -6.5 },
    { 42.0, 0.75, 1.15, 0.8 },
    { -0.06, -0.08, -4.0 },
    { 0.4, 2.0 } },
  // TranceAir
  { { 3.0, 3.5, 1.2, -0.3, 0.2, -0.5, -3.8 },
    { 18.0, 0.90, 1.10, 0.2 },
    { 0.08, 0.10, 2.5 },
    { 2.2, 3.2 } },
  // Synthwave
  { { 3.0, 4.0, 2.2, 1.0, -0.5, -1.8, -7.5 },
    { 24.0, 1.10, 0.85, 0.4 },
    { 0.07, 0.08, -2.0 },
    { 1.8, 4.0 } },
  // FlatPink
  { { 0.0, 0.0, 0.0, 0.0, 0.0, -0.5, -4.5 },
    { 20.0, 1.0, 1.0, -0.5 },
    { -0.04, -0.06, -5.0 },
    { 2.8, 3.5 } },
  // PopVocal
  { { 2.5, 3.0, 1.2, 0.2, 0.6, 0.2, -3.5 },
    { 20.0, 1.0, 0.95, 0.2 },
    { 0.02, 0.06, 1.5 },
    { 1.8, 3.2 } },
  // AcousticAmbient
  { { 1.0, 2.0, 1.5, 0.8, 0.0, -1.8, -6.0 },
    { 30.0, 0.65, 0.65, -1.8 },
    { 0.05, 0.06, -14.0 },
    { 3.5, 4.5 } },
  // HipHopTrap
  { { 6.5, 4.0, -0.3, -0.5, 0.5, 0.0, -4.0 },
    { 34.0, 0.85, 0.78, 0.4 },
    { -0.02, 0.08, 1.5 },
    { 0.7, 2.4 } },
  // LoFiVintage
  { { -1.0, 1.5, 2.8, 1.8, -0.4, -4.2, -10.5 },
    { 14.0, 1.25, 1.05, 0.5 },
    { -0.08, -0.10, -14.0 },
    { 1.6, 5.0 } },
} };

ProfileVoicing resolveProfileVoicing(MagicMaster::EqProfile profile, const MasterProfile * customProfile = nullptr)
{
    if (profile == MagicMaster::EqProfile::Custom && customProfile && customProfile->valid) {
        return ProfileVoicing {
            customProfile->contour,
            { customProfile->mbLowAttackMs, customProfile->mbLowRatioScale, customProfile->mbLowPushScale, customProfile->mbThresholdTrimDb },
            { customProfile->stereoMidWidthTrim, customProfile->stereoHighWidthTrim, customProfile->stereoSheenOffsetDb },
            { customProfile->clipCeilingOffsetDb, customProfile->clipKneeDb }
        };
    }
    const size_t idx { std::min(static_cast<size_t>(profile), MagicMaster::BuiltInProfileCount - 1) };
    return ProfileVoicings[idx];
}

double softLimitReductionDb(double grDb, double maxRangeDb)
{
    if (grDb >= 0.0 || maxRangeDb <= 0.0) {
        return 0.0;
    }
    return -maxRangeDb * std::tanh((-grDb) / maxRangeDb);
}

} // namespace

void MagicMaster::CorrelationTracker::update(double left, double right, double coeff)
{
    lr = coeff * lr + (1.0 - coeff) * (left * right);
    ll = coeff * ll + (1.0 - coeff) * (left * left);
    rr = coeff * rr + (1.0 - coeff) * (right * right);
    const double denom { std::sqrt(std::max(0.0, ll * rr)) };
    if (denom > 1.0e-12) {
        lastCorrelation = std::clamp(lr / denom, -1.0, 1.0);
    }
}

void MagicMaster::CorrelationTracker::reset()
{
    lr = 0.0;
    ll = 0.0;
    rr = 0.0;
    lastCorrelation = 1.0;
}

MagicMaster::MagicMaster()
{
    namespace C = Constants::NahdXml;

    addParameter(Parameter { C::xmlKeyThreshold().toStdString(), 0.75f, -2400, 0, -600, 100 });
    addParameter(Parameter { C::xmlKeyCeiling().toStdString(), 0.8f, -600, 0, -120, 100 });
    addParameter(Parameter { C::xmlKeyInputGain().toStdString(), inputGainPosition(0.0), static_cast<int>(-MaxInputGainDb * 100.0), static_cast<int>(MaxInputGainDb * 100.0), 0, 100 });
    addParameter(Parameter { C::xmlKeyEqProfile().toStdString(), 0.0f, 0, static_cast<int>(EqProfileCount) - 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeySubCleanEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyEqEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    // An EqMode. Default by default, so a project saved before it corrects as much as it did. It was a
    // Gentle switch before Wide, and the values of that switch still mean the same.
    addParameter(Parameter { C::xmlKeyEqGentle().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyResonanceEnabled().toStdString(), 1.0f, 0, 2, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { C::xmlKeyMultibandEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyLowGain().toStdString(), 0.5f, -600, 600, 0, 100 });
    addParameter(Parameter { C::xmlKeyMidGain().toStdString(), 0.5f, -600, 600, 0, 100 });
    addParameter(Parameter { C::xmlKeyHighGain().toStdString(), 0.5f, -600, 600, 0, 100 });
    addParameter(Parameter { C::xmlKeyStereoEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyClipperEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyLimiterEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { C::xmlKeyTruePeak().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });

    using Display = ParameterDisplay;
    setParameterDisplay(C::xmlKeyThreshold().toStdString(), { .mapping = Display::Mapping::Value, .unit = "dB", .min = MinThresholdDb, .max = MaxThresholdDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Threshold") });
    setParameterDisplay(C::xmlKeyCeiling().toStdString(), { .mapping = Display::Mapping::Value, .unit = "dBTP", .min = MinCeilingDb, .max = MaxCeilingDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Ceiling") });
    setParameterDisplay(C::xmlKeyInputGain().toStdString(), { .mapping = Display::Mapping::Value, .unit = "dB", .min = -MaxInputGainDb, .max = MaxInputGainDb, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Input Trim") });
    setParameterDisplay(C::xmlKeyLowGain().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "dB", .min = -MaxToneGainDb, .max = MaxToneGainDb, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Low") });
    setParameterDisplay(C::xmlKeyMidGain().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "dB", .min = -MaxToneGainDb, .max = MaxToneGainDb, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mid") });
    setParameterDisplay(C::xmlKeyHighGain().toStdString(), { .mapping = Display::Mapping::Linear, .unit = "dB", .min = -MaxToneGainDb, .max = MaxToneGainDb, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "High") });

    for (size_t b = 0; b < EqBandCount; b++) {
        m_meterAutoEqBandDb[b].store(0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandLimited[b].store(false, std::memory_order_relaxed);
        m_meterAutoEqBandDesiredDb[b].store(0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandLimitDb[b].store(0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandBassExcessHeld[b].store(false, std::memory_order_relaxed);
    }
    for (auto & meter : m_meterMbReductionDb) {
        meter.store(0.0f, std::memory_order_relaxed);
    }

    syncParameters();
    updateClipperLevels();
    m_limiter.setLookaheadMs(4.0);
    m_limiter.setAutoRelease(true);
    m_limiter.setBoost(true);
    m_limiter.setTruePeak(m_truePeakEnabled);

    updateStageConfigurations(true);
    m_inputTrimGain.setTargetDb(m_inputGainDb, sampleRate());
    m_inputTrimGain.reset();
    m_eqAutoGain.reset();
    m_toneAutoGain.reset();
    m_quietFrames = InitialQuietFrames;
}

MagicMaster::~MagicMaster() = default;

std::string MagicMaster::typeIdString()
{
    return "e9efb3ca-f61b-46fb-8095-979d318903db";
}

std::string MagicMaster::type() const
{
    return Constants::RackEffectType::magicMaster().toStdString();
}

std::string MagicMaster::typeId() const
{
    return typeIdString();
}

std::vector<std::string> MagicMaster::modulationPriority() const
{
    namespace C = Constants::NahdXml;
    return {
        C::xmlKeyThreshold().toStdString(),
        C::xmlKeyCeiling().toStdString(),
        C::xmlKeyInputGain().toStdString(),
        C::xmlKeyLowGain().toStdString(),
        C::xmlKeyMidGain().toStdString(),
        C::xmlKeyHighGain().toStdString(),
    };
}

const EffectPresetList & MagicMaster::factoryPresets() const
{
    return MagicMasterPresets::presets();
}

Effect::PresetExemptValues MagicMaster::presetExemptValues() const
{
    namespace C = Constants::NahdXml;
    auto values { Effect::presetExemptValues() };
    for (const auto & key : { C::xmlKeyThreshold().toStdString(), C::xmlKeyCeiling().toStdString(), C::xmlKeyInputGain().toStdString(), C::xmlKeyTruePeak().toStdString(), C::xmlKeyEqGentle().toStdString(), C::xmlKeyResonanceEnabled().toStdString() }) {
        if (const auto p { parameter(key) }; p) {
            values.emplace_back(key, p->get().value());
        }
    }
    return values;
}

void MagicMaster::setSampleRate(double sampleRate)
{
    // The racks set the rate before every block. Configuring again for the same rate would clear
    // the resonance tamer's analysis each time, so that it never saw more than one block.
    if (sampleRate == m_configuredSampleRate) {
        return;
    }
    Effect::setSampleRate(sampleRate);
    m_dcBlockerL.setSampleRate(sampleRate);
    m_dcBlockerR.setSampleRate(sampleRate);
    m_monoBassL.setSampleRate(sampleRate);
    m_monoBassR.setSampleRate(sampleRate);
    m_mbLowSplitL.setSampleRate(sampleRate);
    m_mbHighSplitL.setSampleRate(sampleRate);
    m_mbLowAllPassL.setSampleRate(sampleRate);
    m_mbLowSplitR.setSampleRate(sampleRate);
    m_mbHighSplitR.setSampleRate(sampleRate);
    m_mbLowAllPassR.setSampleRate(sampleRate);
    m_stLowSplitL.setSampleRate(sampleRate);
    m_stHighSplitL.setSampleRate(sampleRate);
    m_stLowAllPassL.setSampleRate(sampleRate);
    m_stLowSplitR.setSampleRate(sampleRate);
    m_stHighSplitR.setSampleRate(sampleRate);
    m_stLowAllPassR.setSampleRate(sampleRate);
    m_limiter.setSampleRate(sampleRate);
    m_outputLoudness.setSampleRate(static_cast<uint32_t>(std::max(1.0, sampleRate)));
    m_outputTruePeak.setSampleRate(sampleRate);
    m_peakDetector.configure(sampleRate);
    m_resonanceBank.setSampleRate(sampleRate);

    updateStageConfigurations(true);
}

void MagicMaster::setBpm(float bpm)
{
    Effect::setBpm(bpm);
    const double activeBpm { m_activeSongContext.hasSongData ? std::clamp(m_activeSongContext.bpm, 40.0, 300.0) : static_cast<double>(bpm) };
    m_limiter.setBpm(activeBpm);
}

size_t MagicMaster::latencyFrames(double sampleRate) const
{
    if (m_calibrationBypass.load(std::memory_order_relaxed)) {
        return 0;
    }

    namespace C = Constants::NahdXml;
    size_t total { 0 };
    if (const auto clipperParam { parameter(C::xmlKeyClipperEnabled().toStdString()) }; !clipperParam || clipperParam->get().value() >= 0.5f) {
        total += ClipperOversampleLatencyFrames;
    }
    if (const auto limiterParam { parameter(C::xmlKeyLimiterEnabled().toStdString()) }; !limiterParam || limiterParam->get().value() >= 0.5f) {
        total += TruePeakLimiterCore::latencyFramesFor(sampleRate, 4.0);
    }
    return total;
}

bool MagicMaster::isSettled() const
{
    if (m_calibrationBypass.load(std::memory_order_relaxed)) {
        return true;
    }
    const size_t currentLatency { latencyFrames(sampleRate()) };
    return (!m_limiterEnabled || m_limiter.isSettled()) && (!m_eqEnabled || m_tameMode == TameMode::Off || m_resonanceBank.isSettled()) && (m_quietFrames >= currentLatency);
}

bool MagicMaster::isDspIdle() const
{
    if (!isSettled()) {
        return false;
    }
    if (m_clipperEnabled && std::abs(m_clipReductionDb) >= 1.0e-4) {
        return false;
    }
    if (m_multibandEnabled && std::ranges::any_of(m_mbComps, [](const auto & comp) { return std::abs(comp.reductionDb()) >= 1.0e-4; })) {
        return false;
    }
    return true;
}

bool MagicMaster::isIdle() const
{
    if (m_calibrationBypass.load(std::memory_order_relaxed)) {
        return true;
    }
    if (m_contextDirty.load(std::memory_order_relaxed) || m_calibrationDirty.load(std::memory_order_relaxed) || m_resetMetersRequested.load(std::memory_order_relaxed)) {
        return false;
    }
    return isDspIdle() && m_outputLoudness.isSettled() && m_outputTruePeak.isSettled();
}

void MagicMaster::setSongContext(const SongContext & context)
{
    {
        std::lock_guard<std::mutex> lock { m_stateMutex };
        m_pendingSongContext = context;
    }
    m_contextDirty.store(true, std::memory_order_release);
}

SongContext MagicMaster::songContext() const
{
    std::lock_guard<std::mutex> lock { m_stateMutex };
    return m_pendingSongContext;
}

void MagicMaster::requestResetMeters()
{
    m_outputLoudness.requestReset();
    m_resetMetersRequested.store(true, std::memory_order_relaxed);
    m_meterShortTermLufs.store(LoudnessMeter::MinimumLufs, std::memory_order_relaxed);
    m_meterIntegratedLufs.store(LoudnessMeter::MinimumLufs, std::memory_order_relaxed);
    m_meterTruePeakDb.store(-70.0f, std::memory_order_relaxed);
    m_meterTruePeakHoldDb.store(-70.0f, std::memory_order_relaxed);
}

void MagicMaster::setCalibration(const MasterCalibration & calibration)
{
    {
        std::lock_guard<std::mutex> lock { m_stateMutex };
        m_pendingCalibration = calibration;
    }
    m_calibrationDirty.store(true, std::memory_order_release);
    m_meterIsCalibrated.store(calibration.valid, std::memory_order_relaxed);
    if (!calibration.valid) {
        for (size_t b = 0; b < EqBandCount; b++) {
            m_meterAutoEqBandDb[b].store(0.0f, std::memory_order_relaxed);
            m_meterAutoEqBandLimited[b].store(false, std::memory_order_relaxed);
            m_meterAutoEqBandDesiredDb[b].store(0.0f, std::memory_order_relaxed);
            m_meterAutoEqBandLimitDb[b].store(0.0f, std::memory_order_relaxed);
            m_meterAutoEqBandBassExcessHeld[b].store(false, std::memory_order_relaxed);
        }
        m_meterAutoEqMaxMoveDb.store(0.0f, std::memory_order_relaxed);
        m_meterInputTrimLimitReason.store(0, std::memory_order_relaxed);
        m_meterInputTrimDesiredDb.store(0.0f, std::memory_order_relaxed);
        m_meterInputTrimAppliedDb.store(0.0f, std::memory_order_relaxed);
    }
}

void MagicMaster::clearCalibration()
{
    setCalibration(MasterCalibration {});
}

MasterCalibration MagicMaster::calibration() const
{
    std::lock_guard<std::mutex> lock { m_stateMutex };
    return m_pendingCalibration;
}

void MagicMaster::setCalibrationBypass(bool bypass)
{
    m_calibrationBypass.store(bypass, std::memory_order_relaxed);
}

void MagicMaster::applyCalibratedInputTrim(double trimDb)
{
    if (const auto p { parameter(Constants::NahdXml::xmlKeyInputGain().toStdString()) }; p) {
        p->get().setValue(inputGainPosition(trimDb));
        sync();
    }
}

void MagicMaster::setCustomProfile(const MasterProfile & profile)
{
    {
        std::lock_guard<std::mutex> lock { m_stateMutex };
        m_pendingCustomProfile = profile;
    }
    m_customProfileDirty.store(true, std::memory_order_release);
}

void MagicMaster::clearCustomProfile()
{
    setCustomProfile(MasterProfile {});
}

MasterProfile MagicMaster::customProfile() const
{
    std::lock_guard<std::mutex> lock { m_stateMutex };
    return m_pendingCustomProfile;
}

double MagicMaster::inputGainDb() const
{
    return m_inputGainDb;
}

double MagicMaster::thresholdDb() const
{
    return m_thresholdDb;
}

double MagicMaster::ceilingDb() const
{
    return m_ceilingDb;
}

MagicMaster::EqProfile MagicMaster::eqProfile() const
{
    return m_eqProfile;
}

double MagicMaster::eqStrength() const
{
    return eqMode() == EqMode::Gentle ? GentleEqStrength : 1.0;
}

MagicMaster::EqMode MagicMaster::eqMode() const
{
    return m_eqMode.load(std::memory_order_relaxed);
}

const MagicMaster::EqCaps & MagicMaster::eqCaps() const
{
    return eqMode() == EqMode::Wide ? WideEqCaps : DefaultEqCaps;
}

double MagicMaster::lowGainDb() const
{
    return m_toneLowDb;
}

double MagicMaster::midGainDb() const
{
    return m_toneMidDb;
}

double MagicMaster::highGainDb() const
{
    return m_toneHighDb;
}

MagicMaster::TameMode MagicMaster::tameMode() const
{
    return m_tameMode;
}

bool MagicMaster::resonanceEnabled() const
{
    return m_tameMode != TameMode::Off;
}

bool MagicMaster::truePeakEnabled() const
{
    return m_truePeakEnabled;
}

MasterCalibration MagicMaster::calibrateFromStereo(std::span<const float> interleavedStereo, uint32_t sampleRate) const
{
    return MagicMasterCalibrator::calibrate(*this, interleavedStereo, sampleRate);
}

void MagicMaster::pullPendingSnapshots()
{
    if (m_contextDirty.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lock { m_stateMutex, std::try_to_lock };
        if (lock.owns_lock()) {
            m_activeSongContext = m_pendingSongContext;
            m_contextDirty.store(false, std::memory_order_relaxed);
            if (m_activeSongContext.hasSongData && m_activeSongContext.bpm > 0.0) {
                setBpm(static_cast<float>(m_activeSongContext.bpm));
            }
            if (m_activeCalibration.valid && m_activeCalibration.hasMeasuredSpectrum) {
                recalculateCalibratedEq();
            }
            updateMultibandThresholds();
        }
    }

    bool customProfileUpdated { false };
    if (m_customProfileDirty.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lock { m_stateMutex, std::try_to_lock };
        if (lock.owns_lock()) {
            m_activeCustomProfile = m_pendingCustomProfile;
            m_customProfileDirty.store(false, std::memory_order_relaxed);
            m_customProfileVersion++;
            customProfileUpdated = true;
        }
    }

    if (m_calibrationDirty.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lock { m_stateMutex, std::try_to_lock };
        if (lock.owns_lock()) {
            m_activeCalibration = m_pendingCalibration;
            m_calibrationDirty.store(false, std::memory_order_relaxed);
            m_meterIsCalibrated.store(m_activeCalibration.valid, std::memory_order_relaxed);
            if (m_activeCalibration.valid) {
                if (m_activeCalibration.hasMeasuredSpectrum) {
                    m_eqBandLimits = computeAutoEqEvaluation(m_activeCalibration.measuredBandRelDb, m_eqProfile, m_activeSongContext, CalibratedEqSlope, eqStrength(), &m_activeCustomProfile, eqCaps());
                    for (size_t b = 0; b < EqBandCount; b++) {
                        m_activeCalibration.autoEqBandDb[b] = m_eqBandLimits[b].appliedDb;
                    }
                } else {
                    m_eqBandLimits = {};
                }
                m_eqGainDb = m_activeCalibration.autoEqBandDb;
                updateAutoEqCoefficients();
            } else {
                m_eqBandLimits = {};
                m_eqGainDb.fill(0.0);
                updateAutoEqCoefficients();
            }
            publishAutoEqMeters();
            publishInputTrimLimit();
            publishResonanceMeter();
            updateMultibandThresholds();
        }
    } else if (customProfileUpdated && m_activeCalibration.valid && m_activeCalibration.hasMeasuredSpectrum) {
        recalculateCalibratedEq();
        updateMultibandThresholds();
        updateClipperLevels();
    } else if (customProfileUpdated) {
        updateMultibandThresholds();
        updateClipperLevels();
    }
}

void MagicMaster::syncParameters()
{
    namespace C = Constants::NahdXml;

    const double prevInputGainDb { m_inputGainDb };
    const double prevThresholdDb { m_thresholdDb };
    const double prevCeilingDb { m_ceilingDb };
    const EqProfile prevEqProfile { m_eqProfile };
    const double prevToneLowDb { m_toneLowDb };
    const double prevToneMidDb { m_toneMidDb };
    const double prevToneHighDb { m_toneHighDb };
    const bool prevEqEnabled { m_eqEnabled };
    const EqMode prevEqMode { eqMode() };
    const double prevEqStrength { eqStrength() };
    const TameMode prevTameMode { m_tameMode };
    const bool prevLimiterEnabled { m_limiterEnabled };
    if (const auto p { parameter(C::xmlKeyInputGain().toStdString()) }; p) {
        m_inputGainDb = inputGainDb(p->get().value());
    }
    if (const auto p { parameter(C::xmlKeyThreshold().toStdString()) }; p) {
        m_thresholdDb = MinThresholdDb + static_cast<double>(p->get().value()) * (MaxThresholdDb - MinThresholdDb);
    }
    if (const auto p { parameter(C::xmlKeyCeiling().toStdString()) }; p) {
        m_ceilingDb = MinCeilingDb + static_cast<double>(p->get().value()) * (MaxCeilingDb - MinCeilingDb);
    }
    if (const auto p { parameter(C::xmlKeyEqProfile().toStdString()) }; p) {
        const int idx { std::clamp(static_cast<int>(std::lround(p->get().value())), 0, static_cast<int>(EqProfileCount) - 1) };
        m_eqProfile = static_cast<EqProfile>(idx);
    }
    if (const auto p { parameter(C::xmlKeySubCleanEnabled().toStdString()) }; p) {
        m_subCleanEnabled = p->get().value() > 0.5f;
    }
    if (const auto p { parameter(C::xmlKeyEqEnabled().toStdString()) }; p) {
        m_eqEnabled = p->get().value() > 0.5f;
    }
    if (const auto p { parameter(C::xmlKeyEqGentle().toStdString()) }; p) {
        const int idx { std::clamp(static_cast<int>(std::lround(p->get().value())), 0, 2) };
        m_eqMode.store(static_cast<EqMode>(idx), std::memory_order_relaxed);
    }
    if (const auto p { parameter(C::xmlKeyResonanceEnabled().toStdString()) }; p) {
        const int idx { std::clamp(static_cast<int>(std::lround(p->get().value())), 0, 2) };
        m_tameMode = static_cast<TameMode>(idx);
    }
    if (const auto p { parameter(C::xmlKeyMultibandEnabled().toStdString()) }; p) {
        m_multibandEnabled = p->get().value() > 0.5f;
    }
    if (const auto p { parameter(C::xmlKeyLowGain().toStdString()) }; p) {
        m_toneLowDb = toneGainDb(p->get().value());
    }
    if (const auto p { parameter(C::xmlKeyMidGain().toStdString()) }; p) {
        m_toneMidDb = toneGainDb(p->get().value());
    }
    if (const auto p { parameter(C::xmlKeyHighGain().toStdString()) }; p) {
        m_toneHighDb = toneGainDb(p->get().value());
    }
    if (const auto p { parameter(C::xmlKeyStereoEnabled().toStdString()) }; p) {
        m_stereoEnabled = p->get().value() > 0.5f;
    }
    if (const auto p { parameter(C::xmlKeyClipperEnabled().toStdString()) }; p) {
        m_clipperEnabled = p->get().value() > 0.5f;
    }
    if (const auto p { parameter(C::xmlKeyLimiterEnabled().toStdString()) }; p) {
        m_limiterEnabled = p->get().value() > 0.5f;
    }
    if (const auto p { parameter(C::xmlKeyTruePeak().toStdString()) }; p) {
        m_truePeakEnabled = p->get().value() > 0.5f;
    }

    if (std::abs(m_toneLowDb - prevToneLowDb) > 1.0e-9
        || std::abs(m_toneMidDb - prevToneMidDb) > 1.0e-9
        || std::abs(m_toneHighDb - prevToneHighDb) > 1.0e-9) {
        updateToneEqCoefficients();
    }

    const EqMode currentEqMode { eqMode() };
    const double currentEqStrength { eqStrength() };

    // A scan measured the spectrum, not the gains: a profile or EQ mode picked afterwards is
    // applied to it at once, with no new scan
    if ((m_eqProfile != prevEqProfile || currentEqMode != prevEqMode) && m_activeCalibration.valid && m_activeCalibration.hasMeasuredSpectrum) {
        recalculateCalibratedEq();
    } else if ((m_tameMode != prevTameMode || currentEqStrength != prevEqStrength) && m_activeCalibration.valid) {
        updateAutoEqCoefficients();
    }

    if (std::abs(m_inputGainDb - prevInputGainDb) > 1.0e-9) {
        m_inputTrimGain.setTargetDb(m_inputGainDb, sampleRate());
        publishInputTrimLimit();
    }

    if (std::abs(m_inputGainDb - prevInputGainDb) > 1.0e-9
        || std::abs(m_thresholdDb - prevThresholdDb) > 1.0e-9
        || std::abs(m_ceilingDb - prevCeilingDb) > 1.0e-9
        || m_eqProfile != prevEqProfile) {
        updateMultibandThresholds();
    }
    if (std::abs(m_thresholdDb - prevThresholdDb) > 1.0e-9
        || std::abs(m_ceilingDb - prevCeilingDb) > 1.0e-9
        || m_limiterEnabled != prevLimiterEnabled
        || m_eqProfile != prevEqProfile) {
        updateClipperLevels();
    }

    if (prevTameMode != TameMode::Off && m_tameMode == TameMode::Off) {
        m_peakDetector.reset();
        m_resonanceBank.reset();
    }
    if (m_eqEnabled != prevEqEnabled) {
        publishAutoEqMeters();
    }
    if (m_tameMode != prevTameMode || currentEqStrength != prevEqStrength || m_eqEnabled != prevEqEnabled) {
        publishResonanceMeter();
    }

    m_limiter.setThresholdDb(m_thresholdDb);
    m_limiter.setCeilingDb(m_ceilingDb);
    m_limiter.setLookaheadMs(4.0);
    m_limiter.setAutoRelease(true);
    m_limiter.setBoost(true);
    m_limiter.setTruePeak(m_truePeakEnabled);
    m_meterLimiterBoostDb.store(m_limiterEnabled ? static_cast<float>(std::max(0.0, m_ceilingDb - m_thresholdDb)) : 0.0f, std::memory_order_relaxed);
}

std::array<double, MagicMaster::EqBandCount> MagicMaster::eqProfileContour(EqProfile profile, const SongContext & context, const MasterProfile * customProfile)
{
    auto contour { resolveProfileVoicing(profile, customProfile).contour };
    if (profile != EqProfile::FlatPink) {
        if (context.hasSubOr808) {
            contour[0] -= 0.5;
        }
        if (context.arrangementDensity >= 0.65) {
            contour[2] -= 0.5;
        }
        if (context.hasBrightOrFmSynths) {
            contour[5] -= 0.5;
        }
    }
    return contour;
}

std::array<MagicMaster::AutoEqBandLimit, MagicMaster::EqBandCount> MagicMaster::computeAutoEqEvaluation(
  const std::array<double, EqBandCount> & measuredRelDb,
  EqProfile profile,
  const SongContext & context,
  double slope,
  double strength,
  const MasterProfile * customProfile,
  const EqCaps & caps)
{
    std::array<AutoEqBandLimit, EqBandCount> out {};
    const auto contour { eqProfileContour(profile, context, customProfile) };
    const double maxMove { (context.arrangementDensity <= 0.3 ? caps.sparseMoveDb : caps.moveDb) * strength };
    const double bassExcessDb { std::max(0.0, measuredRelDb[1] - contour[1]) };
    const double maxSubBoost { std::max(0.0, caps.subBoostDb - bassExcessDb) * strength };
    const double maxLowMidCut { caps.lowMidCutDb * strength };
    const double maxAirBoost { caps.airBoostDb * strength };
    for (size_t b = 0; b < EqBandCount; b++) {
        const double err { contour[b] - measuredRelDb[b] };
        double upLimit { maxMove };
        double downLimit { maxMove };
        if (b == 0) {
            upLimit = std::min(maxMove, maxSubBoost);
        } else if (b == 2) {
            downLimit = std::min(maxMove, maxLowMidCut);
        } else if (b == EqBandCount - 1) {
            upLimit = std::min(maxMove, maxAirBoost);
        }
        if (std::abs(err) > 0.25) {
            const double excess { std::abs(err) - 0.25 };
            const double raw { (err >= 0.0 ? excess : -excess) * slope * strength };
            const double applied { std::clamp(raw, -downLimit, upLimit) };
            out[b].desiredDb = raw;
            out[b].appliedDb = applied;
            if (raw > upLimit && (raw - applied) >= AutoEqLimitWarningThresholdDb) {
                out[b].limited = true;
                out[b].limitDb = upLimit;
                out[b].bassExcessHeld = (b == 0 && bassExcessDb > 0.0 && maxSubBoost < caps.subBoostDb * strength);
            } else if (raw < -downLimit && (applied - raw) >= AutoEqLimitWarningThresholdDb) {
                out[b].limited = true;
                out[b].limitDb = -downLimit;
            } else {
                out[b].limited = false;
                out[b].limitDb = raw >= 0.0 ? upLimit : -downLimit;
            }
        } else {
            out[b].limitDb = err >= 0.0 ? upLimit : -downLimit;
        }
    }
    return out;
}

std::array<double, MagicMaster::EqBandCount> MagicMaster::computeAutoEqGains(
  const std::array<double, EqBandCount> & measuredRelDb,
  EqProfile profile,
  const SongContext & context,
  double slope,
  double strength,
  const MasterProfile * customProfile,
  const EqCaps & caps)
{
    const auto eval { computeAutoEqEvaluation(measuredRelDb, profile, context, slope, strength, customProfile, caps) };
    std::array<double, EqBandCount> eqDb {};
    for (size_t b = 0; b < EqBandCount; b++) {
        eqDb[b] = eval[b].appliedDb;
    }
    return eqDb;
}

double MagicMaster::computeSubHpfHz(const SongContext & context)
{
    return context.hasSongData
      ? std::clamp(context.lowestBassHz * 0.72, 22.0, context.hasSubOr808 ? 26.0 : 36.0)
      : 28.0;
}

double MagicMaster::guardStereoWidth(double desiredWidth, double correlation)
{
    constexpr double NarrowCeilingCorr { 0.25 };
    constexpr double FullWidthFloorCorr { 0.55 };

    if (correlation <= NarrowCeilingCorr) {
        const double safeCap { correlation < 0.0
                                 ? std::clamp(0.90 + 0.30 * correlation, 0.75, 0.90)
                                 : 0.90 + 0.10 * (correlation / NarrowCeilingCorr) };
        return std::min(desiredWidth, safeCap);
    }
    if (desiredWidth <= 1.0 || correlation >= FullWidthFloorCorr) {
        return desiredWidth;
    }
    const double ramp { (correlation - NarrowCeilingCorr) / (FullWidthFloorCorr - NarrowCeilingCorr) };
    return 1.0 + (desiredWidth - 1.0) * ramp;
}

void MagicMaster::publishAutoEqMeters()
{
    double maxEqMove { 0.0 };
    for (size_t b = 0; b < EqBandCount; b++) {
        const float bandDb { m_eqEnabled ? static_cast<float>(m_eqGainDb[b]) : 0.0f };
        m_meterAutoEqBandDb[b].store(bandDb, std::memory_order_relaxed);
        const bool limited { m_eqEnabled && m_eqBandLimits[b].limited };
        m_meterAutoEqBandLimited[b].store(limited, std::memory_order_relaxed);
        m_meterAutoEqBandDesiredDb[b].store(limited ? static_cast<float>(m_eqBandLimits[b].desiredDb) : 0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandLimitDb[b].store(limited ? static_cast<float>(m_eqBandLimits[b].limitDb) : 0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandBassExcessHeld[b].store(limited && m_eqBandLimits[b].bassExcessHeld, std::memory_order_relaxed);
        if (m_eqEnabled && std::abs(m_eqGainDb[b]) > std::abs(maxEqMove)) {
            maxEqMove = m_eqGainDb[b];
        }
    }
    m_meterAutoEqMaxMoveDb.store(static_cast<float>(maxEqMove), std::memory_order_relaxed);
}

void MagicMaster::publishInputTrimLimit()
{
    InputTrimLimit::Reason reason { InputTrimLimit::Reason::None };
    float desired { 0.0f };
    float applied { 0.0f };
    if (m_activeCalibration.valid && m_activeCalibration.measuredInputLufs > -60.0) {
        const double rawTrimDb { TargetCalibratedInputLufs - m_activeCalibration.measuredInputLufs };
        if (std::abs(rawTrimDb) > MaxInputGainDb + 0.5 && std::abs(m_inputGainDb) >= MaxInputGainDb - 0.25) {
            reason = InputTrimLimit::Reason::RangeLimit;
            desired = static_cast<float>(rawTrimDb);
            applied = static_cast<float>(m_inputGainDb);
        } else if (m_activeCalibration.measuredInputPeakDb > -60.0) {
            const double peakCapDb { CalibratedInputPeakCapDb - m_activeCalibration.measuredInputPeakDb };
            if (peakCapDb < rawTrimDb - 2.0 && std::abs(m_inputGainDb - m_activeCalibration.recommendedInputTrimDb) <= 0.25) {
                reason = InputTrimLimit::Reason::PeakHeadroom;
                desired = static_cast<float>(rawTrimDb);
                applied = static_cast<float>(m_inputGainDb);
            }
        }
    }
    m_meterInputTrimLimitReason.store(static_cast<int>(reason), std::memory_order_relaxed);
    m_meterInputTrimDesiredDb.store(desired, std::memory_order_relaxed);
    m_meterInputTrimAppliedDb.store(applied, std::memory_order_relaxed);
}

void MagicMaster::publishResonanceMeter()
{
    double maxCut { 0.0 };
    if (m_eqEnabled && m_tameMode != TameMode::Off) {
        if (m_tameMode == TameMode::Full) {
            maxCut = m_calibratedNotchMaxCutDb;
        }
        std::array<TrackingBellBank::Bell, TrackingBellBank::MaxBells> bells {};
        const size_t activeCount { m_resonanceBank.activeBells(bells) };
        for (size_t i = 0; i < activeCount; i++) {
            maxCut = std::min(maxCut, bells[i].gainDb);
        }
    }
    m_meterResonanceCutDb.store(static_cast<float>(maxCut), std::memory_order_relaxed);
}

void MagicMaster::recalculateCalibratedEq()
{
    m_eqBandLimits = computeAutoEqEvaluation(m_activeCalibration.measuredBandRelDb, m_eqProfile, m_activeSongContext, CalibratedEqSlope, eqStrength(), &m_activeCustomProfile, eqCaps());
    for (size_t b = 0; b < EqBandCount; b++) {
        m_activeCalibration.autoEqBandDb[b] = m_eqBandLimits[b].appliedDb;
    }
    m_eqGainDb = m_activeCalibration.autoEqBandDb;
    updateAutoEqCoefficients();
    publishAutoEqMeters();
    publishResonanceMeter();
}

void MagicMaster::updateClipperLevels()
{
    const auto voicing { resolveProfileVoicing(m_eqProfile, &m_activeCustomProfile) };
    const double clipCeilingDb { m_limiterEnabled
                                   ? std::min(0.0, std::min(m_thresholdDb, m_ceilingDb) + voicing.clipper.clipCeilingOffsetDb)
                                   : m_ceilingDb };
    m_clipCeilingLin = std::max(1.0e-5, static_cast<double>(Utils::Dsp::dbToLinear(static_cast<float>(clipCeilingDb))));
    const double kneeDb { m_limiterEnabled ? voicing.clipper.clipKneeDb : std::min(2.5, voicing.clipper.clipKneeDb) };
    m_clipKneeLin = m_clipCeilingLin * static_cast<double>(Utils::Dsp::dbToLinear(static_cast<float>(-kneeDb)));
    m_clipHeadroom = m_clipCeilingLin - m_clipKneeLin;
    m_clipInvHeadroom = m_clipHeadroom > 0.0 ? 1.0 / m_clipHeadroom : 0.0;
}

void MagicMaster::updateAutoEqCoefficients()
{
    const double sr { sampleRate() > 0.0 ? sampleRate() : 48000.0 };

    if (std::abs(m_eqGainDb[0]) < 1.0e-6) {
        m_eqBands[0].filterL.setBypass();
        m_eqBands[0].filterR.setBypass();
    } else {
        m_eqBands[0].filterL.calculateLowShelf(EqCenterHz[0], sr, EqQ[0], m_eqGainDb[0]);
        m_eqBands[0].filterR.calculateLowShelf(EqCenterHz[0], sr, EqQ[0], m_eqGainDb[0]);
    }
    for (size_t b = 1; b < EqBandCount - 1; b++) {
        if (std::abs(m_eqGainDb[b]) < 1.0e-6) {
            m_eqBands[b].filterL.setBypass();
            m_eqBands[b].filterR.setBypass();
        } else {
            m_eqBands[b].filterL.calculateBell(EqCenterHz[b], sr, EqQ[b], m_eqGainDb[b]);
            m_eqBands[b].filterR.calculateBell(EqCenterHz[b], sr, EqQ[b], m_eqGainDb[b]);
        }
    }
    if (std::abs(m_eqGainDb[EqBandCount - 1]) < 1.0e-6) {
        m_eqBands[EqBandCount - 1].filterL.setBypass();
        m_eqBands[EqBandCount - 1].filterR.setBypass();
    } else {
        m_eqBands[EqBandCount - 1].filterL.calculateHighShelf(EqCenterHz[EqBandCount - 1], sr, EqQ[EqBandCount - 1], m_eqGainDb[EqBandCount - 1]);
        m_eqBands[EqBandCount - 1].filterR.calculateHighShelf(EqCenterHz[EqBandCount - 1], sr, EqQ[EqBandCount - 1], m_eqGainDb[EqBandCount - 1]);
    }

    size_t activeNotches { 0 };
    double notchMaxCutDb { 0.0 };
    const size_t candidateCount { (m_activeCalibration.valid && m_tameMode == TameMode::Full)
                                    ? std::min(m_activeCalibration.peakNotchCount, MasterCalibration::MaxPeakNotches)
                                    : size_t { 0 } };
    for (size_t i = 0; i < candidateCount; i++) {
        const auto & notch { m_activeCalibration.peakNotches[i] };
        const double gainDb { notch.gainDb * eqStrength() };
        if (notch.frequencyHz > 0.0 && notch.q > 0.0 && gainDb < -1.0e-6) {
            m_peakNotchL[activeNotches].calculateBell(notch.frequencyHz, sr, notch.q, gainDb);
            m_peakNotchR[activeNotches].calculateBell(notch.frequencyHz, sr, notch.q, gainDb);
            notchMaxCutDb = std::min(notchMaxCutDb, gainDb);
            activeNotches++;
        }
    }
    for (size_t i = activeNotches; i < MasterCalibration::MaxPeakNotches; i++) {
        m_peakNotchL[i].setBypass();
        m_peakNotchR[i].setBypass();
    }
    m_activePeakNotchCount = activeNotches;
    m_calibratedNotchMaxCutDb = notchMaxCutDb;

    const auto gridFreqs { AutoGain::gridFrequencies(sr) };
    AutoGain::Grid magnitudesDb {};
    for (size_t gi = 0; gi < AutoGain::GridSize; gi++) {
        const double freq { gridFreqs[gi] };
        double mag { 1.0 };
        for (size_t b = 0; b < EqBandCount; b++) {
            mag *= m_eqBands[b].filterL.magnitudeAt(freq, sr);
        }
        for (size_t i = 0; i < m_activePeakNotchCount; i++) {
            mag *= m_peakNotchL[i].magnitudeAt(freq, sr);
        }
        magnitudesDb[gi] = 20.0 * std::log10(std::max(1.0e-6, mag));
    }
    const double compDb { AutoGain::kWeightedCompensationDb(magnitudesDb, gridFreqs) };
    m_eqAutoGain.setTargetDb(compDb, sr);
}

void MagicMaster::updateToneEqCoefficients()
{
    const double sr { sampleRate() > 0.0 ? sampleRate() : 48000.0 };
    const bool lowOn { std::abs(m_toneLowDb) >= 1.0e-6 };
    const bool midOn { std::abs(m_toneMidDb) >= 1.0e-6 };
    const bool highOn { std::abs(m_toneHighDb) >= 1.0e-6 };
    m_toneActive = lowOn || midOn || highOn;

    if (lowOn) {
        m_toneLowL.calculateLowShelf(ToneLowHz, sr, ToneLowQ, m_toneLowDb);
        m_toneLowR.calculateLowShelf(ToneLowHz, sr, ToneLowQ, m_toneLowDb);
    } else {
        m_toneLowL.setBypass();
        m_toneLowR.setBypass();
    }

    if (m_toneLowDb > 1.0e-6) {
        m_toneLowDipL.calculateBell(ToneLowDipHz, sr, ToneLowDipQ, m_toneLowDb * ToneLowDipRatio);
        m_toneLowDipR.calculateBell(ToneLowDipHz, sr, ToneLowDipQ, m_toneLowDb * ToneLowDipRatio);
    } else {
        m_toneLowDipL.setBypass();
        m_toneLowDipR.setBypass();
    }

    if (midOn) {
        m_toneMidL.calculateBell(ToneMidHz, sr, ToneMidQ, m_toneMidDb);
        m_toneMidR.calculateBell(ToneMidHz, sr, ToneMidQ, m_toneMidDb);
    } else {
        m_toneMidL.setBypass();
        m_toneMidR.setBypass();
    }

    if (highOn) {
        m_toneHighL.calculateHighShelf(ToneHighHz, sr, ToneHighQ, m_toneHighDb);
        m_toneHighR.calculateHighShelf(ToneHighHz, sr, ToneHighQ, m_toneHighDb);
    } else {
        m_toneHighL.setBypass();
        m_toneHighR.setBypass();
    }

    if (!m_toneActive) {
        m_toneAutoGain.setTargetDb(0.0, sr);
        return;
    }

    const auto gridFreqs { AutoGain::gridFrequencies(sr) };
    AutoGain::Grid magnitudesDb {};
    for (size_t gi = 0; gi < AutoGain::GridSize; gi++) {
        const double freq { gridFreqs[gi] };
        const double mag { m_toneLowL.magnitudeAt(freq, sr)
                           * m_toneLowDipL.magnitudeAt(freq, sr)
                           * m_toneMidL.magnitudeAt(freq, sr)
                           * m_toneHighL.magnitudeAt(freq, sr) };
        magnitudesDb[gi] = 20.0 * std::log10(std::max(1.0e-6, mag));
    }
    m_toneAutoGain.setTargetDb(AutoGain::kWeightedCompensationDb(magnitudesDb, gridFreqs), sr);
}

void MagicMaster::updateMultibandThresholds()
{
    const auto voicing { resolveProfileVoicing(m_eqProfile, &m_activeCustomProfile) };
    const double boostDb { std::max(0.0, m_ceilingDb - m_thresholdDb) };
    const double aggressiveness { std::clamp(boostDb / 12.0, 0.0, 1.0) };
    const double basePushDb { 0.5 + 1.8 * aggressiveness };
    const double baseLowRatio { m_activeSongContext.hasSidechainDucking ? 1.55 : (m_activeSongContext.hasSubOr808 ? 1.7 : 1.8) };
    const double lowRatio { std::clamp(baseLowRatio * voicing.mb.lowRatioScale, 1.2, 3.0) };
    const double midRatio { m_activeSongContext.hasSidechainDucking ? 1.5 : 1.7 };
    const double highRatio { 1.8 };
    m_mbMaxRangeDb = 2.2 + 0.8 * aggressiveness;
    for (size_t b = 0; b < MbBandCount; b++) {
        const double pushDb { basePushDb * (b == 0 ? voicing.mb.lowPushScale : 1.0) + voicing.mb.thresholdTrimDb };
        const double crestOffsetDb { b == 2 ? 8.0 : 0.0 };
        const double refRmsDb { m_activeCalibration.valid
                                  ? std::clamp(m_activeCalibration.multibandRefRmsDb[b] + m_inputGainDb, -36.0, -4.0)
                                  : (m_mbBandPower[b] > 1.0e-9 ? 10.0 * std::log10(m_mbBandPower[b]) : -24.0) };
        const double thresholdDb { std::clamp(refRmsDb + crestOffsetDb - pushDb, -32.0, -4.0) };
        const double bandRatio { b == 0 ? lowRatio : (b == 1 ? midRatio : highRatio) };
        const double compFraction { 1.0 - 1.0 / bandRatio };
        const double pulseRecoverDb { b == 0 ? 0.2 : 0.0 };
        const double makeupDb { std::clamp(std::max(0.0, pushDb) * compFraction * 0.45 + pulseRecoverDb, 0.0, 1.0) };
        m_mbThresholdsDb[b] = thresholdDb;
        m_mbComps[b].setThresholdDb(thresholdDb);
        m_mbMakeupsLin[b] = static_cast<double>(Utils::Dsp::dbToLinear(static_cast<float>(makeupDb)));
    }
}

void MagicMaster::updateStageConfigurations(bool force)
{
    const double sr { sampleRate() > 0.0 ? sampleRate() : 48000.0 };
    const double activeBpm { m_activeSongContext.hasSongData ? std::clamp(m_activeSongContext.bpm, 40.0, 300.0) : static_cast<double>(bpm()) };
    const double activeSubHpfHz { computeSubHpfHz(m_activeSongContext) };
    const double activeMonoBassHz { (m_activeSongContext.hasSubOr808 || activeBpm < 118.0) ? 115.0 : (activeBpm >= 145.0 ? 135.0 : 125.0) };
    const double activeLowMidHz { m_activeSongContext.hasSubOr808 ? 125.0 : (activeBpm >= 145.0 ? 150.0 : 140.0) };
    const double activeMidHighHz { m_activeSongContext.hasBrightOrFmSynths ? 2800.0 : 3000.0 };

    const bool srChanged { force || sr != m_configuredSampleRate };
    const bool profileChanged { m_eqProfile != m_configuredEqProfile || m_customProfileVersion != m_configuredCustomProfileVersion };
    const auto voicing { resolveProfileVoicing(m_eqProfile, &m_activeCustomProfile) };
    if (srChanged) {
        m_dcBlockerL.setSampleRate(sr);
        m_dcBlockerR.setSampleRate(sr);
        m_monoBassL.setSampleRate(sr);
        m_monoBassR.setSampleRate(sr);
        m_mbLowSplitL.setSampleRate(sr);
        m_mbHighSplitL.setSampleRate(sr);
        m_mbLowAllPassL.setSampleRate(sr);
        m_mbLowSplitR.setSampleRate(sr);
        m_mbHighSplitR.setSampleRate(sr);
        m_mbLowAllPassR.setSampleRate(sr);
        m_stLowSplitL.setSampleRate(sr);
        m_stHighSplitL.setSampleRate(sr);
        m_stLowAllPassL.setSampleRate(sr);
        m_stLowSplitR.setSampleRate(sr);
        m_stHighSplitR.setSampleRate(sr);
        m_stLowAllPassR.setSampleRate(sr);

        constexpr size_t NormBins { 384 };
        const double fMin { 5.0 };
        const double fMax { std::max(fMin * 2.0, 0.48 * sr) };
        const double logMin { std::log(fMin) };
        const double logSpan { std::log(fMax) - logMin };
        for (size_t b = 0; b < EqBandCount; b++) {
            m_eqBands[b].detector.calculateBandPass(EqCenterHz[b], sr, EqDetectorQ[b]);
            m_eqBands[b].detector2.calculateBandPass(EqCenterHz[b], sr, EqDetectorQ[b]);
            double pinkIntegral { 0.0 };
            for (size_t k = 0; k < NormBins; k++) {
                const double f { std::exp(logMin + logSpan * (static_cast<double>(k) / static_cast<double>(NormBins - 1))) };
                const double mag { m_eqBands[b].detector.magnitudeAt(f, sr) };
                const double mag2 { mag * mag };
                pinkIntegral += mag2 * mag2;
            }
            m_eqDetectorPinkNorm[b] = std::max(1.0e-12, pinkIntegral / static_cast<double>(NormBins));
        }
        m_eqBandFastCoeff = std::exp(-1.0 / (0.18 * sr));
        m_eqEnvFallCoeff = std::exp(-1.0 / (1.50 * sr / 64.0));
        m_eqPresenceUpCoeff = std::exp(-1.0 / (0.60 * sr / 64.0));
        m_eqPresenceDownCoeff = std::exp(-1.0 / (0.08 * sr / 64.0));
        m_eqSmoothUpCoeff = std::exp(-1.0 / (0.50 * sr / 64.0));
        m_eqSmoothDownCoeff = std::exp(-1.0 / (0.10 * sr / 64.0));
        m_eqFastCoeff = std::exp(-1.0 / (0.020 * sr));
        m_mbRmsRiseCoeff = std::exp(-1.0 / (0.35 * sr));
        m_mbRmsFallCoeff = std::exp(-1.0 / (5.0 * sr));
        m_corrCoeff = std::exp(-1.0 / (0.15 * sr));
        m_widthSmoothCoeff = std::exp(-1.0 / (0.04 * sr));
        m_sheenEnvCoeff = std::exp(-1.0 / (0.025 * sr));
        m_clipMeterReleaseCoeff = std::exp(-1.0 / (0.100 * sr));

        m_sheenPreHpfL.calculateHighCut(4500.0, sr, 0.707);
        m_sheenPreHpfR.calculateHighCut(4500.0, sr, 0.707);
        m_sheenPostHpfL.calculateHighCut(4500.0, sr, 0.707);
        m_sheenPostHpfR.calculateHighCut(4500.0, sr, 0.707);

        m_peakDetector.setChannelCount(2);
        m_peakDetector.configure(sr);
        m_resonanceBank.setSampleRate(sr);
        m_resonanceBank.setBellCount(4);
        m_resonanceBank.setQ(9.0);
        m_resonanceBank.setAttackMs(40.0);
        m_resonanceBank.setReleaseMs(180.0);

        for (auto & comp : m_mbComps) {
            comp.setSampleRate(sr);
        }
        m_limiter.setSampleRate(sr);
        m_outputLoudness.setSampleRate(static_cast<uint32_t>(std::max(1.0, sr)));
        m_outputTruePeak.setSampleRate(sr);

        m_configuredSampleRate = sr;
    }

    if (srChanged || std::abs(activeSubHpfHz - m_configuredSubHpfHz) > 0.05) {
        m_subHpf1L.calculateLowCut(activeSubHpfHz, sr, ButterworthQ1);
        m_subHpf2L.calculateLowCut(activeSubHpfHz, sr, ButterworthQ2);
        m_subHpf1R.calculateLowCut(activeSubHpfHz, sr, ButterworthQ1);
        m_subHpf2R.calculateLowCut(activeSubHpfHz, sr, ButterworthQ2);
        m_subHpfHz = activeSubHpfHz;
        m_configuredSubHpfHz = activeSubHpfHz;
        m_meterSubHpfHz.store(static_cast<float>(activeSubHpfHz), std::memory_order_relaxed);
    }

    if (srChanged || std::abs(activeMonoBassHz - m_configuredMonoBassHz) > 0.05) {
        m_monoBassL.setCutoff(activeMonoBassHz);
        m_monoBassR.setCutoff(activeMonoBassHz);
        m_stLowSplitL.setCutoff(activeMonoBassHz);
        m_stLowAllPassL.setCutoff(2500.0);
        m_stLowSplitR.setCutoff(activeMonoBassHz);
        m_stLowAllPassR.setCutoff(2500.0);
        m_stHighSplitL.setCutoff(2500.0);
        m_stHighSplitR.setCutoff(2500.0);
        m_monoBassHz = activeMonoBassHz;
        m_configuredMonoBassHz = activeMonoBassHz;
        m_meterMonoBassHz.store(static_cast<float>(activeMonoBassHz), std::memory_order_relaxed);
    }

    if (srChanged || std::abs(activeLowMidHz - m_configuredLowMidHz) > 0.05 || std::abs(activeMidHighHz - m_configuredMidHighHz) > 0.05) {
        m_mbLowSplitL.setCutoff(activeLowMidHz);
        m_mbLowAllPassL.setCutoff(activeMidHighHz);
        m_mbHighSplitL.setCutoff(activeMidHighHz);
        m_mbLowSplitR.setCutoff(activeLowMidHz);
        m_mbLowAllPassR.setCutoff(activeMidHighHz);
        m_mbHighSplitR.setCutoff(activeMidHighHz);
        m_configuredLowMidHz = activeLowMidHz;
        m_configuredMidHighHz = activeMidHighHz;
    }

    const double activeEqStrength { eqStrength() };
    if (srChanged || m_activeSongContext.hasBrightOrFmSynths != m_configuredBright || activeEqStrength != m_configuredEqStrength || profileChanged) {
        SpectralPeakDetector::Settings peakSettings {};
        peakSettings.lowHz = 1200.0;
        peakSettings.highHz = 11000.0;
        peakSettings.focus = 0.15;
        peakSettings.selectivityDb = m_activeSongContext.hasBrightOrFmSynths ? 9.5 : 10.5;
        peakSettings.depthDb = (m_activeSongContext.hasBrightOrFmSynths ? 2.0 : 1.5) * activeEqStrength;
        m_peakDetector.setSettings(peakSettings);
        m_configuredBright = m_activeSongContext.hasBrightOrFmSynths;
        m_configuredEqStrength = activeEqStrength;
        const double baseSheenDb { m_activeSongContext.hasBrightOrFmSynths ? -24.0 : -20.0 };
        const double sheenDb { std::clamp(baseSheenDb + voicing.stereo.sheenLevelOffsetDb, -36.0, -12.0) };
        m_sheenMixLin = static_cast<double>(Utils::Dsp::dbToLinear(static_cast<float>(sheenDb)));
    }

    if (srChanged || std::abs(activeBpm - m_configuredBpm) > 0.05 || m_activeSongContext.hasSubOr808 != m_configuredSub808 || m_activeSongContext.hasSidechainDucking != m_configuredSidechain || profileChanged) {
        const double beatMs { 60000.0 / activeBpm };

        m_mbComps[0].setDetectorMode(CompressorCore::DetectorMode::Rms);
        m_mbComps[0].setAttackMs(voicing.mb.lowAttackMs);
        m_mbComps[0].setReleaseMs(std::clamp(0.35 * beatMs, 60.0, 180.0));
        const double baseLowRatio { m_activeSongContext.hasSidechainDucking ? 1.55 : (m_activeSongContext.hasSubOr808 ? 1.7 : 1.8) };
        m_mbComps[0].setRatio(std::clamp(baseLowRatio * voicing.mb.lowRatioScale, 1.2, 3.0));
        m_mbComps[0].setKneeDb(6.0);

        m_mbComps[1].setDetectorMode(CompressorCore::DetectorMode::Rms);
        m_mbComps[1].setAttackMs(16.0);
        m_mbComps[1].setReleaseMs(std::clamp(0.50 * beatMs, 80.0, 220.0));
        m_mbComps[1].setRatio(m_activeSongContext.hasSidechainDucking ? 1.5 : 1.7);
        m_mbComps[1].setKneeDb(6.0);

        m_mbComps[2].setDetectorMode(CompressorCore::DetectorMode::Peak);
        m_mbComps[2].setAttackMs(6.0);
        m_mbComps[2].setReleaseMs(std::clamp(0.18 * beatMs, 30.0, 90.0));
        m_mbComps[2].setRatio(1.8);
        m_mbComps[2].setKneeDb(4.0);

        m_limiter.setBpm(activeBpm);

        m_configuredBpm = activeBpm;
        m_configuredSub808 = m_activeSongContext.hasSubOr808;
        m_configuredSidechain = m_activeSongContext.hasSidechainDucking;
    }

    if (srChanged) {
        updateAutoEqCoefficients();
        updateToneEqCoefficients();
        updateMultibandThresholds();
    } else if (profileChanged) {
        updateMultibandThresholds();
    }

    m_configuredEqProfile = m_eqProfile;
    m_configuredCustomProfileVersion = m_customProfileVersion;
}

void MagicMaster::processSubCleanStage(double & left, double & right)
{
    left = m_dcBlockerL.process(left);
    right = m_dcBlockerR.process(right);

    left = m_subHpf2L.process(m_subHpf1L.process(left));
    right = m_subHpf2R.process(m_subHpf1R.process(right));

    double lowL { 0.0 };
    double highL { 0.0 };
    double lowR { 0.0 };
    double highR { 0.0 };
    m_monoBassL.process(left, lowL, highL);
    m_monoBassR.process(right, lowR, highR);

    const double monoLow { 0.5 * (lowL + lowR) };
    left = monoLow + highL;
    right = monoLow + highR;
}

void MagicMaster::processAutoEqStage(double & left, double & right)
{
    if (!m_activeCalibration.valid) {
        const double mono { 0.5 * (left + right) };
        m_eqFastPower = m_eqFastCoeff * m_eqFastPower + (1.0 - m_eqFastCoeff) * (mono * mono);
        const bool activeSignal { m_eqFastPower > 1.0e-5 };
        for (size_t b = 0; b < EqBandCount; b++) {
            const double d { m_eqBands[b].detector2.process(m_eqBands[b].detector.process(mono)) };
            if (activeSignal) {
                m_eqBandFastPower[b] = m_eqBandFastCoeff * m_eqBandFastPower[b] + (1.0 - m_eqBandFastCoeff) * (d * d);
            }
        }
        if (activeSignal) {
            m_eqUpdateCounter++;
            if (m_eqUpdateCounter >= 64) {
                m_eqUpdateCounter = 0;
                std::array<double, EqBandCount> bandDb {};
                std::array<double, EqBandCount> fastBandDb {};
                for (size_t b = 0; b < EqBandCount; b++) {
                    if (m_eqBandFastPower[b] > m_eqEnvPower[b]) {
                        m_eqEnvPower[b] = m_eqBandFastPower[b];
                    } else {
                        m_eqEnvPower[b] = m_eqEnvFallCoeff * m_eqEnvPower[b] + (1.0 - m_eqEnvFallCoeff) * m_eqBandFastPower[b];
                    }
                    const double normPower { std::max(1.0e-12, m_eqEnvPower[b] / m_eqDetectorPinkNorm[b]) };
                    bandDb[b] = 10.0 * std::log10(normPower);
                    const double fastNormPower { std::max(1.0e-12, m_eqBandFastPower[b] / m_eqDetectorPinkNorm[b]) };
                    fastBandDb[b] = 10.0 * std::log10(fastNormPower);
                }
                const double midRefDb { 0.25 * (bandDb[2] + bandDb[3] + bandDb[4] + bandDb[5]) };
                const double fastMidRefDb { 0.25 * (fastBandDb[2] + fastBandDb[3] + fastBandDb[4] + fastBandDb[5]) };
                std::array<double, EqBandCount> measuredRelDb {};
                for (size_t b = 0; b < EqBandCount; b++) {
                    measuredRelDb[b] = bandDb[b] - midRefDb;
                }
                const auto eval { computeAutoEqEvaluation(measuredRelDb, m_eqProfile, m_activeSongContext, LiveEqSlope, eqStrength(), &m_activeCustomProfile, eqCaps()) };
                const auto contour { eqProfileContour(m_eqProfile, m_activeSongContext, &m_activeCustomProfile) };
                for (size_t b = 0; b < EqBandCount; b++) {
                    double targetGain { eval[b].appliedDb };
                    const double fastDeficitDb { contour[b] - (fastBandDb[b] - fastMidRefDb) };
                    const double relPresence { std::clamp((LiveEqPresenceAbsentDeficitDb - fastDeficitDb) / (LiveEqPresenceAbsentDeficitDb - LiveEqPresenceFullDeficitDb), 0.0, 1.0) };
                    const double rawFastDb { 10.0 * std::log10(std::max(1.0e-12, m_eqBandFastPower[b])) };
                    const double absPresence { std::clamp((rawFastDb - LiveEqPresenceAbsFloorDb) / (LiveEqPresenceAbsFullDb - LiveEqPresenceAbsFloorDb), 0.0, 1.0) };
                    const double instPresence { relPresence * absPresence };
                    const double presCoeff { instPresence < m_eqPresence[b] ? m_eqPresenceDownCoeff : m_eqPresenceUpCoeff };
                    m_eqPresence[b] = presCoeff * m_eqPresence[b] + (1.0 - presCoeff) * instPresence;
                    if (targetGain > 0.0) {
                        targetGain *= m_eqPresence[b];
                    }
                    const double smoothCoeff { targetGain < m_eqGainDb[b] ? m_eqSmoothDownCoeff : m_eqSmoothUpCoeff };
                    m_eqGainDb[b] = smoothCoeff * m_eqGainDb[b] + (1.0 - smoothCoeff) * targetGain;
                    const bool liveLimited { eval[b].limited && (eval[b].desiredDb <= 0.0 || m_eqPresence[b] >= 0.5) && std::abs(m_eqGainDb[b] - eval[b].limitDb) <= 0.35 };
                    m_eqBandLimits[b] = AutoEqBandLimit {
                        .desiredDb = eval[b].desiredDb,
                        .appliedDb = m_eqGainDb[b],
                        .limitDb = eval[b].limitDb,
                        .limited = liveLimited,
                        .bassExcessHeld = eval[b].bassExcessHeld,
                    };
                }
                updateAutoEqCoefficients();
            }
        }
    }

    for (size_t b = 0; b < EqBandCount; b++) {
        left = m_eqBands[b].filterL.process(left);
        right = m_eqBands[b].filterR.process(right);
    }

    for (size_t i = 0; i < m_activePeakNotchCount; i++) {
        left = m_peakNotchL[i].process(left);
        right = m_peakNotchR[i].process(right);
    }

    const double gainComp { m_eqAutoGain.next() };
    left *= gainComp;
    right *= gainComp;

    if (m_tameMode != TameMode::Off) {
        const std::array<double, 2> stereoFrame { left, right };
        if (m_peakDetector.push(stereoFrame.data())) {
            m_resonanceBank.track(m_peakDetector.peaks());
        }
        m_resonanceBank.advance();
        m_resonanceBank.processStereo(left, right);
    }
}

void MagicMaster::processMultibandStage(double & left, double & right)
{
    double lowL { 0.0 };
    double midHighL { 0.0 };
    double midL { 0.0 };
    double highL { 0.0 };
    m_mbLowSplitL.process(left, lowL, midHighL);
    lowL = m_mbLowAllPassL.processAllPass(lowL);
    m_mbHighSplitL.process(midHighL, midL, highL);

    double lowR { 0.0 };
    double midHighR { 0.0 };
    double midR { 0.0 };
    double highR { 0.0 };
    m_mbLowSplitR.process(right, lowR, midHighR);
    lowR = m_mbLowAllPassR.processAllPass(lowR);
    m_mbHighSplitR.process(midHighR, midR, highR);

    if (!m_activeCalibration.valid) {
        const std::array<double, MbBandCount> bandEnergies {
            0.5 * (lowL * lowL + lowR * lowR),
            0.5 * (midL * midL + midR * midR),
            0.5 * (highL * highL + highR * highR)
        };
        for (size_t b = 0; b < MbBandCount; b++) {
            if (bandEnergies[b] > 1.0e-5) { // > -50 dBFS
                const double coeff { bandEnergies[b] > m_mbBandPower[b] ? m_mbRmsRiseCoeff : m_mbRmsFallCoeff };
                m_mbBandPower[b] = coeff * m_mbBandPower[b] + (1.0 - coeff) * bandEnergies[b];
            }
        }

        m_mbThresholdCounter++;
        if (m_mbThresholdCounter >= 64) {
            m_mbThresholdCounter = 0;
            updateMultibandThresholds();
        }
    }

    const auto dbToLin = [](double db) {
        return db == 0.0 ? 1.0 : std::pow(10.0, db * 0.05);
    };
    const double grLow { softLimitReductionDb(m_mbComps[0].processGainDb(lowL, lowR), m_mbMaxRangeDb) };
    const double grMid { softLimitReductionDb(m_mbComps[1].processGainDb(midL, midR), m_mbMaxRangeDb) };
    const double grHigh { softLimitReductionDb(m_mbComps[2].processGainDb(highL, highR), m_mbMaxRangeDb) };
    m_mbLastAppliedGrDb = { grLow, grMid, grHigh };
    const double gainLow { dbToLin(grLow) * m_mbMakeupsLin[0] };
    const double gainMid { dbToLin(grMid) * m_mbMakeupsLin[1] };
    const double gainHigh { dbToLin(grHigh) * m_mbMakeupsLin[2] };

    left = lowL * gainLow + midL * gainMid + highL * gainHigh;
    right = lowR * gainLow + midR * gainMid + highR * gainHigh;
}

void MagicMaster::processToneEqStage(double & left, double & right)
{
    if (m_toneActive) {
        left = m_toneHighL.process(m_toneMidL.process(m_toneLowDipL.process(m_toneLowL.process(left))));
        right = m_toneHighR.process(m_toneMidR.process(m_toneLowDipR.process(m_toneLowR.process(right))));
    }
    const double gainComp { m_toneAutoGain.next() };
    left *= gainComp;
    right *= gainComp;
}

void MagicMaster::processStereoAirStage(double & left, double & right)
{
    double lowL { 0.0 };
    double midHighL { 0.0 };
    double midL { 0.0 };
    double highL { 0.0 };
    m_stLowSplitL.process(left, lowL, midHighL);
    lowL = m_stLowAllPassL.processAllPass(lowL);
    m_stHighSplitL.process(midHighL, midL, highL);

    double lowR { 0.0 };
    double midHighR { 0.0 };
    double midR { 0.0 };
    double highR { 0.0 };
    m_stLowSplitR.process(right, lowR, midHighR);
    lowR = m_stLowAllPassR.processAllPass(lowR);
    m_stHighSplitR.process(midHighR, midR, highR);

    m_corrMid.update(midL, midR, m_corrCoeff);
    m_corrHigh.update(highL, highR, m_corrCoeff);

    const auto voicing { resolveProfileVoicing(m_eqProfile, &m_activeCustomProfile) };
    const double spreadHint { m_activeSongContext.hasSongData ? m_activeSongContext.stereoSpreadHint : 0.5 };
    const double desiredMid { std::clamp(1.00 + (1.0 - spreadHint) * 0.12 + voicing.stereo.midWidthTrim, 0.85, 1.30) };
    const double desiredHigh { std::clamp(1.05 + (1.0 - spreadHint) * 0.19 + voicing.stereo.highWidthTrim, 0.90, 1.45) };

    const double targetMidW { guardStereoWidth(desiredMid, m_corrMid.lastCorrelation) };
    const double targetHighW { guardStereoWidth(desiredHigh, m_corrHigh.lastCorrelation) };

    m_currentMidWidth = m_widthSmoothCoeff * m_currentMidWidth + (1.0 - m_widthSmoothCoeff) * targetMidW;
    m_currentHighWidth = m_widthSmoothCoeff * m_currentHighWidth + (1.0 - m_widthSmoothCoeff) * targetHighW;

    const auto widenBand = [](double & bL, double & bR, double width) {
        const double m { 0.5 * (bL + bR) };
        const double s { 0.5 * (bL - bR) * width };
        bL = m + s;
        bR = m - s;
    };

    widenBand(midL, midR, m_currentMidWidth);
    widenBand(highL, highR, m_currentHighWidth);

    double mainL { lowL + midL + highL };
    double mainR { lowR + midR + highR };

    // Zero-main-path-latency 2x oversampled pure HF harmonic sheen (> 4.5 kHz)
    const double sideL { mainL - m_sheenPreHpfL.process(mainL) };
    const double sideR { mainR - m_sheenPreHpfR.process(mainR) };
    const double instHf { std::max(std::abs(sideL), std::abs(sideR)) };
    m_sheenHfEnv = std::max(instHf, m_sheenEnvCoeff * m_sheenHfEnv + (1.0 - m_sheenEnvCoeff) * instHf);

    if (m_sheenHfEnv > 1.0e-5) {
        const double normInv { 1.0 / std::max(m_sheenHfEnv, 0.02) };
        std::array<float, 2> upL {};
        std::array<float, 2> upR {};
        m_sheenUpL.process(static_cast<float>(std::clamp(sideL * normInv, -1.0, 1.0)), upL[0], upL[1]);
        m_sheenUpR.process(static_cast<float>(std::clamp(sideR * normInv, -1.0, 1.0)), upR[0], upR[1]);

        for (size_t k = 0; k < 2; k++) {
            const auto shapeHarmonic = [](float s) {
                const float c { std::clamp(s, -1.0f, 1.0f) };
                // Pure generated harmonics: fundamental cancelled cleanly
                const float x { 2.5f * c };
                return 0.7f * (static_cast<float>(Utils::Dsp::fastTanh(static_cast<double>(x))) - x) + 0.12f * (c * c - 0.25f);
            };
            upL[k] = shapeHarmonic(upL[k]);
            upR[k] = shapeHarmonic(upR[k]);
        }

        const double hL { static_cast<double>(m_sheenDownL.process(upL[0], upL[1])) };
        const double hR { static_cast<double>(m_sheenDownR.process(upR[0], upR[1])) };
        const double airL { hL - m_sheenPostHpfL.process(hL) };
        const double airR { hR - m_sheenPostHpfR.process(hR) };
        mainL += airL * m_sheenHfEnv * m_sheenMixLin;
        mainR += airR * m_sheenHfEnv * m_sheenMixLin;
    }

    left = mainL;
    right = mainR;
}

double MagicMaster::softClip4xSample(double x) const
{
    const double ax { std::abs(x) };
    if (ax <= m_clipKneeLin || m_clipCeilingLin <= m_clipKneeLin) {
        return x;
    }
    const double shaped { m_clipKneeLin + m_clipHeadroom * Utils::Dsp::fastTanh((ax - m_clipKneeLin) * m_clipInvHeadroom) };
    return x >= 0.0 ? shaped : -shaped;
}

void MagicMaster::updateClipperMeter(double peakPre, double peakPost)
{
    double reductionDb { 0.0 };
    if (peakPre > 1.0e-10 && peakPost < peakPre) {
        reductionDb = static_cast<double>(Utils::Dsp::linearToDb(static_cast<float>(peakPost / peakPre)));
    }
    if (reductionDb == 0.0 && m_clipReductionDb == 0.0) {
        return;
    }
    if (reductionDb < m_clipReductionDb) {
        m_clipReductionDb = reductionDb;
    } else {
        m_clipReductionDb = m_clipMeterReleaseCoeff * m_clipReductionDb + (1.0 - m_clipMeterReleaseCoeff) * reductionDb;
    }
    if (std::abs(m_clipReductionDb) < 1.0e-15) {
        m_clipReductionDb = 0.0;
    }
}

void MagicMaster::processClipperStage(double & left, double & right)
{
    std::array<float, 4> highL {};
    std::array<float, 4> highR {};
    m_clipUpL.process(static_cast<float>(left), highL.data(), 4);
    m_clipUpR.process(static_cast<float>(right), highR.data(), 4);

    double peakPre { 0.0 };
    double peakPost { 0.0 };
    for (size_t k = 0; k < 4; k++) {
        const double preAbs { std::max(std::abs(static_cast<double>(highL[k])), std::abs(static_cast<double>(highR[k]))) };
        peakPre = std::max(peakPre, preAbs);
        highL[k] = static_cast<float>(softClip4xSample(static_cast<double>(highL[k])));
        highR[k] = static_cast<float>(softClip4xSample(static_cast<double>(highR[k])));
        const double postAbs { std::max(std::abs(static_cast<double>(highL[k])), std::abs(static_cast<double>(highR[k]))) };
        peakPost = std::max(peakPost, postAbs);
    }
    updateClipperMeter(peakPre, peakPost);

    // Insert exact 1-sample delay at 4x rate -> total group delay = 276 4x-samples = exact 69 base frames
    const std::array<float, 4> alignedL { m_clipPrevL, highL[0], highL[1], highL[2] };
    const std::array<float, 4> alignedR { m_clipPrevR, highR[0], highR[1], highR[2] };
    m_clipPrevL = highL[3];
    m_clipPrevR = highR[3];

    left = static_cast<double>(m_clipDownL.process(alignedL.data(), 4));
    right = static_cast<double>(m_clipDownR.process(alignedR.data(), 4));
}

void MagicMaster::processClipperStageBlock(std::span<double> interleavedStereo, uint32_t frameCount, bool updateMeter)
{
    constexpr uint32_t ChunkFrames { 64 };
    std::array<float, ChunkFrames> inL {};
    std::array<float, ChunkFrames> inR {};
    std::array<float, 4 * ChunkFrames + 1> highL {};
    std::array<float, 4 * ChunkFrames + 1> highR {};
    std::array<float, ChunkFrames> outL {};
    std::array<float, ChunkFrames> outR {};

    uint32_t offset { 0 };
    while (offset < frameCount) {
        const uint32_t n { std::min(ChunkFrames, frameCount - offset) };
        double * chunk { interleavedStereo.data() + static_cast<size_t>(offset) * 2 };
        for (uint32_t i = 0; i < n; i++) {
            inL[i] = static_cast<float>(chunk[i * 2]);
            inR[i] = static_cast<float>(chunk[i * 2 + 1]);
        }

        // Preserve exact 1-sample 4x delay ahead of the newly upsampled chunk
        highL[0] = m_clipPrevL;
        highR[0] = m_clipPrevR;
        m_clipUpL.processBlock(inL.data(), highL.data() + 1, n, 4);
        m_clipUpR.processBlock(inR.data(), highR.data() + 1, n, 4);

        const size_t n4 { static_cast<size_t>(n) * 4 };
        if (updateMeter) {
            for (uint32_t i = 0; i < n; i++) {
                const size_t base { 1 + static_cast<size_t>(i) * 4 };
                double peakPre { 0.0 };
                double peakPost { 0.0 };
                for (size_t k = 0; k < 4; k++) {
                    const size_t idx { base + k };
                    const double preAbs { std::max(std::abs(static_cast<double>(highL[idx])), std::abs(static_cast<double>(highR[idx]))) };
                    peakPre = std::max(peakPre, preAbs);
                    highL[idx] = static_cast<float>(softClip4xSample(static_cast<double>(highL[idx])));
                    highR[idx] = static_cast<float>(softClip4xSample(static_cast<double>(highR[idx])));
                    const double postAbs { std::max(std::abs(static_cast<double>(highL[idx])), std::abs(static_cast<double>(highR[idx]))) };
                    peakPost = std::max(peakPost, postAbs);
                }
                updateClipperMeter(peakPre, peakPost);
            }
        } else if (m_clipCeilingLin > m_clipKneeLin) {
            for (size_t idx = 1; idx <= n4; idx++) {
                highL[idx] = static_cast<float>(softClip4xSample(static_cast<double>(highL[idx])));
                highR[idx] = static_cast<float>(softClip4xSample(static_cast<double>(highR[idx])));
            }
        }

        m_clipPrevL = highL[n4];
        m_clipPrevR = highR[n4];

        m_clipDownL.processBlock(highL.data(), outL.data(), n, 4);
        m_clipDownR.processBlock(highR.data(), outR.data(), n, 4);
        for (uint32_t i = 0; i < n; i++) {
            chunk[i * 2] = static_cast<double>(outL[i]);
            chunk[i * 2 + 1] = static_cast<double>(outR[i]);
        }

        offset += n;
    }
}

void MagicMaster::processSingleFrame(double & left, double & right)
{
    if (std::max(std::abs(left), std::abs(right)) < SilenceFloor) {
        if (m_quietFrames < InitialQuietFrames) {
            m_quietFrames++;
        }
    } else {
        m_quietFrames = 0;
    }

    if (!m_inputTrimGain.isUnity()) {
        const double inGain { m_inputTrimGain.next() };
        left *= inGain;
        right *= inGain;
    }

    if (m_subCleanEnabled) {
        processSubCleanStage(left, right);
    }

    if (m_multibandEnabled) {
        processMultibandStage(left, right);
    }

    if (m_eqEnabled) {
        processAutoEqStage(left, right);
    }

    if (m_toneActive || !m_toneAutoGain.isUnity()) {
        processToneEqStage(left, right);
    }

    if (m_stereoEnabled) {
        processStereoAirStage(left, right);
    }

    if (m_clipperEnabled) {
        processClipperStage(left, right);
    } else {
        m_clipReductionDb = 0.0;
    }

    if (m_limiterEnabled) {
        m_limiter.processSample(left, right);
    }

    m_outputLoudness.processSample(left, right);
    m_outputTruePeak.processSample(left, right);
}

void MagicMaster::publishTelemetry()
{
    m_meterShortTermLufs.store(m_outputLoudness.shortTermLufs(), std::memory_order_relaxed);
    m_meterIntegratedLufs.store(m_outputLoudness.integratedLufs(), std::memory_order_relaxed);
    m_meterTruePeakDb.store(std::max(m_outputTruePeak.truePeakL(), m_outputTruePeak.truePeakR()), std::memory_order_relaxed);
    m_meterTruePeakHoldDb.store(std::max(m_outputTruePeak.truePeakHoldL(), m_outputTruePeak.truePeakHoldR()), std::memory_order_relaxed);
    m_meterLimiterBoostDb.store(m_limiterEnabled ? static_cast<float>(std::max(0.0, m_ceilingDb - m_thresholdDb)) : 0.0f, std::memory_order_relaxed);
    m_meterIsCalibrated.store(m_activeCalibration.valid, std::memory_order_relaxed);

    double maxEqMove { 0.0 };
    for (size_t b = 0; b < EqBandCount; b++) {
        const float bandDb { m_eqEnabled ? static_cast<float>(m_eqGainDb[b]) : 0.0f };
        m_meterAutoEqBandDb[b].store(bandDb, std::memory_order_relaxed);
        const bool limited { m_eqEnabled && m_eqBandLimits[b].limited };
        m_meterAutoEqBandLimited[b].store(limited, std::memory_order_relaxed);
        m_meterAutoEqBandDesiredDb[b].store(limited ? static_cast<float>(m_eqBandLimits[b].desiredDb) : 0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandLimitDb[b].store(limited ? static_cast<float>(m_eqBandLimits[b].limitDb) : 0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandBassExcessHeld[b].store(limited && m_eqBandLimits[b].bassExcessHeld, std::memory_order_relaxed);
        if (m_eqEnabled && std::abs(m_eqGainDb[b]) > std::abs(maxEqMove)) {
            maxEqMove = m_eqGainDb[b];
        }
    }
    m_meterAutoEqMaxMoveDb.store(static_cast<float>(maxEqMove), std::memory_order_relaxed);
    publishInputTrimLimit();

    publishResonanceMeter();

    for (size_t b = 0; b < MbBandCount; b++) {
        const double red { m_multibandEnabled ? m_mbLastAppliedGrDb[b] : 0.0 };
        m_meterMbReductionDb[b].store(static_cast<float>(red), std::memory_order_relaxed);
    }

    if (m_stereoEnabled) {
        m_meterStereoCorr.store(static_cast<float>(0.5 * (m_corrMid.lastCorrelation + m_corrHigh.lastCorrelation)), std::memory_order_relaxed);
        m_meterStereoWidthPct.store(static_cast<float>(100.0 * 0.5 * (m_currentMidWidth + m_currentHighWidth)), std::memory_order_relaxed);
    } else {
        m_meterStereoCorr.store(1.0f, std::memory_order_relaxed);
        m_meterStereoWidthPct.store(100.0f, std::memory_order_relaxed);
    }

    m_meterClipperReductionDb.store(m_clipperEnabled ? static_cast<float>(m_clipReductionDb) : 0.0f, std::memory_order_relaxed);
    m_meterLimiterReductionDb.store(m_limiterEnabled ? m_limiter.reductionDb() : 0.0f, std::memory_order_relaxed);
}

void MagicMaster::processSample(double & left, double & right)
{
    if (m_calibrationBypass.load(std::memory_order_relaxed)) {
        return;
    }
    if (m_resetMetersRequested.exchange(false, std::memory_order_relaxed)) {
        m_outputTruePeak.reset();
        m_outputLoudness.reset();
    }

    syncParameters();
    pullPendingSnapshots();
    updateStageConfigurations(false);

    if (m_activeCalibration.valid) {
        m_eqGainDb = m_activeCalibration.autoEqBandDb;
    }

    processSingleFrame(left, right);
    publishTelemetry();
}

void MagicMaster::processBlock(AudioContext & context)
{
    if (m_calibrationBypass.load(std::memory_order_relaxed)) {
        return;
    }
    if (m_resetMetersRequested.exchange(false, std::memory_order_relaxed)) {
        m_outputTruePeak.reset();
        m_outputLoudness.reset();
    }

    syncParameters();
    pullPendingSnapshots();
    updateStageConfigurations(false);

    if (m_activeCalibration.valid) {
        m_eqGainDb = m_activeCalibration.autoEqBandDb;
    }

    const uint32_t frames { context.frameCount };
    double * buf { context.buffer.data() };

    if (!context.priming && isDspIdle()) {
        const size_t sampleCount { static_cast<size_t>(frames) * 2 };
        bool bufferSilent { true };
        for (size_t i = 0; i < sampleCount; i++) {
            if (std::abs(buf[i]) >= 1.0e-12) {
                bufferSilent = false;
                break;
            }
        }
        if (bufferSilent) {
            m_inputTrimGain.reset();
            m_toneAutoGain.reset();
            m_eqAutoGain.reset();
            m_clipReductionDb = 0.0;
            if (!context.offline) {
                if (!m_outputLoudness.isSettled()) {
                    m_outputLoudness.processBlock(buf, frames);
                }
                if (!m_outputTruePeak.isSettled()) {
                    m_outputTruePeak.ensureSampleRate(context.sampleRate);
                    m_outputTruePeak.processBlock(context);
                }
            }
            publishTelemetry();
            return;
        }
    }

    for (uint32_t i = 0; i < frames; i++) {
        double & left { buf[i * 2] };
        double & right { buf[i * 2 + 1] };

        if (std::max(std::abs(left), std::abs(right)) < SilenceFloor) {
            if (m_quietFrames < InitialQuietFrames) {
                m_quietFrames++;
            }
        } else {
            m_quietFrames = 0;
        }

        if (!m_inputTrimGain.isUnity()) {
            const double inGain { m_inputTrimGain.next() };
            left *= inGain;
            right *= inGain;
        }

        if (m_subCleanEnabled) {
            processSubCleanStage(left, right);
        }
        if (m_multibandEnabled) {
            processMultibandStage(left, right);
        }
        if (m_eqEnabled) {
            processAutoEqStage(left, right);
        }
        if (m_toneActive || !m_toneAutoGain.isUnity()) {
            processToneEqStage(left, right);
        }
        if (m_stereoEnabled) {
            processStereoAirStage(left, right);
        }
    }

    if (m_clipperEnabled) {
        processClipperStageBlock({ buf, static_cast<size_t>(frames) * 2 }, frames, !context.offline);
    } else {
        m_clipReductionDb = 0.0;
    }

    if (m_limiterEnabled) {
        m_limiter.processBlock({ buf, static_cast<size_t>(frames) * 2 }, frames, !context.offline);
    }

    if (!context.offline) {
        m_outputLoudness.processBlock(buf, frames);
        m_outputTruePeak.ensureSampleRate(context.sampleRate);
        m_outputTruePeak.processBlock(context);
    }

    publishTelemetry();
}

void MagicMaster::reset()
{
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
    m_subHpf1L.reset();
    m_subHpf2L.reset();
    m_subHpf1R.reset();
    m_subHpf2R.reset();
    m_monoBassL.reset();
    m_monoBassR.reset();

    for (auto & band : m_eqBands) {
        band.filterL.reset();
        band.filterR.reset();
        band.detector.reset();
        band.detector2.reset();
    }
    std::fill(m_eqBandFastPower.begin(), m_eqBandFastPower.end(), 0.0);
    std::fill(m_eqEnvPower.begin(), m_eqEnvPower.end(), 0.0);
    std::fill(m_eqPresence.begin(), m_eqPresence.end(), 0.0);
    m_eqFastPower = 0.0;
    if (!m_activeCalibration.valid) {
        std::fill(m_eqGainDb.begin(), m_eqGainDb.end(), 0.0);
    } else {
        m_eqGainDb = m_activeCalibration.autoEqBandDb;
    }
    m_eqUpdateCounter = 0;
    m_peakDetector.reset();
    m_resonanceBank.reset();
    for (size_t i = 0; i < MasterCalibration::MaxPeakNotches; i++) {
        m_peakNotchL[i].reset();
        m_peakNotchR[i].reset();
    }

    m_mbLowSplitL.reset();
    m_mbHighSplitL.reset();
    m_mbLowAllPassL.reset();
    m_mbLowSplitR.reset();
    m_mbHighSplitR.reset();
    m_mbLowAllPassR.reset();
    for (auto & comp : m_mbComps) {
        comp.reset();
    }
    std::fill(m_mbBandPower.begin(), m_mbBandPower.end(), 0.0);
    m_mbLastAppliedGrDb.fill(0.0);
    m_mbThresholdCounter = 0;

    m_toneLowL.reset();
    m_toneLowR.reset();
    m_toneLowDipL.reset();
    m_toneLowDipR.reset();
    m_toneMidL.reset();
    m_toneMidR.reset();
    m_toneHighL.reset();
    m_toneHighR.reset();

    m_stLowSplitL.reset();
    m_stHighSplitL.reset();
    m_stLowAllPassL.reset();
    m_stLowSplitR.reset();
    m_stHighSplitR.reset();
    m_stLowAllPassR.reset();
    m_corrMid.reset();
    m_corrHigh.reset();
    m_currentMidWidth = 1.0;
    m_currentHighWidth = 1.0;

    m_sheenPreHpfL.reset();
    m_sheenPreHpfR.reset();
    m_sheenPostHpfL.reset();
    m_sheenPostHpfR.reset();
    m_sheenUpL.reset();
    m_sheenUpR.reset();
    m_sheenDownL.reset();
    m_sheenDownR.reset();
    m_sheenHfEnv = 0.0;

    m_clipUpL.reset();
    m_clipUpR.reset();
    m_clipDownL.reset();
    m_clipDownR.reset();
    m_clipPrevL = 0.0f;
    m_clipPrevR = 0.0f;
    m_clipReductionDb = 0.0;

    m_limiter.reset();
    m_outputLoudness.reset();
    m_outputTruePeak.reset();
    m_quietFrames = InitialQuietFrames;

    // Preserve m_pendingSongContext / m_activeSongContext and m_pendingCalibration / m_activeCalibration across reset()
    updateStageConfigurations(true);
    m_inputTrimGain.setTargetDb(m_inputGainDb, sampleRate());
    m_inputTrimGain.reset();
    m_eqAutoGain.reset();
    m_toneAutoGain.reset();

    m_meterShortTermLufs.store(LoudnessMeter::MinimumLufs, std::memory_order_relaxed);
    m_meterIntegratedLufs.store(LoudnessMeter::MinimumLufs, std::memory_order_relaxed);
    m_meterTruePeakDb.store(-70.0f, std::memory_order_relaxed);
    m_meterTruePeakHoldDb.store(-70.0f, std::memory_order_relaxed);
    m_meterLimiterBoostDb.store(m_limiterEnabled ? static_cast<float>(std::max(0.0, m_ceilingDb - m_thresholdDb)) : 0.0f, std::memory_order_relaxed);
    if (!m_activeCalibration.valid) {
        m_eqBandLimits = {};
    }
    m_meterAutoEqMaxMoveDb.store(0.0f, std::memory_order_relaxed);
    for (size_t b = 0; b < EqBandCount; b++) {
        m_meterAutoEqBandDb[b].store(0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandLimited[b].store(false, std::memory_order_relaxed);
        m_meterAutoEqBandDesiredDb[b].store(0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandLimitDb[b].store(0.0f, std::memory_order_relaxed);
        m_meterAutoEqBandBassExcessHeld[b].store(false, std::memory_order_relaxed);
    }
    m_meterResonanceCutDb.store(0.0f, std::memory_order_relaxed);
    for (auto & meter : m_meterMbReductionDb) {
        meter.store(0.0f, std::memory_order_relaxed);
    }
    m_meterStereoCorr.store(1.0f, std::memory_order_relaxed);
    m_meterStereoWidthPct.store(100.0f, std::memory_order_relaxed);
    m_meterClipperReductionDb.store(0.0f, std::memory_order_relaxed);
    m_meterLimiterReductionDb.store(0.0f, std::memory_order_relaxed);
}

void MagicMaster::sync()
{
    syncParameters();
    pullPendingSnapshots();
    updateStageConfigurations(false);
}

float MagicMaster::shortTermLufs() const
{
    return m_meterShortTermLufs.load(std::memory_order_relaxed);
}

float MagicMaster::integratedLufs() const
{
    return m_meterIntegratedLufs.load(std::memory_order_relaxed);
}

float MagicMaster::truePeakDb() const
{
    return m_meterTruePeakDb.load(std::memory_order_relaxed);
}

float MagicMaster::truePeakHoldDb() const
{
    return m_meterTruePeakHoldDb.load(std::memory_order_relaxed);
}

float MagicMaster::limiterBoostDb() const
{
    return m_meterLimiterBoostDb.load(std::memory_order_relaxed);
}

bool MagicMaster::isCalibrated() const
{
    return m_meterIsCalibrated.load(std::memory_order_relaxed);
}

std::string MagicMaster::songContextSummary() const
{
    std::lock_guard<std::mutex> lock { m_stateMutex };
    if (m_eqProfile == EqProfile::Custom && m_pendingCustomProfile.valid) {
        std::string customLabel { "Learned: " + m_pendingCustomProfile.name };
        if (m_pendingCustomProfile.sourceTrackCount > 0) {
            customLabel += " (" + std::to_string(m_pendingCustomProfile.sourceTrackCount) + "t)";
        }
        if (!m_pendingSongContext.summaryText.empty()) {
            return customLabel + " · " + m_pendingSongContext.summaryText;
        }
        return customLabel;
    }
    return m_pendingSongContext.summaryText;
}

float MagicMaster::subHpfHz() const
{
    return m_meterSubHpfHz.load(std::memory_order_relaxed);
}

float MagicMaster::monoBassHz() const
{
    return m_meterMonoBassHz.load(std::memory_order_relaxed);
}

float MagicMaster::autoEqMaxMoveDb() const
{
    return m_meterAutoEqMaxMoveDb.load(std::memory_order_relaxed);
}

float MagicMaster::autoEqBandDb(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= EqBandCount) {
        return 0.0f;
    }
    return m_meterAutoEqBandDb[static_cast<size_t>(band)].load(std::memory_order_relaxed);
}

bool MagicMaster::autoEqBandLimited(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= EqBandCount) {
        return false;
    }
    return m_meterAutoEqBandLimited[static_cast<size_t>(band)].load(std::memory_order_relaxed);
}

float MagicMaster::autoEqBandDesiredDb(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= EqBandCount) {
        return 0.0f;
    }
    return m_meterAutoEqBandDesiredDb[static_cast<size_t>(band)].load(std::memory_order_relaxed);
}

float MagicMaster::autoEqBandLimitDb(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= EqBandCount) {
        return 0.0f;
    }
    return m_meterAutoEqBandLimitDb[static_cast<size_t>(band)].load(std::memory_order_relaxed);
}

bool MagicMaster::autoEqBandBassExcessHeld(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= EqBandCount) {
        return false;
    }
    return m_meterAutoEqBandBassExcessHeld[static_cast<size_t>(band)].load(std::memory_order_relaxed);
}

bool MagicMaster::anyAutoEqBandLimited() const
{
    for (size_t b = 0; b < EqBandCount; b++) {
        if (m_meterAutoEqBandLimited[b].load(std::memory_order_relaxed)) {
            return true;
        }
    }
    return false;
}

MagicMaster::InputTrimLimit MagicMaster::inputTrimLimit() const
{
    return InputTrimLimit {
        .reason = static_cast<InputTrimLimit::Reason>(m_meterInputTrimLimitReason.load(std::memory_order_relaxed)),
        .desiredDb = static_cast<double>(m_meterInputTrimDesiredDb.load(std::memory_order_relaxed)),
        .appliedDb = static_cast<double>(m_meterInputTrimAppliedDb.load(std::memory_order_relaxed)),
    };
}

float MagicMaster::resonanceCutDb() const
{
    return m_meterResonanceCutDb.load(std::memory_order_relaxed);
}

float MagicMaster::multibandReductionDb(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= MbBandCount) {
        return 0.0f;
    }
    return m_meterMbReductionDb[static_cast<size_t>(band)].load(std::memory_order_relaxed);
}

float MagicMaster::stereoCorrelation() const
{
    return m_meterStereoCorr.load(std::memory_order_relaxed);
}

float MagicMaster::stereoWidthPercent() const
{
    return m_meterStereoWidthPct.load(std::memory_order_relaxed);
}

float MagicMaster::clipperReductionDb() const
{
    return m_meterClipperReductionDb.load(std::memory_order_relaxed);
}

float MagicMaster::limiterReductionDb() const
{
    return m_meterLimiterReductionDb.load(std::memory_order_relaxed);
}

float MagicMaster::thresholdPosition(double db)
{
    return static_cast<float>(std::clamp((db - MinThresholdDb) / (MaxThresholdDb - MinThresholdDb), 0.0, 1.0));
}

float MagicMaster::ceilingPosition(double db)
{
    return static_cast<float>(std::clamp((db - MinCeilingDb) / (MaxCeilingDb - MinCeilingDb), 0.0, 1.0));
}

float MagicMaster::inputGainPosition(double db)
{
    return static_cast<float>(std::clamp((db + MaxInputGainDb) / (2.0 * MaxInputGainDb), 0.0, 1.0));
}

double MagicMaster::inputGainDb(float position)
{
    return -MaxInputGainDb + static_cast<double>(std::clamp(position, 0.0f, 1.0f)) * (2.0 * MaxInputGainDb);
}

float MagicMaster::toneGainPosition(double db)
{
    return static_cast<float>(std::clamp((db + MaxToneGainDb) / (2.0 * MaxToneGainDb), 0.0, 1.0));
}

double MagicMaster::toneGainDb(float position)
{
    return -MaxToneGainDb + static_cast<double>(std::clamp(position, 0.0f, 1.0f)) * (2.0 * MaxToneGainDb);
}

} // namespace noteahead
