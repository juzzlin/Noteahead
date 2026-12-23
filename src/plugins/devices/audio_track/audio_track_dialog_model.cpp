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

#include "audio_track_dialog_model.hpp"

#include "audio_track_device.hpp"

#include <utility>

namespace noteahead {

AudioTrackDialogModel::AudioTrackDialogModel(std::shared_ptr<AudioTrackDevice> device, QObject * parent)
  : DeviceDialogModel { parent }
  , m_device { std::move(device) }
{
    connectDeviceSignals();
}

AudioTrackDialogModel::~AudioTrackDialogModel() = default;

DeviceDialogModel::DeviceS AudioTrackDialogModel::device() const
{
    return m_device;
}

bool AudioTrackDialogModel::setDevice(DeviceS device)
{
    const auto audioTrack = std::dynamic_pointer_cast<AudioTrackDevice>(device);
    if (!audioTrack) {
        return false;
    }
    if (m_device != audioTrack) {
        if (m_device) {
            disconnect(m_device.get(), nullptr, this, nullptr);
        }
        m_device = audioTrack;
        connectDeviceSignals();
        requestSettings();
    }
    return true;
}

void AudioTrackDialogModel::requestSettings()
{
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit sampleRateChanged();
}

} // namespace noteahead
