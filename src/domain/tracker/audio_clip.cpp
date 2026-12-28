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

#include "audio_clip.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"

#include <algorithm>
#include <cmath>

#include <QString>
#include <QVariant>

namespace noteahead {

namespace {
namespace Xml = Constants::NahdXml;
} // namespace

double AudioClip::durationSeconds() const
{
    return sampleRate ? static_cast<double>(frameCount) / sampleRate : 0.0;
}

double AudioClip::gain() const
{
    return std::pow(10.0, gainTenths / 200.0);
}

double AudioClip::framesPerLine(double beatsPerMinute, size_t linesPerBeat) const
{
    return beatsPerMinute > 0.0 && linesPerBeat ? sampleRate * 60.0 / (beatsPerMinute * static_cast<double>(linesPerBeat)) : 0.0;
}

void AudioClip::serializeToXml(ProjectWriter & writer) const
{
    writer.writeStartElement(Xml::xmlKeyAudioClip());
    writer.writeAttribute(Xml::xmlKeyId(), QString::number(id));
    writer.writeAttribute(Xml::xmlKeyAudioClipFilePath(), QString::fromStdString(filePath));
    writer.writeAttribute(Xml::xmlKeyName(), QString::fromStdString(name));
    writer.writeAttribute(Xml::xmlKeyLineAttribute(), QString::number(line));
    if (delayTicks) {
        writer.writeAttribute(Xml::xmlKeyDelay(), QString::number(delayTicks));
    }
    writer.writeAttribute(Xml::xmlKeyAudioClipStartFrame(), QString::number(startFrame));
    writer.writeAttribute(Xml::xmlKeyAudioClipFrameCount(), QString::number(frameCount));
    writer.writeAttribute(Xml::xmlKeySampleRate(), QString::number(sampleRate));
    if (gainTenths) {
        writer.writeAttribute(Xml::xmlKeyAudioClipGainTenths(), QString::number(gainTenths));
    }
    if (fadeInFrames) {
        writer.writeAttribute(Xml::xmlKeyAudioClipFadeInFrames(), QString::number(fadeInFrames));
    }
    if (fadeOutFrames) {
        writer.writeAttribute(Xml::xmlKeyAudioClipFadeOutFrames(), QString::number(fadeOutFrames));
    }
    writer.writeEndElement();
}

AudioClip AudioClip::deserializeFromXml(ProjectReader & reader)
{
    AudioClip clip;
    clip.id = reader.attribute(Xml::xmlKeyId()).toString().toULongLong();
    clip.filePath = reader.attribute(Xml::xmlKeyAudioClipFilePath()).toString().toStdString();
    clip.name = reader.attribute(Xml::xmlKeyName()).toString().toStdString();
    clip.line = reader.attribute(Xml::xmlKeyLineAttribute()).toString().toULongLong();
    clip.delayTicks = reader.attribute(Xml::xmlKeyDelay()).toString().toULongLong();
    clip.startFrame = reader.attribute(Xml::xmlKeyAudioClipStartFrame()).toString().toLongLong();
    clip.frameCount = reader.attribute(Xml::xmlKeyAudioClipFrameCount()).toString().toULongLong();
    clip.sampleRate = reader.attribute(Xml::xmlKeySampleRate()).toString().toUInt();
    clip.gainTenths = reader.attribute(Xml::xmlKeyAudioClipGainTenths()).toString().toInt();
    clip.fadeInFrames = reader.attribute(Xml::xmlKeyAudioClipFadeInFrames()).toString().toULongLong();
    clip.fadeOutFrames = reader.attribute(Xml::xmlKeyAudioClipFadeOutFrames()).toString().toULongLong();
    return clip;
}

double AudioClipTiming::secondsPerTick() const
{
    const double ticksPerMinute = beatsPerMinute * static_cast<double>(linesPerBeat * ticksPerLine);
    return ticksPerMinute > 0.0 ? 60.0 / ticksPerMinute : 0.0;
}

size_t AudioClipTiming::startTick(const AudioClip & clip) const
{
    return clip.line * ticksPerLine + clip.delayTicks;
}

AudioClipList placeAudioClip(const AudioClipList & clips, const AudioClip & newClip, const AudioClipTiming & timing, uint64_t nextFreeId)
{
    const double secondsPerTick = timing.secondsPerTick();
    const auto startOf = [&](const AudioClip & clip) {
        return static_cast<double>(timing.startTick(clip)) * secondsPerTick;
    };
    const double newStart = startOf(newClip);
    const double newEnd = newStart + newClip.durationSeconds();

    AudioClipList result;
    for (const auto & clip : clips) {
        const double start = startOf(clip);
        const double end = start + clip.durationSeconds();
        if (secondsPerTick <= 0.0 || end <= newStart || start >= newEnd) {
            result.push_back(clip);
            continue;
        }
        const bool keepsHead = start < newStart;
        if (keepsHead) {
            auto head = clip;
            head.frameCount = std::min(clip.frameCount, static_cast<uint64_t>(std::llround((newStart - start) * clip.sampleRate)));
            head.fadeOutFrames -= std::min(head.fadeOutFrames, clip.frameCount - head.frameCount);
            result.push_back(head);
        }
        if (end > newEnd) {
            // A clip starts on a tick, so the tail does from the first one the new clip leaves free.
            // The epsilon keeps an end that is on a tick from being rounded up to the next.
            const auto tick = static_cast<size_t>(std::ceil(newEnd / secondsPerTick - 1e-6));
            const auto skipped = static_cast<uint64_t>(std::llround((static_cast<double>(tick) * secondsPerTick - start) * clip.sampleRate));
            if (skipped < clip.frameCount) {
                auto tail = clip;
                tail.id = keepsHead ? nextFreeId++ : clip.id;
                tail.line = tick / timing.ticksPerLine;
                tail.delayTicks = tick % timing.ticksPerLine;
                tail.startFrame += static_cast<int64_t>(skipped);
                tail.frameCount -= skipped;
                tail.fadeInFrames -= std::min(tail.fadeInFrames, skipped);
                result.push_back(tail);
            }
        }
    }
    result.push_back(newClip);
    std::ranges::stable_sort(result, {}, startOf);
    return result;
}

} // namespace noteahead
