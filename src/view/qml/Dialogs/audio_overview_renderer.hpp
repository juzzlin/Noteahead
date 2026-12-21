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

#ifndef AUDIO_OVERVIEW_RENDERER_HPP
#define AUDIO_OVERVIEW_RENDERER_HPP

#include <QColor>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVariantList>
#include <QVariantMap>

#include <set>
#include <vector>

namespace noteahead {

//! Paints the song's signal flow: a box per device, its chain drawn left to right in the order the
//! engine runs it, track colors, sends, sidechains, modulation wires, and live signal pulses.
//!
//! Takes the graph already laid out in grid coordinates and only turns it into pixels. The rects it
//! works out are handed back through boxRects() so that QML can put its own mouse areas over them:
//! hit testing stays declarative, where the rest of this application keeps it.
class AudioOverviewRenderer : public QQuickPaintedItem
{
    Q_OBJECT

    Q_PROPERTY(QVariantList nodes READ nodes WRITE setNodes NOTIFY nodesChanged)
    Q_PROPERTY(QVariantList edges READ edges WRITE setEdges NOTIFY edgesChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY accentColorChanged)
    Q_PROPERTY(QVariantList trackColors READ trackColors WRITE setTrackColors NOTIFY trackColorsChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(qreal panX READ panX WRITE setPanX NOTIFY panChanged)
    Q_PROPERTY(qreal panY READ panY WRITE setPanY NOTIFY panChanged)
    Q_PROPERTY(bool showPulses READ showPulses WRITE setShowPulses NOTIFY showPulsesChanged)
    Q_PROPERTY(bool showSidechains READ showSidechains WRITE setShowSidechains NOTIFY showSidechainsChanged)
    Q_PROPERTY(bool showModulation READ showModulation WRITE setShowModulation NOTIFY showModulationChanged)
    Q_PROPERTY(bool showCpu READ showCpu WRITE setShowCpu NOTIFY showCpuChanged)
    Q_PROPERTY(QVariantList nodeTelemetry READ nodeTelemetry WRITE setNodeTelemetry NOTIFY nodeTelemetryChanged)
    Q_PROPERTY(QVariantList edgeTelemetry READ edgeTelemetry WRITE setEdgeTelemetry NOTIFY edgeTelemetryChanged)
    //! Node the pointer is over, or -1. Everything downstream of it is lit and the rest is dimmed,
    //! which is the only way to follow one device through the bundle of lines converging on the
    //! master once a project has a dozen of them.
    Q_PROPERTY(int hoveredNode READ hoveredNode WRITE setHoveredNode NOTIFY hoveredNodeChanged)
    Q_PROPERTY(int hoveredCell READ hoveredCell WRITE setHoveredCell NOTIFY hoveredCellChanged)
    //! One entry per node, in node order: { x, y, width, height }, scaled by zoom. Read-only.
    Q_PROPERTY(QVariantList boxRects READ boxRects NOTIFY boxRectsChanged)
    //! What the graph needs to be drawn in full (scaled by zoom), so the view can scroll cleanly.
    Q_PROPERTY(qreal contentWidth READ contentWidth NOTIFY boxRectsChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY boxRectsChanged)
    Q_PROPERTY(qreal logicalWidth READ logicalWidth NOTIFY boxRectsChanged)
    Q_PROPERTY(qreal logicalHeight READ logicalHeight NOTIFY boxRectsChanged)

public:
    explicit AudioOverviewRenderer(QQuickItem * parent = nullptr);

    QVariantList nodes() const;
    void setNodes(const QVariantList & nodes);

    QVariantList edges() const;
    void setEdges(const QVariantList & edges);

    QColor accentColor() const;
    void setAccentColor(const QColor & color);

    QVariantList trackColors() const;
    void setTrackColors(const QVariantList & colors);

    qreal zoom() const;
    void setZoom(qreal zoom);

    qreal panX() const;
    void setPanX(qreal panX);

    qreal panY() const;
    void setPanY(qreal panY);

    Q_INVOKABLE int nodeAt(qreal x, qreal y) const;
    Q_INVOKABLE QVariantMap hitTest(qreal x, qreal y) const;

    bool showPulses() const;
    void setShowPulses(bool show);

    bool showSidechains() const;
    void setShowSidechains(bool show);

    bool showModulation() const;
    void setShowModulation(bool show);

    bool showCpu() const;
    void setShowCpu(bool show);

    QVariantList nodeTelemetry() const;
    void setNodeTelemetry(const QVariantList & telemetry);

    QVariantList edgeTelemetry() const;
    void setEdgeTelemetry(const QVariantList & telemetry);

    int hoveredNode() const;
    void setHoveredNode(int nodeIndex);

    int hoveredCell() const;
    void setHoveredCell(int cellIndex);

    QVariantList boxRects() const;
    qreal contentWidth() const;
    qreal contentHeight() const;
    qreal logicalWidth() const;
    qreal logicalHeight() const;

    void paint(QPainter * painter) override;

signals:
    void nodesChanged();
    void edgesChanged();
    void accentColorChanged();
    void trackColorsChanged();
    void zoomChanged();
    void panChanged();
    void showPulsesChanged();
    void showSidechainsChanged();
    void showModulationChanged();
    void showCpuChanged();
    void nodeTelemetryChanged();
    void edgeTelemetryChanged();
    void boxRectsChanged();
    void hoveredNodeChanged();
    void hoveredCellChanged();

private:
    struct NoteAnim
    {
        QString text;
        quint64 serial { 0 };
        qreal progress { 0.0 };
    };

    void updateLayout();
    void rebuildScaledBoxRects();
    void updateHighlight();

    QColor trackColor(int trackIndex) const;
    QColor nodePrimaryColor(const QVariantMap & node) const;
    QString titleText(const QVariantMap & node) const;
    QString notesText(const QVariantMap & node) const;

    QVariantList m_nodes;
    QVariantList m_edges;
    std::vector<QRectF> m_logicalBoxRects;
    std::vector<std::vector<QRectF>> m_logicalCellRects;
    QVariantList m_boxRects;
    QColor m_accentColor { "#ffaa00" };
    QVariantList m_trackColors;
    qreal m_zoom { 1.0 };
    qreal m_panX { 0.0 };
    qreal m_panY { 0.0 };
    bool m_showPulses { true };
    bool m_showSidechains { true };
    bool m_showModulation { true };
    bool m_showCpu { true };
    QVariantList m_nodeTelemetry;
    QVariantList m_edgeTelemetry;
    std::vector<qreal> m_edgeLevels;
    std::vector<qreal> m_smoothedEdgeLevels;
    std::vector<qreal> m_edgeFlashLevels;
    bool m_hadActiveSignal { false };
    std::vector<NoteAnim> m_noteAnims;
    bool m_noteAnimsSeeded { false };
    int m_hoveredNode { -1 };
    int m_hoveredCell { -1 };
    std::set<int> m_highlightedNodes;
    std::set<int> m_highlightedEdges;
    qreal m_logicalWidth { 0.0 };
    qreal m_logicalHeight { 0.0 };
};

} // namespace noteahead

#endif // AUDIO_OVERVIEW_RENDERER_HPP
