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

#ifndef SONG_DIFF_HPP
#define SONG_DIFF_HPP

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <functional>

namespace noteahead {

//! Describes what changed between two versions of a project file, in words a commit message can use.
//!
//! Compares the two XML trees element by element, matching elements by what identifies them (a
//! device's uuid, an effect's id, a pattern's or a line's index, a parameter's name) rather than by
//! line, and then groups the differences by what the user edited: notes per pattern and track,
//! tracks, patterns, devices, effects, automations, the mixer. Anything the file holds is covered,
//! including what a later version adds, if only as "Other changes".
class SongDiff
{
    Q_DECLARE_TR_FUNCTIONS(SongDiff)

public:
    //! Gives the display name of a device by its type id, or of an effect by its type string. An
    //! empty answer falls back to the name the file has.
    struct NameResolver
    {
        std::function<QString(const QString & typeId)> deviceName {};
        std::function<QString(const QString & type)> effectName {};
    };

    SongDiff();
    explicit SongDiff(NameResolver nameResolver);

    //! The changes from @p oldXml to @p newXml, the most significant first. Empty when nothing that
    //! matters changed: the application version and the time spent are not changes to the song.
    QStringList changes(const QString & oldXml, const QString & newXml) const;

    //! A commit message for @p changes: the first one as the subject, and all of them as bullets
    //! when there is more than one.
    static QString commitMessage(const QStringList & changes);

private:
    NameResolver m_nameResolver;
};

} // namespace noteahead

#endif // SONG_DIFF_HPP
