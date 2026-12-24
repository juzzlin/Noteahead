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

#include "reverb_random_hall.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"
#include "reverb_random_hall_keys.hpp"

#include <cmath>
#include <format>

namespace noteahead {

void registerReverbRandomHallEffectView()
{
    PluginCatalog::addEffect({
      .name = "Reverb Random Hall",
      .typeId = ReverbRandomHall::typeIdString(),
      .type = Constants::RackEffectType::reverbRandomHall(),
      .category = PluginCatalog::EffectCategory::Space,
      .keywords = { "Lexicon 480L", "concert", "lush", "bloom", "spin", "wander", "chorus-free", "studio", "vintage", "vocal", "pad" },
      .dialogFile = "RandomHallDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          namespace C = Constants::NahdXml;
          const auto valueOf { [&effect](const QString & key) {
              const auto p { effect->parameter(key.toStdString()) };
              return p ? p->get().value() : 0.0f;
          } };
          return QString::fromStdString(std::format(
            "(rt60={:.1f}s, size={}m, pre={}ms, mix={}%)",
            ReverbRandomHall::decaySeconds(valueOf(C::xmlKeyDecay())),
            static_cast<int>(std::lround(ReverbRandomHall::sizeMeters(valueOf(C::xmlKeySize())))),
            static_cast<int>(std::lround(ReverbRandomHall::preDelayMs(valueOf(C::xmlKeyPreDelay())))),
            static_cast<int>(std::lround(valueOf(C::xmlKeyMix()) * 100.0f))));
      },
    });
}

} // namespace noteahead
