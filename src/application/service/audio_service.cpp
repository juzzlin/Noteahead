// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "audio_service.hpp"

#include "../../infra/settings.hpp"

#include "../../common/audio_backend.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/waveform_generator.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/utility/stereo_level_meter.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/implementation/jack/audio_player_jack.hpp"
#include "../../infra/audio/implementation/jack/audio_recorder_jack.hpp"
#include "../../infra/audio/implementation/librtaudio/audio_player_rt_audio.hpp"
#include "../../infra/audio/implementation/librtaudio/audio_recorder_rt_audio.hpp"
#include "audio_worker.hpp"
#include "settings_service.hpp"

#include <QFile>
#include <QTimer>
#include <QVariant>
#include <RtAudio.h>
#include <sndfile.h>

namespace noteahead {
static const auto TAG = "AudioService";

AudioService::AudioService(SettingsServiceS settingsService, JackServiceS jackService, AudioEngineS audioEngine, QObject * parent, bool autoInitialize)
  : QObject { parent }
  , m_settingsService { std::move(settingsService) }
  , m_jackService { std::move(jackService) }
  , m_audioEngine { std::move(audioEngine) }
{
    connect(m_settingsService.get(), &SettingsService::playbackOversampleFactorChanged, this, [this]() {
        m_audioEngine->setPlaybackOversampleFactor(static_cast<uint8_t>(m_settingsService->playbackOversampleFactor()));
    });
    if (autoInitialize) {
        reinitialize();
    }
}

void AudioService::reinitialize()
{
    juzzlin::L(TAG).info() << "Reinitializing audio engine...";

    m_audioEngine->setPlaybackOversampleFactor(static_cast<uint8_t>(m_settingsService->playbackOversampleFactor()));
    // Get the allocations out of the way here rather than inside the first audio callback.
    m_audioEngine->prepare(static_cast<uint32_t>(Settings::audioBufferSize()));

    if (m_isRecording) {
        stopRecording(m_currentRecordingStartTick);
    }

    if (m_isPlayingPlayback) {
        stopPlayback();
    }

    if (m_audioWorker) {
        m_audioWorkerThread.quit();
        m_audioWorkerThread.wait();
        m_audioWorker.reset();
    }

    std::unique_ptr<AudioRecorder> audioRecorder;
    std::unique_ptr<AudioPlayer> audioPlayer;

    const auto backend = static_cast<AudioBackend>(m_settingsService->audioBackend());
    if (backend == AudioBackend::Jack) {
        audioRecorder = std::make_unique<AudioRecorderJack>(m_jackService);
        audioPlayer = std::make_unique<AudioPlayerJack>(m_jackService);
    } else {
        RtAudio::Api api = RtAudio::UNSPECIFIED;
        if (backend == AudioBackend::Alsa) {
            api = RtAudio::LINUX_ALSA;
        } else if (backend == AudioBackend::PulseAudio) {
            api = RtAudio::LINUX_PULSE;
        }
        audioRecorder = std::make_unique<AudioRecorderRtAudio>(m_audioEngine, api);
        audioPlayer = std::make_unique<AudioPlayerRtAudio>(m_audioEngine, api);
    }

    m_audioWorker = std::make_unique<AudioWorker>(std::move(audioRecorder), std::move(audioPlayer), m_audioEngine);
    initializeWorker();
    if (m_monitoredInput) {
        applyInputMonitoring();
    }

    emit reinitialized();
}

void AudioService::initializeWorker()
{
    connect(m_audioWorker.get(), &AudioWorker::errorOccurred, this, &AudioService::onErrorOccurred);
    connect(m_audioWorker.get(), &AudioWorker::playbackPositionChanged, this, [this](double pos) {
        if (std::abs(m_playbackPosition - pos) > 0.0001) {
            m_playbackPosition = pos;
            emit playbackPositionChanged();
        }
    });
    connect(m_audioWorker.get(), &AudioWorker::playbackFinished, this, &AudioService::stopPlayback);
    connect(m_audioWorker.get(), &AudioWorker::recordingStarted, this, &AudioService::recordingStarted);
    connect(m_audioWorker.get(), &AudioWorker::recordingProgressed, this, &AudioService::recordingProgressed);
    connect(m_audioWorker.get(), &AudioWorker::recordingStopped, this, [this](std::optional<std::chrono::steady_clock::time_point> captureStart, double latencySeconds) {
        // The file this take wrote, not the song's latest recording: a Sampler pad take never becomes
        // that, and reading it from there handed the sampler the wrong file the moment it did not.
        if (!m_finishedRecordingFileName.isEmpty()) {
            const auto finished = m_finishedRecordingFileName;
            m_finishedRecordingFileName.clear();
            emit recordingFinished(finished);
            emit recordingTimed(finished, captureStart, latencySeconds);
        }
    });

    m_audioWorker->moveToThread(&m_audioWorkerThread);
    m_audioWorkerThread.start(QThread::HighPriority);

    const auto functionName = "initializeRealTimeStream";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Q_ARG(quint32, m_settingsService->audioBufferSize())); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
}

void AudioService::onErrorOccurred(QString message)
{
    if (m_isRecording) {
        m_isRecording = false;
        emit isRecordingChanged();
        m_currentRecordingFileName.clear();
    }
    if (m_isPlayingPlayback) {
        m_isPlayingPlayback = false;
        emit isPlayingPlaybackChanged();
    }
    emit errorOccurred(message);
}

void AudioService::startRecording(QString filePath, quint32 bufferSize, quint64 startTick)
{
    startRecording(filePath, bufferSize, startTick, true, AudioInputChannels::Stereo);
}

void AudioService::startSampleRecording(QString filePath, quint32 bufferSize, AudioInputChannels channels)
{
    // No start tick: a pad take has no place on the song's timeline.
    startRecording(filePath, bufferSize, 0, false, channels);
}

void AudioService::startRecording(QString filePath, quint32 bufferSize, quint64 startTick, bool songTake, AudioInputChannels channels)
{
    // Zero means "whatever is configured". The sampler has no reason to know about buffer sizes,
    // and a zero handed to RtAudio asks it to open a stream of no length.
    if (!bufferSize) {
        bufferSize = static_cast<quint32>(m_settingsService->audioBufferSize());
    }
    m_isRecording = true;
    emit isRecordingChanged();
    m_currentRecordingFileName = filePath;
    m_currentRecordingStartTick = startTick;
    m_currentRecordingIsSongTake = songTake;
    QMetaObject::invokeMethod(m_audioWorker.get(), [worker = m_audioWorker.get(), filePath, bufferSize, channels] { worker->startRecording(filePath, bufferSize, channels); });
}

void AudioService::stopRecording(quint64 stopTick)
{
    const auto functionName = "stopRecording";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
    if (!m_currentRecordingFileName.isEmpty()) {
        // Handed to recordingFinished() below whatever kind of take it was, so whoever asked for the
        // recording gets the file it actually wrote.
        m_finishedRecordingFileName = m_currentRecordingFileName;
        if (m_currentRecordingIsSongTake) {
            m_latestRecordingFileName = m_currentRecordingFileName;
            m_latestRecordingStartTick = m_currentRecordingStartTick;
            m_latestRecordingEndTick = stopTick;
            emit latestRecordingFileNameChanged();
            emit latestRecordingStartTickChanged();
            emit latestRecordingEndTickChanged();
        }
        m_currentRecordingFileName.clear();
    }
    m_isRecording = false;
    emit isRecordingChanged();
}

void AudioService::startPlayback(QString filePath, quint32 bufferSize)
{
    m_isPlayingPlayback = true;
    emit isPlayingPlaybackChanged();
    const auto functionName = "startPlayback";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Q_ARG(QString, filePath), Q_ARG(quint32, bufferSize)); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
}

void AudioService::stopPlayback()
{
    const auto functionName = "stopPlayback";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
    m_isPlayingPlayback = false;
    emit isPlayingPlaybackChanged();
}

void AudioService::setLatestRecordingInfo(QString filePath, quint64 startTick, quint64 endTick)
{
    m_latestRecordingFileName = filePath;
    m_latestRecordingStartTick = startTick;
    m_latestRecordingEndTick = endTick;
    emit latestRecordingFileNameChanged();
    emit latestRecordingStartTickChanged();
    emit latestRecordingEndTickChanged();
}

bool AudioService::isPlayingPlayback() const
{
    return m_isPlayingPlayback;
}

void AudioService::setPlaybackPosition(double position)
{
    const auto functionName = "setPlaybackPosition";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Q_ARG(double, position)); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
    m_playbackPosition = position;
    emit playbackPositionChanged();
}

double AudioService::playbackPosition() const
{
    return m_playbackPosition;
}

void AudioService::startMetronome(int countInBeats, int beatsPerBar, double level)
{
    if (!m_audioEngine) {
        return;
    }
    m_audioEngine->metronome().setBeatsPerBar(beatsPerBar);
    m_audioEngine->metronome().setLevel(level);
    m_audioEngine->metronome().start(countInBeats);
}

void AudioService::stopMetronome()
{
    if (m_audioEngine) {
        m_audioEngine->metronome().stop();
    }
}

bool AudioService::metronomeCountInFinished() const
{
    return m_audioEngine && m_audioEngine->metronome().countInFinished();
}

int AudioService::metronomeCountInBeatsRemaining() const
{
    return m_audioEngine ? m_audioEngine->metronome().countInBeatsRemaining() : 0;
}

double AudioService::beatsToSeconds(int beats) const
{
    const auto bpm = m_audioEngine ? static_cast<double>(m_audioEngine->bpm()) : 0.0;
    return bpm > 0.0 ? static_cast<double>(beats) * 60.0 / bpm : 0.0;
}

QVariantMap AudioService::inputLevels() const
{
    const auto meter = m_audioWorker ? m_audioWorker->inputMeter() : nullptr;
    if (!meter) {
        return {};
    }
    return {
        { "leftPeakDb", meter->leftPeakDb() },
        { "leftRmsDb", meter->leftRmsDb() },
        { "rightPeakDb", meter->rightPeakDb() },
        { "rightRmsDb", meter->rightRmsDb() }
    };
}

void AudioService::setInputMeterActive(bool active)
{
    m_inputMeterActive = active;
    if (const auto meter = m_audioWorker ? m_audioWorker->inputMeter() : nullptr; meter) {
        meter->setActive(active || m_monitoredInput);
    }
}

void AudioService::setInputMonitoring(std::optional<AudioInputChannels> channels)
{
    if (m_monitoredInput != channels) {
        m_monitoredInput = channels;
        applyInputMonitoring();
    }
}

void AudioService::applyInputMonitoring()
{
    if (!m_audioWorker) {
        return;
    }
    setInputMeterActive(m_inputMeterActive);
    const auto bufferSize = static_cast<quint32>(m_settingsService->audioBufferSize());
    QMetaObject::invokeMethod(m_audioWorker.get(), [worker = m_audioWorker.get(), channels = m_monitoredInput, bufferSize] {
        if (channels) {
            worker->startInputMonitoring(bufferSize, *channels);
        } else {
            worker->stopInputMonitoring();
        }
    });
}

QVariantList AudioService::getInputDevices()
{
    const auto functionName = "getInputDevices";
    QVariantList devices;
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Qt::BlockingQueuedConnection, Q_RETURN_ARG(QVariantList, devices)); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
    return devices;
}

void AudioService::setInputDevice(int deviceId)
{
    const auto functionName = "setInputDevice";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Q_ARG(int, deviceId)); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
}

QVariantList AudioService::getOutputDevices()
{
    const auto functionName = "getOutputDevices";
    QVariantList devices;
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Qt::BlockingQueuedConnection, Q_RETURN_ARG(QVariantList, devices)); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
    return devices;
}

void AudioService::setOutputDevice(int deviceId)
{
    const auto functionName = "setOutputDevice";
    if (const bool invoked = QMetaObject::invokeMethod(m_audioWorker.get(), functionName, Q_ARG(int, deviceId)); !invoked) {
        juzzlin::L(TAG).error() << "Invoking a method failed!: " << functionName;
    }
}

QString AudioService::latestRecordingFileName() const
{
    return m_latestRecordingFileName;
}

bool AudioService::isRecording() const
{
    return m_isRecording;
}

QVariantList AudioService::getWaveformData(int numPoints)
{
    return WaveformGenerator::getWaveformData(m_latestRecordingFileName, numPoints);
}

quint64 AudioService::latestRecordingStartTick() const
{
    return m_latestRecordingStartTick;
}

quint64 AudioService::latestRecordingEndTick() const
{
    return m_latestRecordingEndTick;
}

void AudioService::serializeToXml(ProjectWriter & writer) const
{
    if (!m_latestRecordingFileName.isEmpty()) {
        writer.writeStartElement(Constants::NahdXml::xmlKeyAudioRecorder());
        writer.writeAttribute(Constants::NahdXml::xmlKeyLatestRecordingFilePath(), m_latestRecordingFileName);
        writer.writeAttribute(Constants::NahdXml::xmlKeyLatestRecordingStartTick(), QString::number(m_latestRecordingStartTick));
        writer.writeAttribute(Constants::NahdXml::xmlKeyLatestRecordingEndTick(), QString::number(m_latestRecordingEndTick));
        writer.writeEndElement();
    }
}

void AudioService::deserializeFromXml(ProjectReader & reader)
{
    const auto filePath = reader.attribute(Constants::NahdXml::xmlKeyLatestRecordingFilePath()).toString();
    const auto startTick = reader.attribute(Constants::NahdXml::xmlKeyLatestRecordingStartTick()).toULongLong();
    const auto endTick = reader.attribute(Constants::NahdXml::xmlKeyLatestRecordingEndTick()).toULongLong();
    if (QFile::exists(filePath)) {
        setLatestRecordingInfo(filePath, startTick, endTick);
    }
}

AudioService::~AudioService()
{
    juzzlin::L(TAG).info() << "Stopping worker threads";

    m_audioWorkerThread.exit();
    m_audioWorkerThread.wait();
}

} // namespace noteahead
