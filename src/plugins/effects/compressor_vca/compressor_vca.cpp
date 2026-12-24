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

#include "compressor_vca.hpp"

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/dsp/upsampler.hpp"
#include "compressor_vca_presets.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <cmath>

namespace noteahead {

namespace {

constexpr double MinThresholdDb { -40.0 };
constexpr double MaxThresholdDb { 0.0 };
constexpr double DefaultThresholdDb { -18.0 };
constexpr double MinMakeupDb { -6.0 };
constexpr double MaxMakeupDb { 20.0 };
constexpr double DefaultMakeupDb { 0.0 };
constexpr double MinLowCutHz { 20.0 };
constexpr double MaxLowCutHz { 250.0 };
constexpr double DefaultDrive { 0.20 };

std::string key(const QString & name)
{
    return name.toStdString();
}

} // namespace

struct CompressorVca::Oversampling
{
    Upsampler upsamplerL;
    Upsampler upsamplerR;
    Decimator decimatorL;
    Decimator decimatorR;

    //! Latency-matched dry path so oversampled Mix blends in phase without comb filtering.
    Decimator dryDecimatorL;
    Decimator dryDecimatorR;
};

CompressorVca::CompressorVca()
  : m_oversampling { std::make_unique<Oversampling>() }
{
    namespace C = Constants::NahdXml;
    using Display = ParameterDisplay;

    const float defaultThreshold { thresholdPosition(DefaultThresholdDb) };
    const float defaultMakeup { makeupPosition(DefaultMakeupDb) };

    addParameter(Parameter { key(C::xmlKeyThreshold()), defaultThreshold, static_cast<int>(MinThresholdDb * 100.0), static_cast<int>(MaxThresholdDb * 100.0), static_cast<int>(DefaultThresholdDb * 100.0), 100 });
    addParameter(Parameter { key(C::xmlKeyMakeup()), defaultMakeup, static_cast<int>(MinMakeupDb * 100.0), static_cast<int>(MaxMakeupDb * 100.0), static_cast<int>(DefaultMakeupDb * 100.0), 100 });
    addParameter(Parameter { key(C::xmlKeyRatio()), static_cast<float>(Ratio::FourToOne), 0, static_cast<int>(Ratio::TenToOne), static_cast<int>(Ratio::FourToOne), 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyAttack()), static_cast<float>(Attack::Ms10), 0, static_cast<int>(Attack::Ms30), static_cast<int>(Attack::Ms10), 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyRelease()), static_cast<float>(Release::Ms300), 0, static_cast<int>(Release::Ms1200), static_cast<int>(Release::Ms300), 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyMode()), static_cast<float>(ReleaseMode::ClassicAuto), 0, static_cast<int>(ReleaseMode::Manual), static_cast<int>(ReleaseMode::ClassicAuto), 1, Parameter::Type::Discrete });
    addParameter(Parameter { key(C::xmlKeyHpfCutoff()), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { key(C::xmlKeyDrive()), static_cast<float>(DefaultDrive), 0, 10000, static_cast<int>(DefaultDrive * 10000.0), 100 });
    addParameter(Parameter { key(C::xmlKeyStereoLink()), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addMixParameter(1.0f, MixLaw::Internal, 0, 10000, 100);

    setParameterDisplay(key(C::xmlKeyThreshold()), { .mapping = Display::Mapping::Value, .unit = "dB", .min = MinThresholdDb, .max = MaxThresholdDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Threshold") });
    setParameterDisplay(key(C::xmlKeyMakeup()), { .mapping = Display::Mapping::Value, .unit = "dB", .min = MinMakeupDb, .max = MaxMakeupDb, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Makeup") });
    setParameterDisplay(key(C::xmlKeyHpfCutoff()), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = MinLowCutHz, .max = MaxLowCutHz, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Low Cut") });
    setParameterDisplay(key(C::xmlKeyDrive()), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Drive") });
    setParameterDisplay(key(C::xmlKeyMix()), { .mapping = Display::Mapping::Linear, .unit = "%", .min = 0.0, .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Mix") });

    m_core.setBpm(static_cast<double>(bpm()));
    syncParameters();
}

CompressorVca::~CompressorVca() = default;

std::string CompressorVca::typeIdString()
{
    return "30c26f78-c723-4b33-8b84-18e8537921b6";
}

std::string CompressorVca::type() const
{
    return Constants::RackEffectType::compressorVca().toStdString();
}

std::string CompressorVca::typeId() const
{
    return typeIdString();
}

void CompressorVca::setBpm(float bpm)
{
    Effect::setBpm(bpm);
    m_core.setBpm(static_cast<double>(bpm));
}

double CompressorVca::thresholdDb(float position)
{
    return MinThresholdDb + std::clamp(static_cast<double>(position), 0.0, 1.0) * (MaxThresholdDb - MinThresholdDb);
}

float CompressorVca::thresholdPosition(double db)
{
    return static_cast<float>(std::clamp((db - MinThresholdDb) / (MaxThresholdDb - MinThresholdDb), 0.0, 1.0));
}

double CompressorVca::makeupDb(float position)
{
    return MinMakeupDb + std::clamp(static_cast<double>(position), 0.0, 1.0) * (MaxMakeupDb - MinMakeupDb);
}

float CompressorVca::makeupPosition(double db)
{
    return static_cast<float>(std::clamp((db - MinMakeupDb) / (MaxMakeupDb - MinMakeupDb), 0.0, 1.0));
}

double CompressorVca::lowCutHz(float position)
{
    if (position <= 0.0001f) {
        return 0.0;
    }
    return ParameterMapper::mapLogFrequency(std::clamp(static_cast<double>(position), 0.0, 1.0), MinLowCutHz, MaxLowCutHz);
}

float CompressorVca::lowCutPosition(double hz)
{
    if (hz <= 0.0) {
        return 0.0f;
    }
    return static_cast<float>(std::clamp(ParameterMapper::unmapLogFrequency(hz, MinLowCutHz, MaxLowCutHz), 0.0, 1.0));
}

std::string CompressorVca::ratioLabel(Ratio ratio)
{
    switch (ratio) {
    case Ratio::TwoToOne:
        return "2:1";
    case Ratio::FourToOne:
        return "4:1";
    case Ratio::TenToOne:
        return "10:1";
    }
    return "4:1";
}

std::string CompressorVca::attackLabel(Attack attack)
{
    switch (attack) {
    case Attack::Ms0_1:
        return "0.1ms";
    case Attack::Ms0_3:
        return "0.3ms";
    case Attack::Ms1:
        return "1ms";
    case Attack::Ms3:
        return "3ms";
    case Attack::Ms10:
        return "10ms";
    case Attack::Ms30:
        return "30ms";
    }
    return "10ms";
}

std::string CompressorVca::releaseLabel(Release release)
{
    switch (release) {
    case Release::Ms100:
        return "0.1s";
    case Release::Ms300:
        return "0.3s";
    case Release::Ms600:
        return "0.6s";
    case Release::Ms1200:
        return "1.2s";
    }
    return "0.3s";
}

std::string CompressorVca::releaseModeLabel(ReleaseMode mode)
{
    switch (mode) {
    case ReleaseMode::ClassicAuto:
        return "Classic Auto";
    case ReleaseMode::BpmAuto:
        return "BPM-synced Auto";
    case ReleaseMode::Manual:
        return "Manual";
    }
    return "Classic Auto";
}

double CompressorVca::vcaShape(double value, double drive, double grNorm)
{
    if (drive <= 1.0e-6) {
        return value;
    }
    const double k { 1.0 + drive * (1.2 + 0.8 * grNorm) };
    return std::tanh(k * value) / k;
}

double CompressorVca::outputShape(double value, double drive)
{
    if (drive <= 1.0e-6) {
        return value;
    }
    const double k { 1.0 + drive * 1.6 };
    const double u { std::tanh(k * value) / k };
    return u + (0.08 * drive) * u * u;
}

void CompressorVca::syncParameters()
{
    namespace C = Constants::NahdXml;
    const auto valueOf = [this](const QString & name) {
        const auto p { parameter(key(name)) };
        return p ? p->get().value() : 0.0f;
    };

    m_core.setThresholdDb(thresholdDb(valueOf(C::xmlKeyThreshold())));
    m_makeupGain = std::pow(10.0, makeupDb(valueOf(C::xmlKeyMakeup())) / 20.0);

    const auto ratio { static_cast<Ratio>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyRatio()))), 0, static_cast<int>(Ratio::TenToOne))) };
    const auto attack { static_cast<Attack>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyAttack()))), 0, static_cast<int>(Attack::Ms30))) };
    const auto release { static_cast<Release>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyRelease()))), 0, static_cast<int>(Release::Ms1200))) };
    const auto releaseMode { static_cast<ReleaseMode>(std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyMode()))), 0, static_cast<int>(ReleaseMode::Manual))) };

    m_core.setRatio(ratio);
    m_core.setAttack(attack);
    m_core.setRelease(release);
    m_core.setReleaseMode(releaseMode);
    m_core.setSideChainHpfHz(lowCutHz(valueOf(C::xmlKeyHpfCutoff())));
    m_core.setStereoLink(valueOf(C::xmlKeyStereoLink()) > 0.5f);
    m_drive = std::clamp(static_cast<double>(valueOf(C::xmlKeyDrive())), 0.0, 1.0);
}

void CompressorVca::processSample(double & left, double & right)
{
    if (m_shouldSyncParameters) {
        syncParameters();
        m_shouldSyncParameters = false;
    }

    const double baseSampleRate { m_sampleRate > 0.0 ? m_sampleRate : Constants::defaultSampleRate() };
    const uint8_t factor { clampOversampleFactor(oversampleFactor()) };
    const double stageSampleRate { baseSampleRate * factor };

    m_core.setSampleRate(stageSampleRate);
    m_averageReduction.setSampleRate(baseSampleRate);

    const auto processFrame = [&](double & frameL, double & frameR) {
        double grDbL { 0.0 };
        double grDbR { 0.0 };
        m_core.processGainDb(frameL, frameR, grDbL, grDbR);
        const double grLinL { std::pow(10.0, grDbL / 20.0) };
        const double grLinR { std::pow(10.0, grDbR / 20.0) };
        const double grNormL { std::clamp(-grDbL / 20.0, 0.0, 1.0) };
        const double grNormR { std::clamp(-grDbR / 20.0, 0.0, 1.0) };

        const double vcaL { vcaShape(frameL * grLinL, m_drive, grNormL) };
        const double vcaR { vcaShape(frameR * grLinR, m_drive, grNormR) };

        frameL = outputShape(vcaL * m_makeupGain, m_drive);
        frameR = outputShape(vcaR * m_makeupGain, m_drive);
    };

    const double rawDryL { left };
    const double rawDryR { right };
    double dryL { rawDryL };
    double dryR { rawDryR };
    double wetL { rawDryL };
    double wetR { rawDryR };

    if (factor == 1) {
        processFrame(wetL, wetR);
    } else {
        std::array<float, 4> highL {};
        std::array<float, 4> highR {};
        m_oversampling->upsamplerL.process(static_cast<float>(rawDryL), highL.data(), factor);
        m_oversampling->upsamplerR.process(static_cast<float>(rawDryR), highR.data(), factor);
        const std::array<float, 4> dryHighL { highL };
        const std::array<float, 4> dryHighR { highR };
        for (uint8_t k = 0; k < factor; k++) {
            double sL { static_cast<double>(highL[k]) };
            double sR { static_cast<double>(highR[k]) };
            processFrame(sL, sR);
            highL[k] = static_cast<float>(sL);
            highR[k] = static_cast<float>(sR);
        }
        wetL = static_cast<double>(m_oversampling->decimatorL.process(highL.data(), factor));
        wetR = static_cast<double>(m_oversampling->decimatorR.process(highR.data(), factor));
        dryL = static_cast<double>(m_oversampling->dryDecimatorL.process(dryHighL.data(), factor));
        dryR = static_cast<double>(m_oversampling->dryDecimatorR.process(dryHighR.data(), factor));
    }

    m_averageReduction.add(std::max(std::abs(rawDryL), std::abs(rawDryR)), 0.5 * (m_core.reductionDbL() + m_core.reductionDbR()));

    m_dcBlockerL.setSampleRate(baseSampleRate);
    m_dcBlockerR.setSampleRate(baseSampleRate);
    wetL = m_dcBlockerL.process(wetL);
    wetR = m_dcBlockerR.process(wetR);

    const double mixValue { static_cast<double>(mix()) };
    left = completeBlend(rawDryL, blendWetPart(dryL, wetL, mixValue), 1.0);
    right = completeBlend(rawDryR, blendWetPart(dryR, wetR, mixValue), 1.0);
}

void CompressorVca::reset()
{
    m_core.reset();
    m_averageReduction.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
    m_oversampling->upsamplerL.reset();
    m_oversampling->upsamplerR.reset();
    m_oversampling->decimatorL.reset();
    m_oversampling->decimatorR.reset();
    m_oversampling->dryDecimatorL.reset();
    m_oversampling->dryDecimatorR.reset();
}

void CompressorVca::sync()
{
    m_shouldSyncParameters = true;
}

bool CompressorVca::isSettled() const
{
    return m_core.isSettled();
}

float CompressorVca::reductionDb() const
{
    return static_cast<float>(m_core.reductionDb());
}

float CompressorVca::reductionDbL() const
{
    return static_cast<float>(m_core.reductionDbL());
}

float CompressorVca::averageReductionDb() const
{
    return m_averageReduction.averageDb();
}

float CompressorVca::makeupMatchPosition() const
{
    return makeupPosition(-static_cast<double>(averageReductionDb()));
}

float CompressorVca::reductionDbR() const
{
    return static_cast<float>(m_core.reductionDbR());
}

const EffectPresetList & CompressorVca::factoryPresets() const
{
    return CompressorVcaPresets::presets();
}

std::vector<std::string> CompressorVca::modulationPriority() const
{
    namespace C = Constants::NahdXml;
    return {
        key(C::xmlKeyThreshold()),
        key(C::xmlKeyMakeup()),
        key(C::xmlKeyDrive()),
        key(C::xmlKeyMix())
    };
}

} // namespace noteahead
