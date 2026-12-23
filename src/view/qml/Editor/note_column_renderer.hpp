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

#ifndef NOTE_COLUMN_RENDERER_HPP
#define NOTE_COLUMN_RENDERER_HPP

#include "../../../application/models/note_column_model.hpp"

#include <QColor>
#include <QFont>
#include <QList>
#include <QPointer>
#include <QPolygonF>
#include <QQuickPaintedItem>
#include <QVariantList>
#include <QVariantMap>

#include <optional>
#include <utility>
#include <vector>

class QAbstractListModel;

namespace noteahead {

class NoteColumnRenderer : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QAbstractListModel * model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(double scrollOffset READ scrollOffset WRITE setScrollOffset NOTIFY scrollOffsetChanged)
    Q_PROPERTY(int visibleLines READ visibleLines WRITE setVisibleLines NOTIFY visibleLinesChanged)
    //! See Constants::AutomationDisplayMode. Curve draws each automation as its own vertical trace.
    Q_PROPERTY(int automationDisplayMode READ automationDisplayMode WRITE setAutomationDisplayMode NOTIFY automationDisplayModeChanged)
    //! Width of a drawn automation curve, in tenths of a pixel.
    Q_PROPERTY(int automationCurveThicknessTenths READ automationCurveThicknessTenths WRITE setAutomationCurveThicknessTenths NOTIFY automationCurveThicknessTenthsChanged)
    //! Hue of the edit cursor. Drawn half-transparent, so the note under the cursor stays readable.
    Q_PROPERTY(QColor cursorColor READ cursorColor WRITE setCursorColor NOTIFY cursorColorChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY textColorChanged)
    Q_PROPERTY(QColor textColorEmpty READ textColorEmpty WRITE setTextColorEmpty NOTIFY textColorEmptyChanged)
    Q_PROPERTY(QColor textColorGhost READ textColorGhost WRITE setTextColorGhost NOTIFY textColorGhostChanged)
    //! Colours the automation curves cycle through, so several automations on one column stay apart.
    Q_PROPERTY(QVariantList automationCurveColors READ automationCurveColors WRITE setAutomationCurveColors NOTIFY automationCurveColorsChanged)
    Q_PROPERTY(QColor automationCurveCenterLineColor READ automationCurveCenterLineColor WRITE setAutomationCurveCenterLineColor NOTIFY automationCurveCenterLineColorChanged)
    Q_PROPERTY(QColor audioClipColor READ audioClipColor WRITE setAudioClipColor NOTIFY audioClipColorChanged)
    //! Whether the mouse is over a curve that a click would open
    Q_PROPERTY(bool automationCurveHovered READ automationCurveHovered NOTIFY automationCurveHoveredChanged)

public:
    explicit NoteColumnRenderer(QQuickItem * parent = nullptr);

    //! Contiguous spans of set values as inclusive [first, last] index pairs. A gap where the
    //! automation does not reach breaks the span, so it becomes a gap on screen too.
    //!
    //! A span of one is what a single-line automation collapses to, and also what a longer one
    //! clips to when only its first or last row is on screen. Those cannot be drawn as a polyline,
    //! which is why the runs are named here rather than being drawn as they are found.
    static std::vector<std::pair<size_t, size_t>> valueRuns(const std::vector<std::optional<double>> & values);

    //! The automation curve drawn under @p x, @p y, as { id, kind } with kind the ordinal of
    //! AutomationService::AutomationKind, or an empty map.
    //!
    //! Only in Curve display mode, and only this pattern's curves: the ghosts in the offset areas
    //! belong to a neighbor. The nearest wins where curves cross.
    Q_INVOKABLE QVariantMap automationCurveAt(qreal x, qreal y) const;
    //! The id of the audio clip under @p y, or zero. Only this pattern's clips, as with the curves.
    Q_INVOKABLE quint64 audioClipAt(qreal y) const;
    //! What of that clip a drag from @p y takes hold of, as the ordinal of an AudioClipPart.
    Q_INVOKABLE int audioClipPartAt(qreal y) const;
    //! Highlights the curve under the mouse, repainting only when that changes.
    Q_INVOKABLE void setHoverPosition(qreal x, qreal y);
    Q_INVOKABLE void clearHover();
    bool automationCurveHovered() const;

    QAbstractListModel * model() const;
    void setModel(QAbstractListModel * model);

    double scrollOffset() const;
    void setScrollOffset(double scrollOffset);

    int visibleLines() const;
    void setVisibleLines(int visibleLines);

    int automationDisplayMode() const;
    void setAutomationDisplayMode(int mode);

    int automationCurveThicknessTenths() const;
    void setAutomationCurveThicknessTenths(int tenths);

    QColor cursorColor() const;
    void setCursorColor(const QColor & cursorColor);

    QColor textColor() const;
    void setTextColor(const QColor & textColor);

    QColor textColorEmpty() const;
    void setTextColorEmpty(const QColor & textColorEmpty);

    QColor textColorGhost() const;
    void setTextColorGhost(const QColor & textColorGhost);

    QVariantList automationCurveColors() const;
    void setAutomationCurveColors(const QVariantList & automationCurveColors);

    QColor automationCurveCenterLineColor() const;
    void setAutomationCurveCenterLineColor(const QColor & automationCurveCenterLineColor);

    QColor audioClipColor() const;
    void setAudioClipColor(const QColor & audioClipColor);

    void paint(QPainter * painter) override;

signals:
    void modelChanged();
    void scrollOffsetChanged();
    void visibleLinesChanged();
    void automationDisplayModeChanged();
    void automationCurveThicknessTenthsChanged();
    void cursorColorChanged();
    void textColorChanged();
    void textColorEmptyChanged();
    void textColorGhostChanged();
    void automationCurveColorsChanged();
    void automationCurveCenterLineColorChanged();
    void audioClipColorChanged();
    void automationCurveHoveredChanged();

private:
    QPointer<QAbstractListModel> m_model { nullptr };
    double m_scrollOffset { 0.0 };
    int m_visibleLines { 0 };
    int m_automationDisplayMode { 0 };
    int m_automationCurveThicknessTenths { 15 };
    QColor m_cursorColor { "red" };
    QColor m_textColor { "#ffffff" };
    QColor m_textColorEmpty { "#888888" };
    QColor m_textColorGhost { "#444444" };
    QList<QColor> m_automationCurveColors;
    QColor m_automationCurveCenterLineColor { "#808080" };
    QColor m_audioClipColor { "#4fb3d9" };
    //! Set until the requested full repaint has actually been painted. QQuickPaintedItem keeps a
    //! single dirty rect, so a partial update issued afterwards would silently shrink it to that row.
    bool m_fullRepaintPending { true };

    //! A curve as it is drawn, in pixels: one polyline per run of set values. A run of one is a short
    //! dash across its row, so it is a polyline of two points like any other.
    struct CurveGeometry
    {
        quint64 id { 0 };
        int kind { 0 };
        bool isPitchBend { false };
        bool isGhost { false };
        size_t indexInPattern { 0 };
        std::vector<QPolygonF> runs;
    };

    //! Identifies a curve across repaints: ids are only unique within one kind
    struct CurveKey
    {
        quint64 id { 0 };
        int kind { 0 };
        bool operator==(const CurveKey &) const = default;
    };

    std::optional<CurveKey> m_hoveredCurve;
    std::optional<CurveKey> curveAt(QPointF point) const;
    std::optional<NoteColumnModel::AudioClipRows> findAudioClipAt(qreal y) const;
    void setHoveredCurve(std::optional<CurveKey> curve);

    int startRow() const;
    int endRow() const;
    qreal rowHeight() const;
    qreal curveMargin() const;
    //! What both painting and hit testing work from, so a click lands on exactly what is drawn.
    std::vector<CurveGeometry> automationCurveGeometry(int startRow, int endRow, qreal rowHeight) const;
    void paintAudioClips(QPainter * painter, const std::vector<NoteColumnModel::AudioClipRows> & clips, qreal rowHeight) const;
    void paintAutomationCurves(QPainter * painter, int startRow, int endRow, qreal rowHeight);

    //! Marks the whole column dirty and remembers it until it has been painted.
    void requestFullRepaint();

    //! Repaints only the rows a dataChanged() covers. A cursor move touches one row, so it no
    //! longer costs a repaint and texture upload of the whole column.
    void updateRows(int firstRow, int lastRow);

    QFont m_cachedFont;
    int m_cachedFontPixelSize { -1 };
    //! The font size fitted to the row height and the column width, and what it was fitted to
    int m_fittedPixelSize { 0 };
    int m_fittedRowPixelSize { -1 };
    qreal m_fittedWidth { -1.0 };
    qreal m_cachedCharWidth { 0.0 };
    qreal m_cachedFontAscent { 0.0 };
    qreal m_cachedFontDescent { 0.0 };
    qreal m_cachedFontHeight { 0.0 };
};

} // namespace noteahead

#endif // NOTE_COLUMN_RENDERER_HPP
