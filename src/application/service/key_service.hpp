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

#ifndef KEY_SERVICE_HPP
#define KEY_SERVICE_HPP

#include "../../domain/tracker/musical_key.hpp"

#include <QObject>

#include <memory>
#include <optional>
#include <set>

namespace noteahead {

class DeviceService;
class EditorService;
class SettingsService;

//! The keys the song is in, as Song::detectKeys() finds them, kept up to date as the song is
//! edited. What anything that wants to know the key asks: the Song Overview, and later automations.
//!
//! Not saved with the project: the keys come from the notes, so a saved copy would only go stale.
class KeyService : public QObject
{
    Q_OBJECT

public:
    using EditorServiceS = std::shared_ptr<EditorService>;
    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    KeyService(EditorServiceS editorService, DeviceServiceS deviceService, SettingsServiceS settingsService = nullptr, QObject * parent = nullptr);

    const KeyChangeList & keyChanges() const;

    //! The key at play order position @p position: the last change at or before it. None before
    //! the first, and where the notes fit no key.
    std::optional<MusicalKey> keyAtPosition(size_t position) const;
    //! The key at @p tick of the song as it plays, skipped positions left out.
    std::optional<MusicalKey> keyAtTick(size_t tick) const;

    //! The key to write @p pattern's notes by. A pattern can play at several positions, in different
    //! keys: the one at @p songPosition if it plays there, and otherwise the first that plays it.
    std::optional<MusicalKey> keyForPattern(size_t pattern, size_t songPosition) const;

    //! The keys to write notes by, as sharps or flats: as above while Spell notes by key is on, and
    //! none, meaning sharps, while it is off.
    std::optional<MusicalKey> spellingKeyAtPosition(size_t position) const;
    std::optional<MusicalKey> spellingKeyForPattern(size_t pattern, size_t songPosition) const;

    //! Detects the keys again now rather than on the next turn of the event loop.
    void update();

signals:
    void keysChanged();
    //! The keys changed, or the setting did: whatever writes note names should write them again.
    void spellingChanged();

private:
    void scheduleUpdate();
    bool spellsByKey() const;

    //! Tracks that play a drum machine or a Sampler: devices without an octave, whose notes pick
    //! pads rather than pitches.
    std::set<size_t> drumPadTracks() const;

    EditorServiceS m_editorService;
    DeviceServiceS m_deviceService;
    SettingsServiceS m_settingsService;
    KeyChangeList m_keyChanges;
    bool m_updateScheduled = false;
};

} // namespace noteahead

#endif // KEY_SERVICE_HPP
