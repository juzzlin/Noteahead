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

#include "shimmer_reverb.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <cmath>

namespace noteahead {

void registerShimmerReverbEffectView()
{
    PluginCatalog::addEffect({
      .name = "Shimmer Reverb",
      .typeId = ShimmerReverb::typeIdString(),
      .type = QString::fromStdString(ShimmerReverb::typeIdString()),
      .category = PluginCatalog::EffectCategory::Space,
      .keywords = { "octave", "pitch shift", "ambient", "ethereal", "choir", "pad", "freeze", "FDN" },
      .dialogFile = "ShimmerReverbDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          namespace C = Constants::NahdXml;
          const auto percentOf = [&effect](const QString & key) {
              const auto p = effect->parameter(key.toStdString());
              return p ? static_cast<int>(std::round(p->get().shownValue() * 100.0f)) : 0;
          };
          const auto freeze = effect->parameter(C::xmlKeyFreeze().toStdString());
          const QString summary { QString { "(size=%1%, decay=%2%, shimmer=%3%)" }
                                    .arg(percentOf(C::xmlKeySize()))
                                    .arg(percentOf(C::xmlKeyDecay()))
                                    .arg(percentOf(C::xmlKeyShimmer())) };
          return freeze && freeze->get().shownValue() > 0.5f ? summary + " " + EffectSummary::tr("frozen") : summary;
      },
    });
}

} // namespace noteahead
