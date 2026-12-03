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


#include "gallery_search.hpp"

#include <algorithm>

namespace noteahead {

namespace {

//! One searchable text of an entry: its name, its category or one of its keywords
struct Field
{
    //! As given, for reporting a keyword
    QString text;
    QString normalized;
    bool isKeyword = false;
};

Field makeField(const QString & text, bool isKeyword)
{
    return { text, GallerySearch::normalized(text), isKeyword };
}

//! The first field @p term is found in: the name and category before the keywords
const Field * findTerm(const std::vector<Field> & fields, const GallerySearch::Term & term)
{
    const auto found = std::ranges::find_if(fields, [&term](const Field & field) { return field.normalized.contains(term.text); });
    return found != fields.end() ? &*found : nullptr;
}

//! The words a filter is split into, before they are read as terms
struct Token
{
    QString text;
    bool quoted = false;
    bool isOr = false;
};

std::vector<Token> tokenize(const QString & filter)
{
    std::vector<Token> tokens;
    QString current;
    bool inQuotes = false;
    bool currentQuoted = false;

    const auto flush = [&]() {
        if (!current.isEmpty() || currentQuoted) {
            const bool isOr = !currentQuoted && current == "OR";
            tokens.push_back({ current, currentQuoted, isOr });
        }
        current.clear();
        currentQuoted = false;
    };

    for (auto && character : filter) {
        if (character == '"') {
            if (inQuotes) {
                inQuotes = false;
                flush();
            } else {
                // A quote opens a phrase after its prefix, as in -"two words"
                inQuotes = true;
                currentQuoted = true;
            }
        } else if (inQuotes) {
            current.append(character);
        } else if (character.isSpace() || character == '+') {
            // foo+bar is foo bar, as in a search engine's address
            flush();
        } else if (character == '|') {
            flush();
            tokens.push_back({ {}, false, true });
        } else {
            current.append(character);
        }
    }
    // An unclosed quote takes the rest of the text, which is what is being typed
    flush();
    return tokens;
}

std::optional<GallerySearch::Term> readTerm(const Token & token)
{
    GallerySearch::Term term {};
    auto text = token.text;
    // Only in front: a hyphen inside a word, as in LA-2A, is a part of it. Of a phrase, the minus
    // was collected before its quote opened.
    while (text.startsWith('-')) {
        term.excluded = true;
        text.remove(0, 1);
    }
    term.text = GallerySearch::normalized(text);
    if (term.text.isEmpty()) {
        return {};
    }
    return term;
}

} // namespace

std::vector<GallerySearch::Alternatives> GallerySearch::parse(const QString & filter)
{
    std::vector<Alternatives> groups;
    bool joinNext = false;
    for (auto && token : tokenize(filter)) {
        if (token.isOr) {
            // Only between two terms: a leading or doubled OR joins nothing
            joinNext = !groups.empty() && !groups.back().front().excluded;
            continue;
        }
        const auto term = readTerm(token);
        if (!term) {
            continue;
        }
        if (joinNext && !term->excluded) {
            groups.back().push_back(*term);
        } else {
            groups.push_back({ *term });
        }
        joinNext = false;
    }
    return groups;
}

std::optional<GallerySearch::Match> GallerySearch::match(const Entry & entry, const QString & filter)
{
    std::vector<Field> fields;
    fields.reserve(static_cast<size_t>(entry.keywords.size()) + 2);
    fields.push_back(makeField(entry.name, false));
    fields.push_back(makeField(entry.category, false));
    for (auto && keyword : entry.keywords) {
        fields.push_back(makeField(keyword, true));
    }

    Match result {};
    for (auto && group : parse(filter)) {
        if (group.front().excluded) {
            if (findTerm(fields, group.front())) {
                return {};
            }
            continue;
        }
        // The alternative found without a keyword, if any, so that no keyword is reported for a
        // group the name or category already answers
        const Field * best = nullptr;
        for (auto && term : group) {
            if (const auto field = findTerm(fields, term); field && (!best || (best->isKeyword && !field->isKeyword))) {
                best = field;
            }
        }
        if (!best) {
            return {};
        }
        if (best->isKeyword && !result.keyword) {
            result.keyword = best->text;
        }
    }
    return result;
}

QString GallerySearch::normalized(const QString & text)
{
    QString result;
    result.reserve(text.size());
    for (auto && character : text) {
        if (character.isLetterOrNumber()) {
            result.append(character.toLower());
        }
    }
    return result;
}

} // namespace noteahead
