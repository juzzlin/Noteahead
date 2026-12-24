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

#include "tube_stage.hpp"
#include "tube_stage_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"

#include <cmath>

#include <QQmlEngine>

namespace noteahead {

void registerTubeStageEffectView()
{
    PluginCatalog::addEffect({
      .name = "Tube Stage",
      .typeId = Constants::RackEffectType::tubeStage().toStdString(),
      .type = Constants::RackEffectType::tubeStage(),
      .category = PluginCatalog::EffectCategory::Distortion,
      .keywords = { "valve", "preamp", "warmth", "triode" },
      .dialogFile = "TubeStageDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          const auto drive = effect->parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString());
          const auto bias = effect->parameter(Constants::NahdXml::xmlKeyBias().toStdString());
          if (drive && bias) {
              return QString { "(drive=%1dB, bias=%2%)" }
                .arg(drive->get().shownValue() * 48.0f, 0, 'f', 1)
                .arg(static_cast<int>(std::round(bias->get().shownValue() * 100.0f)));
          }
          return {};
      },
      .registerQmlTypes = [] { qmlRegisterType<TubeStageDialogModel>("Noteahead", 1, 0, "TubeStageDialogModel"); },
    });
}

} // namespace noteahead
