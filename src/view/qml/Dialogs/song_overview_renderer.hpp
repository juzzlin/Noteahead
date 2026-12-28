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

#ifndef SONG_OVERVIEW_RENDERER_HPP
#define SONG_OVERVIEW_RENDERER_HPP

#include "../../../application/service/song_overview_builder.hpp"

#include <QColor>
#include <QList>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QVariantMap>

#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace noteahead {

class SongOverviewController;

//! Paints the Song Overview: a lane per track, the song's timeline running across them in play
//! order, each lane's notes as a piano roll, and the play order as a strip of pattern blocks on top.
//!
//! Content coordinates put the track names in a column at the left and the strip in a band at the
//! top; both stay in place while the rest scrolls, the way a spreadsheet freezes its headers. Only
//! what is in view is painted: the item is as large as its view and is told how far the view has
//! scrolled, so a long song does not become a texture of tens of thousands of pixels. Everything
//! that moves during playback (the playhead, the active position) is QML laid over it, placed
//! through songLineX(), so that playing never repaints the notes.
class SongOverviewRenderer : public QQuickPaintedItem
{
    Q_OBJECT

    Q_PROPERTY(QObject * controller READ controller WRITE setController NOTIFY controllerChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY accentColorChanged)
    //! What the editor draws its audio clips in.
    Q_PROPERTY(QColor audioClipColor READ audioClipColor WRITE setAudioClipColor NOTIFY audioClipColorChanged)
    //! Whether the automations are drawn over the notes.
    Q_PROPERTY(bool automationsVisible READ automationsVisible WRITE setAutomationsVisible NOTIFY automationsVisibleChanged)
    //! The palette the editor draws its automation curves in, picked from by a curve's colorIndex.
    Q_PROPERTY(QVariantList automationCurveColors READ automationCurveColors WRITE setAutomationCurveColors NOTIFY automationCurveColorsChanged)
    //! The palette the editor colours its tracks with, picked from by track index as the editor does.
    Q_PROPERTY(QVariantList trackColors READ trackColors WRITE setTrackColors NOTIFY trackColorsChanged)
    //! How far the view has scrolled: the content point at the item's top left.
    Q_PROPERTY(qreal scrollX READ scrollX WRITE setScrollX NOTIFY scrollChanged)
    Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY scrollChanged)
    //! The active position, whose block in the strip is tinted. Changes once per position, not per
    //! line, so it is painted here rather than laid over the text.
    Q_PROPERTY(int activeRow READ activeRow WRITE setActiveRow NOTIFY activeRowChanged)

    //! Set by the view: lanes grow to fill it when there are few tracks, within the limits below.
    Q_PROPERTY(qreal laneHeight READ laneHeight WRITE setLaneHeight NOTIFY layoutChanged)
    //! The track indices in focus: only their lanes are shown, each tall enough to read its notes,
    //! filling the view when they fit in it. Empty shows every lane.
    Q_PROPERTY(QVariantList focusedTracks READ focusedTracks WRITE setFocusedTracks NOTIFY layoutChanged)
    //! The track indices whose focus buttons are lit: the focused ones, and those picked to join them.
    Q_PROPERTY(QVariantList markedTracks READ markedTracks WRITE setMarkedTracks NOTIFY markedTracksChanged)
    Q_PROPERTY(qreal minLaneHeight READ minLaneHeight CONSTANT)
    Q_PROPERTY(qreal maxLaneHeight READ maxLaneHeight CONSTANT)
    Q_PROPERTY(qreal laneSpacing READ laneSpacing CONSTANT)
    //! Set by the view: the zoom. The view fits the song to its width when it can.
    Q_PROPERTY(qreal pixelsPerLine READ pixelsPerLine WRITE setPixelsPerLine NOTIFY layoutChanged)
    Q_PROPERTY(qreal minPixelsPerLine READ minPixelsPerLine CONSTANT)
    Q_PROPERTY(qreal maxPixelsPerLine READ maxPixelsPerLine CONSTANT)

    //! The frozen track column and play order strip.
    Q_PROPERTY(qreal trackColumnWidth READ trackColumnWidth CONSTANT)
    Q_PROPERTY(qreal stripHeight READ stripHeight CONSTANT)

    Q_PROPERTY(qreal contentWidth READ contentWidth NOTIFY layoutChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY layoutChanged)
    //! The song's length in lines, so the view can work out what fits.
    Q_PROPERTY(qreal totalLines READ totalLines NOTIFY totalLinesChanged)
    //! Set by the view while the selection is dragged: where it would go, in semitones, drawn as
    //! an outline over each selected note.
    Q_PROPERTY(int selectionShift READ selectionShift WRITE setSelectionShift NOTIFY selectionShiftChanged)

public:
    explicit SongOverviewRenderer(QQuickItem * parent = nullptr);

    QObject * controller() const;
    void setController(QObject * controller);

    QColor accentColor() const;
    void setAccentColor(const QColor & color);

    QColor audioClipColor() const;
    void setAudioClipColor(const QColor & color);

    bool automationsVisible() const;
    void setAutomationsVisible(bool visible);

    QVariantList automationCurveColors() const;
    void setAutomationCurveColors(const QVariantList & colors);
    QVariantList trackColors() const;
    void setTrackColors(const QVariantList & colors);

    qreal scrollX() const;
    void setScrollX(qreal scrollX);
    qreal scrollY() const;
    void setScrollY(qreal scrollY);

    int activeRow() const;
    void setActiveRow(int activeRow);

    qreal laneHeight() const;
    void setLaneHeight(qreal laneHeight);
    qreal minLaneHeight() const;
    qreal maxLaneHeight() const;
    qreal laneSpacing() const;

    QVariantList focusedTracks() const;
    void setFocusedTracks(const QVariantList & tracks);
    QVariantList markedTracks() const;
    void setMarkedTracks(const QVariantList & tracks);

    qreal pixelsPerLine() const;
    void setPixelsPerLine(qreal pixelsPerLine);
    qreal minPixelsPerLine() const;
    qreal maxPixelsPerLine() const;

    qreal trackColumnWidth() const;
    qreal stripHeight() const;
    qreal contentWidth() const;
    qreal contentHeight() const;
    qreal totalLines() const;

    int selectionShift() const;
    void setSelectionShift(int semitones);

    //! The content x of @p songLine on the timeline, and the content y of @p lane's top: the lane
    //! is the track's position in the overview, and a hidden one's top is its next shown one's.
    Q_INVOKABLE qreal songLineX(double songLine) const;
    Q_INVOKABLE qreal laneY(int lane) const;
    //! The content y of the middle of @p pitch's bar in @p lane.
    Q_INVOKABLE qreal pitchY(int lane, int pitch) const;

    //! What is under view point (@p x, @p y): SongOverviewController::targetAt()'s map, plus row
    //! and lane, and for a note its bar as barX, barY, barWidth and barHeight in content coordinates, as for an audio clip.
    //! On a track's name: valid, isTrack and track, and isFocusButton on its focus button. With @p includeCurves, a drawn automation curve
    //! near the point comes first: valid, isCurve, curveKind, automationId, comment, controller (-1
    //! for none), parameter, trackName, row and lane.
    Q_INVOKABLE QVariantMap hitTest(qreal x, qreal y, bool includeCurves = false) const;

    //! Selects the notes whose bars reach into the view rectangle between (@p x1, @p y1) and
    //! (@p x2, @p y2), in the lanes shown: in place of the selection or, with @p extend, as well as it.
    Q_INVOKABLE void selectRect(qreal x1, qreal y1, qreal x2, qreal y2, bool extend);

    //! Draws the automation of @p kind and @p automationId thicker, wherever it is drawn; a negative
    //! @p kind draws none so.
    Q_INVOKABLE void setHoveredCurve(int kind, qint64 automationId);

    //! The colour of the track shown at @p trackPosition: the editor's colour for its track.
    Q_INVOKABLE QColor trackColor(int trackPosition) const;

    void paint(QPainter * painter) override;

signals:
    void controllerChanged();
    void accentColorChanged();
    void audioClipColorChanged();
    void automationsVisibleChanged();
    void automationCurveColorsChanged();
    void trackColorsChanged();
    void scrollChanged();
    void activeRowChanged();
    void layoutChanged();
    void markedTracksChanged();
    //! Apart from layoutChanged(), which setting the zoom emits: the zoom is bound to this.
    void totalLinesChanged();
    void selectionShiftChanged();

protected:
    void geometryChange(const QRectF & newGeometry, const QRectF & oldGeometry) override;

private:
    struct PitchScale
    {
        double top { 0.0 };
        double pixelsPerSemitone { 1.0 };
        int lowest { 0 };
        int highest { 0 };
    };

    //! Where a shown lane is, in content coordinates.
    struct LaneGeometry
    {
        double top { 0.0 };
        double height { 0.0 };
    };

    //! A lane per track position: where it is, or none if it is hidden.
    using LaneLayout = std::vector<std::optional<LaneGeometry>>;

    LaneLayout laneLayout() const;
    //! The shown lane at content y @p contentY, if any.
    std::optional<size_t> laneAt(const LaneLayout & layout, double contentY) const;
    bool isFocused(size_t lane) const;
    //! The top of the band of a track's cell its focus button and name are in.
    double headerTop(const LaneGeometry & geometry) const;
    QRectF focusButtonRect(const LaneGeometry & geometry) const;

    //! Where pitches land in the lane at @p lane, laid out as @p geometry.
    PitchScale pitchScale(size_t lane, const LaneGeometry & geometry) const;
    //! Where @p note of the row starting at @p rowStart is drawn, @p semitoneShift semitones up.
    QRectF noteBar(const SongOverview::Note & note, double rowStart, const PitchScale & scale, int semitoneShift = 0) const;
    //! Marks @p bar as selected, and outlines where the selection's drag would put it.
    void paintSelectedNote(QPainter * painter, const SongOverview::Note & note, double rowStart, const PitchScale & scale, const QRectF & bar) const;

    void paintStrip(QPainter * painter) const;
    void paintTrackColumn(QPainter * painter) const;
    void paintFocusButton(QPainter * painter, const QRectF & rect, bool marked) const;
    void paintLanes(QPainter * painter) const;
    //! What @p row mutes of @p track's lane, over its @p block: a muted track hatched and labelled,
    //! a muted column marked along the top with its number.
    void paintPositionMutes(QPainter * painter, const SongOverview::Row & row, size_t track, const QRectF & block, bool trackMuted) const;
    //! Where @p clip of the row starting at @p rowStart is drawn: across the part of the lane its column has.
    QRectF clipRect(const SongOverview::Clip & clip, const SongOverview::Track & track, double rowStart, const LaneGeometry & geometry) const;
    //! The clips of @p track in @p row, under its notes.
    void paintClips(QPainter * painter, const SongOverview::Row & row, const std::vector<SongOverview::Clip> & clips, const SongOverview::Track & track, const LaneGeometry & geometry) const;
    //! The curves of @p track in the row starting at @p rowStart, over the lane at @p top.
    void paintCurves(QPainter * painter, const std::vector<SongOverview::Curve> & curves, size_t track, double rowStart, const LaneGeometry & geometry, double firstLine, double lastLine) const;
    //! The curve of the lane at @p lane in @p row nearest content point @p point, within reach.
    const SongOverview::Curve * curveAt(size_t row, size_t lane, const LaneGeometry & geometry, QPointF point) const;

    QPointer<SongOverviewController> m_controller;
    QColor m_accentColor { "#ffaa00" };
    QColor m_audioClipColor { "#4fa3c7" };
    bool m_automationsVisible { true };
    QList<QColor> m_automationCurveColors;
    QList<QColor> m_trackColors;
    std::optional<std::pair<int, uint64_t>> m_hoveredCurve;
    qreal m_scrollX { 0.0 };
    qreal m_scrollY { 0.0 };
    int m_activeRow { -1 };
    qreal m_laneHeight { 60.0 };
    std::set<size_t> m_focusedTracks;
    std::set<size_t> m_markedTracks;
    qreal m_pixelsPerLine { 4.0 };
    int m_selectionShift { 0 };
};

} // namespace noteahead

#endif // SONG_OVERVIEW_RENDERER_HPP
