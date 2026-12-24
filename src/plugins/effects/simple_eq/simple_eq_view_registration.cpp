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

#include "simple_eq.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <cmath>

namespace noteahead {

void registerSimpleEqEffectView()
{
    PluginCatalog::addEffect({
      .name = "Simple EQ",
      .typeId = Constants::RackEffectType::simpleEq().toStdString(),
      .type = Constants::RackEffectType::simpleEq(),
      .category = PluginCatalog::EffectCategory::EqAndFilter,
      .keywords = { "smile", "loudness", "one knob", "easy" },
      .dialogFile = "SimpleEqDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          if (const auto amount = effect->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()); amount) {
              return QString { "(%1%)" }.arg(static_cast<int>(std::round(amount->get().shownValue() * 100.0f)));
          }
          return {};
      },
    });
}

} // namespace noteahead
