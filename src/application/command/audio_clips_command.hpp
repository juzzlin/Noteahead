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

#ifndef AUDIO_CLIPS_COMMAND_HPP
#define AUDIO_CLIPS_COMMAND_HPP

#include "../../domain/tracker/audio_clip.hpp"
#include "command.hpp"

#include <functional>

namespace noteahead {

//! Changes the audio clips of one column as an undoable step.
class AudioClipsCommand : public Command
{
public:
    //! Puts the given clips on the column the command is about
    using Setter = std::function<void(const AudioClipList & clips)>;

    AudioClipsCommand(Setter setter, AudioClipList before, AudioClipList after);

    void undo() override;
    void redo() override;

private:
    Setter m_setter;
    AudioClipList m_before;
    AudioClipList m_after;
};

} // namespace noteahead

#endif // AUDIO_CLIPS_COMMAND_HPP
