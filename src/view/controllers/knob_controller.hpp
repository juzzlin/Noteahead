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

#ifndef KNOB_CONTROLLER_HPP
#define KNOB_CONTROLLER_HPP

#include "../../common/constants/ui_keys.hpp"

#include <QObject>
#include <QString>
#include <QVariant>

namespace noteahead {

class KnobController : public QObject
{
    Q_OBJECT
public:
    explicit KnobController(QObject * parent = nullptr);

    Q_INVOKABLE double map(double value, const QString & type, double min, double max) const;
    Q_INVOKABLE double unmap(double mappedValue, const QString & type, double min, double max) const;
    Q_INVOKABLE QString format(double mappedValue, const QString & type, const QString & suffix, double min = 0, double max = 1) const;

    //! The inverse of format(): turns a typed readout back into a normalized 0..1 knob position.
    //! Returns an invalid QVariant (undefined in QML) when the text carries no number.
    Q_INVOKABLE QVariant parse(const QString & text, const QString & type, const QString & suffix, double min = 0, double max = 1) const;

    Q_INVOKABLE QString bipolarToString(double value, const QString & suffix, double from, double to) const;

    Q_INVOKABLE double mapPan(double value, double from, double to) const;
    Q_INVOKABLE double unmapPan(double value, double from, double to) const;
    Q_INVOKABLE QString panToString(double value, double from, double to) const;

    Q_INVOKABLE double mapTime(double value, double from, double to) const;
    Q_INVOKABLE double unmapTime(double value, double from, double to) const;
    Q_INVOKABLE QString timeToString(double value, const QString & suffix) const;

    Q_INVOKABLE double mapExponential(double value, double min, double max) const;
    Q_INVOKABLE double unmapExponential(double value, double min, double max) const;

    Q_INVOKABLE QString percentageToString(double value, double from = 0, double to = Constants::uiInternalScaling()) const;
    Q_INVOKABLE QString decibelToString(double value, double from = 0, double to = Constants::uiInternalScaling()) const;
    Q_INVOKABLE QString decibelMultiplierToString(double multiplier) const;
    Q_INVOKABLE QString valueToString(double value, const QString & suffix, double from = 0, double to = Constants::uiInternalScaling(), bool isInteger = true) const;
    //! @p forceHz reads the top of the travel as a frequency rather than as Bypass, for a filter
    //! that is not out of the way there.
    Q_INVOKABLE QString frequencyToString(double value, double cutoffHz, bool forceHz) const;
    //! A frequency to as many decimals as it needs: "0.05 Hz", "640 Hz", "2.50 kHz"
    Q_INVOKABLE QString hertzToString(double hz) const;

    Q_INVOKABLE int syncIndex(double value) const;
    Q_INVOKABLE double syncValue(int index) const;
    Q_INVOKABLE QString syncLabel(int index) const;
    Q_INVOKABLE int syncCount() const;

    //! Accumulates a pointer delta (in pixels) onto @p currentValue over @p travelPx,
    //! scaled by @p factor and clamped to [min(from, to), max(from, to)].
    Q_INVOKABLE double stepDragValue(double currentValue, double deltaPx, double travelPx, double from, double to, double factor = 1.0) const;

    //! Maps a pointer coordinate along the slider axis to a value in [min(from, to), max(from, to)].
    Q_INVOKABLE double positionToValue(double posPx, double paddingPx, double handleExtentPx, double availableExtentPx, double from, double to, bool inverted = false) const;
};

} // namespace noteahead

#endif // KNOB_CONTROLLER_HPP
