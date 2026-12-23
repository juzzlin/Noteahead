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

#ifndef AUDIO_TRACK_DIALOG_MODEL_HPP
#define AUDIO_TRACK_DIALOG_MODEL_HPP

#include "../../../view/controllers/device_dialog_model.hpp"

#include <memory>

namespace noteahead {

class AudioTrackDevice;

class AudioTrackDialogModel : public DeviceDialogModel
{
    Q_OBJECT

public:
    explicit AudioTrackDialogModel(std::shared_ptr<AudioTrackDevice> device, QObject * parent = nullptr);
    ~AudioTrackDialogModel() override;

    DeviceS device() const override;
    bool setDevice(DeviceS device) override;

    Q_INVOKABLE void requestSettings() override;

private:
    std::shared_ptr<AudioTrackDevice> m_device;
};

} // namespace noteahead

#endif // AUDIO_TRACK_DIALOG_MODEL_HPP
