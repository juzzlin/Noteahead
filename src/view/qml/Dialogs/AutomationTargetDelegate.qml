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
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Universal 2.15

//! An entry of a target combo box, as the default delegate draws it, with the targets of the track
//! the list is about in the accent colour. See PropertyService::targetsOfPort().
ItemDelegate {
    required property string modelData
    required property int index
    required property ComboBox comboBox
    //! Whether the entry is one of the track's targets
    property bool activeTrackTarget: false
    width: ListView.view ? ListView.view.width : comboBox.width
    text: modelData
    font: comboBox.font
    highlighted: comboBox.highlightedIndex === index
    hoverEnabled: comboBox.hoverEnabled
    Universal.foreground: activeTrackTarget ? themeService.accentColor : comboBox.Universal.foreground
}
