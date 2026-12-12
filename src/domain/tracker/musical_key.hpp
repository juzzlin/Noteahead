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

#ifndef MUSICAL_KEY_HPP
#define MUSICAL_KEY_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! How much of each pitch class sounds, C first. In any unit: only the shape counts.
using PitchClassHistogram = std::array<double, 12>;

//! A major or minor key, e.g. A minor. What the song's notes are detected to be in, and what decides
//! whether a black key is written as a sharp or a flat.
class MusicalKey
{
public:
    enum class Mode
    {
        Major,
        Minor
    };

    //! @p tonic is a pitch class, 0 = C .. 11 = B.
    MusicalKey(uint8_t tonic, Mode mode);

    uint8_t tonic() const;
    Mode mode() const;

    //! Whether the key signature has flats, so that its black keys are written as flats. F# major
    //! and Eb minor are the ones with six either way, and are written the way they usually are.
    bool usesFlats() const;

    //! E.g. "C", "Eb", "Am" or "F#m".
    std::string name() const;

    //! @p midiNote as the editor writes it, with the key's accidentals: "C-3", and "C#3" or "Db3".
    std::string spell(uint8_t midiNote) const;

    //! How well @p histogram fits the key: the correlation with its key profile, -1 to 1. Zero for
    //! a histogram without any notes.
    double fit(const PitchClassHistogram & histogram) const;

    //! All 24 keys: the majors C to B, then the minors C to B.
    static std::vector<MusicalKey> all();

    bool operator==(const MusicalKey & other) const = default;

private:
    uint8_t m_tonic = 0;
    Mode m_mode = Mode::Major;
};

//! Where the song changes key: at the start of a play order position.
struct KeyChange
{
    size_t position = 0;
    //! None when the notes from here on fit no key well enough to name one.
    std::optional<MusicalKey> key;
    //! How well the notes up to the next change fit the key: their mean correlation, 0 to 1.
    double confidence = 0.0;

    bool operator==(const KeyChange & other) const = default;
};

using KeyChangeList = std::vector<KeyChange>;

} // namespace noteahead

#endif // MUSICAL_KEY_HPP
