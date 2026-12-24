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

#ifndef PARAMETER_AUTOMATION_HPP
#define PARAMETER_AUTOMATION_HPP

#include "automation.hpp"
#include "automation_curve.hpp"
#include "interpolator.hpp"
#include "modulation.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace noteahead {

class Parameter;
class ProjectReader;
class ProjectWriter;

//! An automation that drives one of the application's own parameters directly, rather than through
//! a MIDI controller: it names the parameter, so it needs no controller number, and it is not held
//! to the 128 steps of a MIDI data byte.
//!
//! Values are knob positions, 0 to 1, which is how the parameter itself is saved: a project that
//! stores both the same way keeps them in step if a knob's curve is ever changed. Anything showing
//! one to a person converts it through the parameter's ParameterDisplay, so it reads in hertz or
//! milliseconds there. Interpolating positions rather than units is also what makes a sweep move
//! the way the knob does -- evenly in octaves on a cutoff, not crowded into its top.
class ParameterAutomation : public Automation
{
public:
    //! What the automation drives: a parameter of an effect, or of a device.
    struct Target
    {
        enum class Owner
        {
            Effect,
            Device,
            //! A MIDI controller or the pitch bend of an instrument rather than a parameter: what
            //! a modulator moves on external gear, or through an internal device's own MIDI
            //! handling. Only modulators aim at one; a parameter automation never does.
            Midi
        };

        //! What a MIDI target sends.
        enum class MidiMessage
        {
            Cc,
            PitchBend
        };

        //! Where a MIDI target sends: the channel, 0 to 15, and the message. The controller is for a
        //! CC only.
        struct MidiAddress
        {
            uint8_t channel {};
            MidiMessage message { MidiMessage::Cc };
            uint8_t controller {};
        };

        Owner owner = Owner::Effect;
        //! The owner's id: Effect::id() for an effect, Device::uuid() for a device, the port's name
        //! for a MIDI target.
        std::string ownerId;
        //! The parameter's key within its owner. For a MIDI target, its channel and message as
        //! midiCcKey() or midiPitchBendKey() write them.
        std::string parameter;
        //! What the bottom and the top of a modulator's swing send, for a MIDI target, normalized
        //! and so in no protocol's resolution: a CC's value 0 to 1, or the pitch bend -1 to 1 of its
        //! range. Min above Max turns it around.
        double midiMin { 0.0 };
        double midiMax { 1.0 };

        bool operator==(const Target & other) const = default;

        //! Whether @p other is the same parameter or controller, whatever range it is moved over.
        bool isSameDestination(const Target & other) const;
        //! This target with @p previous's range when both send the same kind of MIDI message, so
        //! that picking another controller keeps the range set for the last. Otherwise a MIDI
        //! target gets its message's full range.
        Target withRangeOf(const Target & previous) const;

        //! The full normalized range of @p message: 0 to 1 for a CC, -1 to 1 for pitch bend.
        static std::pair<double, double> fullRange(MidiMessage message);
        //! Whether a MIDI target's range is something other than its message's full range, and so
        //! worth saving.
        bool hasPartialMidiRange() const;
        //! Sets a MIDI target's range from what a project says, the full range where it says
        //! nothing and clamped into it where it says too much.
        void setMidiRange(std::optional<double> min, std::optional<double> max);
        //! A normalized MIDI value of this target as the UI shows it: a CC's in MIDI 1.0's 0 to
        //! 127, which is how gear documents its controllers, or a pitch bend's in percent, -100 to
        //! 100. midiValueFromDisplayed() turns it back.
        int displayedMidiValue(double value) const;
        double midiValueFromDisplayed(int displayed) const;

        //! "effect", "device" or "midi", as the project file and the UI both name an owner.
        //! Anything else reads as an effect, which is what an automation that does not say is
        //! aimed at.
        static QString ownerToString(Owner owner);
        static Owner ownerFromString(const QString & owner);

        //! The parameter key of a MIDI CC target: "2:74" for controller 74 on channel 2.
        static std::string midiCcKey(uint8_t channel, uint8_t controller);
        //! The parameter key of a MIDI pitch bend target: "2:pb" on channel 2.
        static std::string midiPitchBendKey(uint8_t channel);
        //! Where a MIDI target sends, or nothing for any other target, or one whose key does not
        //! parse.
        std::optional<MidiAddress> midiAddress() const;
        //! What a MIDI target sends for a modulator at @p position, 0 to 1, normalized as Min and
        //! Max are: whoever sends it puts it into a protocol's resolution.
        double midiValue(double position) const;
    };

    enum class Mode
    {
        //! The values are where the knob goes.
        Absolute,
        //! The values scale the control from its rest point at 0 (0%) through the knob's own
        //! setting at 1 (100%) up to MaxRelativeScale (200%). Works the way Expression does when
        //! attenuating, and also allows relative boosts above the knob setting.
        Relative
    };

    static constexpr double MaxRelativeScale { 2.0 };

    static constexpr double maxValueForMode(Mode mode)
    {
        return mode == Mode::Relative ? MaxRelativeScale : 1.0;
    }

    struct InterpolationParameters
    {
        size_t line0 = 0;
        size_t line1 = 0;
        double value0 = 0.0;
        double value1 = 0.0;
        Interpolator::CurveType curve = Interpolator::CurveType::Linear;
        //! The nodes, when the curve is Drawn: value0 and value1 are then its ends.
        AutomationCurve drawnCurve {};

        bool operator==(const InterpolationParameters & other) const = default;
    };

    ParameterAutomation();
    //! Modulation amplitude and offset are in percent of the knob's travel, since a fixed number of
    //! hertz means something different at every point of a log scale.
    ParameterAutomation(size_t id, AutomationLocation location, Target target, Mode mode, InterpolationParameters interpolation, ModulationParameters modulation, QString comment, bool enabled);

    bool operator==(const ParameterAutomation & other) const;
    bool operator!=(const ParameterAutomation & other) const;
    bool operator<(const ParameterAutomation & other) const;

    const Target & target() const;
    void setTarget(const Target & target);

    Mode mode() const;
    void setMode(Mode mode);

    const InterpolationParameters & interpolation() const;
    void setInterpolation(const InterpolationParameters & interpolation);

    const ModulationParameters & modulation() const;
    void setModulation(const ModulationParameters & modulation);

    uint8_t eventsPerBeat() const;
    void setEventsPerBeat(uint8_t eventsPerBeat);

    uint8_t lineOffset() const;
    void setLineOffset(uint8_t lineOffset);

    //! The value @p parameter is to run at when an automation in @p mode reaches @p value.
    //!
    //! Relative scales the knob's own setting from the control's rest point, so 0 is rest, 1 is the
    //! knob's authored setting, and values up to MaxRelativeScale (2.0) push past it toward the end
    //! of travel. Clamped to [0, 1]. Read from the authored value rather than the live one, so moving
    //! the knob while the song plays moves the automation target with it.
    static float effectiveValue(Mode mode, double value, const Parameter & parameter);

    void serializeToXml(ProjectWriter & writer) const;
    using ParameterAutomationU = std::unique_ptr<ParameterAutomation>;
    static ParameterAutomationU deserializeFromXml(ProjectReader & reader);

    QString toString() const;

private:
    Target m_target;
    Mode m_mode = Mode::Absolute;
    uint8_t m_eventsPerBeat = 0;
    uint8_t m_lineOffset = 0;
    InterpolationParameters m_interpolation;
    ModulationParameters m_modulation;
};

} // namespace noteahead

#endif // PARAMETER_AUTOMATION_HPP
