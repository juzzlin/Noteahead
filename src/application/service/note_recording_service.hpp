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

#ifndef NOTE_RECORDING_SERVICE_HPP
#define NOTE_RECORDING_SERVICE_HPP

#include <QObject>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <tuple>

#include "../position.hpp"

namespace noteahead {

class EditorService;
class SettingsService;

//! Routes incoming note-on / note-off events during Edit Mode across track columns, automatically
//! adding columns (up to SettingsService::maxAutoAddColumns()) when simultaneous or overlapping
//! notes arrive while recording.
class NoteRecordingService : public QObject
{
    Q_OBJECT

public:
    NoteRecordingService(std::shared_ptr<EditorService> editorService,
                         std::shared_ptr<SettingsService> settingsService,
                         QObject * parent = nullptr);
    ~NoteRecordingService() override;

    bool recordNoteOn(quint8 key, quint8 octave, quint8 velocity, bool isLive);
    void recordNoteOff(quint8 midiNote, bool isLive);

    void onPositionChanged(const Position & newPosition, const Position & oldPosition, bool isLive);
    void reset();

private:
    struct HeldNote
    {
        quint64 track { 0 };
        quint64 column { 0 };
    };

    quint64 allocateColumn(quint64 track, quint64 anchorColumn, quint8 midiNote, const std::set<quint64> & usedOnLine);

    std::shared_ptr<EditorService> m_editorService;
    std::shared_ptr<SettingsService> m_settingsService;

    std::map<quint8, HeldNote> m_heldNotes;

    bool m_stepChordActive { false };
    Position m_stepAnchorPosition {};
    std::set<quint64> m_stepUsedColumns;

    std::optional<std::tuple<quint64, quint64, quint64>> m_liveLastLine;
    std::set<quint64> m_liveUsedColumnsOnLine;
};

} // namespace noteahead

#endif // NOTE_RECORDING_SERVICE_HPP
