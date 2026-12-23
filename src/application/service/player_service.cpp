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

#include "player_service.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/tracker/audio_clip.hpp"
#include "../../domain/tracker/event.hpp"
#include "../../domain/tracker/song.hpp"
#include "jack_service.hpp"
#include "midi_service.hpp"
#include "player_worker.hpp"
#include "settings_service.hpp"

#include <QThread>

namespace noteahead {

static const auto TAG = "PlayerService";

PlayerService::PlayerService(
  MidiServiceS midiService,
  MixerServiceS mixerService,
  AutomationServiceS automationService,
  SettingsServiceS settingsService,
  SideChainServiceS sideChainService,
  JackServiceS jackService,
  QObject * parent)
  : QObject { parent }
  , m_midiService { std::move(midiService) }
  , m_automationService { std::move(automationService) }
  , m_settingsService { std::move(settingsService) }
  , m_sideChainService { std::move(sideChainService) }
  , m_jackService { std::move(jackService) }
  , m_playerWorker { std::make_unique<PlayerWorker>(m_midiService, std::move(mixerService), m_jackService) }
{
    initializeWorker();
    connect(m_jackService.get(), &JackService::bpmChanged, this, [this]() {
        if (m_settingsService->jackSyncEnabled() && m_settingsService->jackBpmSyncEnabled()) {
            emit beatsPerMinuteChanged();
        }
    });
    connect(m_settingsService.get(), &SettingsService::jackSyncEnabledChanged, this, &PlayerService::beatsPerMinuteChanged);
    connect(m_settingsService.get(), &SettingsService::jackBpmSyncEnabledChanged, this, &PlayerService::beatsPerMinuteChanged);
}

quint64 PlayerService::tick() const
{
    return m_tick;
}

void PlayerService::setSongPosition(quint64 position)
{
    m_songPosition = position;
    if (m_song) {
        m_tick = m_song->positionToTick(m_songPosition);
    }
}

void PlayerService::setSong(SongS song)
{
    m_song = song;
}

void PlayerService::initializeWorker()
{
    connect(m_playerWorker.get(), &PlayerWorker::tickUpdated, this, [this](quint64 tick) {
        m_tick = tick;
        emit tickUpdated(tick); }, Qt::QueuedConnection);
    connect(m_playerWorker.get(), &PlayerWorker::isPlayingChanged, this, &PlayerService::isPlayingChanged, Qt::QueuedConnection);
    connect(m_playerWorker.get(), &PlayerWorker::songEnded, this, &PlayerService::songEnded, Qt::QueuedConnection);
    connect(m_playerWorker.get(), &PlayerWorker::timelineStarted, this, &PlayerService::timelineStarted, Qt::QueuedConnection);
    connect(m_playerWorker.get(), &PlayerWorker::countInStarted, this, &PlayerService::countInStarted, Qt::DirectConnection);
    connect(m_playerWorker.get(), &PlayerWorker::countInBeatChanged, this, [this](int beat) {
        // A beat can still be on its way here when the count-in is stopped
        if (m_isCountingIn) {
            setCountInBeat(beat);
            setIsCountingIn(beat > 0);
        } }, Qt::QueuedConnection);
    m_playerWorker->moveToThread(&m_playerWorkerThread);
    m_playerWorkerThread.start(QThread::HighestPriority);
}

PlayerService::PortNoteCounts PlayerService::deviceSeek() const
{
    // A device that counts the notes it is given holds a position the song does not carry, so
    // starting from the middle would leave it wherever the last run stopped -- the right notes with
    // the wrong words under them. What comes before the start position is rendered a second time,
    // purely to be counted.
    //
    // Behind the question rather than done always: nothing but a Speech device set to speak a line
    // per note asks for this, and the render is not free.
    if (!m_songPosition || !m_midiService->anyDeviceWantsNoteIndexSeek()) {
        return {};
    }
    return Song::countNoteOnsByPort(m_song->renderToEvents(m_automationService, m_sideChainService, 0, m_songPosition));
}

void PlayerService::initializeWorkerWithSongData()
{
    const PlayerWorker::Timing timing { m_song->beatsPerMinute(), m_song->linesPerBeat(), m_song->ticksPerLine() };
    m_playerWorker->setJackBpmSyncEnabled(m_settingsService->jackSyncEnabled() && m_settingsService->jackBpmSyncEnabled());
    const auto seek = deviceSeek();
    auto events = m_playerWorker->isLooping()
      ? m_song->renderToEvents(m_automationService, m_sideChainService, m_songPosition, m_songPosition + 1)
      : m_song->renderToEvents(m_automationService, m_sideChainService, m_songPosition);
    if (m_recordedColumn) {
        // What the take is about to replace is not to be played along with
        std::erase_if(events, [this](auto && event) {
            const auto clip = event->audioClipData();
            return clip && clip->track == m_recordedColumn->first && clip->column == m_recordedColumn->second;
        });
    }
    m_playerWorker->initialize(events, timing, seek);
}

quint64 PlayerService::songPosition() const
{
    return m_songPosition;
}

void PlayerService::setRecordedColumn(std::optional<std::pair<quint64, quint64>> column)
{
    m_recordedColumn = column;
}

void PlayerService::startWorker()
{
    juzzlin::L(TAG).debug() << "Starting playback";
    m_midiService->stopAllNotes();
    QMetaObject::invokeMethod(m_playerWorker.get(), "play", Qt::QueuedConnection);
}

void PlayerService::stopWorker()
{
    if (m_playerWorker) {
        m_playerWorker->stop();
    }
}

bool PlayerService::play()
{
    if (isPlaying()) {
        return true;
    }

    juzzlin::L(TAG).debug() << "Song for playback requested";

    emit songRequested();

    if (m_song) {
        emit playbackStarting();
        initializeWorkerWithSongData();
        startWorker();
        return true;
    }

    return false;
}

bool PlayerService::playWithCountIn()
{
    if (isPlaying()) {
        return true;
    }

    const int beats = countInBeatsForPlay();
    m_playerWorker->setCountInBeats(beats);
    // Before the worker starts, so that whoever hears of the playback knows it is only counting
    setIsCountingIn(beats > 0);
    if (!play()) {
        m_playerWorker->setCountInBeats(0);
        setIsCountingIn(false);
        return false;
    }
    return true;
}

int PlayerService::countInBeatsForPlay() const
{
    // JACK's transport does not wait for a count-in, so a song following it cannot either
    if (!m_settingsService || !m_settingsService->recordingEnabled() || m_settingsService->jackSyncEnabled()) {
        return 0;
    }
    return m_settingsService->countInBeats();
}

int PlayerService::countInBeat() const
{
    return m_countInBeat;
}

void PlayerService::setCountInBeat(int beat)
{
    if (m_countInBeat != beat) {
        m_countInBeat = beat;
        emit countInBeatChanged();
    }
}

bool PlayerService::isCountingIn() const
{
    return m_isCountingIn;
}

void PlayerService::setIsCountingIn(bool isCountingIn)
{
    if (m_isCountingIn != isCountingIn) {
        m_isCountingIn = isCountingIn;
        emit isCountingInChanged();
    }
}

bool PlayerService::isPlaying() const
{
    return m_playerWorker->isPlaying();
}

void PlayerService::stop()
{
    juzzlin::L(TAG).debug() << "Stop requested";
    stopWorker();
    m_song.reset();
    setCountInBeat(0);
    setIsCountingIn(false);
    emit playbackStopped();
}

void PlayerService::prev()
{
    juzzlin::L(TAG).debug() << "Prev requested";
}

bool PlayerService::isLooping() const
{
    return m_playerWorker->isLooping();
}

void PlayerService::setIsLooping(bool isLooping)
{
    m_playerWorker->setIsLooping(isLooping);
    emit isLoopingChanged();
}

double PlayerService::beatsPerMinute() const
{
    if (m_settingsService->jackSyncEnabled() && m_settingsService->jackBpmSyncEnabled()) {
        return m_jackService->bpm();
    }
    return m_song ? m_song->beatsPerMinute() : 120.0;
}

PlayerService::~PlayerService()
{
    stop();

    juzzlin::L(TAG).debug() << "Stopping playback thread";

    m_playerWorkerThread.exit();
    m_playerWorkerThread.wait();

    juzzlin::L(TAG).debug() << "Deleted";
}

} // namespace noteahead
