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

#ifndef AUDIO_SERVICE_HPP
#define AUDIO_SERVICE_HPP

#include <chrono>
#include <memory>
#include <optional>

#include "../../common/audio_backend.hpp"
#include "../../domain/dsp/waveform_peaks.hpp"

#include <QObject>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVector>

namespace noteahead {

class AudioEngine;
class AudioWorker;
class JackService;
class ProjectReader;
class ProjectWriter;
class SettingsService;

class AudioService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString latestRecordingFileName READ latestRecordingFileName NOTIFY latestRecordingFileNameChanged)
    Q_PROPERTY(bool isRecording READ isRecording NOTIFY isRecordingChanged)
    Q_PROPERTY(bool isPlayingPlayback READ isPlayingPlayback NOTIFY isPlayingPlaybackChanged)
    Q_PROPERTY(double playbackPosition READ playbackPosition WRITE setPlaybackPosition NOTIFY playbackPositionChanged)
    Q_PROPERTY(quint64 latestRecordingStartTick READ latestRecordingStartTick NOTIFY latestRecordingStartTickChanged)
    Q_PROPERTY(quint64 latestRecordingEndTick READ latestRecordingEndTick NOTIFY latestRecordingEndTickChanged)

public:
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using JackServiceS = std::shared_ptr<JackService>;
    using AudioEngineS = std::shared_ptr<AudioEngine>;
    AudioService(SettingsServiceS settingsService, JackServiceS jackService, AudioEngineS audioEngine, QObject * parent = nullptr, bool autoInitialize = true);
    ~AudioService() override;

public slots:
    virtual void reinitialize();

private slots:
    void onErrorOccurred(QString message);

public:
    Q_INVOKABLE void startRecording(QString filePath, quint32 bufferSize, quint64 startTick);
    //! Records a file that is not a take of the song.
    //!
    //! What the Sampler's pad recording uses. A pad take is a sample, not a recording of the song, so
    //! it has no business becoming the song's latest recording: that is what the wave view under the
    //! editor draws, what its play button plays, what its position is mapped onto the song's ticks
    //! from, and what the project saves a path to. It still arrives back through recordingFinished().
    void startSampleRecording(QString filePath, quint32 bufferSize, AudioInputChannels channels = AudioInputChannels::Stereo);
    Q_INVOKABLE void stopRecording(quint64 stopTick);

    Q_INVOKABLE void startPlayback(QString filePath, quint32 bufferSize);
    Q_INVOKABLE void stopPlayback();
    Q_INVOKABLE void setLatestRecordingInfo(QString filePath, quint64 startTick, quint64 endTick);
    Q_INVOKABLE bool isPlayingPlayback() const;
    Q_INVOKABLE void setPlaybackPosition(double position);
    Q_INVOKABLE double playbackPosition() const;

    //! Starts the click, counting \p countInBeats of it as a pre-count. The tempo is the song's, so
    //! there is nothing to pass: the engine already carries it.
    Q_INVOKABLE void startMetronome(int countInBeats, int beatsPerBar, double level);
    Q_INVOKABLE void stopMetronome();
    //! True once the pre-count has been clicked through. Polled, because it is decided on the audio
    //! thread and nothing can be signalled out of there.
    Q_INVOKABLE bool metronomeCountInFinished() const;
    Q_INVOKABLE int metronomeCountInBeatsRemaining() const;
    //! Seconds \p beats last at the tempo the engine is running at. What a take is trimmed by so
    //! that it starts on the downbeat.
    Q_INVOKABLE double beatsToSeconds(int beats) const;

    //! Level of what is arriving at the record input: leftPeakDb, leftRmsDb, rightPeakDb,
    //! rightRmsDb, all dBFS. Empty when no recorder is open, so a caller can tell "silent" from
    //! "nothing to ask". One call so both channels come from the same moment.
    Q_INVOKABLE QVariantMap inputLevels() const;
    //! Turns the input level tap on. Off, the audio thread does nothing but load one atomic.
    Q_INVOKABLE void setInputMeterActive(bool active);
    //! Keeps the input open and metered while nothing is recorded, or closes it with nothing.
    void setInputMonitoring(std::optional<AudioInputChannels> channels);

    Q_INVOKABLE QVariantList getInputDevices();
    Q_INVOKABLE virtual void setInputDevice(int deviceId);
    Q_INVOKABLE QVariantList getOutputDevices();
    Q_INVOKABLE virtual void setOutputDevice(int deviceId);

    Q_INVOKABLE QString latestRecordingFileName() const;
    Q_INVOKABLE bool isRecording() const;
    Q_INVOKABLE QVariantList getWaveformData(int numPoints);
    Q_INVOKABLE quint64 latestRecordingStartTick() const;
    Q_INVOKABLE quint64 latestRecordingEndTick() const;

    void serializeToXml(ProjectWriter & writer) const;
    void deserializeFromXml(ProjectReader & reader);

signals:
    //! The recorder's stream is open and frames are arriving. See AudioWorker::recordingStarted().
    void recordingStarted();
    //! See AudioWorker::recordingProgressed(). Can still come for a recording that has been stopped.
    void recordingProgressed(QString filePath, WaveformPeakList peaks, std::optional<std::chrono::steady_clock::time_point> captureStart, quint32 sampleRate, double latencySeconds);
    void latestRecordingFileNameChanged();
    void isRecordingChanged();
    void isPlayingPlaybackChanged();
    void playbackPositionChanged();
    void latestRecordingStartTickChanged();
    void latestRecordingEndTickChanged();
    //! A recording has finished and its file is complete. Carries the file that was written.
    //!
    //! Not the same moment as isRecordingChanged(), which is emitted as soon as the stop is asked
    //! for: the worker still has the file open then, so anything that reads it belongs here.
    void recordingFinished(QString filePath);
    //! Emitted with recordingFinished(). See AudioWorker::recordingStopped() for the timing.
    void recordingTimed(QString filePath, std::optional<std::chrono::steady_clock::time_point> captureStart, double latencySeconds);
    void reinitialized();
    void errorOccurred(QString message);

private:
    void initializeWorker();

    std::unique_ptr<AudioWorker> m_audioWorker;
    QThread m_audioWorkerThread;
    QString m_latestRecordingFileName;
    void startRecording(QString filePath, quint32 bufferSize, quint64 startTick, bool songTake, AudioInputChannels channels);
    void applyInputMonitoring();

    QString m_currentRecordingFileName;
    //! Whether the take running now is a take of the song, and so the one the wave view under the
    //! editor is about. False for a Sampler pad recording.
    bool m_currentRecordingIsSongTake = true;
    //! The file the take that just stopped wrote. Kept because the worker reports the stop after the
    //! caller has already finished with the current take, and because recordingFinished() has to carry
    //! the file that was actually recorded rather than whatever is in the song's latest slot.
    QString m_finishedRecordingFileName;
    bool m_isRecording = false;
    bool m_inputMeterActive = false;
    std::optional<AudioInputChannels> m_monitoredInput;
    bool m_isPlayingPlayback = false;
    double m_playbackPosition = 0.0;
    quint64 m_latestRecordingStartTick = 0;
    quint64 m_currentRecordingStartTick = 0;
    quint64 m_latestRecordingEndTick = 0;
    quint64 m_currentRecordingEndTick = 0;

    SettingsServiceS m_settingsService;
    JackServiceS m_jackService;
    AudioEngineS m_audioEngine;
};

} // namespace noteahead

#endif // AUDIO_SERVICE_HPP
