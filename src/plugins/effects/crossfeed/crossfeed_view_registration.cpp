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

#include "crossfeed.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

namespace noteahead {

void registerCrossfeedEffectView()
{
    PluginCatalog::addEffect({
      .name = "Crossfeed",
      .typeId = Constants::RackEffectType::crossfeed().toStdString(),
      .type = Constants::RackEffectType::crossfeed(),
      .category = PluginCatalog::EffectCategory::Stereo,
      .keywords = { "headphones", "speakers", "bs2b", "listening" },
      .dialogFile = "CrossfeedDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          if (const auto amount = effect->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()); amount) {
              return QString { "(%1 %2%)" }.arg(EffectSummary::tr("amount")).arg(amount->get().xmlValue() / 100);
          }
          return {};
      },
    });
}

} // namespace noteahead
