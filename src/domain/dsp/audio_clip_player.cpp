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

#include "audio_clip_player.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

size_t AudioClipSource::frameCount() const
{
    return channels ? samples.size() / channels : 0;
}

AudioClipPlayer::Voice & AudioClipPlayer::freeVoice()
{
    if (const auto free = std::ranges::find_if(m_voices, [](auto && voice) { return !voice.active; }); free != m_voices.end()) {
        return *free;
    }
    // One on its way out is missed the least
    if (const auto stopping = std::ranges::find_if(m_voices, [](auto && voice) { return voice.stopping; }); stopping != m_voices.end()) {
        return *stopping;
    }
    return m_voices.front();
}

void AudioClipPlayer::start(const Start & start)
{
    stop(start.column);
    if (!start.source || !start.source->sampleRate || !start.frameCount) {
        return;
    }
    const auto fileFrames = static_cast<int64_t>(start.source->frameCount());
    if (start.startFrame >= fileFrames) {
        return;
    }
    auto & voice = freeVoice();
    voice.column = start.column;
    voice.source = start.source;
    voice.position = static_cast<double>(start.startFrame);
    voice.endFrame = static_cast<double>(std::min(start.startFrame + static_cast<int64_t>(start.frameCount), fileFrames));
    voice.startFrame = voice.position;
    voice.fadeInFrames = static_cast<double>(start.fadeInFrames);
    voice.fadeOutFrames = static_cast<double>(start.fadeOutFrames);
    voice.gain = start.gain;
    // The start of a file is where its sound starts, and fading it in would soften the attack
    voice.fade = start.startFrame > 0 ? 0.0 : 1.0;
    voice.muted = start.muted;
    voice.muteLevel = start.muted ? 0.0 : 1.0;
    voice.stopping = false;
    voice.active = true;
}

void AudioClipPlayer::stop(const Column & column)
{
    for (auto && voice : m_voices) {
        if (voice.active && voice.column == column) {
            voice.stopping = true;
        }
    }
}

void AudioClipPlayer::setMuted(const Column & column, bool muted)
{
    for (auto && voice : m_voices) {
        if (voice.active && voice.column == column) {
            voice.muted = muted;
        }
    }
}

void AudioClipPlayer::stopAll()
{
    for (auto && voice : m_voices) {
        voice.stopping = true;
    }
}

void AudioClipPlayer::reset()
{
    for (auto && voice : m_voices) {
        voice.active = false;
    }
}

bool AudioClipPlayer::isActive() const
{
    return std::ranges::any_of(m_voices, [](auto && voice) { return voice.active; });
}

double AudioClipPlayer::fadeLevel(double position, double startFrame, double endFrame, double fadeInFrames, double fadeOutFrames)
{
    const double in = fadeInFrames > 0.0 ? std::clamp((position - startFrame) / fadeInFrames, 0.0, 1.0) : 1.0;
    const double out = fadeOutFrames > 0.0 ? std::clamp((endFrame - position) / fadeOutFrames, 0.0, 1.0) : 1.0;
    return in * out;
}

double AudioClipPlayer::sampleAt(const AudioClipSource & source, double position, size_t channel)
{
    const auto frames = static_cast<int64_t>(source.frameCount());
    const auto index = static_cast<int64_t>(std::floor(position));
    const auto at = [&](int64_t frame) {
        return frame >= 0 && frame < frames ? static_cast<double>(source.samples[static_cast<size_t>(frame) * source.channels + channel]) : 0.0;
    };
    const double t = position - static_cast<double>(index);
    const double y1 = at(index);
    if (t == 0.0) {
        return y1;
    }
    // Hermite
    const double y0 = at(index - 1);
    const double y2 = at(index + 1);
    const double y3 = at(index + 2);
    const double c1 = 0.5 * (y2 - y0);
    const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + y1;
}

void AudioClipPlayer::process(std::span<double> buffer, uint32_t frameCount, uint32_t sampleRate, double leftGain, double rightGain)
{
    if (!sampleRate) {
        return;
    }
    const double fadeStep = 1.0 / std::max(1.0, FadeSeconds * sampleRate);
    for (auto && voice : m_voices) {
        if (!voice.active) {
            continue;
        }
        const double step = static_cast<double>(voice.source->sampleRate) / sampleRate;
        const size_t rightChannel = voice.source->channels > 1 ? 1 : 0;
        const auto fileEnd = static_cast<double>(voice.source->frameCount());
        for (uint32_t frame = 0; frame < frameCount; frame++) {
            // The fade out lies past the clip's end, on whatever the file goes on with
            if (voice.position >= voice.endFrame) {
                voice.stopping = true;
            }
            if (voice.position >= fileEnd || (voice.stopping && voice.fade <= 0.0)) {
                voice.active = false;
                break;
            }
            const double gain = voice.gain * voice.fade * voice.muteLevel * fadeLevel(voice.position, voice.startFrame, voice.endFrame, voice.fadeInFrames, voice.fadeOutFrames);
            buffer[frame * 2] += sampleAt(*voice.source, voice.position, 0) * gain * leftGain;
            buffer[frame * 2 + 1] += sampleAt(*voice.source, voice.position, rightChannel) * gain * rightGain;
            voice.fade = voice.stopping ? std::max(0.0, voice.fade - fadeStep) : std::min(1.0, voice.fade + fadeStep);
            voice.muteLevel = voice.muted ? std::max(0.0, voice.muteLevel - fadeStep) : std::min(1.0, voice.muteLevel + fadeStep);
            voice.position += step;
        }
    }
}

} // namespace noteahead
