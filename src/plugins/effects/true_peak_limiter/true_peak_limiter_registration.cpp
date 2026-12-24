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

#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../domain/effects/effect_factory.hpp"

namespace noteahead {

void registerTruePeakLimiterEffect()
{
    const auto create = [] { return std::make_shared<TruePeakLimiter>(); };
    EffectFactory::registerEffect(TruePeakLimiter::typeIdString(), create);
    EffectFactory::registerEffect(Constants::RackEffectType::truePeakLimiter().toStdString(), create);
}

} // namespace noteahead
