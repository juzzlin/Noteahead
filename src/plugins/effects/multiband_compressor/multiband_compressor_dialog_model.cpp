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

#include "multiband_compressor_dialog_model.hpp"

#include "multiband_compressor.hpp"

#include "../../../common/constants.hpp"

namespace noteahead {

MultibandCompressorDialogModel::MultibandCompressorDialogModel(QObject * parent)
  : EffectDialogModel { parent }
{
}

float MultibandCompressorDialogModel::bandReductionDb(quint32 bandIndex) const
{
    if (const auto effect = this->effect(); effect) {
        if (const auto compressor = std::dynamic_pointer_cast<MultibandCompressor>(effect); compressor) {
            return compressor->bandReductionDb(bandIndex);
        }
    }

    return 0.0f;
}

float MultibandCompressorDialogModel::bandAverageReductionDb(quint32 bandIndex) const
{
    const auto compressor = std::dynamic_pointer_cast<MultibandCompressor>(this->effect());
    return compressor ? compressor->bandAverageReductionDb(bandIndex) : 0.0f;
}

void MultibandCompressorDialogModel::matchBandMakeup(quint32 bandIndex)
{
    if (const auto compressor = std::dynamic_pointer_cast<MultibandCompressor>(this->effect()); compressor && bandIndex < MultibandCompressor::NumBands) {
        setParameterValue(Constants::NahdXml::xmlKeyBandMakeup(bandIndex), compressor->bandMakeupMatchPosition(bandIndex));
    }
}

} // namespace noteahead
