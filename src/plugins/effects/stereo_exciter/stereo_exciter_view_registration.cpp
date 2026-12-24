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

#include "stereo_exciter.hpp"
#include "stereo_exciter_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"
#include "stereo_exciter_keys.hpp"

#include <cmath>

#include <QQmlEngine>

namespace noteahead {

void registerStereoExciterEffectView()
{
    PluginCatalog::addEffect({
      .name = "Stereo Exciter",
      .typeId = Constants::RackEffectType::stereoExciter().toStdString(),
      .type = Constants::RackEffectType::stereoExciter(),
      .category = PluginCatalog::EffectCategory::Stereo,
      .keywords = { "aural exciter", "harmonics", "brightness", "presence" },
      .dialogFile = "StereoExciterDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          const auto tune = effect->parameter(Constants::NahdXml::xmlKeyTune().toStdString());
          const auto harmonics = effect->parameter(Constants::NahdXml::xmlKeyHarmonics().toStdString());
          if (tune && harmonics) {
              return QString { "(tune=%1Hz, harmonics=%2%)" }
                .arg(static_cast<int>(std::round(ParameterMapper::mapLogFrequency(tune->get().shownValue(), 700.0, 8000.0))))
                .arg(static_cast<int>(std::round(harmonics->get().shownValue() * 100.0f)));
          }
          return {};
      },
      .registerQmlTypes = [] { qmlRegisterType<StereoExciterDialogModel>("Noteahead", 1, 0, "StereoExciterDialogModel"); },
    });
}

} // namespace noteahead
