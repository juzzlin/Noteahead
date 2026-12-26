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

#ifndef AUDIO_WORKER_HPP
#define AUDIO_WORKER_HPP

#include "../../common/audio_backend.hpp"
#include "../../domain/dsp/waveform_peaks.hpp"
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <RtAudio.h>
#include <chrono>
#include <memory>
#include <optional>

namespace noteahead {

class AudioRecorder;
class StereoLevelMeter;
class AudioPlayer;
class AudioEngine;

class AudioWorker : public QObject
{
    Q_OBJECT

public:
    using AudioEngineS = std::shared_ptr<AudioEngine>;
    AudioWorker(std::unique_ptr<AudioRecorder> audioRecorder, std::unique_ptr<AudioPlayer> audioPlayer, AudioEngineS audioEngine = nullptr, QObject * parent = nullptr);
    ~AudioWorker() override;

    Q_INVOKABLE void initializeRealTimeStream(quint32 bufferSize);

    void startRecording(QString filePath, quint32 bufferSize, AudioInputChannels channels);
    void startInputMonitoring(quint32 bufferSize, AudioInputChannels channels);
    void stopInputMonitoring();
    Q_INVOKABLE void stopRecording();

    //! The recorder's input level tap, or nullptr when there is no recorder.
    //!
    //! Not a slot: it hands back a meter of atomics, which is what a meter is for, and the caller
    //! reads it without waiting on this worker's thread.
    StereoLevelMeter * inputMeter() const;

    Q_INVOKABLE void startPlayback(QString filePath, quint32 bufferSize);
    Q_INVOKABLE void stopPlayback();
    Q_INVOKABLE bool isPlaybackFinished() const;
    Q_INVOKABLE void setPlaybackPosition(double position);
    Q_INVOKABLE double playbackPosition() const;

    Q_INVOKABLE QVariantList getInputDevices() const;
    Q_INVOKABLE void setInputDevice(int deviceId);
    Q_INVOKABLE QVariantList getOutputDevices() const;
    Q_INVOKABLE void setOutputDevice(int deviceId);

signals:
    void errorOccurred(QString message);
    void playbackPositionChanged(double position);
    void playbackFinished();
    //! The recorder's stream is open and frames are arriving.
    //!
    //! Not the same moment as asking for the recording: opening an input stream takes long enough
    //! that anything meant to line up with the audio -- a count-in, above all -- has to start from
    //! here rather than from the request.
    void recordingStarted();

    //! What has been recorded since the last time, with the timing as in recordingStopped().
    void recordingProgressed(QString filePath, WaveformPeakList peaks, std::optional<std::chrono::steady_clock::time_point> captureStart, quint32 sampleRate, double latencySeconds);

    //! The recorder has stopped and its file is closed.
    //!
    //! stopRecording() is queued onto this thread, so anything that wants to read what was
    //! recorded has to wait for this rather than for the call that asked for the stop.
    //! Carries when its first frame was captured, if any arrived, and how much later than it is
    //! played what is played along to the song comes in.
    void recordingStopped(std::optional<std::chrono::steady_clock::time_point> captureStart, double latencySeconds);

private:
    double recordingLatencySeconds() const;

private slots:
    void onStatusTimerTimeout();

private:
    std::unique_ptr<AudioRecorder> m_audioRecorder;
    std::unique_ptr<AudioPlayer> m_audioPlayer;
    AudioEngineS m_audioEngine;
    QTimer * m_statusTimer = nullptr;
    quint32 m_bufferSize = 0;
};

} // namespace noteahead

#endif // AUDIO_WORKER_HPP
