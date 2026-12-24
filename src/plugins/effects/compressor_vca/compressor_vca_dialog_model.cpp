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

#include "compressor_vca_dialog_model.hpp"

#include "compressor_vca.hpp"

#include "../../../common/constants/parameter_keys.hpp"

namespace noteahead {

CompressorVcaDialogModel::CompressorVcaDialogModel(QObject * parent)
  : EffectDialogModel { parent }
{
}

float CompressorVcaDialogModel::reductionDb() const
{
    if (const auto effect { this->effect() }; effect) {
        if (const auto compressor { std::dynamic_pointer_cast<CompressorVca>(effect) }; compressor) {
            return compressor->reductionDb();
        }
    }

    return 0.0f;
}

float CompressorVcaDialogModel::reductionDbL() const
{
    if (const auto effect { this->effect() }; effect) {
        if (const auto compressor { std::dynamic_pointer_cast<CompressorVca>(effect) }; compressor) {
            return compressor->reductionDbL();
        }
    }

    return 0.0f;
}

float CompressorVcaDialogModel::reductionDbR() const
{
    if (const auto effect { this->effect() }; effect) {
        if (const auto compressor { std::dynamic_pointer_cast<CompressorVca>(effect) }; compressor) {
            return compressor->reductionDbR();
        }
    }

    return 0.0f;
}

float CompressorVcaDialogModel::averageReductionDb() const
{
    const auto compressor = std::dynamic_pointer_cast<CompressorVca>(this->effect());
    return compressor ? compressor->averageReductionDb() : 0.0f;
}

void CompressorVcaDialogModel::matchMakeup()
{
    if (const auto compressor = std::dynamic_pointer_cast<CompressorVca>(this->effect()); compressor) {
        setParameterValue(Constants::NahdXml::xmlKeyMakeup(), compressor->makeupMatchPosition());
    }
}

} // namespace noteahead
