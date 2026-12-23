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

#ifndef AUDIO_TRACK_DEVICE_HPP
#define AUDIO_TRACK_DEVICE_HPP

#include "../../../domain/devices/device.hpp"

#include <string>
#include <vector>

namespace noteahead {

//! A device with no sound of its own, for a track that only plays audio clips. The clips are played
//! by Device, as they are on a track with any other device.
class AudioTrackDevice : public Device
{
public:
    explicit AudioTrackDevice(std::string name);
    ~AudioTrackDevice() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    static std::string typeIdString();

    bool supportsOctave() const override;

    void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) override;
    void processDeviceMidiNoteOff(uint8_t note) override;
    std::vector<MidiCcController> deviceMidiCcControllers() const override;
    void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;

private:
    std::string m_name;
};

} // namespace noteahead

#endif // AUDIO_TRACK_DEVICE_HPP
