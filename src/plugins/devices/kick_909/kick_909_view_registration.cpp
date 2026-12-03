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

#include "kick_909_device.hpp"
#include "kick_909_dialog_model.hpp"

#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerKick909DeviceView()
{
    PluginCatalog::addDevice({
      .name = "Kick 909",
      .typeId = Kick909Device::typeIdString(),
      .category = PluginCatalog::DeviceCategory::Drums,
      .keywords = { "TR-909", "RD-9", "bass drum", "techno" },
      .dialogFile = "Kick909Dialog.qml",
      .controllerProperty = "kick909Controller",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS &) { return std::make_shared<Kick909DialogModel>(std::make_shared<Kick909Device>("Default Kick909")); },
      .registerQmlTypes = [] { qmlRegisterType<Kick909DialogModel>("Noteahead", 1, 0, "Kick909DialogModel"); },
    });
}

} // namespace noteahead
