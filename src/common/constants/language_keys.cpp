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

#include "language_keys.hpp"

#include <map>

namespace noteahead::Constants {

namespace Language {

QStringList supportedLanguages()
{
    return { "fi", "de", "es", "fr", "it", "nl", "pl", "pt_BR", "zh_CN" };
}

QString nativeLanguageName(const QString & language)
{
    static const std::map<QString, QString> nativeNames {
        { "de", QString::fromUtf8("Deutsch") },
        { "en", QString::fromUtf8("English") },
        { "es", QString::fromUtf8("Espa\u00f1ol") },
        { "fi", QString::fromUtf8("Suomi") },
        { "fr", QString::fromUtf8("Fran\u00e7ais") },
        { "it", QString::fromUtf8("Italiano") },
        { "nl", QString::fromUtf8("Nederlands") },
        { "pl", QString::fromUtf8("Polski") },
        { "pt_BR", QString::fromUtf8("Portugu\u00eas (Brasil)") },
        { "zh_CN", QString::fromUtf8("\u7b80\u4f53\u4e2d\u6587") }
    };
    if (const auto it = nativeNames.find(language); it != nativeNames.end()) {
        return it->second;
    }
    return language;
}

QString translationsResourceBase()
{
    return ":/translations/noteahead_";
}

QString sourceLanguage()
{
    return "en";
}

} // namespace Language

} // namespace noteahead::Constants
