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

#include "string_voice_v4_device.hpp"
#include "string_voice_v4_dialog_model.hpp"

#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerStringVoiceV4DeviceView()
{
    PluginCatalog::addDevice({
      .name = "String & Voice V4",
      .typeId = StringVoiceV4Device::typeIdString(),
      .category = PluginCatalog::DeviceCategory::StringsAndVoice,
      .keywords = { "VP-330", "VC340", "choir", "vocoder", "ensemble", "BBD", "divide-down" },
      .dialogFile = "StringVoiceV4Dialog.qml",
      .controllerProperty = "stringVoiceV4Controller",
      .createDialogModel = [](const PluginCatalog::DeviceServiceS &) { return std::make_shared<StringVoiceV4DialogModel>(std::make_shared<StringVoiceV4Device>("Default StringVoiceV4")); },
      .registerQmlTypes = [] { qmlRegisterType<StringVoiceV4DialogModel>("Noteahead", 1, 0, "StringVoiceV4DialogModel"); },
    });
}

} // namespace noteahead
