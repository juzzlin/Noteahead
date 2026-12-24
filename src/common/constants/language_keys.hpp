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

#ifndef LANGUAGE_KEYS_HPP
#define LANGUAGE_KEYS_HPP

#include <QString>
#include <QStringList>

namespace noteahead::Constants {

namespace Language {

//! Qt locale names of the languages shipped with the application, in the order the selector lists
//! them. Must stay in sync with the TS list in src/CMakeLists.txt: a name here without a matching
//! .qm resource leaves the selector offering a language that silently does nothing.
QStringList supportedLanguages();

//! The language's name in that language itself, as language menus conventionally show it. Not
//! translated: a reader looking for their own language recognises it in its own spelling.
QString nativeLanguageName(const QString & language);

//! Resource path prefix the application's own .qm files are embedded under, sans language suffix.
QString translationsResourceBase();

//! Language used by the untranslated source strings, and the fallback when nothing else matches.
QString sourceLanguage();

} // namespace Language

} // namespace noteahead::Constants

#endif // LANGUAGE_KEYS_HPP
