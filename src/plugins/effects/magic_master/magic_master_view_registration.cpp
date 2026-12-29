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

#include "magic_master.hpp"
#include "magic_master_dialog_model.hpp"
#include "magic_master_panel_renderer.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"
#include "magic_master_keys.hpp"

#include <QQmlEngine>

#include <algorithm>
#include <array>
#include <cmath>

namespace noteahead {

void registerMagicMasterEffectView()
{
    PluginCatalog::addEffect({
      .name = "Magic Master",
      .typeId = MagicMaster::typeIdString(),
      .type = Constants::RackEffectType::magicMaster(),
      .category = PluginCatalog::EffectCategory::Dynamics,
      .keywords = { "mastering", "auto", "EDM", "loudness", "one knob" },
      .dialogFile = "MagicMasterDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          namespace C = Constants::NahdXml;
          const auto threshold { effect->parameter(C::xmlKeyThreshold().toStdString()) };
          const auto ceiling { effect->parameter(C::xmlKeyCeiling().toStdString()) };
          if (!threshold || !ceiling) {
              return {};
          }
          const std::array<QString, 6> stageKeys {
              C::xmlKeySubCleanEnabled(),
              C::xmlKeyEqEnabled(),
              C::xmlKeyMultibandEnabled(),
              C::xmlKeyStereoEnabled(),
              C::xmlKeyClipperEnabled(),
              C::xmlKeyLimiterEnabled(),
          };
          int activeStages { 0 };
          for (const auto & key : stageKeys) {
              if (const auto p { effect->parameter(key.toStdString()) }; p && p->get().shownValue() > 0.5f) {
                  activeStages++;
              }
          }
          const auto eqProfileParam { effect->parameter(C::xmlKeyEqProfile().toStdString()) };
          const auto eqEnabledParam { effect->parameter(C::xmlKeyEqEnabled().toStdString()) };
          const auto truePeakParam { effect->parameter(C::xmlKeyTruePeak().toStdString()) };
          const bool eqEnabled { !eqEnabledParam || eqEnabledParam->get().shownValue() > 0.5f };
          const bool tpOn { !truePeakParam || truePeakParam->get().shownValue() > 0.5f };
          const QString ceilUnit { tpOn ? QStringLiteral("dBTP") : QStringLiteral("dBFS") };
          static constexpr std::array<const char *, MagicMaster::BuiltInProfileCount> profileNames {
              "EDM", "Club Bass", "Festival", "House Warm", "Techno Punch", "Trance Air", "Synthwave", "Flat (Pink)",
              "Pop / Vocal", "Acoustic / Ambient", "Hip-Hop / Trap", "Lo-Fi / Vintage"
          };
          const size_t profileIdx { eqProfileParam
                                      ? std::clamp(static_cast<size_t>(std::lround(eqProfileParam->get().shownValue())), size_t { 0 }, MagicMaster::EqProfileCount - 1)
                                      : size_t { 0 } };
          QString profileLabel;
          if (profileIdx == static_cast<size_t>(MagicMaster::EqProfile::Custom)) {
              const auto * mm { dynamic_cast<const MagicMaster *>(effect.get()) };
              const auto custom { mm ? mm->customProfile() : MasterProfile {} };
              profileLabel = custom.valid && !custom.name.empty()
                ? QString::fromStdString("Learned: " + custom.name)
                : EffectSummary::tr("Custom");
          } else if (profileIdx > 0) {
              profileLabel = QString::fromLatin1(profileNames[profileIdx]);
          }
          const auto eqModeParam { effect->parameter(C::xmlKeyEqGentle().toStdString()) };
          const int eqMode { eqEnabled && eqModeParam ? static_cast<int>(std::lround(eqModeParam->get().shownValue())) : 0 };
          const auto resonanceParam { effect->parameter(C::xmlKeyResonanceEnabled().toStdString()) };
          const int tameMode { resonanceParam ? static_cast<int>(std::lround(resonanceParam->get().shownValue())) : 1 };
          const auto inParam { effect->parameter(C::xmlKeyInputGain().toStdString()) };
          const double inDb { inParam ? MagicMaster::inputGainDb(inParam->get().shownValue()) : 0.0 };
          const QString inPrefix { std::abs(inDb) >= 0.05
                                     ? QString { "in=%1%2 dB, " }.arg(inDb >= 0.0 ? "+" : "").arg(inDb, 0, 'f', 1)
                                     : QString {} };
          QString base { (eqEnabled && !profileLabel.isEmpty())
                           ? QString { "(%1%2, thresh=%3 dB, ceil=%4 %5)" }
                               .arg(inPrefix)
                               .arg(profileLabel)
                               .arg(static_cast<double>(threshold->get().xmlValue()) / 100.0, 0, 'f', 1)
                               .arg(static_cast<double>(ceiling->get().xmlValue()) / 100.0, 0, 'f', 1)
                               .arg(ceilUnit)
                           : QString { "(%1thresh=%2 dB, ceil=%3 %4)" }
                               .arg(inPrefix)
                               .arg(static_cast<double>(threshold->get().xmlValue()) / 100.0, 0, 'f', 1)
                               .arg(static_cast<double>(ceiling->get().xmlValue()) / 100.0, 0, 'f', 1)
                               .arg(ceilUnit) };
          if (eqMode == static_cast<int>(MagicMaster::EqMode::Gentle)) {
              base += " " + EffectSummary::tr("gentle EQ");
          } else if (eqMode == static_cast<int>(MagicMaster::EqMode::Wide)) {
              base += " " + EffectSummary::tr("wide EQ");
          }
          if (eqEnabled && tameMode == 0) {
              base += " " + EffectSummary::tr("no tame");
          } else if (eqEnabled && tameMode == 2) {
              base += " " + EffectSummary::tr("highs tame");
          }
          if (activeStages < 6) {
              return QString { "%1 [%2/6]" }.arg(base).arg(activeStages);
          }
          return base;
      },
      .registerQmlTypes = [] {
          qmlRegisterType<MagicMasterDialogModel>("Noteahead", 1, 0, "MagicMasterDialogModel");
          qmlRegisterType<MagicMasterPanelRenderer>("Noteahead", 1, 0, "MagicMasterPanelRenderer"); },
      .panelElement = PluginCatalog::PanelElement {
        .type = Constants::PanelElementType::magicMaster(),
        .qmlFile = "MagicMasterPanelElement.qml",
        .update = [](const std::shared_ptr<Effect> & effect, QObject & renderer) {
            const auto magicMaster = std::dynamic_pointer_cast<MagicMaster>(effect);
            if (const auto panelRenderer = qobject_cast<MagicMasterPanelRenderer *>(&renderer); magicMaster && panelRenderer) {
                panelRenderer->setReading(MagicMasterPanelRenderer::readingOf(*magicMaster));
            }
        },
      },
    });
}

} // namespace noteahead
