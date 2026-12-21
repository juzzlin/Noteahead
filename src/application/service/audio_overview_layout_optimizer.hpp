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

#ifndef AUDIO_OVERVIEW_LAYOUT_OPTIMIZER_HPP
#define AUDIO_OVERVIEW_LAYOUT_OPTIMIZER_HPP

#include "audio_overview_service.hpp"

#include <cstddef>

namespace noteahead {

//! Column-constrained simulated annealing layout optimizer for Audio Overview.
//! Reorders node rows within each column band (keeping signal-flow columns intact and
//! SubMixers above SendEffects) to minimize wire crossings, vertical wire distance,
//! and intermediate box overlaps.
namespace AudioOverviewLayoutOptimizer {

struct OptimizationInfo
{
    double initialCost { 0.0 };
    double finalCost { 0.0 };
    size_t acceptedMoves { 0 };
};

OptimizationInfo optimize(AudioOverviewService::Graph & graph);

} // namespace AudioOverviewLayoutOptimizer

} // namespace noteahead

#endif // AUDIO_OVERVIEW_LAYOUT_OPTIMIZER_HPP
