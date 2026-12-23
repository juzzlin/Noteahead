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
    if (first >= peaks.size()) {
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
    const ColumnAddress columnAddress { m_editorService->currentPattern(), trackIndex, columnIndex };
    auto clips = m_editorService->audioClips(columnAddress);
    std::erase_if(clips, [clipId](const AudioClip & clip) { return clip.id == clipId; });
    m_editorService->setAudioClips(columnAddress, std::move(clips));
}

void AudioClipService::copyAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    const auto clips = m_editorService->audioClips({ m_editorService->currentPattern(), trackIndex, columnIndex });
    if (const auto it = std::ranges::find(clips, clipId, &AudioClip::id); it != clips.end()) {
        setClipToPaste(*it);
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

} // namespace noteahead
