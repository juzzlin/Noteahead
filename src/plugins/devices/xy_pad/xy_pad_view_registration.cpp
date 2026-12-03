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

#include "xy_pad_device.hpp"
#include "xy_pad_dialog_model.hpp"

#include "../../../application/service/device_service.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerXyPadDeviceView()
{
    PluginCatalog::addDevice({
      .name = "XY Pad",
      .typeId = XyPadDevice::typeIdString(),
      .category = PluginCatalog::DeviceCategory::Modulators,
      .keywords = { "performance", "modulation", "macro", "touch" },
      .dialogFile = "XyPadDialog.qml",
      .controllerProperty = "xyPadController",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS & deviceService) { return std::make_shared<XyPadDialogModel>(deviceService); },
      .registerQmlTypes = [] { qmlRegisterType<XyPadDialogModel>("Noteahead", 1, 0, "XyPadDialogModel"); },
    });
}

} // namespace noteahead
