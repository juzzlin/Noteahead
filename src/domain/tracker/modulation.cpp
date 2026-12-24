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

#include "modulation.hpp"

#include "../../common/constants/project_keys.hpp"

namespace noteahead {

QString ModulationParameters::typeToXmlValue(ModulationType type)
{
    switch (type) {
    case ModulationType::Random:
        return Constants::NahdXml::xmlValueRandom();
    case ModulationType::HalfSine:
        return Constants::NahdXml::xmlValueHalfSine();
    case ModulationType::SineWave:
        break;
    }
    return Constants::NahdXml::xmlValueSineWave();
}

ModulationParameters::ModulationType ModulationParameters::typeFromXmlValue(QStringView value)
{
    if (value == Constants::NahdXml::xmlValueRandom()) {
        return ModulationType::Random;
    }
    if (value == Constants::NahdXml::xmlValueHalfSine()) {
        return ModulationType::HalfSine;
    }
    return ModulationType::SineWave;
}

} // namespace noteahead
