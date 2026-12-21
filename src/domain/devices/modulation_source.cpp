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

#include "modulation_source.hpp"

namespace noteahead {

ModulationSource::~ModulationSource() = default;

std::vector<ModulationSource::TargetReading> ModulationSource::modulationReadings() const
{
    std::vector<TargetReading> readings;
    for (const auto & target : modulationTargets()) {
        readings.push_back({ target, 0.0f });
    }
    return readings;
}

size_t ModulationSource::retargetDeviceModulations(const std::string &, const std::string &, const ParameterResolver &)
{
    return 0;
}

} // namespace noteahead
