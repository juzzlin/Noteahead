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

#ifndef PLAYER_SERVICE_HPP
#define PLAYER_SERVICE_HPP

#include <QObject>
#include <QThread>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <utility>

namespace noteahead {

class AutomationService;
class JackService;
class MidiService;
class MixerService;
class PlayerWorker;
class SettingsService;
class SideChainService;
class Song;

class PlayerService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY isPlayingChanged)
    Q_PROPERTY(bool isLooping READ isLooping WRITE setIsLooping NOTIFY isLoopingChanged)
    Q_PROPERTY(double beatsPerMinute READ beatsPerMinute NOTIFY beatsPerMinuteChanged)
    Q_PROPERTY(int countInBeat READ countInBeat NOTIFY countInBeatChanged)

public:
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using MidiServiceS = std::shared_ptr<MidiService>;
    using MixerServiceS = std::shared_ptr<MixerService>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;
    using SideChainServiceS = std::shared_ptr<SideChainService>;
    using JackServiceS = std::shared_ptr<JackService>;
    explicit PlayerService(
      MidiServiceS midiService,
      MixerServiceS mixerService,
      AutomationServiceS automationService,
      SettingsServiceS settingsService,
      SideChainServiceS sideChainService,
      JackServiceS jackService,
      QObject * parent = nullptr);

    ~PlayerService() override;

    virtual Q_INVOKABLE bool play();
    //! Plays like play(), counting in first if the settings ask for it. For a play the user asked
    //! for: a jump in a song that already plays, or a start from outside, must not be held up.
    Q_INVOKABLE bool playWithCountIn();
    virtual Q_INVOKABLE bool isPlaying() const;
    virtual Q_INVOKABLE void stop();
    virtual Q_INVOKABLE void prev();

    Q_INVOKABLE bool isLooping() const;
    Q_INVOKABLE void setIsLooping(bool isLooping);

    Q_INVOKABLE double beatsPerMinute() const;

    //! The beat of the count-in, down to 1. Zero when nothing is being counted.
    int countInBeat() const;

    //! The play order position playback starts from
    quint64 songPosition() const;

    //! The column being recorded onto, whose clips are left out of the next play().
    void setRecordedColumn(std::optional<std::pair<quint64, quint64>> column);
    //! True from the play that counts in until the song starts
    bool isCountingIn() const;

    quint64 tick() const;

    void setSongPosition(quint64 position);

    using SongS = std::shared_ptr<Song>;
    void setSong(SongS song);

signals:
    //! Emitted by stop() on the caller's thread, once the worker can send nothing more. What playback
    //! left behind has to be cleared here rather than on isPlayingChanged(), which arrives queued:
    //! by then a jump to another song position may already be playing again.
    void playbackStopped();
    //! Emitted by play() on the caller's thread before the worker starts. A song that ran to its end
    //! leaves its automation where it took it, so a new run has to start from the set values.
    void playbackStarting();
    void isPlayingChanged();
    void isLoopingChanged();

    //! Emitted on the player's thread, ahead of the first beat of a count-in.
    //! See PlayerWorker::timelineStarted().
    void timelineStarted(std::chrono::steady_clock::time_point start, quint64 tickCount);
    void countInStarted(std::chrono::steady_clock::time_point firstBeat, int beats);
    void countInBeatChanged();
    //! Counting in started, or ended because the song started or was stopped
    void isCountingInChanged();

    void songEnded();

    void songRequested();

    void tickUpdated(quint64 tick);
    void beatsPerMinuteChanged();

private:
    int countInBeatsForPlay() const;
    void setCountInBeat(int beat);
    void setIsCountingIn(bool isCountingIn);

    void initializeWorker();
    void initializeWorkerWithSongData();
    //! Where each port's counting device belongs when playback starts from m_songPosition.
    using PortNoteCounts = std::map<QString, size_t>;
    PortNoteCounts deviceSeek() const;

    void startWorker();
    void stopWorker();

    SongS m_song;

    MidiServiceS m_midiService;
    AutomationServiceS m_automationService;
    SettingsServiceS m_settingsService;
    SideChainServiceS m_sideChainService;
    JackServiceS m_jackService;

    std::unique_ptr<PlayerWorker> m_playerWorker;

    QThread m_playerWorkerThread;

    quint64 m_songPosition = 0;
    std::optional<std::pair<quint64, quint64>> m_recordedColumn; // Track, column
    quint64 m_tick = 0;
    int m_countInBeat = 0;
    bool m_isCountingIn = false;
};

} // namespace noteahead

#endif // PLAYER_SERVICE_HPP
