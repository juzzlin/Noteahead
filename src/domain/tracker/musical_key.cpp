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

#include "musical_key.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace noteahead {

namespace {

const std::array<std::string, 12> SharpNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const std::array<std::string, 12> FlatNames { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

//! Albrecht & Shanahan (2013), fitted to a corpus of art and popular music. They tell a minor key
//! from its relative major better than the original Krumhansl-Kessler profiles, which matters
//! here, as the two share every note.
constexpr std::array<double, 12> MajorProfile { 0.238, 0.006, 0.111, 0.006, 0.137, 0.094, 0.016, 0.214, 0.009, 0.080, 0.008, 0.081 };
constexpr std::array<double, 12> MinorProfile { 0.220, 0.006, 0.104, 0.123, 0.019, 0.103, 0.012, 0.214, 0.062, 0.022, 0.061, 0.052 };

double correlation(const std::array<double, 12> & a, const std::array<double, 12> & b)
{
    const double meanA = std::accumulate(a.begin(), a.end(), 0.0) / 12.0;
    const double meanB = std::accumulate(b.begin(), b.end(), 0.0) / 12.0;
    double covariance = 0.0;
    double varianceA = 0.0;
    double varianceB = 0.0;
    for (size_t i = 0; i < 12; i++) {
        covariance += (a.at(i) - meanA) * (b.at(i) - meanB);
        varianceA += (a.at(i) - meanA) * (a.at(i) - meanA);
        varianceB += (b.at(i) - meanB) * (b.at(i) - meanB);
    }
    return varianceA > 0.0 && varianceB > 0.0 ? covariance / std::sqrt(varianceA * varianceB) : 0.0;
}

} // namespace

MusicalKey::MusicalKey(uint8_t tonic, Mode mode)
  : m_tonic { static_cast<uint8_t>(tonic % 12) }
  , m_mode { mode }
{
}

uint8_t MusicalKey::tonic() const
{
    return m_tonic;
}

MusicalKey::Mode MusicalKey::mode() const
{
    return m_mode;
}

bool MusicalKey::usesFlats() const
{
    // F, Bb, Eb, Ab, Db major; D, G, C, F, Bb, Eb minor
    constexpr std::array<bool, 12> majorFlats { false, true, false, true, false, true, false, false, true, false, true, false };
    constexpr std::array<bool, 12> minorFlats { true, false, true, true, false, true, false, true, false, false, true, false };
    return m_mode == Mode::Major ? majorFlats.at(m_tonic) : minorFlats.at(m_tonic);
}

std::string MusicalKey::name() const
{
    return (usesFlats() ? FlatNames : SharpNames).at(m_tonic) + (m_mode == Mode::Minor ? "m" : "");
}

std::string MusicalKey::spell(uint8_t midiNote) const
{
    const auto & noteName = (usesFlats() ? FlatNames : SharpNames).at(midiNote % 12);
    // A natural is padded to the width of an accidental, as in "C-3"
    return noteName + (noteName.size() == 1 ? "-" : "") + std::to_string(midiNote / 12);
}

double MusicalKey::fit(const PitchClassHistogram & histogram) const
{
    const auto & profile = m_mode == Mode::Major ? MajorProfile : MinorProfile;
    std::array<double, 12> rotated {};
    for (size_t pitchClass = 0; pitchClass < 12; pitchClass++) {
        rotated.at(pitchClass) = profile.at((pitchClass + 12 - m_tonic) % 12);
    }
    return correlation(histogram, rotated);
}

std::vector<MusicalKey> MusicalKey::all()
{
    std::vector<MusicalKey> keys;
    for (const auto mode : { Mode::Major, Mode::Minor }) {
        for (uint8_t tonic = 0; tonic < 12; tonic++) {
            keys.emplace_back(tonic, mode);
        }
    }
    return keys;
}

} // namespace noteahead
