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

#include "snare_synth_device.hpp"
#include "snare_synth_dialog_model.hpp"

#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerSnareSynthDeviceView()
{
    PluginCatalog::addDevice({
      .name = "Snare Synth",
      .typeId = SnareSynthDevice::typeIdString(),
      .category = PluginCatalog::DeviceCategory::Drums,
      .keywords = { "snare drum", "acoustic", "physical model" },
      .dialogFile = "SnareSynthDialog.qml",
      .controllerProperty = "snareSynthController",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS &) { return std::make_shared<SnareSynthDialogModel>(std::make_shared<SnareSynthDevice>("Default SnareSynth")); },
      .registerQmlTypes = [] { qmlRegisterType<SnareSynthDialogModel>("Noteahead", 1, 0, "SnareSynthDialogModel"); },
    });
}

} // namespace noteahead
