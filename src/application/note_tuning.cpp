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

#include "note_tuning.hpp"

#include "note_converter.hpp"

#include <QString>
#include <QVariantMap>

#include <cmath>
#include <cstdint>
#include <limits>

namespace noteahead::NoteTuning {

namespace {
QString formatHz(double hz)
{
    if (hz < 100.0) {
        return QString { "%1 Hz" }.arg(hz, 0, 'f', 1);
    }
    if (hz < 1000.0) {
        return QString { "%1 Hz" }.arg(std::round(hz));
    }
    return QString { "%1 kHz" }.arg(hz / 1000.0, 0, 'f', 2);
}
} // namespace

double midiNoteToHz(int midiNote)
{
    return 440.0 * std::exp2((static_cast<double>(midiNote) - 69.0) / 12.0);
}

std::vector<int> notesInRange(double minHz, double maxHz)
{
    std::vector<int> notes;
    for (int midiNote = 0; midiNote <= 127; midiNote++) {
        if (const double hz = midiNoteToHz(midiNote); hz >= minHz && hz <= maxHz) {
            notes.push_back(midiNote);
        }
    }
    return notes;
}

std::optional<size_t> nearestNoteIndex(double hz, const std::vector<int> & notes, double toleranceCents)
{
    if (!(hz > 0.0)) {
        return std::nullopt;
    }
    std::optional<size_t> bestIndex;
    double bestCents = std::numeric_limits<double>::max();
    for (size_t i = 0; i < notes.size(); i++) {
        if (const double cents = std::abs(1200.0 * std::log2(hz / midiNoteToHz(notes.at(i)))); cents < bestCents) {
            bestCents = cents;
            bestIndex = i;
        }
    }
    return bestCents <= toleranceCents ? bestIndex : std::nullopt;
}

QVariantList noteChoices(const std::vector<int> & notes)
{
    QVariantList choices;
    for (const int midiNote : notes) {
        const auto noteName = QString::fromStdString(NoteConverter::midiToString(static_cast<uint8_t>(midiNote)));
        choices.push_back(QVariantMap {
          { "midiNote", midiNote },
          { "note", noteName },
          { "label", QString { "%1 (%2)" }.arg(noteName, formatHz(midiNoteToHz(midiNote))) },
        });
    }
    return choices;
}

} // namespace noteahead::NoteTuning
