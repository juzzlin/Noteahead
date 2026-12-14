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

#ifndef PROPERTY_SERVICE_HPP
#define PROPERTY_SERVICE_HPP

#include <QObject>
#include <QVariantList>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/devices/device.hpp"

namespace noteahead {

class DeviceService;

class PropertyService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList availableMidiControllers READ availableMidiControllers CONSTANT)

public:
    explicit PropertyService(QObject * parent = nullptr);

    void setDeviceService(std::weak_ptr<DeviceService> deviceService);

    QVariantList availableMidiControllers() const;
    Q_INVOKABLE QVariantList getAvailableMidiControllers(const QString & portName = {}) const;

    //! Value range a controller accepts on the given port.
    //!
    //! External ports get the MIDI 1.0 range, because anything wider is not a legal data byte on
    //! the wire. An internal device answers for itself through availableMidiCcControllers(), which
    //! is how the fader exposes its boost range. An unknown or empty port falls back to MIDI 1.0.
    Q_INVOKABLE int minValue(int controller, const QString & portName = {}) const;
    Q_INVOKABLE int maxValue(int controller, const QString & portName = {}) const;

    //! Everything a parameter automation can drive: the devices, then every effect in the project,
    //! each with where it sits and the parameters it offers.
    //!
    //! Every entry carries owner ("device" or "effect"), ownerId and parameters. A device adds
    //! deviceSlot and deviceTypeName; an effect adds typeId, type, rack (DeviceService::EffectLocation
    //! ::Rack as an int), deviceSlot, deviceTypeName, rackIndex and effectSlot. Each parameter carries
    //! key, label, unit, mapping, min, max, rest and knob (its authored position) -- what Knob.qml and
    //! KnobController take, so a value reads and is typed exactly as on the knob.
    //!
    //! Only continuous parameters are offered: a position between two choices of a switch means
    //! nothing. An effect offers all of them, as a bare percentage of the travel where it has not
    //! said how one reads out. A device offers only those it has described: it has far more, most of
    //! them the inner workings of a voice or a pad, and listing them all would bury the few worth
    //! riding. A device that describes none is not listed.
    Q_INVOKABLE QVariantList automationTargets() const;
    //! The part of automationTargets() a track playing @p portName is about: the internal device
    //! behind the port, when it offers anything, and the effects in that device's own racks. Empty
    //! for a port with no internal device behind it, where nothing narrows the list down.
    Q_INVOKABLE QVariantList automationTargetsForPort(const QString & portName) const;
    //! Which of @p targets a track playing @p portName is about, as one bool per target: those
    //! automationTargetsForPort() keeps, and the MIDI destinations of modulationTargets() on that
    //! port. What the target lists mark as the active track's.
    Q_INVOKABLE QVariantList targetsOfPort(const QVariantList & targets, const QString & portName) const;
    //! One parameter of automationTargets(), or an empty map when the target or the parameter is gone.
    Q_INVOKABLE QVariantMap automationParameter(const QString & owner, const QString & ownerId, const QString & key) const;
    //! What a controller mapping on the device in @p slot can move, as { key, label }: the device's
    //! own parameters by label, then each pad's, the label naming the pad. Empty for an empty slot.
    Q_INVOKABLE QVariantList midiMappingTargets(int slot) const;

    //! A port and channel the song plays, and the tracks that play it.
    struct MidiDestination
    {
        std::string port;
        uint8_t channel {};
        std::vector<std::string> trackNames;
    };

    using MidiDestinationList = std::vector<MidiDestination>;
    using MidiDestinationResolver = std::function<MidiDestinationList()>;
    void setMidiDestinationResolver(MidiDestinationResolver resolver);

    //! What a modulator -- the LFO device, the XY pad -- can move: everything automationTargets()
    //! lists, then the pitch bend and the MIDI controllers of every port and channel the song
    //! plays, as owner "midi", the port as ownerId, a label, and those as parameters keyed by
    //! ParameterAutomation::Target::midiPitchBendKey() and midiCcKey(). Kept apart from
    //! automationTargets() because a parameter automation never aims at a controller: a MIDI CC
    //! or pitch bend automation does that.
    Q_INVOKABLE QVariantList modulationTargets() const;

private:
    //! Whether a target of automationTargets() or modulationTargets() belongs to a track playing
    //! @p portName. Always false for an empty port.
    std::function<bool(const QVariantMap &)> portMatcher(const QString & portName) const;

    //! The controller as the port's device declares it, or nothing when the port is not an
    //! internal device or does not offer that controller.
    std::optional<MidiCcController> deviceController(int controller, const QString & portName) const;

    std::weak_ptr<DeviceService> m_deviceService;
    MidiDestinationResolver m_midiDestinationResolver;
};

} // namespace noteahead

#endif // PROPERTY_SERVICE_HPP
