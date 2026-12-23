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

#include "recording_latency.hpp"

#include "metronome.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {
//! Silence before the click. Without it, a later part of the decaying click would match as well.
constexpr double LeadSeconds { 0.004 };
constexpr double ClickSeconds { 0.012 };
//! 1 is the exact shape. A cable gives nearly that, a steady tone of the click's pitch about 0.7 and
//! noise a fraction.
constexpr double MinSimilarity { 0.8 };
//! Quieter than this, there is only noise
constexpr double MinRms { 0.001 };
constexpr double AgreementSeconds { 0.0015 };
//! Higher sample rates are reduced to about this, which is more than exact enough
constexpr uint32_t SearchSampleRate { 44100 };

std::vector<float> reduced(std::span<const float> samples, size_t factor)
{
    std::vector<float> result(samples.size() / factor);
    for (size_t i = 0; i < result.size(); i++) {
        float sum = 0.0f;
        for (size_t j = 0; j < factor; j++) {
            sum += samples[i * factor + j];
        }
        result[i] = sum / static_cast<float>(factor);
    }
    return result;
}

//! The start of a click after a moment of silence, with no offset and of unit energy
std::vector<float> clickTemplate(uint32_t sampleRate)
{
    const auto leadFrames = static_cast<uint32_t>(LeadSeconds * sampleRate);
    const auto frameCount = leadFrames + static_cast<uint32_t>(ClickSeconds * sampleRate);
    std::vector<double> stereo(static_cast<size_t>(frameCount) * 2);
    Metronome metronome;
    metronome.startCountInAt(leadFrames, 1);
    metronome.render(stereo, frameCount, sampleRate);

    double mean = 0.0;
    for (size_t i = 0; i < frameCount; i++) {
        mean += stereo[i * 2] / frameCount;
    }
    double energy = 0.0;
    for (size_t i = 0; i < frameCount; i++) {
        energy += (stereo[i * 2] - mean) * (stereo[i * 2] - mean);
    }
    std::vector<float> result(frameCount);
    for (size_t i = 0; i < frameCount; i++) {
        result[i] = static_cast<float>((stereo[i * 2] - mean) / std::sqrt(energy));
    }
    return result;
}
} // namespace

std::optional<double> findClickSeconds(std::span<const float> samples, uint32_t sampleRate)
{
    const size_t factor = std::max<size_t>(1, sampleRate / SearchSampleRate);
    const auto rate = static_cast<uint32_t>(sampleRate / factor);
    if (!rate) {
        return {};
    }
    const auto audio = reduced(samples, factor);
    const auto click = clickTemplate(rate);
    const auto count = click.size();
    if (audio.size() < count) {
        return {};
    }

    double sum = 0.0;
    double squares = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += audio[i];
        squares += static_cast<double>(audio[i]) * audio[i];
    }

    double bestSimilarity = MinSimilarity;
    std::optional<size_t> best;
    for (size_t start = 0;; start++) {
        if (const auto energy = squares - sum * sum / static_cast<double>(count); energy > MinRms * MinRms * static_cast<double>(count)) {
            float product = 0.0f;
            for (size_t i = 0; i < count; i++) {
                product += audio[start + i] * click[i];
            }
            if (const auto similarity = std::abs(product) / std::sqrt(energy); similarity > bestSimilarity) {
                bestSimilarity = similarity;
                best = start;
            }
        }
        if (start + count >= audio.size()) {
            break;
        }
        const double oldest = audio[start];
        const double newest = audio[start + count];
        sum += newest - oldest;
        squares += newest * newest - oldest * oldest;
    }

    if (!best) {
        return {};
    }
    const auto leadFrames = static_cast<size_t>(LeadSeconds * rate);
    return static_cast<double>((*best + leadFrames) * factor) / sampleRate;
}

std::vector<double> findClickDelays(std::span<const float> samples, uint32_t sampleRate, std::span<const double> expectedSeconds)
{
    std::vector<double> delays;
    for (const auto expected : expectedSeconds) {
        const auto toFrame = [&](double seconds) {
            return static_cast<size_t>(std::clamp(seconds * sampleRate, 0.0, static_cast<double>(samples.size())));
        };
        const auto first = toFrame(expected + MinRecordingLatencySeconds - LeadSeconds);
        const auto end = toFrame(expected + MaxRecordingLatencySeconds + ClickSeconds);
        if (const auto click = findClickSeconds(samples.subspan(first, end - first), sampleRate); click) {
            delays.push_back(static_cast<double>(first) / sampleRate + *click - expected);
        }
    }
    return delays;
}

std::optional<RecordingLatency> recordingLatency(std::vector<double> delays)
{
    if (delays.empty()) {
        return {};
    }
    std::ranges::sort(delays);
    const auto middle = delays[delays.size() / 2];
    const auto agreeingCount = std::ranges::count_if(delays, [middle](double delay) { return std::abs(delay - middle) <= AgreementSeconds; });
    return RecordingLatency { middle, delays.back() - delays.front(), static_cast<size_t>(agreeingCount) };
}

} // namespace noteahead
