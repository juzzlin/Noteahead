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

#include "audio_track_device.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"

#include <cstdint>
#include <mutex>
#include <utility>

namespace noteahead {

AudioTrackDevice::AudioTrackDevice(std::string name)
  : m_name { std::move(name) }
{
}

AudioTrackDevice::~AudioTrackDevice() = default;

std::string AudioTrackDevice::name() const
{
    return m_name;
}

std::string AudioTrackDevice::category() const
{
    return Constants::NahdXml::xmlValueSamplers().toStdString();
}

std::string AudioTrackDevice::typeName() const
{
    return Constants::audioTrackDeviceName().toStdString();
}

std::string AudioTrackDevice::typeIdString()
{
    return "e2526d7e-5030-4d6a-afe5-5a4cf0f72076";
}

std::string AudioTrackDevice::typeId() const
{
    return typeIdString();
}

bool AudioTrackDevice::supportsOctave() const
{
    return false;
}

void AudioTrackDevice::processDeviceMidiNoteOn(uint8_t, uint8_t)
{
}

void AudioTrackDevice::processDeviceMidiNoteOff(uint8_t)
{
}

std::vector<MidiCcController> AudioTrackDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" }
    };
}

void AudioTrackDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            // Back to whatever the knobs were set to by hand, discarding what CC rode them to.
            changed |= clearAutomationInternal();
        } else {
            const auto val = static_cast<float>(value) / 127.0f;
            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void AudioTrackDevice::processMidiAllNotesOff()
{
}

void AudioTrackDevice::processAudio(AudioContext &)
{
}

bool AudioTrackDevice::hasActiveAudio() const
{
    return false;
}

void AudioTrackDevice::reset()
{
    Device::reset();
    resetAudio();
}

} // namespace noteahead
