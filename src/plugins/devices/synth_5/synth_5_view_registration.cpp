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

#include "synth_5_device.hpp"
#include "synth_5_dialog_model.hpp"

#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerSynth5DeviceView()
{
    PluginCatalog::addDevice({
      .name = "Synth 5",
      .typeId = Synth5Device::typeIdString(),
      .category = PluginCatalog::DeviceCategory::Synths,
      .keywords = { "Prophet-5", "Prophet", "Sequential", "poly mod", "polysynth" },
      .dialogFile = "Synth5Dialog.qml",
      .controllerProperty = "synth5Controller",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS &) { return std::make_shared<Synth5DialogModel>(std::make_shared<Synth5Device>("Default Synth 5")); },
      .registerQmlTypes = [] { qmlRegisterType<Synth5DialogModel>("Noteahead", 1, 0, "Synth5DialogModel"); },
    });
}

} // namespace noteahead
