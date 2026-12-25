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

#ifndef UI_KEYS_HPP
#define UI_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

// How many note columns the editor shows side by side at most. Narrow editors show fewer,
// down to minVisibleUnitCount(), so that the track headers stay readable.
quint64 defaultVisibleUnitCount();
quint64 minVisibleUnitCount();

//! The Performance Panel's height until it is resized, in pixels.
int defaultPerformancePanelHeight();

//! Minutes without input or playback after which the session timer stops counting.
constexpr int defaultIdleTimeoutMinutes()
{
    return 5;
}

constexpr int minIdleTimeoutMinutes()
{
    return 1;
}

constexpr int maxIdleTimeoutMinutes()
{
    return 60;
}

//! Which reading the Mixer's OUT region shows on every strip: an id from the view list in
//! OutputMeter.qml, stored as a string rather than an index so that reordering that list cannot
//! silently change what an existing installation shows. "level" is the unweighted post-fader level,
//! which is the one that answers headroom and energy; "loudness" is the K-weighted LUFS reading.
QString defaultMixerOutputMeterView();

constexpr float uiInternalScaling()
{
    return 1000.0f;
}

//! How automations are drawn over the tracker lines.
//!
//! Curve plots each automation as its own vertical trace across the column, value on the horizontal
//! axis; Tint is the older single blended background colour per line.
enum class AutomationDisplayMode
{
    Tint = 0,
    Curve = 1
};

constexpr int defaultAutomationDisplayMode()
{
    return static_cast<int>(AutomationDisplayMode::Curve);
}

//! How the per-column volume meter is drawn in the tracker.
//!
//! Gradient is the continuous red/yellow/green bar; Lines is a ladder of thin accent-coloured
//! rungs in the same footprint.
enum class VolumeMeterStyle
{
    Gradient = 0,
    Lines = 1
};

constexpr int defaultVolumeMeterStyle()
{
    return static_cast<int>(VolumeMeterStyle::Gradient);
}

//! How the notes played are drawn in the bottom bar.
//!
//! Gradient colours each note by its pitch, red through yellow to green; Accent draws them all in
//! the accent color.
enum class NoteAnimationStyle
{
    Gradient = 0,
    Accent = 1
};

constexpr int defaultNoteAnimationStyle()
{
    return static_cast<int>(NoteAnimationStyle::Accent);
}

//! Width of an automation curve in the tracker, in tenths of a pixel. Stored as tenths because the
//! useful range is finer than a whole pixel, matching how the render settings store their level.
constexpr int defaultAutomationCurveThicknessTenths()
{
    return 15;
}

//! What a Performance Panel element shows. Saved in projects: never rename.
namespace PanelElementType {

QString xyPad();
QString rta();
QString lufsMeter();
QString dbtpMeter();
QString stereoFieldMeter();
QString magicMaster();
QString masterStereoMeter();
QString masterSourceId();

} // namespace PanelElementType

} // namespace noteahead::Constants

#endif // UI_KEYS_HPP
