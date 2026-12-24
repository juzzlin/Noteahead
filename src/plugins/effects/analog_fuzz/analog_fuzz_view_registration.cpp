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

#include "analog_fuzz.hpp"
#include "analog_fuzz_dialog_model.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../view/plugins/effect_summary.hpp"
#include "../../../view/plugins/plugin_catalog.hpp"
#include "analog_fuzz_keys.hpp"

#include <cmath>

#include <QQmlEngine>

namespace noteahead {

void registerAnalogFuzzEffectView()
{
    PluginCatalog::addEffect({
      .name = "Analog Fuzz",
      .typeId = Constants::RackEffectType::analogFuzz().toStdString(),
      .type = Constants::RackEffectType::analogFuzz(),
      .category = PluginCatalog::EffectCategory::Distortion,
      .keywords = { "filter drive", "overdrive", "synth", "resonance" },
      .dialogFile = "AnalogFuzzDialog.qml",
      .summary = [](const std::shared_ptr<Effect> & effect, const PluginCatalog::SummaryContext &) -> QString {
          const auto drive = effect->parameter(Constants::NahdXml::xmlKeyDrive().toStdString());
          const auto fuzz = effect->parameter(Constants::NahdXml::xmlKeyFuzz().toStdString());
          if (drive && fuzz) {
              return QString { "(drive=%1dB, fuzz=%2%)" }
                .arg(drive->get().shownValue() * 42.0f, 0, 'f', 1)
                .arg(static_cast<int>(std::round(fuzz->get().shownValue() * 100.0f)));
          }
          return {};
      },
      .registerQmlTypes = [] { qmlRegisterType<AnalogFuzzDialogModel>("Noteahead", 1, 0, "AnalogFuzzDialogModel"); },
    });
}

} // namespace noteahead
