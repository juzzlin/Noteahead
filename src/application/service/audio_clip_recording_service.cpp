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

#include "audio_clip_recording_service.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../../plugins/devices/audio_track/audio_track_device.hpp"
#include "audio_clip_service.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"
#include "settings_service.hpp"

#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>

#include <algorithm>
#include <utility>

namespace noteahead {

static const auto TAG = "AudioClipRecordingService";

namespace {
double secondsBetween(AudioClipRecordingService::TimePoint from, AudioClipRecordingService::TimePoint to)
{
    return std::chrono::duration<double>(to - from).count();
}
} // namespace

AudioClipRecordingService::AudioClipRecordingService(EditorServiceS editorService, DeviceServiceS deviceService, SettingsServiceS settingsService, AudioClipServiceS audioClipService, QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
  , m_deviceService { std::move(deviceService) }
  , m_settingsService { std::move(settingsService) }
  , m_audioClipService { std::move(audioClipService) }
{
    m_tailTimer.setSingleShot(true);
    connect(&m_tailTimer, &QTimer::timeout, this, &AudioClipRecordingService::stopRecording);

    // A column left armed would look like recording when nothing is recorded
    connect(m_settingsService.get(), &SettingsService::recordingEnabledChanged, this, [this] {
        if (!m_settingsService->recordingEnabled()) {
            m_enabledRecording = false;
            disarm();
        }
    });
    connect(m_editorService.get(), &EditorService::songChanged, this, [this] {
        m_takes.clear();
        disarm();
    });
    connect(m_editorService.get(), &EditorService::trackDeleted, this, [this](quint64 trackIndex) {
        if (m_armedColumn && m_armedColumn->first == trackIndex) {
            disarm();
        }
    });
    connect(m_editorService.get(), &EditorService::columnDeleted, this, [this](quint64 trackIndex) {
        if (m_armedColumn && m_armedColumn->first == trackIndex) {
            if (const auto columns = m_editorService->columnIndices(trackIndex); std::ranges::find(columns, m_armedColumn->second) == columns.end()) {
                disarm();
            }
        }
    });
}

AudioClipRecordingService::~AudioClipRecordingService() = default;

int AudioClipRecordingService::armedRevision() const
{
    return m_armedRevision;
}

std::optional<AudioClipRecordingService::ColumnId> AudioClipRecordingService::armedColumn() const
{
    return m_armedColumn;
}

bool AudioClipRecordingService::isArmed(quint64 trackIndex, quint64 columnIndex) const
{
    return m_armedColumn == ColumnId { trackIndex, columnIndex };
}

bool AudioClipRecordingService::hasArmedColumn() const
{
    return m_armedColumn.has_value();
}

AudioInputChannels AudioClipRecordingService::inputChannels() const
{
    return m_settingsService->recordingInputChannels();
}

int AudioClipRecordingService::inputChannelsIndex() const
{
    return static_cast<int>(inputChannels());
}

bool AudioClipRecordingService::isStereo() const
{
    return inputChannels() == AudioInputChannels::Stereo;
}

QString AudioClipRecordingService::armedText() const
{
    if (!m_armedColumn) {
        return {};
    }
    const auto name = columnText(m_armedColumn->first, m_armedColumn->second);
    switch (inputChannels()) {
    case AudioInputChannels::Input1:
        return tr("%1: input 1").arg(name);
    case AudioInputChannels::Input2:
        return tr("%1: input 2").arg(name);
    case AudioInputChannels::Stereo:
        break;
    }
    return tr("%1: inputs 1+2").arg(name);
}

QString AudioClipRecordingService::columnText(quint64 trackIndex, quint64 columnIndex) const
{
    const auto columnName = m_editorService->columnName(trackIndex, columnIndex);
    const auto trackName = m_editorService->trackName(trackIndex);
    return columnName.isEmpty() ? trackName : trackName + " / " + columnName;
}

bool AudioClipRecordingService::playsExternalDevice(quint64 trackIndex) const
{
    const auto portName = m_editorService->instrumentPortName(trackIndex);
    return !portName.isEmpty() && !m_deviceService->isInternalDevice(portName);
}

bool AudioClipRecordingService::arm(quint64 trackIndex, quint64 columnIndex, AudioInputChannels channels)
{
    if (!ensureAudioDevice(trackIndex)) {
        return false;
    }
    m_settingsService->setRecordingInputChannels(channels);
    setArmedColumn(ColumnId { trackIndex, columnIndex });
    if (!m_settingsService->recordingEnabled()) {
        m_enabledRecording = true;
        m_settingsService->setRecordingEnabled(true);
    }
    return true;
}

bool AudioClipRecordingService::armColumn(quint64 trackIndex, quint64 columnIndex, int inputChannelsIndex)
{
    return arm(trackIndex, columnIndex, static_cast<AudioInputChannels>(inputChannelsIndex));
}

bool AudioClipRecordingService::armNewColumn(quint64 trackIndex, int inputChannelsIndex)
{
    if (!ensureAudioDevice(trackIndex)) {
        return false;
    }
    const auto before = m_editorService->columnIndices(trackIndex);
    m_editorService->requestNewColumn(trackIndex);
    const auto after = m_editorService->columnIndices(trackIndex);
    const auto added = std::ranges::find_if(after, [&before](auto columnIndex) { return std::ranges::find(before, columnIndex) == before.end(); });
    if (added == after.end()) {
        return false;
    }
    if (m_editorService->columnName(trackIndex, *added).isEmpty()) {
        m_editorService->setColumnName(trackIndex, *added, tr("Audio"));
    }
    moveTo(trackIndex, *added);
    return armColumn(trackIndex, *added, inputChannelsIndex);
}

bool AudioClipRecordingService::armNewTrack(int inputChannelsIndex)
{
    // Before the track is added, so that a full rack does not leave an empty one behind
    if (!requireFreeSlot()) {
        return false;
    }
    const auto before = m_editorService->trackIndices();
    m_editorService->requestNewTrackToRight();
    const auto after = m_editorService->trackIndices();
    const auto added = std::ranges::find_if(after, [&before](auto trackIndex) { return std::ranges::find(before, trackIndex) == before.end(); });
    if (added == after.end()) {
        return false;
    }
    m_editorService->setTrackName(*added, tr("Audio"));
    moveTo(*added, 0);
    return armColumn(*added, 0, inputChannelsIndex);
}

void AudioClipRecordingService::disarm()
{
    if (m_armedColumn) {
        setArmedColumn({});
        if (std::exchange(m_enabledRecording, false)) {
            m_settingsService->setRecordingEnabled(false);
        }
    }
}

void AudioClipRecordingService::setArmedColumn(std::optional<ColumnId> column)
{
    m_armedColumn = column;
    m_armedRevision++;
    emit armedColumnChanged();
}

void AudioClipRecordingService::moveTo(quint64 trackIndex, quint64 columnIndex)
{
    const auto position = m_editorService->position();
    m_editorService->requestPosition(position.pattern, trackIndex, columnIndex, static_cast<qint64>(position.line), 0);
    m_editorService->ensureFocusedColumnIsVisible();
}

std::optional<size_t> AudioClipRecordingService::requireFreeSlot()
{
    for (size_t slot = 0; slot < Constants::deviceRackSize(); slot++) {
        if (!m_deviceService->device(slot)) {
            return slot;
        }
    }
    emit errorTextRequested(tr("The device rack has no free slot for an Audio Track device."));
    return {};
}

bool AudioClipRecordingService::ensureAudioDevice(quint64 trackIndex)
{
    const auto portName = m_editorService->audioPortName(trackIndex);
    const bool hasOwnDevice = portName != m_editorService->instrumentPortName(trackIndex);
    // The instrument's own port is left alone even if its device is gone, as its notes are. The
    // device of the clips is this service's doing, so it is replaced.
    if (m_deviceService->isInternalDevice(portName) && (!hasOwnDevice || m_deviceService->device(portName.toStdString()))) {
        return true;
    }
    const auto slot = requireFreeSlot();
    if (!slot) {
        return false;
    }
    const auto name = Constants::internalDevicePortPrefix() + " " + QString::number(*slot + 1);
    m_deviceService->addDevice(*slot, std::make_shared<AudioTrackDevice>(name.toStdString()));
    if (playsExternalDevice(trackIndex)) {
        m_editorService->setAudioPortName(trackIndex, name);
    } else {
        m_editorService->setInstrumentPortName(trackIndex, name);
    }
    return true;
}

void AudioClipRecordingService::beginRun(quint64 songPosition, bool isLooping)
{
    // The last take was still recording its tail
    if (m_tailTimer.isActive()) {
        m_tailTimer.stop();
        stopRecording();
    }

    m_run = std::make_shared<Run>();
    m_run->isLooping = isLooping;
    m_run->timing = { static_cast<double>(m_editorService->beatsPerMinute()), m_editorService->linesPerBeat(), m_editorService->ticksPerLine() };
    if (isLooping) {
        const auto pattern = m_editorService->patternAtSongPosition(songPosition);
        m_run->positions.push_back({ pattern, m_editorService->lineCount(pattern) });
    } else {
        m_run->positions = m_editorService->playedPositions(songPosition);
    }
}

void AudioClipRecordingService::setRunTimeline(TimePoint start, quint64 tickCount)
{
    if (m_run) {
        m_run->start = start;
        m_run->tickCount = tickCount;
    }
}

void AudioClipRecordingService::beginTake(const QString & filePath)
{
    if (!m_armedColumn || !m_run || !m_currentTake.isEmpty()) {
        return;
    }
    m_currentTake = filePath;
    m_takes[filePath] = Take { *m_armedColumn, m_run, {} };
    emit startRecordingRequested(filePath, inputChannels());
}

std::optional<AudioClipRecordingService::ColumnId> AudioClipRecordingService::takeColumn() const
{
    if (const auto it = m_takes.find(m_currentTake); it != m_takes.end()) {
        return it->second.column;
    }
    return {};
}

void AudioClipRecordingService::updateTake(const QString & filePath, const WaveformPeakList & newPeaks, std::optional<TimePoint> captureStart, uint32_t sampleRate, double latencySeconds)
{
    const auto it = m_takes.find(filePath);
    if (it == m_takes.end() || filePath != m_currentTake || it->second.hasFailed) {
        return;
    }
    auto & take = it->second;
    take.shownFrameCount += newPeaks.size() * WaveformPeakCollector::FramesPerPeak;
    ColumnAudioClips columnClips;
    if (take.run->start && captureStart && sampleRate) {
        const auto clips = takeClips(take, filePath, take.shownFrameCount, sampleRate, *captureStart, latencySeconds, !take.stop);
        columnClips = placedClips(take.column, clips, take.run->timing);
    }
    m_audioClipService->showRecording(QFileInfo { filePath }.absoluteFilePath().toStdString(), newPeaks, std::move(columnClips));
}

void AudioClipRecordingService::failTake()
{
    if (const auto it = m_takes.find(m_currentTake); it != m_takes.end()) {
        it->second.hasFailed = true;
        m_audioClipService->endRecording();
    }
}

void AudioClipRecordingService::endTake(TimePoint stop, bool isLooping)
{
    if (m_currentTake.isEmpty() || m_tailTimer.isActive()) {
        return;
    }
    if (const auto it = m_takes.find(m_currentTake); it != m_takes.end()) {
        it->second.stop = stop;
        it->second.run->isLooping |= isLooping;
    }
    // Longer than the latency of any usable setup
    constexpr int tailMilliseconds = 400;
    m_tailTimer.start(tailMilliseconds + std::max(0, m_settingsService->recordingLatencyCompensation()));
}

void AudioClipRecordingService::stopRecording()
{
    m_currentTake.clear();
    emit stopRecordingRequested();
}

void AudioClipRecordingService::finishTake(const QString & filePath, std::optional<TimePoint> captureStart, double latencySeconds)
{
    const auto it = m_takes.find(filePath);
    if (it == m_takes.end()) {
        return;
    }
    const auto take = it->second;
    m_takes.erase(it);
    // Whichever way this ends, and only once the clips are in the song
    const auto endShowing = qScopeGuard([this, &filePath] {
        m_audioClipService->endRecording(QFileInfo { filePath }.absoluteFilePath().toStdString());
    });
    if (m_currentTake == filePath) {
        m_currentTake.clear();
        m_tailTimer.stop();
    }

    const auto & run = *take.run;
    if (!run.start || (take.stop && *take.stop <= *run.start)) {
        juzzlin::L(TAG).info() << "Stopped before the song started, removing the recording";
        QFile::remove(filePath);
        return;
    }

    SndFileReader reader;
    AudioFileReader::Info info;
    if (!captureStart || !reader.open(filePath.toStdString(), AudioFileReader::Mode::Read, info) || info.frames <= 0 || info.samplerate <= 0) {
        emit errorTextRequested(tr("Nothing was recorded. Check the audio input device in the settings."));
        return;
    }
    reader.close();
    juzzlin::L(TAG).info() << "The song starts " << secondsBetween(*captureStart, *run.start) << " s into " << filePath.toStdString() << ", and latency adds " << latencySeconds << " s";

    const auto clips = takeClips(take, filePath, static_cast<uint64_t>(info.frames), static_cast<uint32_t>(info.samplerate), *captureStart, latencySeconds, false);
    m_editorService->setAudioClips(placedClips(take.column, clips, run.timing));
}

PatternAudioClipList AudioClipRecordingService::takeClips(const Take & take, const QString & filePath, uint64_t frameCount, uint32_t sampleRate, TimePoint captureStart, double latencySeconds, bool isRunning) const
{
    const auto & run = *take.run;
    AudioTake audioTake;
    const QFileInfo fileInfo { filePath };
    audioTake.filePath = fileInfo.absoluteFilePath().toStdString();
    audioTake.name = fileInfo.completeBaseName().toStdString();
    audioTake.frameCount = frameCount;
    audioTake.sampleRate = sampleRate;
    audioTake.isRunning = isRunning;
    audioTake.positions = run.positions;
    if (run.isLooping) {
        audioTake.loopTicks = run.tickCount;
    }
    audioTake.songStartSeconds = secondsBetween(captureStart, *run.start) + latencySeconds + m_settingsService->recordingLatencyCompensation() / 1000.0;
    // What was heard was delayed already, and playback delays the clip once more
    audioTake.songStartSeconds += static_cast<double>(m_editorService->song()->audioClipDelayTicks(take.column.first, take.column.second)) * run.timing.secondsPerTick();
    if (take.stop) {
        // The player is done with the song a little before its end is heard
        constexpr double lookaheadSeconds = 0.5;
        const double played = secondsBetween(*run.start, *take.stop);
        if (run.isLooping || played + lookaheadSeconds < static_cast<double>(run.tickCount) * run.timing.secondsPerTick()) {
            audioTake.songSeconds = played;
        }
    }
    return splitAudioTake(audioTake, run.timing);
}

AudioClipRecordingService::ColumnAudioClips AudioClipRecordingService::placedClips(const ColumnId & column, const PatternAudioClipList & clips, const AudioClipTiming & timing) const
{
    auto nextId = m_editorService->nextFreeAudioClipId();
    std::map<size_t, AudioClipList> clipsByPattern;
    for (auto && [pattern, clip] : clips) {
        const auto [it, added] = clipsByPattern.try_emplace(pattern);
        if (added) {
            it->second = m_editorService->audioClips({ pattern, column.first, column.second });
        }
        auto newClip = clip;
        newClip.id = nextId++;
        it->second = placeAudioClip(it->second, newClip, timing, nextId);
        for (auto && placed : it->second) {
            nextId = std::max(nextId, placed.id + 1);
        }
    }
    ColumnAudioClips columnClips;
    for (auto && [pattern, patternClips] : clipsByPattern) {
        columnClips.push_back({ { pattern, column.first, column.second }, patternClips });
    }
    return columnClips;
}

} // namespace noteahead
