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

#include "fm_synth_device.hpp"
#include "fm_synth_dialog_model.hpp"

#include "../../../application/service/device_service.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerFmSynthDeviceView()
{
    PluginCatalog::addDevice({
      .name = "FM Synth",
      .typeId = FmSynthDevice::typeIdString(),
      .category = PluginCatalog::DeviceCategory::Synths,
      .keywords = { "DX", "4-op", "operators", "electric piano", "bell" },
      .dialogFile = "FmSynthDialog.qml",
      .controllerProperty = "fmSynthController",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS &) { return std::make_shared<FmSynthDialogModel>(std::make_shared<FmSynthDevice>("Default FmSynth")); },
      .connectServices = [](DeviceDialogModel & controller, const PluginCatalog::Services & services) { static_cast<FmSynthDialogModel &>(controller).setDeviceService(services.deviceService); },
      .registerQmlTypes = [] { qmlRegisterType<FmSynthDialogModel>("Noteahead", 1, 0, "FmSynthDialogModel"); },
    });
}

} // namespace noteahead
