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

#include "de_esser_dialog_model.hpp"

#include "de_esser.hpp"

namespace noteahead {

namespace {

QVariantList deEsserResponseAt(const std::shared_ptr<DeEsser> & effect, int points, double reductionDb)
{
    QVariantList response;
    if (effect) {
        for (const double db : effect->magnitudesDbAt(EffectDialogModel::responseFrequencies(points), reductionDb)) {
            response.append(db);
        }
    }
    return response;
}

} // namespace

DeEsserDialogModel::DeEsserDialogModel(QObject * parent)
  : EffectDialogModel { parent }
{
}

QVariantList DeEsserDialogModel::response(int points) const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return deEsserResponseAt(effect, points, effect ? static_cast<double>(effect->reductionDb()) : 0.0);
}

QVariantList DeEsserDialogModel::rangeResponse(int points) const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return deEsserResponseAt(effect, points, effect ? effect->rangeDb() : 0.0);
}

float DeEsserDialogModel::reductionDb() const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return effect ? effect->reductionDb() : 0.0f;
}

float DeEsserDialogModel::reductionDbL() const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return effect ? effect->reductionDbL() : 0.0f;
}

float DeEsserDialogModel::reductionDbR() const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return effect ? effect->reductionDbR() : 0.0f;
}

float DeEsserDialogModel::rangeDb() const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return effect ? static_cast<float>(effect->rangeDb()) : 0.0f;
}

float DeEsserDialogModel::detectorLevelDb() const
{
    const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect());
    return effect ? effect->detectorLevelDb() : -120.0f;
}

QVariantList DeEsserDialogModel::reductionHistory() const
{
    QVariantList list;
    if (const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect()); effect) {
        for (const float db : effect->reductionHistory()) {
            list.append(db);
        }
    }
    return list;
}

void DeEsserDialogModel::setActive(bool active)
{
    if (const auto effect = std::dynamic_pointer_cast<DeEsser>(this->effect()); effect) {
        effect->setAnalysisEnabled(active);
    }
}

} // namespace noteahead
