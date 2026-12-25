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

#include "ui_keys.hpp"

namespace noteahead::Constants {

quint64 defaultVisibleUnitCount()
{
    return 6;
}

quint64 minVisibleUnitCount()
{
    return 2;
}

int defaultPerformancePanelHeight()
{
    return 180;
}

QString defaultMixerOutputMeterView()
{
    return "level";
}

namespace PanelElementType {

QString xyPad()
{
    return "xyPad";
}

QString rta()
{
    return "rta";
}

QString lufsMeter()
{
    return "lufsMeter";
}

QString dbtpMeter()
{
    return "dbtpMeter";
}

QString stereoFieldMeter()
{
    return "stereoFieldMeter";
}

QString magicMaster()
{
    return "magicMaster";
}

QString masterStereoMeter()
{
    return "masterStereoMeter";
}

QString masterSourceId()
{
    return "master";
}

} // namespace PanelElementType

} // namespace noteahead::Constants
