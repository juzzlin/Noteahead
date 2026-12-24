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

#include "compressor_vca.hpp"
#include "compressor_vca_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <QQmlEngine>

#include <algorithm>
#include <cmath>

namespace noteahead {

void registerCompressorVcaEffectView()
{
    PluginCatalog::addEffect({
      .name = "Compressor VCA",
      .typeId = CompressorVca::typeIdString(),
      .type = Constants::RackEffectType::compressorVca(),
      .category = PluginCatalog::EffectCategory::Dynamics,
      .keywords = { "SSL", "bus compressor", "G-Bus", "glue", "mix bus" },
      .dialogFile = "CompressorVcaDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          namespace C = Constants::NahdXml;
          const auto ratioParam { effect->parameter(C::xmlKeyRatio().toStdString()) };
          const auto attackParam { effect->parameter(C::xmlKeyAttack().toStdString()) };
          const auto releaseParam { effect->parameter(C::xmlKeyRelease().toStdString()) };
          const auto modeParam { effect->parameter(C::xmlKeyMode().toStdString()) };
          const auto thresholdParam { effect->parameter(C::xmlKeyThreshold().toStdString()) };
          if (ratioParam && attackParam && releaseParam && modeParam && thresholdParam) {
              const auto ratioIndex { std::clamp(static_cast<int>(std::lround(ratioParam->get().shownValue())), 0, static_cast<int>(CompressorVca::Ratio::TenToOne)) };
              const auto attackIndex { std::clamp(static_cast<int>(std::lround(attackParam->get().shownValue())), 0, static_cast<int>(CompressorVca::Attack::Ms30)) };
              const auto releaseIndex { std::clamp(static_cast<int>(std::lround(releaseParam->get().shownValue())), 0, static_cast<int>(CompressorVca::Release::Ms1200)) };
              const auto modeIndex { static_cast<CompressorVca::ReleaseMode>(std::clamp(static_cast<int>(std::lround(modeParam->get().shownValue())), 0, static_cast<int>(CompressorVca::ReleaseMode::Manual))) };

              const QString ratioText { QString::fromStdString(CompressorVca::ratioLabel(static_cast<CompressorVca::Ratio>(ratioIndex))) };
              const QString attackText { QString::fromStdString(CompressorVca::attackLabel(static_cast<CompressorVca::Attack>(attackIndex))) };
              QString releaseText { QString::fromStdString(CompressorVca::releaseLabel(static_cast<CompressorVca::Release>(releaseIndex))) };
              if (modeIndex == CompressorVca::ReleaseMode::ClassicAuto) {
                  releaseText = QString { "Auto" };
              } else if (modeIndex == CompressorVca::ReleaseMode::BpmAuto) {
                  releaseText = QString { "BPM Auto" };
              }

              const double thrDb { CompressorVca::thresholdDb(thresholdParam->get().shownValue()) };
              const double shownThrDb { std::abs(thrDb) < 0.05 ? 0.0 : thrDb };
              return QString { "(%1, %2, %3, thr=%4dB)" }
                .arg(ratioText, attackText, releaseText)
                .arg(shownThrDb, 0, 'f', 1);
          }
          return {};
      },
      .registerQmlTypes = [] { qmlRegisterType<CompressorVcaDialogModel>("Noteahead", 1, 0, "CompressorVcaDialogModel"); },
    });
}

} // namespace noteahead
