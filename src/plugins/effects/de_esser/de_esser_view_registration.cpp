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

#include "de_esser.hpp"
#include "de_esser_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"
#include "de_esser_keys.hpp"

#include <QQmlEngine>

#include <algorithm>
#include <cmath>

namespace noteahead {

void registerDeEsserEffectView()
{
    PluginCatalog::addEffect({
      .name = "De-Esser",
      .typeId = DeEsser::typeIdString(),
      .type = Constants::RackEffectType::deEsser(),
      .category = PluginCatalog::EffectCategory::Dynamics,
      .keywords = { "sibilance", "vocal", "harsh", "esses", "split-band", "wideband", "tamer" },
      .dialogFile = "DeEsserDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          if (const auto deEsser = std::dynamic_pointer_cast<DeEsser>(effect)) {
              namespace C = Constants::NahdXml;
              const auto valueOf = [&deEsser](const QString & key) {
                  const auto p = deEsser->parameter(key.toStdString());
                  return p ? p->get().shownValue() : 0.0f;
              };
              const QStringList modes { EffectSummary::tr("Split-Band"), EffectSummary::tr("Bell"), EffectSummary::tr("Wideband") };
              const int filterIdx { std::clamp(static_cast<int>(std::lround(valueOf(C::xmlKeyFilterType()))), 0, 2) };
              const double hz { DeEsser::frequencyHz(valueOf(C::xmlKeyFrequency())) };
              const QString freqText { hz >= 1000.0 ? QString { "%1 kHz" }.arg(hz / 1000.0, 0, 'f', 1) : QString { "%1 Hz" }.arg(static_cast<int>(std::round(hz))) };
              const double range { DeEsser::rangeDb(valueOf(C::xmlKeyRange())) };
              const double thr { DeEsser::thresholdDb(valueOf(C::xmlKeyThreshold())) };
              const double shownThr { std::abs(thr) < 0.05 ? 0.0 : thr };

              QStringList items { modes.at(filterIdx), freqText };
              if (filterIdx == static_cast<int>(DeEsser::FilterType::Bell)) {
                  const double q { DeEsser::qValue(valueOf(C::xmlKeyQ())) };
                  items << QString { "Q=%1" }.arg(q, 0, 'f', 1);
              }
              items << QString { "max %1 dB" }.arg(range, 0, 'f', 1);
              items << QString { "thr=%1 dB" }.arg(shownThr, 0, 'f', 1);
              return QString { "(%1)" }.arg(items.join(", "));
          }
          return {};
      },
      .registerQmlTypes = [] { qmlRegisterType<DeEsserDialogModel>("Noteahead", 1, 0, "DeEsserDialogModel"); },
    });
}

} // namespace noteahead
