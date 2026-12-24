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

#include "doubler.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <cmath>

namespace noteahead {

void registerDoublerEffectView()
{
    PluginCatalog::addEffect({
      .name = "Doubler",
      .typeId = Constants::RackEffectType::doubler().toStdString(),
      .type = Constants::RackEffectType::doubler(),
      .category = PluginCatalog::EffectCategory::Stereo,
      .keywords = { "ADT", "double tracking", "width", "vocal", "thicken" },
      .dialogFile = "DoublerDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          const auto time { effect->parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()) };
          const auto amount { effect->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()) };
          if (time && amount) {
              return QString { "(time=%1ms, amount=%2%)" }
                .arg(Doubler::timeMs(time->get().shownValue()), 0, 'f', 1)
                .arg(static_cast<int>(std::round(amount->get().shownValue() * 100.0f)));
          }
          return {};
      },
    });
}

} // namespace noteahead
