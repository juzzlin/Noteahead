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

#include "audio_clip_service.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../position.hpp"
#include "editor_service.hpp"

#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <span>

namespace noteahead {

static const auto TAG = "AudioClipService";

AudioClipService::AudioClipService(EditorServiceS editorService, QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
{
    // One file at a time: a project full of clips is not to take every core while it opens
    m_threadPool.setMaxThreadCount(1);

    // The audio that was in the previous project goes with it
    connect(m_editorService.get(), &EditorService::songChanged, this, [this] {
        if (m_clipToPaste && !QFileInfo::exists(QString::fromStdString(m_clipToPaste->filePath))) {
            setClipToPaste({});
        }
        m_drag.reset();
    });
}

AudioClipService::~AudioClipService()
{
    m_cancelled = true;
    m_threadPool.clear();
    m_threadPool.waitForDone();
}

std::optional<AudioClipService::Waveform::Peak> AudioClipService::Waveform::peak(double firstFrame, double lastFrame) const
{
    const auto first = static_cast<size_t>(std::max(0.0, firstFrame) / FramesPerPeak);
    if (lastFrame <= 0.0 || first >= peaks.size()) {
        return std::nullopt;
    }
    const auto end = std::clamp(static_cast<size_t>(std::ceil(std::max(0.0, lastFrame) / FramesPerPeak)), first + 1, peaks.size());
    auto result = peaks[first];
    for (size_t i = first + 1; i < end; i++) {
        result.min = std::min(result.min, peaks[i].min);
        result.max = std::max(result.max, peaks[i].max);
    }
    return result;
}

AudioClipService::WaveformS AudioClipService::readWaveform(const std::string & filePath, const std::atomic_bool & cancelled)
{
    auto waveform = std::make_shared<Waveform>();
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(filePath, AudioFileReader::Mode::Read, info) || info.channels <= 0) {
        juzzlin::L(TAG).error() << "Cannot read audio clip file: " << filePath;
        return waveform;
    }
    const auto channels = static_cast<size_t>(info.channels);
    std::vector<float> buffer(Waveform::FramesPerPeak * channels * 256);
    Waveform::Peak peak;
    uint64_t framesInPeak = 0;
    while (!cancelled) {
        const auto frames = reader.readFloat(buffer);
        if (frames <= 0) {
            break;
        }
        for (size_t frame = 0; frame < static_cast<size_t>(frames); frame++) {
            for (size_t channel = 0; channel < channels; channel++) {
                const float sample = buffer[frame * channels + channel];
                peak.min = std::min(peak.min, sample);
                peak.max = std::max(peak.max, sample);
            }
            if (++framesInPeak == Waveform::FramesPerPeak) {
                waveform->peaks.push_back(peak);
                peak = {};
                framesInPeak = 0;
            }
        }
    }
    if (framesInPeak) {
        waveform->peaks.push_back(peak);
    }
    reader.close();
    return waveform;
}

AudioClipService::WaveformS AudioClipService::waveform(const std::string & filePath)
{
    if (const auto it = m_waveforms.find(filePath); it != m_waveforms.end()) {
        return it->second;
    }
    m_waveforms[filePath] = nullptr;
    m_threadPool.start([this, filePath] {
        const auto waveform = readWaveform(filePath, m_cancelled);
        QMetaObject::invokeMethod(this, [this, filePath, waveform] {
            m_waveforms[filePath] = waveform;
            emit waveformsChanged(); }, Qt::QueuedConnection);
    });
    return nullptr;
}

AudioClipTiming AudioClipService::timing() const
{
    return { static_cast<double>(m_editorService->beatsPerMinute()), m_editorService->linesPerBeat(), m_editorService->ticksPerLine() };
}

bool AudioClipService::addAudioClip(ColumnAddress columnAddress, size_t line, const QString & filePath)
{
    const QFileInfo fileInfo { filePath };
    const auto absolutePath = fileInfo.absoluteFilePath().toStdString();
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(absolutePath, AudioFileReader::Mode::Read, info) || info.frames <= 0 || info.samplerate <= 0) {
        return false;
    }
    reader.close();

    AudioClip clip;
    clip.id = m_editorService->nextFreeAudioClipId();
    clip.filePath = absolutePath;
    clip.name = fileInfo.completeBaseName().toStdString();
    clip.line = line;
    clip.frameCount = static_cast<uint64_t>(info.frames);
    clip.sampleRate = static_cast<uint32_t>(info.samplerate);

    // Read again even if known: the file may have been replaced since
    if (const auto it = m_waveforms.find(absolutePath); it != m_waveforms.end() && it->second) {
        m_waveforms.erase(it);
    }
    m_editorService->setAudioClips(columnAddress, placeAudioClip(m_editorService->audioClips(columnAddress), clip, timing(), clip.id + 1));
    return true;
}

void AudioClipService::importAudioClip(const QUrl & fileUrl)
{
    const auto position = m_editorService->position();
    if (const auto filePath = fileUrl.toLocalFile(); !addAudioClip({ position.pattern, position.track, position.column }, position.line, filePath)) {
        emit errorTextRequested(tr("Cannot read audio file: %1").arg(filePath));
    }
}

void AudioClipService::deleteAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    const auto columnAddress = currentColumnAddress(trackIndex, columnIndex);
    auto clips = m_editorService->audioClips(columnAddress);
    std::erase_if(clips, [clipId](const AudioClip & clip) { return clip.id == clipId; });
    m_editorService->setAudioClips(columnAddress, std::move(clips));
}

void AudioClipService::copyAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    if (const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId); clip) {
        setClipToPaste(clip);
    }
}

void AudioClipService::cutAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    copyAudioClip(trackIndex, columnIndex, clipId);
    deleteAudioClip(trackIndex, columnIndex, clipId);
}

void AudioClipService::pasteAudioClip()
{
    if (!m_clipToPaste) {
        return;
    }
    const auto position = m_editorService->position();
    const ColumnAddress columnAddress { position.pattern, position.track, position.column };
    auto clip = *m_clipToPaste;
    clip.id = m_editorService->nextFreeAudioClipId();
    clip.line = position.line;
    m_editorService->setAudioClips(columnAddress, placeAudioClip(m_editorService->audioClips(columnAddress), clip, timing(), clip.id + 1));
}

bool AudioClipService::hasClipToPaste() const
{
    return m_clipToPaste.has_value();
}

void AudioClipService::setClipToPaste(std::optional<AudioClip> clip)
{
    m_clipToPaste = std::move(clip);
    emit hasClipToPasteChanged();
}

AudioClipService::ColumnAddress AudioClipService::currentColumnAddress(quint64 trackIndex, quint64 columnIndex) const
{
    return { m_editorService->currentPattern(), trackIndex, columnIndex };
}

std::optional<AudioClip> AudioClipService::findAudioClip(ColumnAddress columnAddress, quint64 clipId) const
{
    const auto clips = m_editorService->audioClips(columnAddress);
    const auto it = std::ranges::find(clips, clipId, &AudioClip::id);
    return it != clips.end() ? std::optional { *it } : std::nullopt;
}

size_t AudioClipService::patternTicks(quint64 patternIndex) const
{
    return m_editorService->lineCount(patternIndex) * m_editorService->ticksPerLine();
}

AudioClipList AudioClipService::withAudioClip(ColumnAddress columnAddress, const AudioClip & clip) const
{
    auto clips = m_editorService->audioClips(columnAddress);
    std::erase_if(clips, [&clip](const AudioClip & other) { return other.id == clip.id; });
    return placeAudioClip(clips, clip, timing(), m_editorService->nextFreeAudioClipId());
}

void AudioClipService::moveAudioClipToCursor(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    const auto columnAddress = currentColumnAddress(trackIndex, columnIndex);
    if (auto clip = findAudioClip(columnAddress, clipId); clip) {
        clip->line = m_editorService->position().line;
        m_editorService->setAudioClips(columnAddress, withAudioClip(columnAddress, *clip));
    }
}

void AudioClipService::nudgeAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId, int milliseconds)
{
    const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId);
    if (!clip || !milliseconds) {
        return;
    }
    EditorService::ColumnAudioClips changes;
    auto nextFreeId = m_editorService->nextFreeAudioClipId();
    for (const auto pattern : m_editorService->patternIndices()) {
        for (const auto track : m_editorService->trackIndices()) {
            for (const auto column : m_editorService->columnIndices(track)) {
                const ColumnAddress columnAddress { static_cast<quint64>(pattern), static_cast<quint64>(track), static_cast<quint64>(column) };
                if (const auto clips = m_editorService->audioClips(columnAddress); std::ranges::find(clips, clip->filePath, &AudioClip::filePath) != clips.end()) {
                    auto nudged = nudgedAudioClips(clips, clip->filePath, milliseconds / 1000.0, timing(), patternTicks(std::get<0>(columnAddress)), nextFreeId);
                    for (auto && placed : nudged) {
                        nextFreeId = std::max(nextFreeId, placed.id + 1);
                    }
                    changes.push_back({ columnAddress, std::move(nudged) });
                }
            }
        }
    }
    m_editorService->setAudioClips(changes);
}

std::optional<SoundRange> AudioClipService::findSoundInClip(const AudioClip & clip)
{
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(clip.filePath, AudioFileReader::Mode::Read, info) || info.channels <= 0) {
        return std::nullopt;
    }
    const auto channels = static_cast<int64_t>(info.channels);
    const auto clipStart = std::max<int64_t>(clip.startFrame, 0);
    const auto clipEnd = std::max(clip.startFrame + static_cast<int64_t>(clip.frameCount), clipStart);
    std::vector<float> buffer(static_cast<size_t>(channels) * 32768);
    std::vector<float> samples;
    float peak = 0.0f;
    int64_t position = 0;
    while (true) {
        const auto frames = reader.readFloat(buffer);
        if (frames <= 0) {
            break;
        }
        for (auto && sample : std::span { buffer }.first(static_cast<size_t>(frames * channels))) {
            peak = std::max(peak, std::abs(sample));
        }
        const auto from = std::clamp<int64_t>(clipStart - position, 0, frames) * channels;
        const auto to = std::clamp<int64_t>(clipEnd - position, 0, frames) * channels;
        samples.insert(samples.end(), buffer.begin() + from, buffer.begin() + to);
        position += frames;
    }
    reader.close();

    auto sound = findSound(samples, static_cast<size_t>(channels), peak);
    if (sound) {
        const auto silenceBeforeFile = static_cast<size_t>(clipStart - clip.startFrame);
        sound->firstFrame += silenceBeforeFile;
        sound->endFrame += silenceBeforeFile;
    }
    return sound;
}

void AudioClipService::autoTrimAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    const auto columnAddress = currentColumnAddress(trackIndex, columnIndex);
    if (const auto clip = findAudioClip(columnAddress, clipId); clip) {
        if (const auto sound = findSoundInClip(*clip); sound) {
            m_editorService->setAudioClips(columnAddress, withAudioClip(columnAddress, trimmedAudioClip(*clip, *sound, timing())));
        }
    }
}

void AudioClipService::beginAudioClipDrag(quint64 trackIndex, quint64 columnIndex, quint64 clipId, int part)
{
    m_drag.reset();
    const auto columnAddress = currentColumnAddress(trackIndex, columnIndex);
    const auto clip = findAudioClip(columnAddress, clipId);
    if (!clip) {
        return;
    }
    m_drag = Drag { columnAddress, *clip, static_cast<AudioClipPart>(part), std::nullopt, m_editorService->audioClips(columnAddress) };
    if (m_drag->part == AudioClipPart::End) {
        SndFileReader reader;
        AudioFileReader::Info info;
        if (reader.open(clip->filePath, AudioFileReader::Mode::Read, info)) {
            m_drag->fileFrameCount = static_cast<uint64_t>(info.frames);
            reader.close();
        }
    }
}

void AudioClipService::dragAudioClip(double lines, bool free)
{
    if (!m_drag) {
        return;
    }
    const auto pattern = std::get<0>(m_drag->columnAddress);
    const auto dragged = draggedAudioClip(m_drag->clip, { m_drag->part, lines, free }, timing(), patternTicks(pattern), m_drag->fileFrameCount);
    if (auto clips = withAudioClip(m_drag->columnAddress, dragged); clips != m_drag->shownClips) {
        m_drag->shownClips = std::move(clips);
        emit shownAudioClipsChanged();
    }
}

void AudioClipService::endAudioClipDrag()
{
    if (m_drag) {
        const auto drag = *m_drag;
        m_drag.reset();
        m_editorService->setAudioClips(drag.columnAddress, drag.shownClips);
    }
}

void AudioClipService::cancelAudioClipDrag()
{
    if (m_drag) {
        m_drag.reset();
        emit shownAudioClipsChanged();
    }
}

AudioClipList AudioClipService::shownAudioClips(ColumnAddress columnAddress) const
{
    return m_drag && m_drag->columnAddress == columnAddress ? m_drag->shownClips : m_editorService->audioClips(columnAddress);
}

} // namespace noteahead
