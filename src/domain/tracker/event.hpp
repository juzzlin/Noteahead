// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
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

#ifndef EVENT_HPP
#define EVENT_HPP

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

#include "../midi/midi_cc_data.hpp"
#include "../midi/pitch_bend_data.hpp"
#include "audio_clip.hpp"
#include "note_data.hpp"
#include "parameter_data.hpp"

namespace noteahead {

class Instrument;
class InstrumentSettings;
class NoteData;

//! A MIDI event class - but works at a higher level and drives the actual player.
//! Can have optional data attached or just a valueless event, e.g. EndOfSong.
class Event
{
public:
    enum class Type
    {
        AudioClipData,
        EndOfSong,
        InstrumentSettings,
        MidiCcData,
        MidiClockOut,
        None,
        NoteData,
        ParameterData,
        PitchBendData,
        StartOfSong,
    };

    struct StartOfSong
    {
    };

    struct EndOfSong
    {
    };

    struct MidiClockOut
    {
    };

    struct None
    {
    };

    using InstrumentSettingsS = std::shared_ptr<InstrumentSettings>;
    using Data = std::variant<
      None,
      NoteData,
      MidiCcData,
      PitchBendData,
      ParameterData,
      InstrumentSettingsS,
      StartOfSong,
      EndOfSong,
      MidiClockOut,
      AudioClipEventData>;

    //! Builds a default None event.
    explicit Event(size_t tick);

    //! Builds a MIDI note data event.
    using NoteDataCR = const NoteData &;
    Event(size_t tick, NoteDataCR noteData);

    using MidiCcDataCR = const MidiCcData &;
    //! Builds a MIDI CC data event.
    Event(size_t tick, MidiCcDataCR midiCcData);

    using PitchBendDataCR = const PitchBendData &;
    //! Builds a Pitch Bend data event.
    Event(size_t tick, PitchBendDataCR pitchBendData);

    using ParameterDataCR = const ParameterData &;
    //! Builds a parameter automation event.
    Event(size_t tick, ParameterDataCR parameterData);

    using AudioClipEventDataCR = const AudioClipEventData &;
    //! Builds an audio clip start event.
    Event(size_t tick, AudioClipEventDataCR audioClipData);

    //! Builds an instrument settings event.
    Event(size_t tick, InstrumentSettingsS instrumentSettings);

    size_t tick() const;
    void setTick(size_t tick);

    //! The tick this note-on's note-off falls on, once the render has paired them.
    //!
    //! An annotation the render leaves behind, in the way applyDelay() and applyVelocityJitter()
    //! leave theirs, rather than anything the pattern holds: a note's length in a tracker is the
    //! distance to whatever ends it, and only the rendered list knows where that landed. Nothing
    //! but a device that has to fit something inside the note reads it.
    using TickOpt = std::optional<size_t>;
    TickOpt noteOffTick() const;
    void setNoteOffTick(size_t tick);

    //! Whether this note-off was invented by the render to close a note the song never ends.
    //!
    //! Such a note-off lands past the last line, so pairing a note-on with it would report the note
    //! as lasting all the rest of the song. Nobody wrote that length, and a device that fits
    //! something inside a note -- a spoken line -- is better told nothing than told that.
    bool isAutoNoteOff() const;
    void setAsAutoNoteOff();

    Type type() const;

    template<class Visitor>
    auto visit(Visitor && visitor) const
    {
        return std::visit(std::forward<Visitor>(visitor), m_data);
    }

    //! Applies delay as ticks.
    void applyDelay(std::chrono::milliseconds delay, double msPerTick);

    //! Applies random velocity jitter.
    void applyVelocityJitter(int percentage);

    //! Applies velocity key track scaling.
    void applyVelocityKeyTrack(int percentage, int offset);

    //! Convenience function to transpose note data (if set).
    void transpose(int semitones);

    //! Set as a MIDI clock event.
    void setAsMidiClockOut();

    //! Set as a StartOfSong event.
    void setAsStartOfSong();

    //! Set as an EndOfSong event.
    void setAsEndOfSong();

    using NoteDataOpt = std::optional<NoteData>;
    NoteDataOpt noteData() const;

    using MidiCcDataOpt = std::optional<MidiCcData>;
    MidiCcDataOpt midiCcData() const;

    using PitchBendDataOpt = std::optional<PitchBendData>;
    PitchBendDataOpt pitchBendData() const;

    using ParameterDataOpt = std::optional<ParameterData>;
    ParameterDataOpt parameterData() const;

    using AudioClipEventDataOpt = std::optional<AudioClipEventData>;
    AudioClipEventDataOpt audioClipData() const;

    using InstrumentS = std::shared_ptr<Instrument>;
    InstrumentS instrument() const;
    void setInstrument(InstrumentS instrument);

    InstrumentSettingsS instrumentSettings() const;
    void setInstrumentSettings(InstrumentSettingsS instrumentSettings);

private:
    size_t m_tick;
    TickOpt m_noteOffTick;
    bool m_isAutoNoteOff { false };

    Type m_type;

    Data m_data { None {} };
    InstrumentS m_instrument;
};

} // namespace noteahead

#endif // EVENT_HPP
