// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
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

#ifndef PLAYER_WORKER_HPP
#define PLAYER_WORKER_HPP

#include <QObject>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <vector>

namespace noteahead {

class Event;
class Instrument;
class InstrumentSettings;
class JackService;
class MidiService;
class MixerService;
class NoteData;

class PlayerWorker : public QObject
{
    Q_OBJECT

public:
    using EventS = std::shared_ptr<Event>;
    using EventList = std::vector<EventS>;

    struct Timing
    {
        quint64 beatsPerMinute = 0;

        quint64 linesPerBeat = 0;

        quint64 ticksPerLine = 0;
    };

    using MidiServiceS = std::shared_ptr<MidiService>;
    using MixerServiceS = std::shared_ptr<MixerService>;
    using JackServiceS = std::shared_ptr<JackService>;
    PlayerWorker(MidiServiceS midiService, MixerServiceS mixerService, JackServiceS jackService);

    ~PlayerWorker() override;

    //! \param deviceSeek Where each port's device belongs when this timeline begins, for a device
    //! that counts the notes it is given. Applied when play starts and again on every loop, so a
    //! looping pattern says the same thing every time round rather than drifting through a lyric.
    using PortNoteCounts = std::map<QString, size_t>;
    void initialize(const EventList & events, const Timing & timing, const PortNoteCounts & deviceSeek = {});

    Q_INVOKABLE void play();
    Q_INVOKABLE void stop();
    bool isPlaying() const;

    bool isLooping() const;
    void setIsLooping(bool isLooping);

    void setJackBpmSyncEnabled(bool enabled);

    //! How many beats the next play() counts before the song starts. Used up by it.
    void setCountInBeats(int beats);

signals:
    void isPlayingChanged();
    void songEnded();
    void tickUpdated(quint64 tick);

    //! When the first tick is due, and how many ticks there are until the song ends or loops.
    void timelineStarted(std::chrono::steady_clock::time_point start, quint64 tickCount);
    //! Emitted on the worker's thread, ahead of the first beat.
    void countInStarted(std::chrono::steady_clock::time_point firstBeat, int beats);
    //! The beat that is being counted, down to 1, and 0 as the song starts. Nothing after a stop.
    void countInBeatChanged(int beat);

private:
    quint64 effectiveTick(quint64 tick, quint64 minTick, quint64 maxTick) const;

    void processEvents();
    //! Counts the beats up to where the song starts. False if stopped on the way.
    bool countIn(int beats, std::chrono::steady_clock::time_point firstBeat, std::chrono::steady_clock::duration beatDuration);
    //! False if stopped before @p time
    bool waitUntil(std::chrono::steady_clock::time_point time);

    void setIsPlaying(bool isPlaying);

    //! Whether the notes are stopped by a stop asked for, which resets the controllers, or by the
    //! song running to its end, which leaves them where the song took them.
    enum class Ending
    {
        Stopped,
        SongEnded
    };
    void stop(Ending ending);
    void stopAllNotes(Ending ending);
    //! How long @p event's note lasts, in beats, where the render paired it with a note-off.
    std::optional<double> noteBeatsOf(const Event & event) const;
    //! Puts the counting devices back where this timeline begins.
    void seekDevices();
    void stopTransport();

    MidiServiceS m_midiService;
    MixerServiceS m_mixerService;
    JackServiceS m_jackService;

    Timing m_timing;

    using EventMap = std::map<quint64, EventList>;
    EventMap m_eventMap;
    PortNoteCounts m_deviceSeek;

    using InstrumentS = std::shared_ptr<Instrument>;
    std::set<InstrumentS> m_allInstruments;

    //! How far ahead of its own moment a tick is dispatched, so that an internal device can be given
    //! the frame the note belongs on instead of taking whichever block starts next.
    //!
    //! Zero unless every instrument in the song is an internal device. A song that plays anything
    //! out of a port keeps the timing it always had: the port is written from this thread and is
    //! already accurate to the tick, and running ahead without holding those messages back for the
    //! same span would only put the hardware in front of everything else.
    std::chrono::steady_clock::duration m_scheduleLookahead { std::chrono::steady_clock::duration::zero() };
    //! Whether every instrument in the song is played by an internal device, which is what decides
    //! whether the song runs ahead at all.
    bool m_everythingInternal { false };

    struct ActiveNote
    {
        size_t track;
        size_t column;
        quint8 note;
    };

    std::map<InstrumentS, std::vector<ActiveNote>> m_activeNotes;

    //! The last clip started in each column. A muted one plays on unheard, so that it is there when
    //! the column is unmuted.
    struct ActiveAudioClip
    {
        InstrumentS instrument;
        size_t track;
        size_t column;
        bool muted;
    };

    std::vector<ActiveAudioClip> m_activeAudioClips;

    std::atomic_bool m_isPlaying = false;
    std::atomic_bool m_isLooping = false;
    std::atomic_bool m_jackBpmSyncEnabled = false;
    std::atomic_int m_countInBeats = 0;

    std::condition_variable m_cv;
    std::mutex m_mutex;
    //! Held while a tick's events are read and sent, and taken once by stop() after playback is
    //! flagged off. Once stop() returns nothing more goes out, so whatever clears the state playback
    //! left behind -- automation above all -- cannot be undone by a straggler from the loop, and the
    //! event map can be rebuilt for the next play without the old loop still reading it.
    std::mutex m_eventMutex;
    bool m_mixerChanged = false;
private slots:
    void onMixerChanged();

protected:
    void checkMixerState();
    void handleEvent(const Event & event, std::optional<std::chrono::steady_clock::time_point> when = std::nullopt);
    virtual bool shouldEventPlay(size_t track, size_t column) const;
    //! How far ahead of itself the song is being played. See m_scheduleLookahead.
    std::chrono::steady_clock::duration scheduleLookahead() const;
    //! Settles how far ahead this song runs, from what the backend is actually doing.
    void resolveScheduleLookahead();
};

} // namespace noteahead

#endif // PLAYER_WORKER_HPP
