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

#include "de_esser.hpp"

#include <QtGlobal>

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "../../../domain/dsp/svf_filter.hpp"
#include "de_esser_keys.hpp"
#include "de_esser_presets.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double DefaultFrequencyHz { 6000.0 };
constexpr double DefaultQ { 2.0 };
constexpr double DefaultThresholdDb { -18.0 };
constexpr double DefaultRangeDb { 8.0 };
constexpr double DefaultRatio { 4.0 };
constexpr double DefaultAttackMs { 0.5 };
constexpr double DefaultReleaseMs { 40.0 };

constexpr size_t HistoryLength { 256 };
constexpr double HistoryIntervalMs { 10.0 };

std::string key(const QString & name)
{
    return name.toStdString();
}

int toXml(float position)
{
    return static_cast<int>(std::lround(static_cast<double>(position) * 10000.0));
}

} // namespace

DeEsser::DeEsser()
{
    namespace C = Constants::NahdXml;
    using Display = ParameterDisplay;

    const float defaultFreq { frequencyPosition(DefaultFrequencyHz) };
    const float defaultQ { qPosition(DefaultQ) };
    const float defaultThr { thresholdPosition(DefaultThresholdDb) };
    const float defaultRange { rangePosition(DefaultRangeDb) };
    const float defaultRatio { ratioPosition(DefaultRatio) };
    const float defaultAttack { attackPosition(DefaultAttackMs) };
    const float defaultRelease { releasePosition(DefaultReleaseMs) };

    addParameter(Parameter { key(C::xmlKeyFilterType()), 0.0f, 0, static_cast<int>(FilterType::Wideband), 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyMode()), 0.0f, 0, static_cast<int>(DetectorMode::Absolute), 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyStereoMode()), 0.0f, 0, static_cast<int>(StereoMode::Side), 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyListen()), 0.0f, 0, static_cast<int>(ListenMode::Delta), 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyFrequency()), defaultFreq, 0, 10000, toXml(defaultFreq), 100 });
    addParameter(Parameter { key(C::xmlKeyQ()), defaultQ, 0, 10000, toXml(defaultQ), 100 });
    addParameter(Parameter { key(C::xmlKeyThreshold()), defaultThr, -6000, 0, static_cast<int>(DefaultThresholdDb * 100.0), 100 });
    addParameter(Parameter { key(C::xmlKeyRange()), defaultRange, 0, 2400, static_cast<int>(DefaultRangeDb * 100.0), 100 });
    addParameter(Parameter { key(C::xmlKeyRatio()), defaultRatio, 100, 2000, static_cast<int>(DefaultRatio * 100.0), 100 });
    addParameter(Parameter { key(C::xmlKeyAttack()), defaultAttack, 0, 10000, toXml(defaultAttack), 100 });
    addParameter(Parameter { key(C::xmlKeyRelease()), defaultRelease, 0, 10000, toXml(defaultRelease), 100 });

    const auto describe = [this](const QString & name, Display display) {
        setParameterDisplay(key(name), std::move(display));
    };
    describe(C::xmlKeyFrequency(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = DeEsserCore::MinFrequencyHz, .max = DeEsserCore::MaxFrequencyHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Frequency") });
    describe(C::xmlKeyQ(), { .mapping = Display::Mapping::Exponential, .unit = "", .min = DeEsserCore::MinQ, .max = DeEsserCore::MaxQ, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Q") });
    describe(C::xmlKeyThreshold(), { .unit = "dB", .min = DeEsserCore::MinThresholdDb, .max = DeEsserCore::MaxThresholdDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Threshold") });
    describe(C::xmlKeyRange(), { .unit = "dB", .min = DeEsserCore::MinRangeDb, .max = DeEsserCore::MaxRangeDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Range") });
    describe(C::xmlKeyRatio(), { .unit = ":1", .min = DeEsserCore::MinRatio, .max = DeEsserCore::MaxRatio, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Ratio") });
    describe(C::xmlKeyAttack(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = DeEsserCore::MinAttackMs, .max = DeEsserCore::MaxAttackMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Attack") });
    describe(C::xmlKeyRelease(), { .mapping = Display::Mapping::Exponential, .unit = "ms", .min = DeEsserCore::MinReleaseMs, .max = DeEsserCore::MaxReleaseMs, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Release") });

    m_history.assign(HistoryLength, 0.0f);
    m_publishedHistory.assign(HistoryLength, 0.0f);

    syncParameters();
}

std::string DeEsser::typeIdString()
{
    return Constants::RackEffectType::deEsser().toStdString();
}

std::string DeEsser::type() const
{
    return typeIdString();
}

std::string DeEsser::typeId() const
{
    return typeIdString();
}

std::vector<std::string> DeEsser::modulationPriority() const
{
    namespace C = Constants::NahdXml;
    return {
        key(C::xmlKeyFrequency()),
        key(C::xmlKeyThreshold()),
        key(C::xmlKeyRange()),
        key(C::xmlKeyQ())
    };
}

double DeEsser::frequencyHz(float position)
{
    return ParameterMapper::mapLogFrequency(static_cast<double>(position), DeEsserCore::MinFrequencyHz, DeEsserCore::MaxFrequencyHz);
}

float DeEsser::frequencyPosition(double hz)
{
    return static_cast<float>(ParameterMapper::unmapLogFrequency(hz, DeEsserCore::MinFrequencyHz, DeEsserCore::MaxFrequencyHz));
}

double DeEsser::qValue(float position)
{
    return ParameterMapper::mapExponential(static_cast<double>(position), DeEsserCore::MinQ, DeEsserCore::MaxQ);
}

float DeEsser::qPosition(double q)
{
    return static_cast<float>(ParameterMapper::unmapExponential(q, DeEsserCore::MinQ, DeEsserCore::MaxQ));
}

double DeEsser::thresholdDb(float position)
{
    return DeEsserCore::MinThresholdDb + static_cast<double>(position) * (DeEsserCore::MaxThresholdDb - DeEsserCore::MinThresholdDb);
}

float DeEsser::thresholdPosition(double db)
{
    return static_cast<float>((db - DeEsserCore::MinThresholdDb) / (DeEsserCore::MaxThresholdDb - DeEsserCore::MinThresholdDb));
}

double DeEsser::rangeDb(float position)
{
    return DeEsserCore::MinRangeDb + static_cast<double>(position) * (DeEsserCore::MaxRangeDb - DeEsserCore::MinRangeDb);
}

float DeEsser::rangePosition(double db)
{
    return static_cast<float>((db - DeEsserCore::MinRangeDb) / (DeEsserCore::MaxRangeDb - DeEsserCore::MinRangeDb));
}

double DeEsser::ratioValue(float position)
{
    return DeEsserCore::MinRatio + static_cast<double>(position) * (DeEsserCore::MaxRatio - DeEsserCore::MinRatio);
}

float DeEsser::ratioPosition(double ratio)
{
    return static_cast<float>((ratio - DeEsserCore::MinRatio) / (DeEsserCore::MaxRatio - DeEsserCore::MinRatio));
}

double DeEsser::attackMs(float position)
{
    return ParameterMapper::mapExponential(static_cast<double>(position), DeEsserCore::MinAttackMs, DeEsserCore::MaxAttackMs);
}

float DeEsser::attackPosition(double ms)
{
    return static_cast<float>(ParameterMapper::unmapExponential(ms, DeEsserCore::MinAttackMs, DeEsserCore::MaxAttackMs));
}

double DeEsser::releaseMs(float position)
{
    return ParameterMapper::mapExponential(static_cast<double>(position), DeEsserCore::MinReleaseMs, DeEsserCore::MaxReleaseMs);
}

float DeEsser::releasePosition(double ms)
{
    return static_cast<float>(ParameterMapper::unmapExponential(ms, DeEsserCore::MinReleaseMs, DeEsserCore::MaxReleaseMs));
}

void DeEsser::syncParameters()
{
    namespace C = Constants::NahdXml;
    const auto valueOf = [this](const QString & name) {
        const auto p = parameter(key(name));
        return p ? p->get().value() : 0.0f;
    };

    m_filterType = static_cast<FilterType>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyFilterType()))), 0, static_cast<int>(FilterType::Wideband)));
    const auto detectorMode { static_cast<DetectorMode>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyMode()))), 0, static_cast<int>(DetectorMode::Absolute))) };
    const auto stereoMode { static_cast<StereoMode>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyStereoMode()))), 0, static_cast<int>(StereoMode::Side))) };
    const auto listenMode { static_cast<ListenMode>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyListen()))), 0, static_cast<int>(ListenMode::Delta))) };

    m_frequencyHz = frequencyHz(valueOf(C::xmlKeyFrequency()));
    m_q = qValue(valueOf(C::xmlKeyQ()));
    m_rangeDb = rangeDb(valueOf(C::xmlKeyRange()));

    const double rate { m_sampleRate > 0.0 ? m_sampleRate : Constants::defaultSampleRate() };
    m_core.setSampleRate(rate);
    m_core.setFilterType(m_filterType);
    m_core.setDetectorMode(detectorMode);
    m_core.setStereoMode(stereoMode);
    m_core.setListenMode(listenMode);
    m_core.setFrequencyHz(m_frequencyHz);
    m_core.setQ(m_q);
    m_core.setThresholdDb(thresholdDb(valueOf(C::xmlKeyThreshold())));
    m_core.setRangeDb(m_rangeDb);
    m_core.setRatio(ratioValue(valueOf(C::xmlKeyRatio())));
    m_core.setAttackMs(attackMs(valueOf(C::xmlKeyAttack())));
    m_core.setReleaseMs(releaseMs(valueOf(C::xmlKeyRelease())));
}

void DeEsser::updateBuffers()
{
    const auto rate { static_cast<uint32_t>(m_sampleRate) };
    if (rate != m_lastSampleRate) {
        m_lastSampleRate = rate;
        m_historyInterval = std::max<uint32_t>(1, static_cast<uint32_t>(HistoryIntervalMs * std::max(1.0, m_sampleRate) / 1000.0));
        m_shouldUpdateBuffers = true;
    }
    if (m_shouldUpdateBuffers) {
        syncParameters();
        m_shouldUpdateBuffers = false;
    }
}

void DeEsser::processSample(double & left, double & right)
{
    updateBuffers();
    m_core.processSample(left, right);
    m_publishedReductionDb.store(static_cast<float>(m_core.reductionDb()), std::memory_order_relaxed);
    m_publishedReductionDbL.store(static_cast<float>(m_core.reductionDbL()), std::memory_order_relaxed);
    m_publishedReductionDbR.store(static_cast<float>(m_core.reductionDbR()), std::memory_order_relaxed);
    m_publishedDetectorDb.store(static_cast<float>(m_core.detectorLevelDb()), std::memory_order_relaxed);
}

void DeEsser::processBlock(AudioContext & context)
{
    updateBuffers();
    const bool analysing { m_analysisEnabled.load(std::memory_order_relaxed) };
    m_spectrumTaps.processPre(context);

    for (uint32_t i { 0 }; i < context.frameCount; i++) {
        m_core.processSample(context.buffer[i * 2], context.buffer[i * 2 + 1]);
        if (analysing && (m_historyCountdown == 0 || --m_historyCountdown == 0)) {
            m_historyCountdown = m_historyInterval;
            m_history[m_historyIndex] = static_cast<float>(m_core.reductionDb());
            m_historyIndex = (m_historyIndex + 1) % m_history.size();
        }
    }

    m_spectrumTaps.processPost(context);

    m_publishedReductionDb.store(static_cast<float>(m_core.reductionDb()), std::memory_order_relaxed);
    m_publishedReductionDbL.store(static_cast<float>(m_core.reductionDbL()), std::memory_order_relaxed);
    m_publishedReductionDbR.store(static_cast<float>(m_core.reductionDbR()), std::memory_order_relaxed);
    m_publishedDetectorDb.store(static_cast<float>(m_core.detectorLevelDb()), std::memory_order_relaxed);

    if (analysing) {
        if (std::unique_lock<std::mutex> lock { m_historyMutex, std::try_to_lock }; lock.owns_lock()) {
            for (size_t i { 0 }; i < m_history.size(); i++) {
                m_publishedHistory[i] = m_history[(m_historyIndex + i) % m_history.size()];
            }
        }
    }
}

void DeEsser::reset()
{
    m_core.reset();
    m_publishedReductionDb.store(0.0f, std::memory_order_relaxed);
    m_publishedReductionDbL.store(0.0f, std::memory_order_relaxed);
    m_publishedReductionDbR.store(0.0f, std::memory_order_relaxed);
    m_publishedDetectorDb.store(-120.0f, std::memory_order_relaxed);
    m_shouldUpdateBuffers = true;
}

void DeEsser::sync()
{
    m_shouldUpdateBuffers = true;
}

bool DeEsser::isSettled() const
{
    return !m_spectrumTaps.isEnabled() && m_core.isSettled();
}

SpectrumTaps & DeEsser::spectrumTaps()
{
    return m_spectrumTaps;
}

float DeEsser::reductionDb() const
{
    return m_publishedReductionDb.load(std::memory_order_relaxed);
}

float DeEsser::reductionDbL() const
{
    return m_publishedReductionDbL.load(std::memory_order_relaxed);
}

float DeEsser::reductionDbR() const
{
    return m_publishedReductionDbR.load(std::memory_order_relaxed);
}

float DeEsser::detectorLevelDb() const
{
    return m_publishedDetectorDb.load(std::memory_order_relaxed);
}

double DeEsser::rangeDb() const
{
    const auto p = parameter(key(Constants::NahdXml::xmlKeyRange()));
    return p ? rangeDb(p->get().value()) : DefaultRangeDb;
}

std::vector<double> DeEsser::magnitudesDbAt(std::span<const double> frequencies, double reductionDb) const
{
    namespace C = Constants::NahdXml;
    const auto valueOf = [this](const QString & name) {
        const auto p = parameter(key(name));
        return p ? p->get().value() : 0.0f;
    };

    const auto type { static_cast<FilterType>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyFilterType()))), 0, static_cast<int>(FilterType::Wideband))) };
    const double rate { m_sampleRate > 0.0 ? m_sampleRate : Constants::defaultSampleRate() };
    const double freq { frequencyHz(valueOf(C::xmlKeyFrequency())) };
    const double q { qValue(valueOf(C::xmlKeyQ())) };
    const double clampedGr { std::max(0.0, reductionDb) };

    std::vector<double> result;
    result.reserve(frequencies.size());

    if (type == FilterType::Wideband) {
        result.assign(frequencies.size(), -clampedGr);
        return result;
    }

    if (type == FilterType::Bell) {
        SvfFilter band;
        if (clampedGr > 0.0001) {
            band.calculateBell(freq, rate, q, -clampedGr);
        } else {
            band.setBypass();
        }
        for (const double hz : frequencies) {
            result.push_back(20.0 * std::log10(std::max(1.0e-6, band.magnitudeAt(hz, rate))));
        }
        return result;
    }

    // SplitBand: magnitude of exact bilinear LR4 sum L(s) + g * H(s), which simplifies to (1 + g*u^4) / (1 + u^4)
    const double g { std::pow(10.0, -clampedGr / 20.0) };
    const double clampedFc { std::clamp(freq, 20.0, 0.45 * rate) };
    const double tanFc { std::tan(std::numbers::pi * clampedFc / rate) };
    for (const double hz : frequencies) {
        const double clampedHz { std::clamp(hz, 1.0, 0.495 * rate) };
        const double u { std::tan(std::numbers::pi * clampedHz / rate) / tanFc };
        const double u2 { u * u };
        const double u4 { u2 * u2 };
        const double mag { (1.0 + g * u4) / (1.0 + u4) };
        result.push_back(20.0 * std::log10(std::max(1.0e-6, mag)));
    }
    return result;
}

std::vector<float> DeEsser::reductionHistory() const
{
    const std::lock_guard<std::mutex> lock { m_historyMutex };
    return m_publishedHistory;
}

void DeEsser::setAnalysisEnabled(bool enabled)
{
    if (!enabled) {
        const std::lock_guard<std::mutex> lock { m_historyMutex };
        std::fill(m_history.begin(), m_history.end(), 0.0f);
        std::fill(m_publishedHistory.begin(), m_publishedHistory.end(), 0.0f);
        m_historyIndex = 0;
        m_historyCountdown = 0;
    }
    m_analysisEnabled.store(enabled, std::memory_order_relaxed);
}

const EffectPresetList & DeEsser::factoryPresets() const
{
    return DeEsserPresets::presets();
}

} // namespace noteahead
