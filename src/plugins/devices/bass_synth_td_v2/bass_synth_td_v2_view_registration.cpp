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

#include "bass_synth_td_v2_device.hpp"
#include "bass_synth_td_v2_dialog_model.hpp"

#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerBassSynthTdV2DeviceView()
{
    PluginCatalog::addDevice({
      .name = "Bass Synth TD V2",
      .typeId = BassSynthTdV2Device::typeIdString(),
      .category = PluginCatalog::DeviceCategory::Synths,
      .keywords = { "acid", "303", "TB-303", "TD-3", "TD-3-MO", "ACB", "monophonic", "slide", "accent" },
      .dialogFile = "BassSynthTdV2Dialog.qml",
      .controllerProperty = "bassSynthTdV2Controller",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS &) { return std::make_shared<BassSynthTdV2DialogModel>(std::make_shared<BassSynthTdV2Device>("Default BassSynthTdV2")); },
      .registerQmlTypes = [] { qmlRegisterType<BassSynthTdV2DialogModel>("Noteahead", 1, 0, "BassSynthTdV2DialogModel"); },
    });
}

} // namespace noteahead
