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

#ifndef DE_ESSER_DIALOG_MODEL_HPP
#define DE_ESSER_DIALOG_MODEL_HPP

#include "../../../view/controllers/effect_dialog_model.hpp"

#include <QVariantList>

namespace noteahead {

class DeEsserDialogModel : public EffectDialogModel
{
    Q_OBJECT

public:
    explicit DeEsserDialogModel(QObject * parent = nullptr);

    //! Attenuation curve at the current reduction and at full Range, in dB (<= 0).
    Q_INVOKABLE QVariantList response(int points) const;
    Q_INVOKABLE QVariantList rangeResponse(int points) const;

    Q_INVOKABLE float reductionDb() const;
    Q_INVOKABLE float reductionDbL() const;
    Q_INVOKABLE float reductionDbR() const;
    Q_INVOKABLE float rangeDb() const;
    Q_INVOKABLE float detectorLevelDb() const;

    //! Non-negative gain reduction (in dB) over the last ~2.5 seconds, oldest first.
    Q_INVOKABLE QVariantList reductionHistory() const;
    //! History tracking runs only while the dialog is visible.
    Q_INVOKABLE void setActive(bool active);
};

} // namespace noteahead

#endif // DE_ESSER_DIALOG_MODEL_HPP
