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

#include "eq_8_band_parametric.hpp"

#include <QtGlobal>

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/dsp/audio_context.hpp"
#include "eq_8_band_parametric_keys.hpp"
#include "eq_8_band_parametric_presets.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace noteahead {

Eq8BandParametric::StereoMode Eq8BandParametric::stereoModeFromParameters() const
{
    // Read off the parameter rather than m_stereoMode for the same reason the bands are rebuilt
    // below: m_stereoMode is only brought up to date when a block is processed.
    if (const auto p = parameter(Constants::NahdXml::xmlKeyStereoMode().toStdString()); p) {
        return static_cast<StereoMode>(std::clamp(static_cast<int>(std::round(p->get().value())), 0, 2));
    }
    return StereoMode::MidSide;
}

bool Eq8BandParametric::isPathBypassed(Path path) const
{
    const auto mode = stereoModeFromParameters();
    return path == Path::Mid ? mode == StereoMode::Side : mode == StereoMode::Mid;
}

Eq8BandParametric::Bands Eq8BandParametric::bandsFromParameters() const
{
    Bands bands;
    for (size_t i = 0; i < NumBands; i++) {
        bands.at(i) = bandFromParameters(i);
        bands.at(i).updateCoefficients(m_sampleRate);
    }
    return bands;
}

double Eq8BandParametric::cascadeDbAt(const Bands & bands, double frequency) const
{
    double magnitude = 1.0;
    for (auto && band : bands) {
        magnitude *= band.filterMid.magnitudeAt(frequency, m_sampleRate);
        for (size_t stage = 1; stage < band.stages; stage++) {
            magnitude *= band.extraMid.at(stage - 1).magnitudeAt(frequency, m_sampleRate);
        }
    }
    // Floored, because a notch at its own centre is a division by nothing: the honest answer is
    // minus infinity and there is no curve to draw with it. This is far enough down to read as "all
    // the way off" on any scale a dialog would use.
    constexpr double floorMagnitude = 1.0e-6;
    return 20.0 * std::log10(std::max(floorMagnitude, magnitude));
}

double Eq8BandParametric::autoGainDbFor(const Bands & bands) const
{
    AutoGain::Grid response {};
    const auto frequencies = AutoGain::gridFrequencies(m_sampleRate);
    for (size_t i = 0; i < AutoGain::GridSize; i++) {
        response.at(i) = cascadeDbAt(bands, frequencies.at(i));
    }
    return AutoGain::compensationDb(response);
}

bool Eq8BandParametric::autoGainFromParameters() const
{
    const auto p = parameter(Constants::NahdXml::xmlKeyAutoGain().toStdString());
    return p && p->get().value() >= 0.5f;
}

double Eq8BandParametric::outputGainDbFromParameters() const
{
    const auto p = parameter(Constants::NahdXml::xmlKeyGain().toStdString());
    return p ? (static_cast<double>(p->get().value()) - 0.5) * 2.0 * MaxOutputGainDb : 0.0;
}

double Eq8BandParametric::autoGainDb() const
{
    return autoGainFromParameters() ? autoGainDbFor(bandsFromParameters()) : 0.0;
}

std::vector<double> Eq8BandParametric::magnitudesDbAt(std::span<const double> frequencies, Path path) const
{
    // A path the stereo mode leaves out is a straight wire, however the bands are set, and auto
    // gain leaves it alone too. The Output knob does not: it turns the whole output.
    const double outputDb = outputGainDbFromParameters();
    if (isPathBypassed(path)) {
        return std::vector<double>(frequencies.size(), outputDb);
    }

    // Measured on bands of its own rather than on the ones processing audio. Two reasons, and either
    // alone would be enough: the processing bands are written by the audio thread and this is asked
    // from the user interface thread, and they are only brought up to date when a block is
    // processed -- so a dialog opened before anything played would draw a flat line over settings
    // that are not flat at all.
    const auto bands = bandsFromParameters();
    const double gainDb = outputDb + (autoGainFromParameters() ? autoGainDbFor(bands) : 0.0);

    std::vector<double> result;
    result.reserve(frequencies.size());
    for (const double frequency : frequencies) {
        result.push_back(cascadeDbAt(bands, frequency) + gainDb);
    }
    return result;
}

double Eq8BandParametric::magnitudeDbAt(double frequency, Path path) const
{
    return magnitudesDbAt(std::span { &frequency, 1 }, path).front();
}

double Eq8BandParametric::magnitudeDbAt(double frequency) const
{
    return magnitudeDbAt(frequency, isPathBypassed(Path::Mid) ? Path::Side : Path::Mid);
}

std::optional<float> Eq8BandParametric::defaultQParameterValue(SvfFilter::Type type)
{
    // The Q each type opens at. The parameter is exponential over 0.1 to 10, so the value stored is
    // where that Q falls on it.
    const auto asParameterValue = [](double q) {
        return static_cast<float>(ParameterMapper::unmapExponential(q, 0.1, 10.0));
    };

    switch (type) {
    case SvfFilter::Type::Bell:
        // One octave across, measured at the half-gain points.
        return asParameterValue(1.4142);
    case SvfFilter::Type::LowShelf:
    case SvfFilter::Type::HighShelf:
    case SvfFilter::Type::LowCut:
    case SvfFilter::Type::HighCut:
        // Butterworth, which is the shelf that does not overshoot and the cut whose corner is flat.
        return asParameterValue(0.7071);
    case SvfFilter::Type::Notch:
        // A notch is for removing one thing, so it starts narrow enough to be worth reaching for.
        return asParameterValue(4.0);
    case SvfFilter::Type::Bypass:
    case SvfFilter::Type::BandPass:
        // Nothing is being shaped, so there is no width to have an opinion about.
        return std::nullopt;
    }
    return std::nullopt;
}

Eq8BandParametric::Eq8BandParametric()
{
    for (int i = 0; i < static_cast<int>(NumBands); i++) {
        addParameter(Parameter { Constants::NahdXml::xmlKeyBandType(i).toStdString(), 0.0f, 0, 6, 0, 1, Parameter::Type::Discrete, { std::format("eq8BandParametricBand{}Type", i + 1) } });
        addParameter(Parameter { Constants::NahdXml::xmlKeyBandFreq(i).toStdString(), 0.5f, 20, 20000, 10010, 100, Parameter::Type::Continuous, { std::format("eq8BandParametricBand{}Freq", i + 1) } });
        addParameter(Parameter { Constants::NahdXml::xmlKeyBandGain(i).toStdString(), 0.5f, -2400, 2400, 0, 100, Parameter::Type::Continuous, { std::format("eq8BandParametricBand{}Gain", i + 1) } });
        // 0.5753 maps to Q = 1.414, which is a bell exactly one octave wide -- the width a
        // parametric is expected to open at, and the one a musician reads as "a bit either side of
        // this note". The stored default said 10 where the live one said the equivalent of 50, and
        // only the live one was ever heard; they now agree.
        addParameter(Parameter { Constants::NahdXml::xmlKeyBandQ(i).toStdString(), 0.5753f, 1, 100, 58, 10, Parameter::Type::Continuous, { std::format("eq8BandParametricBand{}Q", i + 1) } });
        // 12 dB/oct, which is what a cut band has always been, so a project that never touches this
        // keeps the curve it was written with.
        addParameter(Parameter { Constants::NahdXml::xmlKeyBandSlope(i).toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    }

    addParameter(Parameter { Constants::NahdXml::xmlKeyStereoMode().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    // Off, which is also what a project from before the switch existed gets
    addParameter(Parameter { Constants::NahdXml::xmlKeyAutoGain().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    // 0 dB, which is also what a project from before the knob existed gets
    addParameter(Parameter { Constants::NahdXml::xmlKeyGain().toStdString(), 0.5f, -1200, 1200, 0, 100, Parameter::Type::Continuous });
    setParameterDisplay(Constants::NahdXml::xmlKeyGain().toStdString(), { .unit = "dB", .min = -MaxOutputGainDb, .max = MaxOutputGainDb, .rest = ParameterDisplay::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Output Gain") });

    syncParameters();
}

void Eq8BandParametric::processSample(double & left, double & right)
{
    if (m_sampleRate <= 0) {
        return;
    }

    updateBuffers();
    processStereo(left, right);
}

void Eq8BandParametric::processBlock(AudioContext & context)
{
    if (m_sampleRate <= 0) {
        return;
    }

    updateBuffers();

    m_spectrumTaps.processPre(context);
    for (uint32_t i = 0; i < context.frameCount; i++) {
        processStereo(context.buffer[i * 2], context.buffer[i * 2 + 1]);
    }
    m_spectrumTaps.processPost(context);
}

bool Eq8BandParametric::isSettled() const
{
    return !m_spectrumTaps.isEnabled();
}

SpectrumTaps & Eq8BandParametric::spectrumTaps()
{
    return m_spectrumTaps;
}

void Eq8BandParametric::updateBuffers()
{
    if (static_cast<uint32_t>(m_sampleRate) != m_lastSampleRate || m_shouldUpdateBuffers) {
        m_lastSampleRate = static_cast<uint32_t>(m_sampleRate);
        m_shouldUpdateBuffers = false;
        m_shouldSyncParameters = true;
    }

    if (m_shouldSyncParameters) {
        syncParameters();
        m_shouldSyncParameters = false;
    }
}

void Eq8BandParametric::processStereo(double & left, double & right)
{
    // The EQ always works in Mid/Side internally. Processing both channels identically (MidSide mode) is
    // mathematically equivalent to processing L/R independently, so it preserves the classic stereo behavior.
    double mid = (left + right) * 0.5;
    double side = (left - right) * 0.5;

    const bool processMid = m_stereoMode != StereoMode::Side;
    const bool processSide = m_stereoMode != StereoMode::Mid;

    if (processMid && processSide) {
        for (size_t i = 0; i < m_activeBandCount; i++) {
            auto & band = m_bands[m_activeBands[i]];
            mid = band.filterMid.process(mid);
            side = band.filterSide.process(side);
            for (size_t stage = 1; stage < band.stages; stage++) {
                mid = band.extraMid.at(stage - 1).process(mid);
                side = band.extraSide.at(stage - 1).process(side);
            }
        }
    } else if (processMid) {
        for (size_t i = 0; i < m_activeBandCount; i++) {
            auto & band = m_bands[m_activeBands[i]];
            mid = band.filterMid.process(mid);
            for (size_t stage = 1; stage < band.stages; stage++) {
                mid = band.extraMid.at(stage - 1).process(mid);
            }
        }
    } else if (processSide) {
        for (size_t i = 0; i < m_activeBandCount; i++) {
            auto & band = m_bands[m_activeBands[i]];
            side = band.filterSide.process(side);
            for (size_t stage = 1; stage < band.stages; stage++) {
                side = band.extraSide.at(stage - 1).process(side);
            }
        }
    }

    // Only on the paths the bands shaped: a path passed straight through has no level to make up
    const double autoGain = m_autoGain.next();
    if (processMid) {
        mid *= autoGain;
    }
    if (processSide) {
        side *= autoGain;
    }

    left = (mid + side) * m_outputGain;
    right = (mid - side) * m_outputGain;
}

void Eq8BandParametric::reset()
{
    for (auto & band : m_bands) {
        band.reset();
    }
    m_autoGain.reset();
}

void Eq8BandParametric::sync()
{
    m_shouldUpdateBuffers = true;
}

Eq8BandParametric::Band Eq8BandParametric::bandFromParameters(size_t index) const
{
    Band band;
    if (const auto p = parameter(Constants::NahdXml::xmlKeyBandType(index).toStdString()); p) {
        band.type = static_cast<SvfFilter::Type>(std::clamp(static_cast<int>(std::round(p->get().value())), 0, 6));
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyBandFreq(index).toStdString()); p) {
        band.frequency = ParameterMapper::mapLogFrequency(static_cast<double>(p->get().value()), 20.0, 20000.0);
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyBandGain(index).toStdString()); p) {
        band.gainDb = -24.0 + static_cast<double>(p->get().value()) * 48.0;
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyBandQ(index).toStdString()); p) {
        band.q = ParameterMapper::mapExponential(static_cast<double>(p->get().value()), 0.1, 10.0);
    }
    if (const auto p = parameter(Constants::NahdXml::xmlKeyBandSlope(index).toStdString()); p) {
        band.slope = static_cast<int>(p->get().value());
    }
    return band;
}

void Eq8BandParametric::syncParameters()
{
    m_activeBandCount = 0;
    for (size_t i = 0; i < NumBands; i++) {
        auto && band = m_bands[i];
        const auto settings = bandFromParameters(i);
        band.type = settings.type;
        band.frequency = settings.frequency;
        band.gainDb = settings.gainDb;
        band.q = settings.q;
        band.slope = settings.slope;
        band.updateCoefficients(m_sampleRate);
        if (band.isActive()) {
            m_activeBands[m_activeBandCount++] = i;
        }
    }

    if (const auto p = parameter(Constants::NahdXml::xmlKeyStereoMode().toStdString()); p) {
        m_stereoMode = static_cast<StereoMode>(std::clamp(static_cast<int>(std::round(p->get().value())), 0, 2));
    }

    // Exactly 1 at 0 dB, so a project that never touches the knob renders as it always did
    const double outputDb = outputGainDbFromParameters();
    m_outputGain = outputDb == 0.0 ? 1.0 : std::pow(10.0, outputDb / 20.0);

    // From the bands just configured, which are the ones the audio runs through
    m_autoGain.setTargetDb(autoGainFromParameters() ? autoGainDbFor(m_bands) : 0.0, m_sampleRate);
}

const EffectPresetList & Eq8BandParametric::factoryPresets() const
{
    return Eq8BandParametricPresets::presets();
}

std::string Eq8BandParametric::typeIdString()
{
    return "b2e1f3a4-c5d6-4e7f-8a9b-0c1d2e3f4a5b";
}

std::string Eq8BandParametric::type() const
{
    return Constants::RackEffectType::eq8BandParametric().toStdString();
}

std::string Eq8BandParametric::typeId() const
{
    return typeIdString();
}

std::vector<std::string> Eq8BandParametric::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyBandFreq(0).toStdString(),
        NahdXml::xmlKeyBandGain(0).toStdString(),
        NahdXml::xmlKeyBandFreq(1).toStdString(),
        NahdXml::xmlKeyBandGain(1).toStdString(),
        NahdXml::xmlKeyBandFreq(2).toStdString(),
        NahdXml::xmlKeyBandGain(2).toStdString(),
        NahdXml::xmlKeyBandFreq(3).toStdString(),
        NahdXml::xmlKeyBandGain(3).toStdString(),
        NahdXml::xmlKeyBandFreq(4).toStdString(),
        NahdXml::xmlKeyBandGain(4).toStdString(),
        NahdXml::xmlKeyBandFreq(5).toStdString(),
        NahdXml::xmlKeyBandGain(5).toStdString(),
        NahdXml::xmlKeyBandFreq(6).toStdString(),
        NahdXml::xmlKeyBandGain(6).toStdString(),
        NahdXml::xmlKeyBandFreq(7).toStdString(),
        NahdXml::xmlKeyBandGain(7).toStdString()
    };
}

} // namespace noteahead
