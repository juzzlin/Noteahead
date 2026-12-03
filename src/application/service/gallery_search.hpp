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


#ifndef GALLERY_SEARCH_HPP
#define GALLERY_SEARCH_HPP

#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace noteahead {

//! The filter of the effect and device galleries: which entries the typed text finds, and why.
//!
//! The text is read the way a search box reads it:
//! - `word`: found in the name, the category or a keyword, as a whole word or a part of one
//! - `foo bar`, `foo+bar`: both found, in any order and anywhere
//! - `-word`: not found anywhere
//! - `"two words"`: found together, in that order, in one name, category or keyword
//! - `a OR b`, `a | b`: either. OR binds tighter than the words around it, as in web searches, so
//!   "tape delay OR echo" is tape, and delay or echo.
//!
//! Case, spaces and punctuation inside a word do not count, so that "la2a" finds "LA-2A" and
//! "sidechain" finds "side chain".
class GallerySearch
{
public:
    struct Entry
    {
        QString name;
        //! As shown, so translated
        QString category;
        //! Search terms the name and category do not say, in English
        QStringList keywords;
    };

    struct Match
    {
        //! The first keyword a term was found only in, shown so that the hit does not look wrong.
        //! Empty when the name and category found every term.
        std::optional<QString> keyword;
    };

    //! What @p filter finds in @p entry, or nothing when it does not match. An empty filter, or one
    //! with nothing to search for in it, finds every entry.
    static std::optional<Match> match(const Entry & entry, const QString & filter);

    //! @p text in lowercase, letters and digits only
    static QString normalized(const QString & text);

    //! One thing to look for, as read from the filter
    struct Term
    {
        //! Normalized. A phrase's words are run together, so it is found the same way as a word,
        //! only always in one place.
        QString text;
        bool excluded = false;

        bool operator==(const Term & other) const = default;
    };

    //! Terms of which one has to match
    using Alternatives = std::vector<Term>;

    //! @p filter read into groups that all have to match. An excluded term is always a group of
    //! its own. Terms that normalize to nothing are dropped.
    static std::vector<Alternatives> parse(const QString & filter);
};

} // namespace noteahead

#endif // GALLERY_SEARCH_HPP
