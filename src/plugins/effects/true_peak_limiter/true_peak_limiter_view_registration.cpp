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

#include "true_peak_limiter.hpp"
#include "true_peak_limiter_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

namespace noteahead {

void registerTruePeakLimiterEffectView()
{
    PluginCatalog::addEffect({
      .name = "True Peak Limiter",
      .typeId = TruePeakLimiter::typeIdString(),
      .type = Constants::RackEffectType::truePeakLimiter(),
      .category = PluginCatalog::EffectCategory::Dynamics,
      .keywords = { "brickwall", "ISP", "intersample", "oversampled", "mastering" },
      .dialogFile = "TruePeakLimiterDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          const auto threshold = effect->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString());
          const auto ceiling = effect->parameter(Constants::NahdXml::xmlKeyCeiling().toStdString());
          const auto boost = effect->parameter(Constants::NahdXml::xmlKeyBoost().toStdString());
          const auto truePeak = effect->parameter(Constants::NahdXml::xmlKeyTruePeak().toStdString());
          if (threshold && ceiling && boost) {
              const bool tpOn { !truePeak || truePeak->get().shownValue() > 0.5f };
              return QString { "(thr=%1 dB, ceil=%2 %3, boost=%4)" }
                .arg(static_cast<double>(threshold->get().xmlValue()) / 100.0, 0, 'f', 1)
                .arg(static_cast<double>(ceiling->get().xmlValue()) / 100.0, 0, 'f', 1)
                .arg(tpOn ? QStringLiteral("dBTP") : QStringLiteral("dBFS"))
                .arg(boost->get().shownValue() > 0.5f ? EffectSummary::tr("on") : EffectSummary::tr("off"));
          }
          return {};
      },
      .registerQmlTypes = [] { qmlRegisterType<TruePeakLimiterDialogModel>("Noteahead", 1, 0, "TruePeakLimiterDialogModel"); },
    });
}

} // namespace noteahead
