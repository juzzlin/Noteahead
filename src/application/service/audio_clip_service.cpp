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
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <span>

namespace noteahead {

static const auto TAG = "AudioClipService";

namespace {

float peakOf(std::span<const float> samples)
{
    float peak = 0.0f;
    for (auto && sample : samples) {
        peak = std::max(peak, std::abs(sample));
    }
    return peak;
}

void setGain(EditorService::ColumnAudioClips & columns, const std::string & filePath, int gainTenths)
{
    for (auto && [columnAddress, clips] : columns) {
        for (auto && clip : clips) {
            if (clip.filePath == filePath) {
                clip.gainTenths = gainTenths;
            }
        }
    }
}

} // namespace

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
        m_nudge.reset();
        endRecording();
        m_recordedWaveforms.clear();
        m_reportedMissingFiles.clear();
        reportMissingFiles(tr("The project loaded, but the audio of these clips is missing:"));
    });
    connect(m_editorService.get(), &EditorService::projectSaved, this, [this] {
        reportMissingFiles(tr("The project was saved without the audio of these clips, as their files are missing:"));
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
    WaveformPeakCollector peakCollector { channels };
    while (!cancelled) {
        const auto frames = reader.readFloat(buffer);
        if (frames <= 0) {
            break;
        }
        peakCollector.add({ buffer.data(), static_cast<size_t>(frames) * channels });
    }
    waveform->peaks = peakCollector.takeAll();
    reader.close();
    return waveform;
}

AudioClipService::WaveformS AudioClipService::waveform(const std::string & filePath)
{
    if (m_recording && m_recording->filePath == filePath) {
        return m_recording->waveform;
    }
    const auto recorded = m_recordedWaveforms.find(filePath);
    const auto soFar = recorded != m_recordedWaveforms.end() ? recorded->second : nullptr;
    if (const auto it = m_waveforms.find(filePath); it != m_waveforms.end()) {
        return it->second ? it->second : soFar;
    }
    m_waveforms[filePath] = nullptr;
    m_threadPool.start([this, filePath] {
        const auto waveform = readWaveform(filePath, m_cancelled);
        QMetaObject::invokeMethod(this, [this, filePath, waveform] {
            m_waveforms[filePath] = waveform;
            m_recordedWaveforms.erase(filePath);
            emit waveformsChanged(); }, Qt::QueuedConnection);
    });
    return soFar;
}

void AudioClipService::reportMissingFiles(const QString & message)
{
    QStringList missing;
    for (auto && [filePath, clipName] : m_editorService->audioClipFiles()) {
        if (!QFileInfo { filePath }.isFile() && m_reportedMissingFiles.insert(filePath).second) {
            // Audio that should have been in the project has no path that would tell anything
            missing << (QFileInfo { filePath }.isAbsolute() ? filePath : clipName);
        }
    }
    if (!missing.isEmpty()) {
        emit errorTextRequested(message + "\n\n" + missing.join("\n"));
    }
}

AudioClipTiming AudioClipService::timing() const
{
    return { static_cast<double>(m_editorService->beatsPerMinute()), m_editorService->linesPerBeat(), m_editorService->ticksPerLine() };
}

std::optional<AudioClip> AudioClipService::readAudioClip(const QString & filePath)
{
    const QFileInfo fileInfo { filePath };
    AudioClip clip;
    clip.filePath = fileInfo.absoluteFilePath().toStdString();
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(clip.filePath, AudioFileReader::Mode::Read, info) || info.frames <= 0 || info.samplerate <= 0) {
        return {};
    }
    reader.close();
    clip.name = fileInfo.completeBaseName().toStdString();
    clip.frameCount = static_cast<uint64_t>(info.frames);
    clip.sampleRate = static_cast<uint32_t>(info.samplerate);
    return clip;
}

void AudioClipService::forgetWaveform(const std::string & filePath)
{
    if (const auto it = m_waveforms.find(filePath); it != m_waveforms.end() && it->second) {
        m_waveforms.erase(it);
    }
}

bool AudioClipService::addAudioClip(ColumnAddress columnAddress, size_t line, const QString & filePath)
{
    auto clip = readAudioClip(filePath);
    if (!clip) {
        return false;
    }
    clip->id = m_editorService->nextFreeAudioClipId();
    clip->line = line;
    // Read again even if known: the file may have been replaced since
    forgetWaveform(clip->filePath);
    m_editorService->setAudioClips(columnAddress, placeAudioClip(m_editorService->audioClips(columnAddress), *clip, timing(), clip->id + 1));
    return true;
}

void AudioClipService::setTrackPreparer(TrackPreparer trackPreparer)
{
    m_trackPreparer = std::move(trackPreparer);
}

bool AudioClipService::prepareTrack(quint64 trackIndex) const
{
    return !m_trackPreparer || m_trackPreparer(trackIndex);
}

AudioClipService::ColumnAddress AudioClipService::cursorColumnAddress() const
{
    const auto position = m_editorService->position();
    return { position.pattern, position.track, position.column };
}

std::optional<AudioClip> AudioClipService::clipAtCursor(const QUrl & fileUrl)
{
    auto clip = readAudioClip(fileUrl.toLocalFile());
    if (!clip) {
        emit errorTextRequested(tr("Cannot read audio file: %1").arg(fileUrl.toLocalFile()));
        return {};
    }
    clip->id = m_editorService->nextFreeAudioClipId();
    clip->line = m_editorService->position().line;
    return clip;
}

void AudioClipService::importAudioClip(const QUrl & fileUrl)
{
    const auto clip = clipAtCursor(fileUrl);
    if (!clip) {
        return;
    }
    if (const auto plan = isAudioClipCut(*clip, m_editorService->currentLineCount(), timing()) ? continuation(*clip) : std::nullopt; plan) {
        const auto seconds = static_cast<int>(std::lround(clip->durationSeconds()));
        const auto duration = QString { "%1:%2" }.arg(seconds / 60).arg(seconds % 60, 2, 10, QChar { '0' });
        auto text = tr("%1 lasts %2, which is longer than the rest of this pattern.").arg(QFileInfo { fileUrl.toLocalFile() }.fileName(), duration);
        if (plan->addedCount) {
            text += "\n\n" + tr("Continuing it over the next patterns adds %n pattern(s) to the song.", nullptr, plan->addedCount);
        }
        emit importLengthQuestionRequested(fileUrl, text);
        return;
    }
    importAudioClipToPattern(fileUrl);
}

void AudioClipService::importAudioClipToPattern(const QUrl & fileUrl)
{
    const auto columnAddress = cursorColumnAddress();
    if (const auto clip = clipAtCursor(fileUrl); clip && prepareTrack(std::get<1>(columnAddress))) {
        addAudioClip(columnAddress, clip->line, fileUrl.toLocalFile());
    }
}

void AudioClipService::importAudioClipOverPatterns(const QUrl & fileUrl)
{
    const auto columnAddress = cursorColumnAddress();
    if (const auto clip = clipAtCursor(fileUrl); clip && prepareTrack(std::get<1>(columnAddress))) {
        forgetWaveform(clip->filePath);
        placeOverPatterns(columnAddress, *clip);
    }
}

bool AudioClipService::canContinueAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId) const
{
    const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId);
    return clip && isAudioClipCut(*clip, m_editorService->currentLineCount(), timing()) && currentPatternPosition();
}

void AudioClipService::continueAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    const auto columnAddress = currentColumnAddress(trackIndex, columnIndex);
    if (const auto clip = findAudioClip(columnAddress, clipId); clip) {
        placeOverPatterns(columnAddress, *clip);
    }
}

std::optional<quint64> AudioClipService::currentPatternPosition() const
{
    const auto isPlayed = [this](quint64 position) {
        return !m_editorService->isSkipped(position) && m_editorService->patternAtSongPosition(position) == m_editorService->currentPattern();
    };
    const auto songLength = m_editorService->songLength();
    for (quint64 i = 0; i < songLength; i++) {
        if (const auto position = (m_editorService->songPosition() + i) % songLength; isPlayed(position)) {
            return position;
        }
    }
    return {};
}

std::optional<AudioClipService::Continuation> AudioClipService::continuation(const AudioClip & clip) const
{
    const auto start = currentPatternPosition();
    if (!start) {
        return {};
    }

    // Copies are as long as what they are copied from, so what is reached does not depend on them
    std::vector<quint64> songPositions;
    PatternPositionList positions;
    const auto endTick = timing().startTick(clip) + static_cast<size_t>(std::ceil(clip.durationSeconds() / timing().secondsPerTick() - 1e-6));
    size_t tick = 0;
    for (auto position = *start; tick < endTick; position++) {
        if (position >= m_editorService->maxSongLength()) {
            return {};
        }
        if (position < m_editorService->songLength() && m_editorService->isSkipped(position)) {
            continue;
        }
        const auto isInSong = position < m_editorService->songLength();
        const auto pattern = isInSong ? m_editorService->patternAtSongPosition(position) : m_editorService->currentPattern();
        songPositions.push_back(position);
        positions.push_back({ pattern, m_editorService->lineCount(pattern) });
        tick += positions.back().lineCount * timing().ticksPerLine;
    }

    // The first of the repeated ones can stay when the audio reaches all of them
    std::set<quint64> takenPatterns;
    for (quint64 position = 0; position < m_editorService->songLength(); position++) {
        if (std::ranges::find(songPositions, position) == songPositions.end()) {
            takenPatterns.insert(m_editorService->patternAtSongPosition(position));
        }
    }

    Continuation result;
    const auto patternIndices = m_editorService->patternIndices();
    auto nextPattern = std::ranges::max(patternIndices) + 1;
    for (size_t i = 0; i < positions.size(); i++) {
        auto & [pattern, lineCount] = positions.at(i);
        const bool isInSong = songPositions.at(i) < m_editorService->songLength();
        if (isInSong && takenPatterns.insert(pattern).second) {
            continue;
        }
        if (nextPattern > m_editorService->maxPatternIndex()) {
            return {};
        }
        result.newPatterns.push_back({ songPositions.at(i), nextPattern, lineCount, isInSong ? std::optional<quint64> { pattern } : std::nullopt });
        result.addedCount += isInSong ? 0 : 1;
        pattern = nextPattern++;
    }
    result.positions = std::move(positions);
    return result;
}

bool AudioClipService::placeOverPatterns(ColumnAddress columnAddress, const AudioClip & clip)
{
    const auto plan = continuation(clip);
    if (!plan) {
        emit errorTextRequested(tr("The song cannot be made long enough for the audio."));
        return false;
    }

    const auto [currentPattern, track, column] = columnAddress;
    std::map<quint64, quint64> sources;
    for (auto && newPattern : plan->newPatterns) {
        if (newPattern.copyOf) {
            sources[newPattern.pattern] = *newPattern.copyOf;
        }
    }
    auto nextId = std::max(m_editorService->nextFreeAudioClipId(), clip.id + 1);
    ColumnAudioClips columnClips;
    for (auto && [pattern, piece] : spreadAudioClip(clip, plan->positions, timing())) {
        const auto source = sources.find(pattern);
        auto clips = m_editorService->audioClips({ source != sources.end() ? source->second : pattern, track, column });
        std::erase_if(clips, [&clip](auto && other) { return other.id == clip.id; });
        if (source != sources.end()) {
            for (auto && other : clips) {
                other.id = nextId++;
            }
        }
        auto newClip = piece;
        newClip.id = columnClips.empty() && source == sources.end() ? clip.id : nextId++;
        clips = placeAudioClip(clips, newClip, timing(), nextId);
        for (auto && other : clips) {
            nextId = std::max(nextId, other.id + 1);
        }
        columnClips.push_back({ { pattern, track, column }, std::move(clips) });
    }
    m_editorService->setAudioClips(columnClips, plan->newPatterns);
    return true;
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

void AudioClipService::beginAudioClipNudge(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    cancelAudioClipNudge();
    if (const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId); clip) {
        m_nudge = Nudge { clip->filePath, 0, {} };
    }
}

void AudioClipService::showAudioClipNudge(int milliseconds)
{
    if (m_nudge && m_nudge->milliseconds != milliseconds) {
        m_nudge->milliseconds = milliseconds;
        m_nudge->shownColumns = nudgedColumns(m_nudge->filePath, milliseconds);
        emit shownAudioClipsChanged();
    }
}

void AudioClipService::endAudioClipNudge()
{
    if (m_nudge) {
        const auto nudge = *m_nudge;
        m_nudge.reset();
        // From the song as it is now, which may have changed since the nudge was shown
        m_editorService->setAudioClips(nudgedColumns(nudge.filePath, nudge.milliseconds));
        emit shownAudioClipsChanged();
    }
}

void AudioClipService::cancelAudioClipNudge()
{
    if (m_nudge) {
        m_nudge.reset();
        emit shownAudioClipsChanged();
    }
}

AudioClipService::ColumnAudioClips AudioClipService::nudgedColumns(const std::string & filePath, int milliseconds) const
{
    auto columns = columnsWithFile(filePath);
    if (!milliseconds) {
        return columns;
    }
    auto nextFreeId = m_editorService->nextFreeAudioClipId();
    for (auto && [columnAddress, clips] : columns) {
        clips = nudgedAudioClips(clips, filePath, milliseconds / 1000.0, timing(), patternTicks(std::get<0>(columnAddress)), nextFreeId);
        for (auto && placed : clips) {
            nextFreeId = std::max(nextFreeId, placed.id + 1);
        }
    }
    return columns;
}

AudioClipService::ColumnAudioClips AudioClipService::columnsWithFile(const std::string & filePath) const
{
    ColumnAudioClips result;
    for (const auto pattern : m_editorService->patternIndices()) {
        for (const auto track : m_editorService->trackIndices()) {
            for (const auto column : m_editorService->columnIndices(track)) {
                const ColumnAddress columnAddress { static_cast<quint64>(pattern), static_cast<quint64>(track), static_cast<quint64>(column) };
                if (auto clips = m_editorService->audioClips(columnAddress); std::ranges::find(clips, filePath, &AudioClip::filePath) != clips.end()) {
                    result.push_back({ columnAddress, std::move(clips) });
                }
            }
        }
    }
    return result;
}

bool AudioClipService::readAudioFile(const std::string & filePath, const AudioBlockHandler & handler)
{
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(filePath, AudioFileReader::Mode::Read, info) || info.channels <= 0) {
        return false;
    }
    const auto channelCount = static_cast<size_t>(info.channels);
    std::vector<float> buffer(channelCount * 32768);
    int64_t position = 0;
    while (true) {
        const auto frames = reader.readFloat(buffer);
        if (frames <= 0) {
            break;
        }
        handler(std::span { buffer }.first(static_cast<size_t>(frames) * channelCount), channelCount, position);
        position += frames;
    }
    reader.close();
    return true;
}

std::span<const float> AudioClipService::partInClip(const AudioClip & clip, std::span<const float> samples, size_t channelCount, int64_t position)
{
    const auto frames = static_cast<int64_t>(samples.size() / channelCount);
    const auto first = std::clamp<int64_t>(clip.startFrame - position, 0, frames);
    const auto last = std::clamp<int64_t>(clip.startFrame + static_cast<int64_t>(clip.frameCount) - position, first, frames);
    return samples.subspan(static_cast<size_t>(first) * channelCount, static_cast<size_t>(last - first) * channelCount);
}

std::optional<SoundRange> AudioClipService::findSoundInClip(const AudioClip & clip)
{
    std::vector<float> clipSamples;
    size_t channels = 0;
    float peak = 0.0f;
    const bool isRead = readAudioFile(clip.filePath, [&](std::span<const float> samples, size_t channelCount, int64_t position) {
        channels = channelCount;
        peak = std::max(peak, peakOf(samples));
        const auto part = partInClip(clip, samples, channelCount, position);
        clipSamples.insert(clipSamples.end(), part.begin(), part.end());
    });
    if (!isRead) {
        return std::nullopt;
    }
    auto sound = findSound(clipSamples, channels, peak);
    if (sound) {
        const auto silenceBeforeFile = static_cast<size_t>(std::max<int64_t>(-clip.startFrame, 0));
        sound->firstFrame += silenceBeforeFile;
        sound->endFrame += silenceBeforeFile;
    }
    return sound;
}

void AudioClipService::normalizeAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId)
{
    const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId);
    if (!clip) {
        return;
    }
    auto changes = columnsWithFile(clip->filePath);
    float peak = 0.0f;
    readAudioFile(clip->filePath, [&](std::span<const float> samples, size_t channelCount, int64_t position) {
        for (auto && [columnAddress, clips] : changes) {
            for (auto && other : clips) {
                if (other.filePath == clip->filePath) {
                    peak = std::max(peak, peakOf(partInClip(other, samples, channelCount, position)));
                }
            }
        }
    });
    if (const auto gainTenths = normalizingGainTenths(peak); gainTenths) {
        setGain(changes, clip->filePath, *gainTenths);
        m_editorService->setAudioClips(changes);
    }
}

QVariantMap AudioClipService::audioClipLevels(quint64 trackIndex, quint64 columnIndex, quint64 clipId) const
{
    const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId);
    if (!clip || !clip->sampleRate) {
        return {};
    }
    const auto milliseconds = [&clip](uint64_t frames) { return static_cast<int>(std::lround(static_cast<double>(frames) * 1000.0 / clip->sampleRate)); };
    int64_t clipCount = 0;
    bool hasOneGain = true;
    for (auto && [columnAddress, clips] : columnsWithFile(clip->filePath)) {
        clipCount += std::ranges::count(clips, clip->filePath, &AudioClip::filePath);
        hasOneGain = hasOneGain && std::ranges::all_of(clips, [&clip](auto && other) { return other.filePath != clip->filePath || other.gainTenths == clip->gainTenths; });
    }
    return { { "gainTenths", clip->gainTenths }, { "fadeInMs", milliseconds(clip->fadeInFrames) }, { "fadeOutMs", milliseconds(clip->fadeOutFrames) }, { "durationMs", milliseconds(clip->frameCount) }, { "hasOtherClips", clipCount > 1 }, { "hasOneGain", hasOneGain } };
}

void AudioClipService::setAudioClipLevels(quint64 trackIndex, quint64 columnIndex, quint64 clipId, int gainTenths, bool allClips, int fadeInMs, int fadeOutMs)
{
    const auto clip = findAudioClip(currentColumnAddress(trackIndex, columnIndex), clipId);
    if (!clip) {
        return;
    }
    const auto frames = [&clip](int milliseconds) { return static_cast<uint64_t>(std::llround(std::max(milliseconds, 0) * static_cast<double>(clip->sampleRate) / 1000.0)); };
    const auto gain = std::clamp(gainTenths, MinAudioClipGainTenths, MaxAudioClipGainTenths);
    auto changes = columnsWithFile(clip->filePath);
    if (allClips) {
        setGain(changes, clip->filePath, gain);
    }
    for (auto && [columnAddress, clips] : changes) {
        if (const auto it = std::ranges::find(clips, clipId, &AudioClip::id); it != clips.end()) {
            it->gainTenths = gain;
            it->fadeInFrames = frames(fadeInMs);
            it->fadeOutFrames = frames(fadeOutMs);
        }
    }
    m_editorService->setAudioClips(changes);
}

int AudioClipService::minGainTenths() const
{
    return MinAudioClipGainTenths;
}

int AudioClipService::maxGainTenths() const
{
    return MaxAudioClipGainTenths;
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
    if (m_recording) {
        if (const auto it = std::ranges::find(m_recording->columns, columnAddress, &ColumnAudioClips::value_type::first); it != m_recording->columns.end()) {
            return it->second;
        }
    }
    if (m_nudge) {
        if (const auto it = std::ranges::find(m_nudge->shownColumns, columnAddress, &ColumnAudioClips::value_type::first); it != m_nudge->shownColumns.end()) {
            return it->second;
        }
    }
    return m_drag && m_drag->columnAddress == columnAddress ? m_drag->shownClips : m_editorService->audioClips(columnAddress);
}

double AudioClipService::audioMeterLevel(quint64 patternIndex, quint64 trackIndex, quint64 columnIndex, quint64 line, double mixerGain)
{
    constexpr double MeterRangeDb { 60.0 };

    const ColumnAddress columnAddress { patternIndex, trackIndex, columnIndex };
    if (m_recording && std::ranges::find(m_recording->columns, columnAddress, &ColumnAudioClips::value_type::first) != m_recording->columns.end()) {
        return 0.0; // The take is being recorded, not played
    }

    double amplitude = 0.0;
    for (auto && clip : m_editorService->audioClips(columnAddress)) {
        const auto framesPerLine = clip.framesPerLine(static_cast<double>(m_editorService->beatsPerMinute()), m_editorService->linesPerBeat());
        const auto startLine = static_cast<double>(clip.line) + static_cast<double>(clip.delayTicks) / static_cast<double>(m_editorService->ticksPerLine());
        // The part of the clip that is on the line, in frames from the start of the clip
        const auto frameCount = static_cast<double>(clip.frameCount);
        const auto first = std::max(0.0, (static_cast<double>(line) - startLine) * framesPerLine);
        const auto last = std::min(frameCount, (static_cast<double>(line) + 1.0 - startLine) * framesPerLine);
        if (first >= last) {
            continue;
        }
        const auto audio = waveform(clip.filePath);
        const auto startFrame = static_cast<double>(clip.startFrame);
        if (const auto peak = audio ? audio->peak(startFrame + first, startFrame + last) : std::nullopt; peak) {
            const auto fadeIn = clip.fadeInFrames ? std::min(1.0, last / static_cast<double>(clip.fadeInFrames)) : 1.0;
            const auto fadeOut = clip.fadeOutFrames ? std::min(1.0, (frameCount - first) / static_cast<double>(clip.fadeOutFrames)) : 1.0;
            const auto loudest = static_cast<double>(std::max(std::abs(peak->min), std::abs(peak->max)));
            amplitude = std::max(amplitude, loudest * clip.gain() * std::min(fadeIn, fadeOut));
        }
    }
    amplitude *= mixerGain;
    return amplitude > 0.0 ? std::clamp(1.0 + 20.0 * std::log10(amplitude) / MeterRangeDb, 0.0, 1.0) : 0.0;
}

void AudioClipService::showRecording(const std::string & filePath, const WaveformPeakList & newPeaks, ColumnAudioClips columns)
{
    if (!m_recording || m_recording->filePath != filePath) {
        endRecording();
        m_recording = Recording { filePath, {}, std::make_shared<Waveform>() };
    }
    auto & peaks = m_recording->waveform->peaks;
    peaks.insert(peaks.end(), newPeaks.begin(), newPeaks.end());
    m_recording->columns = std::move(columns);
    if (!m_recording->columns.empty()) {
        const auto [pattern, track, column] = m_recording->columns.front().first;
        emit recordingShown(track, column);
    }
}

void AudioClipService::endRecording(const std::string & filePath)
{
    if (m_recording && m_recording->filePath == filePath) {
        endRecording();
    }
}

void AudioClipService::endRecording()
{
    if (m_recording) {
        m_recordedWaveforms[m_recording->filePath] = m_recording->waveform;
        m_recording.reset();
        emit shownAudioClipsChanged();
    }
}

} // namespace noteahead
