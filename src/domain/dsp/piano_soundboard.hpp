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

#ifndef PIANO_SOUNDBOARD_HPP
#define PIANO_SOUNDBOARD_HPP

#include <array>
#include <bitset>
#include <cstdint>
#include <vector>

namespace noteahead {

//! What a grand does besides the strings that are struck.
//!
//! The hammer knocks the whole instrument: the soundboard and the rim ring for a fraction of a second
//! at their own low resonances, which is the thump under every note and most of what a treble note
//! has before its strings speak.
//!
//! And every string whose damper is up answers the ones that are sounding: lifting the sustain pedal
//! lifts them all, and the top keys have no dampers at all. Each such string is a comb filter tuned
//! to it, fed with what the soundboard carries.
class PianoSoundboard
{
public:
    static constexpr int LowestNote = 21;
    static constexpr int HighestNote = 108;
    static constexpr int StringCount = HighestNote - LowestNote + 1;

    void setSampleRate(double sampleRate);
    //! Tunes the sympathetic strings to the keys' own tuning: @p stretch is how much of the
    //! recording's stretch to take, @p decayScale scales how long they ring, @p panSpread widens
    //! them across the stereo field, @p release sets how quickly their dampers stop them, and
    //! @p brightness / @p inharmonicity shape the loop filter and dispersion
    void setTuning(double stretch, double decayScale, double panSpread, double release = 0.3, double brightness = 0.5, double inharmonicity = 0.5);

    //! The hammer strikes @p note with @p strength
    void knock(uint8_t note, double strength);

    //! Which strings are free to ring: @p fullOpen holds keys without dampers or held by a finger or
    //! sostenuto; @p pedalLevel lifts the rest (0..1); @p occupied masks keys currently sounded by
    //! active struck strings
    void setOpenStrings(const std::bitset<128> & fullOpen, double pedalLevel = 0.0, const std::bitset<128> & occupied = {});

    //! Adds the soundboard to @p left and @p right. @p strings is what the struck strings put into
    //! it, @p knockLevel and @p resonance how much of each is heard
    void process(double strings, double knockLevel, double resonance, double & left, double & right);

    bool isActive() const;
    void reset();

private:
    static constexpr int BodyModes = 12;

    struct Comb
    {
        std::vector<double> line;
        int write { 0 };
        int intDelay { 1 };
        double apCoeff { 0.0 };
        double apX1 { 0.0 };
        double apY1 { 0.0 };
        double dispCoeff { 0.0 };
        double dispX1 { 0.0 };
        double dispY1 { 0.0 };
        double lpCoeff { 0.5 };
        double lpBlend { 0.1 };
        double coupling { 0.0015 };
        double openGain { 0.0 };
        double closedGain { 0.0 };
        double lowpass { 0.0 };
        double energy { 0.0 };
        double panL { 0.7071067811865475 };
        double panR { 0.7071067811865475 };
    };

    void tune();

    std::array<double, BodyModes> m_bodyA1 {};
    std::array<double, BodyModes> m_bodyA2 {};
    std::array<double, BodyModes> m_bodyY1L {};
    std::array<double, BodyModes> m_bodyY2L {};
    std::array<double, BodyModes> m_bodyY1R {};
    std::array<double, BodyModes> m_bodyY2R {};

    std::array<Comb, StringCount> m_combs {};
    std::bitset<128> m_open;
    std::bitset<128> m_occupied;
    double m_pedalLevel { 0.0 };

    double m_sampleRate { 0.0 };
    double m_stretch { 1.0 };
    double m_decayScale { 1.0 };
    double m_panSpread { 0.6 };
    double m_release { 0.3 };
    double m_brightness { 0.5 };
    double m_inharmonicity { 0.5 };
    double m_bodyEnergy { 0.0 };
    double m_bodyEnergyAlpha { 0.002 };
    double m_energyAlpha { 0.001 };
    bool m_combsActive { false };
};

} // namespace noteahead

#endif // PIANO_SOUNDBOARD_HPP
