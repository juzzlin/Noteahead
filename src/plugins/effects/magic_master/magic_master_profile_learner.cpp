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

#include "magic_master_profile_learner.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace noteahead {

namespace {

double computeSubBandDb(const SpectrumAnalyzer::Result & spectrum)
{
    constexpr double MinSubHz = 30.0;
    constexpr double MaxSubHz = 55.0;

    double powerSum { 0.0 };
    size_t count { 0 };
    for (const auto & band : spectrum.bands) {
        if (band.centerHz >= MinSubHz && band.centerHz <= MaxSubHz) {
            powerSum += std::pow(10.0, static_cast<double>(band.levelDb) / 10.0);
            count++;
        }
    }
    if (count == 0) {
        return static_cast<double>(spectrum.subDb);
    }
    return 10.0 * std::log10(std::max(1.0e-12, powerSum / static_cast<double>(count)));
}

double medianValue(std::vector<double> & values)
{
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const size_t mid { values.size() / 2 };
    return (values.size() % 2 == 1) ? values[mid] : 0.5 * (values[mid - 1] + values[mid]);
}

} // namespace

void MagicMasterProfileLearner::convertToStereo(
  std::span<const float> input,
  int channels,
  std::vector<float> & stereoOut)
{
    if (channels <= 0 || input.empty()) {
        stereoOut.clear();
        return;
    }

    const size_t stride { static_cast<size_t>(channels) };
    const size_t frames { input.size() / stride };
    stereoOut.resize(frames * 2);

    if (channels == 1) {
        for (size_t i = 0; i < frames; i++) {
            const float sample { input[i] };
            stereoOut[i * 2] = sample;
            stereoOut[i * 2 + 1] = sample;
        }
    } else {
        for (size_t i = 0; i < frames; i++) {
            const size_t base { i * stride };
            stereoOut[i * 2] = input[base];
            stereoOut[i * 2 + 1] = input[base + 1];
        }
    }
}

MagicMasterProfileLearner::TrackMeasurements MagicMasterProfileLearner::analyzeInterleaved(
  std::span<const float> interleaved,
  uint32_t sampleRate,
  int channels)
{
    TrackMeasurements result {};
    if (interleaved.empty() || sampleRate == 0 || channels <= 0) {
        return result;
    }

    const double sr { static_cast<double>(sampleRate) };
    LoudnessAnalyzer loudness { sr };
    SpectrumAnalyzer spectrum { sr, channels };
    StereoAnalyzer stereo { sr };

    const size_t frames { interleaved.size() / static_cast<size_t>(channels) };
    const size_t alignedSamples { frames * static_cast<size_t>(channels) };
    if (channels == 2) {
        loudness.process(interleaved.data(), alignedSamples);
        stereo.process(interleaved.data(), alignedSamples);
    } else {
        std::vector<float> stereoBuf;
        convertToStereo(interleaved.first(alignedSamples), channels, stereoBuf);
        loudness.process(stereoBuf.data(), stereoBuf.size());
    }
    spectrum.process(interleaved.data(), alignedSamples);

    result.loudness = loudness.calculate();
    result.spectrum = spectrum.calculate();
    result.stereo = channels == 2 ? stereo.calculate() : StereoAnalyzer::Result {};
    result.valid = result.spectrum.isValid && result.loudness.integratedLoudness > -60.0f;
    return result;
}

MasterProfile MagicMasterProfileLearner::learnFromMeasurements(
  const std::string & name,
  const std::vector<TrackMeasurements> & tracks)
{
    MasterProfile profile {};
    profile.name = name;

    std::array<std::vector<double>, MasterProfile::EqBandCount> bandSamples {};
    std::vector<double> lufsSamples;
    std::vector<double> lraSamples;
    std::vector<double> crestSamples;
    std::vector<double> midSideSamples;
    std::vector<double> highSideSamples;

    for (const auto & track : tracks) {
        if (!track.valid || !track.spectrum.isValid || track.loudness.integratedLoudness <= -60.0f) {
            continue;
        }
        bandSamples[0].push_back(computeSubBandDb(track.spectrum));
        bandSamples[1].push_back(static_cast<double>(track.spectrum.bassDb));
        bandSamples[2].push_back(static_cast<double>(track.spectrum.lowMidDb));
        bandSamples[3].push_back(static_cast<double>(track.spectrum.midDb));
        bandSamples[4].push_back(static_cast<double>(track.spectrum.upperMidDb));
        bandSamples[5].push_back(static_cast<double>(track.spectrum.highDb));
        bandSamples[6].push_back(static_cast<double>(track.spectrum.airDb));

        const double lufs { static_cast<double>(track.loudness.integratedLoudness) };
        const double lra { std::clamp(static_cast<double>(track.loudness.loudnessRange), 0.5, 25.0) };
        const double truePeak { static_cast<double>(track.loudness.truePeak) };
        const double crest { std::clamp(truePeak - lufs, 4.0, 20.0) };

        lufsSamples.push_back(lufs);
        lraSamples.push_back(lra);
        crestSamples.push_back(crest);

        if (track.stereo.isValid) {
            if (track.stereo.mid.hasEnergy) {
                midSideSamples.push_back(std::clamp(track.stereo.mid.sideToMidRatio, 0.0, 1.5));
            }
            if (track.stereo.high.hasEnergy) {
                highSideSamples.push_back(std::clamp(track.stereo.high.sideToMidRatio, 0.0, 1.5));
            }
        }
    }

    const size_t validCount { lufsSamples.size() };
    if (validCount == 0) {
        return profile;
    }

    std::array<double, MasterProfile::EqBandCount> contour {};
    for (size_t b = 0; b < MasterProfile::EqBandCount; b++) {
        contour[b] = medianValue(bandSamples[b]);
    }

    // Smooth single-track measurements mildly to avoid over-fitting a single song's musical key
    if (validCount == 1) {
        const auto raw { contour };
        for (size_t b = 1; b + 1 < MasterProfile::EqBandCount; b++) {
            contour[b] = 0.85 * raw[b] + 0.075 * (raw[b - 1] + raw[b + 1]);
        }
    }

    constexpr std::array<double, MasterProfile::EqBandCount> MinContourDb { -3.0, -1.5, -0.5, -2.0, -2.0, -5.5, -11.0 };
    constexpr std::array<double, MasterProfile::EqBandCount> MaxContourDb { 7.5, 6.5, 3.5, 2.5, 2.5, 1.5, -1.5 };
    for (size_t b = 0; b < MasterProfile::EqBandCount; b++) {
        profile.contour[b] = std::clamp(contour[b], MinContourDb[b], MaxContourDb[b]);
    }

    const double medianLufs { medianValue(lufsSamples) };
    const double medianLra { medianValue(lraSamples) };
    const double medianCrest { medianValue(crestSamples) };
    const double medianMidS2M { midSideSamples.empty() ? 0.35 : medianValue(midSideSamples) };
    const double medianHighS2M { highSideSamples.empty() ? 0.45 : medianValue(highSideSamples) };

    const double crestTightness { std::clamp((13.0 - medianCrest) / 6.0, 0.0, 1.0) };
    const double lraTightness { std::clamp((7.0 - medianLra) / 4.5, 0.0, 1.0) };
    const double aggression { 0.65 * crestTightness + 0.35 * lraTightness };

    profile.mbLowAttackMs = std::clamp(18.0 + 18.0 * aggression, 14.0, 40.0);
    profile.mbLowRatioScale = std::clamp(0.75 + 0.35 * aggression, 0.65, 1.15);
    profile.mbLowPushScale = std::clamp(0.75 + 0.35 * aggression, 0.65, 1.15);
    profile.mbThresholdTrimDb = std::clamp(-1.4 + 2.2 * aggression, -1.8, 0.8);

    profile.stereoMidWidthTrim = std::clamp((medianMidS2M - 0.35) * 0.28, -0.08, 0.10);
    profile.stereoHighWidthTrim = std::clamp((medianHighS2M - 0.45) * 0.35, -0.10, 0.18);
    profile.stereoSheenOffsetDb = std::clamp((profile.contour[6] - (-5.5)) * 1.4, -12.0, 4.5);

    profile.clipCeilingOffsetDb = std::clamp(3.2 - 2.4 * aggression, 0.5, 3.5);
    profile.clipKneeDb = std::clamp(4.4 - 2.2 * aggression, 2.0, 4.8);

    profile.targetLufs = std::clamp(medianLufs, -30.0, -3.0);
    profile.targetLra = std::clamp(medianLra, 0.5, 20.0);
    profile.sourceTrackCount = validCount;
    profile.valid = true;
    return profile;
}

double MagicMasterProfileLearner::computeThresholdForTargetLufs(double targetLufs, double ceilingDb)
{
    // Calibrated input sits around -16 LUFS; multiband glue and soft clipping typically add ~1.2 LU density
    // ahead of the true-peak limiter boost (ceilingDb - thresholdDb).
    constexpr double EffectivePreLimiterLufs = -14.8;
    const double neededBoost { std::clamp(targetLufs - EffectivePreLimiterLufs, 0.0, 18.0) };
    const double thresholdDb { std::clamp(ceilingDb - neededBoost, -18.0, 0.0) };
    return std::round(thresholdDb * 10.0) / 10.0;
}

} // namespace noteahead
