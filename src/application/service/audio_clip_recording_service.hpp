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

#ifndef AUDIO_CLIP_RECORDING_SERVICE_HPP
#define AUDIO_CLIP_RECORDING_SERVICE_HPP

#include "../../common/audio_backend.hpp"
#include "../../domain/dsp/waveform_peaks.hpp"
#include "../../domain/tracker/audio_clip.hpp"
#include "../../domain/tracker/audio_take.hpp"

#include <QObject>
#include <QString>
#include <QTimer>

#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace noteahead {

class AudioClipService;
class DeviceService;
class EditorService;
class SettingsService;

//! Records takes onto the column armed for it, and puts what was recorded on the column as clips.
//!
//! Does not record itself: it asks for a recording by signals and is given the finished file.
class AudioClipRecordingService : public QObject
{
    Q_OBJECT

    //! Changes with the armed column, for bindings that call isArmed()
    Q_PROPERTY(int armedRevision READ armedRevision NOTIFY armedColumnChanged)
    Q_PROPERTY(bool hasArmedColumn READ hasArmedColumn NOTIFY armedColumnChanged)
    Q_PROPERTY(bool isStereo READ isStereo NOTIFY armedColumnChanged)
    //! The armed column and its input in words
    Q_PROPERTY(QString armedText READ armedText NOTIFY armedColumnChanged)
    //! The input to record, as the ordinal of AudioInputChannels
    Q_PROPERTY(int inputChannelsIndex READ inputChannelsIndex NOTIFY armedColumnChanged)

public:
    using AudioClipServiceS = std::shared_ptr<AudioClipService>;
    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using EditorServiceS = std::shared_ptr<EditorService>;
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using TimePoint = std::chrono::steady_clock::time_point;
    using ColumnId = std::pair<quint64, quint64>; // Track, column

    AudioClipRecordingService(EditorServiceS editorService, DeviceServiceS deviceService, SettingsServiceS settingsService, AudioClipServiceS audioClipService, QObject * parent = nullptr);
    ~AudioClipRecordingService() override;

    int armedRevision() const;
    std::optional<ColumnId> armedColumn() const;
    Q_INVOKABLE bool isArmed(quint64 trackIndex, quint64 columnIndex) const;
    bool hasArmedColumn() const;
    //! What the armed column records
    AudioInputChannels inputChannels() const;
    int inputChannelsIndex() const;
    bool isStereo() const;
    QString armedText() const;
    //! Arms the column to record the input, see ensureAudioDevice().
    bool arm(quint64 trackIndex, quint64 columnIndex, AudioInputChannels channels);
    Q_INVOKABLE bool armColumn(quint64 trackIndex, quint64 columnIndex, int inputChannelsIndex);
    //! Adds a track with an Audio Track device to the right of the cursor, moves there and arms it.
    //! False, with an error and no new track, if the device rack is full.
    Q_INVOKABLE bool armNewTrack(int inputChannelsIndex);
    //! Adds a column to the track, moves there and arms it, so that the audio can be muted apart
    //! from the notes of the others.
    Q_INVOKABLE bool armNewColumn(quint64 trackIndex, int inputChannelsIndex);
    //! Whether the track plays an external MIDI device, whose notes still sound along with a take of it
    Q_INVOKABLE bool playsExternalDevice(quint64 trackIndex) const;
    //! The names of the track and the column
    Q_INVOKABLE QString columnText(quint64 trackIndex, quint64 columnIndex) const;
    Q_INVOKABLE void disarm();
    //! Gives a track that cannot play audio clips an Audio Track device for them: as its instrument
    //! if it has none, or beside its external MIDI device. False, with an error, if the rack is full.
    bool ensureAudioDevice(quint64 trackIndex);

    //! The song is about to play from the position.
    void beginRun(quint64 songPosition, bool isLooping);
    //! When the first tick is due, and how many ticks there are until the song ends or loops.
    void setRunTimeline(TimePoint start, quint64 tickCount);

    //! Starts recording onto the armed column.
    void beginTake(const QString & filePath);
    //! The column being recorded onto
    std::optional<ColumnId> takeColumn() const;
    //! Shows what the take has recorded so far on its column. @p newPeaks continue the ones before.
    void updateTake(const QString & filePath, const WaveformPeakList & newPeaks, std::optional<TimePoint> captureStart, uint32_t sampleRate, double latencySeconds);
    //! The recording has broken off, and its file will not come.
    void failTake();
    //! The song has stopped. The recording itself goes on for a moment, as what was played last is
    //! still on its way in.
    void endTake(TimePoint stop, bool isLooping);
    //! Puts the finished file on its column. Ignores files that are not takes.
    void finishTake(const QString & filePath, std::optional<TimePoint> captureStart, double latencySeconds);

signals:
    void armedColumnChanged();
    void startRecordingRequested(QString filePath, AudioInputChannels channels);
    void stopRecordingRequested();
    void errorTextRequested(QString text);

private:
    //! One playback of the song, from play to stop
    struct Run
    {
        std::vector<AudioTake::Position> positions;
        AudioClipTiming timing;
        std::optional<TimePoint> start;
        quint64 tickCount { 0 };
        bool isLooping { false };
    };

    struct Take
    {
        ColumnId column;
        std::shared_ptr<Run> run;
        std::optional<TimePoint> stop;
        //! What updateTake() has been told of
        uint64_t shownFrameCount { 0 };
        bool hasFailed { false };
    };

    void setArmedColumn(std::optional<ColumnId> column);
    //! An empty slot of the device rack. Without one, tells the user so.
    std::optional<size_t> requireFreeSlot();
    void moveTo(quint64 trackIndex, quint64 columnIndex);
    void stopRecording();
    //! The clips the take makes of the first @p frameCount frames of its file
    PatternAudioClipList takeClips(const Take & take, const QString & filePath, uint64_t frameCount, uint32_t sampleRate, TimePoint captureStart, double latencySeconds, bool isRunning) const;
    using ColumnAudioClips = std::vector<std::pair<std::tuple<quint64, quint64, quint64>, AudioClipList>>;
    //! The clips on the column in each pattern, in the place of what they overlap
    ColumnAudioClips placedClips(const ColumnId & column, const PatternAudioClipList & clips, const AudioClipTiming & timing) const;

    EditorServiceS m_editorService;
    DeviceServiceS m_deviceService;
    SettingsServiceS m_settingsService;
    AudioClipServiceS m_audioClipService;

    std::optional<ColumnId> m_armedColumn;
    int m_armedRevision { 0 };
    //! Whether arming is what turned recording on, and so disarming turns it off
    bool m_enabledRecording { false };

    std::shared_ptr<Run> m_run;
    //! By file. More than one when a take is started before the last one's file is complete.
    std::map<QString, Take> m_takes;
    //! The take being recorded
    QString m_currentTake;
    QTimer m_tailTimer;
};

} // namespace noteahead

#endif // AUDIO_CLIP_RECORDING_SERVICE_HPP
