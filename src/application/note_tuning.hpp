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

#ifndef NOTE_TUNING_HPP
#define NOTE_TUNING_HPP

#include <QVariantList>

#include <cstddef>
#include <optional>
#include <vector>

//! Tuning a pitch knob to a note. The note only sets the knob: nothing remembers it, so the knob can
//! be moved off it afterwards and a project keeps the knob's own value.
namespace noteahead::NoteTuning {

//! How far off a note a pitch may be and still be shown as that note
constexpr double DefaultToleranceCents { 15.0 };

//! The equal-tempered frequency of a MIDI note, A4 = 440 Hz.
double midiNoteToHz(int midiNote);

//! The MIDI notes whose frequencies lie within [minHz, maxHz], lowest first.
std::vector<int> notesInRange(double minHz, double maxHz);

//! The index in @p notes of the note nearest to @p hz, or nullopt when none is within @p toleranceCents.
std::optional<size_t> nearestNoteIndex(double hz, const std::vector<int> & notes, double toleranceCents = DefaultToleranceCents);

//! The notes for a note selector: maps of midiNote, note ("C-3") and label ("C-3 (65.4 Hz)").
QVariantList noteChoices(const std::vector<int> & notes);

} // namespace noteahead::NoteTuning

#endif // NOTE_TUNING_HPP
