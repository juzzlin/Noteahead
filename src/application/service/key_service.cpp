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

#include "key_service.hpp"

#include "../../domain/devices/device.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/song.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"
#include "settings_service.hpp"

#include <QTimer>

#include <algorithm>

namespace noteahead {

KeyService::KeyService(EditorServiceS editorService, DeviceServiceS deviceService, SettingsServiceS settingsService, QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
  , m_deviceService { std::move(deviceService) }
  , m_settingsService { std::move(settingsService) }
{
    if (m_editorService) {
        // Everything that changes which notes sound where. A burst of edits asks once.
        const auto editor = m_editorService.get();
        const auto schedule = [this] { scheduleUpdate(); };
        connect(editor, &EditorService::songChanged, this, schedule);
        connect(editor, &EditorService::noteDataAtPositionChanged, this, schedule);
        connect(editor, &EditorService::lineDataChanged, this, schedule);
        connect(editor, &EditorService::songLengthChanged, this, schedule);
        connect(editor, &EditorService::skippedChanged, this, schedule);
        connect(editor, &EditorService::positionMutesChanged, this, schedule);
        connect(editor, &EditorService::patternAtCurrentSongPositionChanged, this, schedule);
        connect(editor, &EditorService::currentLineCountChanged, this, schedule);
        connect(editor, &EditorService::patternCreated, this, schedule);
        connect(editor, &EditorService::patternsDeleted, this, schedule);
        connect(editor, &EditorService::trackAdded, this, schedule);
        connect(editor, &EditorService::trackDeleted, this, schedule);
        connect(editor, &EditorService::columnAdded, this, schedule);
        connect(editor, &EditorService::columnDeleted, this, schedule);
        connect(editor, &EditorService::instrumentChanged, this, schedule);
    }
    if (m_settingsService) {
        connect(m_settingsService.get(), &SettingsService::spellNotesByKeyChanged, this, &KeyService::spellingChanged);
    }
    connect(this, &KeyService::keysChanged, this, &KeyService::spellingChanged);
    if (m_deviceService) {
        // A track that starts playing a drum machine stops counting
        connect(m_deviceService.get(), &DeviceService::dataChanged, this, [this] { scheduleUpdate(); });
    }
}

const KeyChangeList & KeyService::keyChanges() const
{
    return m_keyChanges;
}

std::optional<MusicalKey> KeyService::keyAtPosition(size_t position) const
{
    const auto next = std::ranges::upper_bound(m_keyChanges, position, std::less {}, &KeyChange::position);
    return next == m_keyChanges.begin() ? std::nullopt : std::prev(next)->key;
}

std::optional<MusicalKey> KeyService::keyAtTick(size_t tick) const
{
    if (!m_editorService || !m_editorService->song()) {
        return {};
    }
    // Walked here rather than asked from Song::songPositionByTick(), which knows only the first
    // tick of each line, and only once the song has been rendered for playback
    const auto song = m_editorService->song();
    size_t positionStartTick = 0;
    for (size_t position = 0; position < song->length(); position++) {
        if (song->isSkipped(position)) {
            continue;
        }
        const size_t patternIndex = song->patternAtSongPosition(position);
        const size_t positionTicks = song->hasPattern(patternIndex) ? song->lineCount(patternIndex) * song->ticksPerLine() : 0;
        if (tick < positionStartTick + positionTicks) {
            return keyAtPosition(position);
        }
        positionStartTick += positionTicks;
    }
    return {};
}

std::optional<MusicalKey> KeyService::keyForPattern(size_t pattern, size_t songPosition) const
{
    if (!m_editorService || !m_editorService->song()) {
        return {};
    }
    const auto song = m_editorService->song();
    const auto plays = [&song, pattern](size_t position) { return position < song->length() && !song->isSkipped(position) && song->patternAtSongPosition(position) == pattern; };
    if (plays(songPosition)) {
        return keyAtPosition(songPosition);
    }
    for (size_t position = 0; position < song->length(); position++) {
        if (plays(position)) {
            return keyAtPosition(position);
        }
    }
    return {};
}

std::optional<MusicalKey> KeyService::spellingKeyAtPosition(size_t position) const
{
    return spellsByKey() ? keyAtPosition(position) : std::nullopt;
}

std::optional<MusicalKey> KeyService::spellingKeyForPattern(size_t pattern, size_t songPosition) const
{
    return spellsByKey() ? keyForPattern(pattern, songPosition) : std::nullopt;
}

bool KeyService::spellsByKey() const
{
    return m_settingsService && m_settingsService->spellNotesByKey();
}

void KeyService::update()
{
    m_updateScheduled = false;
    if (!m_editorService || !m_editorService->song()) {
        return;
    }
    auto keyChanges = m_editorService->song()->detectKeys({ .excludedTracks = drumPadTracks() });
    if (keyChanges != m_keyChanges) {
        m_keyChanges = std::move(keyChanges);
        emit keysChanged();
    }
}

void KeyService::scheduleUpdate()
{
    if (m_updateScheduled) {
        return;
    }
    m_updateScheduled = true;
    QTimer::singleShot(0, this, &KeyService::update);
}

std::set<size_t> KeyService::drumPadTracks() const
{
    std::set<size_t> tracks;
    if (!m_deviceService) {
        return tracks;
    }
    const auto song = m_editorService->song();
    for (const size_t trackIndex : song->trackIndices()) {
        if (const auto instrument = song->instrument(trackIndex); instrument) {
            const auto portName = instrument->midiAddress().portName();
            if (m_deviceService->isInternalDevice(portName)) {
                if (const auto device = m_deviceService->device(portName.toStdString()); device && !device->supportsOctave()) {
                    tracks.insert(trackIndex);
                }
            }
        }
    }
    return tracks;
}

} // namespace noteahead
