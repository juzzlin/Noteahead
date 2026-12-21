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

#include "audio_overview_renderer.hpp"

#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <map>

namespace noteahead {

namespace {

constexpr int KindDevice = 0;
constexpr int KindSubMixer = 1;
constexpr int KindMaster = 2;
constexpr int KindSendEffect = 3;
constexpr int KindModulation = 4;

constexpr int CellSource = 0;
constexpr int CellMeter = 1;
constexpr int CellFader = 2;
constexpr int CellInsert = 3;
constexpr int CellClip = 4;

constexpr int EdgeDirectOut = 0;
constexpr int EdgeSubMixerMember = 1;
constexpr int EdgeSend = 2;
constexpr int EdgeSidechain = 3;
constexpr int EdgeModulation = 4;

constexpr qreal Margin = 18.0;
constexpr qreal RowHeight = 94.0;
constexpr qreal RowGap = 18.0;
constexpr qreal ColumnGap = 52.0;
constexpr qreal HeaderHeight = 38.0;
constexpr qreal CellHeight = 26.0;

constexpr int TitlePixelSize = 14;
constexpr int ChainPixelSize = 12;
constexpr int SmallPixelSize = 11;
constexpr int BadgePixelSize = 10;
constexpr qreal CellGap = 4.0;
constexpr qreal MinCellWidth = 20.0;
constexpr qreal TapRadius = 3.2;
constexpr qreal HeaderPadding = 10.0;
constexpr qreal StripeWidth = 4.5;
constexpr qreal BoxLeftInset = 6.0;
constexpr qreal MinZoom = 0.35;
constexpr qreal MaxZoom = 3.0;

constexpr int DimAlpha = 55;

QColor dimmed(QColor color, bool dim)
{
    if (dim) {
        color.setAlpha(DimAlpha);
    }
    return color;
}

const QColor Background { "#141414" };
const QColor BoxFill { "#222224" };
const QColor BoxFillSubMixer { "#25221c" };
const QColor BoxFillModulation { "#211e29" };
const QColor BoxFillMaster { "#2c2418" };
const QColor BoxBorder { "#3d3d42" };
const QColor CellFill { "#18181a" };
const QColor TextColor { "#dddddd" };
const QColor SubtleText { "#8c8c94" };
const QColor LineColor { "#6e6e78" };
const QColor SubMixerColor { "#d89a3c" };
const QColor SidechainColor { "#38d6e8" };
const QColor ModulationColor { "#b682ff" };
const QColor ClipColor { "#e64b4b" };
const QColor WarnColor { "#e0a444" };

qreal cellWidth(const QFontMetricsF & fm, const QVariantMap & cell)
{
    switch (cell["kind"].toInt()) {
    case CellSource:
    case CellMeter:
    case CellClip:
        return MinCellWidth;
    case CellFader:
        return std::max(MinCellWidth * 2.0, fm.horizontalAdvance("FADER") + 12.0);
    default:
        return std::max(MinCellWidth * 2.0, fm.horizontalAdvance(cell["label"].toString()) + 12.0);
    }
}

qreal dbToBar(float db)
{
    constexpr float floorDb { -60.0f };
    if (db <= floorDb) {
        return 0.0;
    }
    return std::pow(std::clamp(static_cast<double>(db - floorDb) / -floorDb, 0.0, 1.0), 1.25);
}

} // namespace

AudioOverviewRenderer::AudioOverviewRenderer(QQuickItem * parent)
  : QQuickPaintedItem { parent }
{
    setAntialiasing(true);
}

QVariantList AudioOverviewRenderer::nodes() const
{
    return m_nodes;
}

void AudioOverviewRenderer::setNodes(const QVariantList & nodes)
{
    m_nodes = nodes;
    std::ranges::fill(m_edgeLevels, 0.0);
    std::ranges::fill(m_edgeFlashLevels, 0.0);
    updateLayout();
    updateHighlight();
    emit nodesChanged();
    update();
}

QVariantList AudioOverviewRenderer::edges() const
{
    return m_edges;
}

void AudioOverviewRenderer::setEdges(const QVariantList & edges)
{
    m_edges = edges;
    m_edgeLevels.assign(static_cast<size_t>(m_edges.size()), 0.0);
    m_smoothedEdgeLevels.assign(static_cast<size_t>(m_edges.size()), 0.0);
    m_edgeFlashLevels.assign(static_cast<size_t>(m_edges.size()), 0.0);
    updateHighlight();
    emit edgesChanged();
    update();
}

QColor AudioOverviewRenderer::accentColor() const
{
    return m_accentColor;
}

void AudioOverviewRenderer::setAccentColor(const QColor & color)
{
    if (m_accentColor != color) {
        m_accentColor = color;
        emit accentColorChanged();
        update();
    }
}

QVariantList AudioOverviewRenderer::trackColors() const
{
    return m_trackColors;
}

void AudioOverviewRenderer::setTrackColors(const QVariantList & colors)
{
    if (m_trackColors != colors) {
        m_trackColors = colors;
        emit trackColorsChanged();
        update();
    }
}

qreal AudioOverviewRenderer::zoom() const
{
    return m_zoom;
}

void AudioOverviewRenderer::setZoom(qreal zoom)
{
    const qreal clamped { std::clamp(zoom, MinZoom, MaxZoom) };
    if (!qFuzzyCompare(m_zoom, clamped)) {
        m_zoom = clamped;
        rebuildScaledBoxRects();
        emit zoomChanged();
        update();
    }
}

qreal AudioOverviewRenderer::panX() const
{
    return m_panX;
}

void AudioOverviewRenderer::setPanX(qreal panX)
{
    if (!qFuzzyCompare(m_panX, panX)) {
        m_panX = panX;
        emit panChanged();
        update();
    }
}

qreal AudioOverviewRenderer::panY() const
{
    return m_panY;
}

void AudioOverviewRenderer::setPanY(qreal panY)
{
    if (!qFuzzyCompare(m_panY, panY)) {
        m_panY = panY;
        emit panChanged();
        update();
    }
}

int AudioOverviewRenderer::nodeAt(qreal x, qreal y) const
{
    if (m_zoom <= 0.0) {
        return -1;
    }
    const QPointF logical { (x - m_panX) / m_zoom, (y - m_panY) / m_zoom };
    for (int i = static_cast<int>(m_logicalBoxRects.size()) - 1; i >= 0; i--) {
        if (m_logicalBoxRects.at(static_cast<size_t>(i)).contains(logical)) {
            return i;
        }
    }
    return -1;
}

bool AudioOverviewRenderer::showPulses() const
{
    return m_showPulses;
}

void AudioOverviewRenderer::setShowPulses(bool show)
{
    if (m_showPulses != show) {
        m_showPulses = show;
        if (!m_showPulses) {
            std::ranges::fill(m_edgeLevels, 0.0);
            std::ranges::fill(m_edgeFlashLevels, 0.0);
        }
        emit showPulsesChanged();
        update();
    }
}

bool AudioOverviewRenderer::showSidechains() const
{
    return m_showSidechains;
}

void AudioOverviewRenderer::setShowSidechains(bool show)
{
    if (m_showSidechains != show) {
        m_showSidechains = show;
        updateHighlight();
        emit showSidechainsChanged();
        update();
    }
}

bool AudioOverviewRenderer::showModulation() const
{
    return m_showModulation;
}

void AudioOverviewRenderer::setShowModulation(bool show)
{
    if (m_showModulation != show) {
        m_showModulation = show;
        updateHighlight();
        emit showModulationChanged();
        update();
    }
}

bool AudioOverviewRenderer::showCpu() const
{
    return m_showCpu;
}

void AudioOverviewRenderer::setShowCpu(bool show)
{
    if (m_showCpu != show) {
        m_showCpu = show;
        emit showCpuChanged();
        update();
    }
}

QVariantList AudioOverviewRenderer::nodeTelemetry() const
{
    return m_nodeTelemetry;
}

void AudioOverviewRenderer::setNodeTelemetry(const QVariantList & telemetry)
{
    const bool changed { m_nodeTelemetry != telemetry };
    m_nodeTelemetry = telemetry;
    if (changed) {
        emit nodeTelemetryChanged();
        if (!m_showPulses) {
            update();
        }
    }
}

QVariantList AudioOverviewRenderer::edgeTelemetry() const
{
    return m_edgeTelemetry;
}

void AudioOverviewRenderer::setEdgeTelemetry(const QVariantList & telemetry)
{
    m_edgeTelemetry = telemetry;
    emit edgeTelemetryChanged();

    const auto edgeCount { static_cast<size_t>(m_edges.size()) };
    if (m_edgeLevels.size() != edgeCount) {
        m_edgeLevels.assign(edgeCount, 0.0);
    }
    if (m_smoothedEdgeLevels.size() != edgeCount) {
        m_smoothedEdgeLevels.assign(edgeCount, 0.0);
    }
    if (m_edgeFlashLevels.size() != edgeCount) {
        m_edgeFlashLevels.assign(edgeCount, 0.0);
    }

    bool anySignal { false };
    if (m_showPulses) {
        for (int i = 0; i < m_edges.size(); i++) {
            const auto idx { static_cast<size_t>(i) };
            const qreal level { i < m_edgeTelemetry.size() ? std::clamp(m_edgeTelemetry.at(i).toReal(), 0.0, 1.0) : 0.0 };

            auto & env { m_edgeLevels[idx] };
            env = std::max(level, env * 0.76);
            if (env < 0.005) {
                env = 0.0;
            }

            auto & smoothed { m_smoothedEdgeLevels[idx] };
            auto & flash { m_edgeFlashLevels[idx] };
            flash *= 0.65;
            if (flash < 0.005) {
                flash = 0.0;
            }
            if (level - smoothed > 0.10 && level > 0.12) {
                flash = std::max(flash, std::clamp(level * 1.15, 0.45, 1.0));
            }
            smoothed = smoothed * 0.72 + level * 0.28;

            if (level > 0.02 || env > 0.02 || flash > 0.02) {
                anySignal = true;
            }
        }
    } else {
        std::ranges::fill(m_edgeLevels, 0.0);
        std::ranges::fill(m_edgeFlashLevels, 0.0);
    }

    if (anySignal || m_hadActiveSignal) {
        m_hadActiveSignal = anySignal;
        update();
    }
}

int AudioOverviewRenderer::hoveredNode() const
{
    return m_hoveredNode;
}

void AudioOverviewRenderer::setHoveredNode(int nodeIndex)
{
    if (m_hoveredNode != nodeIndex) {
        m_hoveredNode = nodeIndex;
        updateHighlight();
        emit hoveredNodeChanged();
        update();
    }
}

void AudioOverviewRenderer::updateHighlight()
{
    m_highlightedNodes.clear();
    m_highlightedEdges.clear();
    if (m_hoveredNode < 0 || m_hoveredNode >= m_nodes.size()) {
        return;
    }

    std::vector<int> queue { m_hoveredNode };
    m_highlightedNodes.insert(m_hoveredNode);
    while (!queue.empty()) {
        const auto node { queue.back() };
        queue.pop_back();
        for (int i = 0; i < m_edges.size(); i++) {
            const auto edge { m_edges.at(i).toMap() };
            if (edge["fromNode"].toInt() != node) {
                continue;
            }
            const auto kind { edge["kind"].toInt() };
            if (kind == EdgeSidechain && !m_showSidechains) {
                continue;
            }
            if (kind == EdgeModulation && !m_showModulation) {
                continue;
            }
            m_highlightedEdges.insert(i);
            const auto to { edge["toNode"].toInt() };
            m_highlightedNodes.insert(to);
            // Only audio flow propagates downstream transitively; sidechains and modulations
            // highlight their direct target without lighting every downstream path from there.
            if (kind != EdgeSidechain && kind != EdgeModulation) {
                queue.push_back(to);
            }
        }
    }
}

QVariantList AudioOverviewRenderer::boxRects() const
{
    return m_boxRects;
}

qreal AudioOverviewRenderer::contentWidth() const
{
    return m_logicalWidth * m_zoom;
}

qreal AudioOverviewRenderer::contentHeight() const
{
    return m_logicalHeight * m_zoom;
}

qreal AudioOverviewRenderer::logicalWidth() const
{
    return m_logicalWidth;
}

qreal AudioOverviewRenderer::logicalHeight() const
{
    return m_logicalHeight;
}

QColor AudioOverviewRenderer::trackColor(int trackIndex) const
{
    if (trackIndex < 0 || m_trackColors.isEmpty()) {
        return LineColor;
    }
    const QColor c { m_trackColors.at(trackIndex % m_trackColors.size()).value<QColor>() };
    return c.isValid() ? c : LineColor;
}

QColor AudioOverviewRenderer::nodePrimaryColor(const QVariantMap & node) const
{
    const auto kind { node["kind"].toInt() };
    if (kind == KindMaster || kind == KindSendEffect) {
        return m_accentColor;
    }
    if (kind == KindSubMixer) {
        return SubMixerColor;
    }
    if (kind == KindModulation) {
        return ModulationColor;
    }
    const auto trackIndices { node["trackIndices"].toList() };
    if (!trackIndices.isEmpty()) {
        return trackColor(trackIndices.first().toInt());
    }
    return LineColor;
}

QString AudioOverviewRenderer::titleText(const QVariantMap & node) const
{
    const auto kind { node["kind"].toInt() };
    return kind == KindDevice || kind == KindSubMixer || kind == KindModulation
      ? QString { "%1  %2" }.arg(node["slot"].toInt() + 1).arg(node["name"].toString())
      : node["name"].toString();
}

QString AudioOverviewRenderer::notesText(const QVariantMap & node) const
{
    const auto kind { node["kind"].toInt() };
    QStringList notes;
    if (const auto tracks { node["trackNames"].toString() }; !tracks.isEmpty()) {
        notes << tracks;
    } else if (kind == KindModulation) {
        if (const auto typeName { node["typeName"].toString() }; !typeName.isEmpty()) {
            notes << typeName;
        }
    }
    if (node["faderPostInserts"].toBool()) {
        notes << tr("fader post-inserts");
    }
    if (node["sendPreFader"].toBool()) {
        notes << tr("sends pre-fader");
    }
    return notes.join(" · ");
}

void AudioOverviewRenderer::rebuildScaledBoxRects()
{
    m_boxRects.clear();
    m_boxRects.reserve(static_cast<qsizetype>(m_logicalBoxRects.size()));
    for (const auto & r : m_logicalBoxRects) {
        QVariantMap rect;
        rect["x"] = r.x() * m_zoom;
        rect["y"] = r.y() * m_zoom;
        rect["width"] = r.width() * m_zoom;
        rect["height"] = r.height() * m_zoom;
        m_boxRects.append(rect);
    }
    emit boxRectsChanged();
}

void AudioOverviewRenderer::updateLayout()
{
    m_logicalBoxRects.clear();
    m_logicalWidth = 0.0;
    m_logicalHeight = 0.0;

    QFont chainFont;
    chainFont.setPixelSize(ChainPixelSize);
    const QFontMetricsF fm { chainFont };

    QFont titleFont;
    titleFont.setPixelSize(TitlePixelSize);
    titleFont.setBold(true);
    const QFontMetricsF titleFm { titleFont };
    QFont smallFont;
    smallFont.setPixelSize(SmallPixelSize);
    const QFontMetricsF smallFm { smallFont };

    std::map<int, qreal> columnWidth;
    std::vector<qreal> nodeWidth(static_cast<size_t>(m_nodes.size()), 0.0);
    for (int i = 0; i < m_nodes.size(); i++) {
        const auto node { m_nodes.at(i).toMap() };
        const auto kind { node["kind"].toInt() };
        const auto chain { node["chain"].toList() };
        qreal width { BoxLeftInset + 2.0 * CellGap };
        const bool drawChain { kind != KindModulation && (kind != KindSendEffect || chain.size() > 1) };
        if (drawChain) {
            for (const auto & cellVariant : chain) {
                width += cellWidth(fm, cellVariant.toMap()) + CellGap;
            }
        }
        // Leave room on the right for CPU/mute badges and on the left for track color dots.
        const qreal dotsExtra { !node["trackIndices"].toList().isEmpty() || !node["memberTrackIndices"].toList().isEmpty() ? 22.0 : 0.0 };
        width = std::max(width, BoxLeftInset + titleFm.horizontalAdvance(titleText(node)) + 2.0 * HeaderPadding + 52.0);
        width = std::max(width, BoxLeftInset + smallFm.horizontalAdvance(notesText(node)) + 2.0 * HeaderPadding + dotsExtra);
        if (const int padFx { node["padEffectCount"].toInt() }; padFx > 0) {
            width = std::max(width, BoxLeftInset + 160.0);
        }
        width = std::max(width, 148.0);
        nodeWidth[static_cast<size_t>(i)] = width;
        const auto column { node["column"].toInt() };
        columnWidth[column] = std::max(columnWidth.contains(column) ? columnWidth[column] : 0.0, width);
    }

    std::map<int, qreal> columnX;
    qreal x { Margin };
    for (const auto & [column, width] : columnWidth) {
        columnX[column] = x;
        x += width + ColumnGap;
    }
    m_logicalWidth = std::max(0.0, x - ColumnGap + Margin);

    for (int i = 0; i < m_nodes.size(); i++) {
        const auto node { m_nodes.at(i).toMap() };
        const auto column { node["column"].toInt() };
        const auto row { node["row"].toInt() };
        const qreal boxY { Margin + static_cast<qreal>(row) * (RowHeight + RowGap) };
        m_logicalBoxRects.emplace_back(columnX.contains(column) ? columnX[column] : Margin,
                                       boxY,
                                       nodeWidth[static_cast<size_t>(i)],
                                       RowHeight);
        m_logicalHeight = std::max(m_logicalHeight, boxY + RowHeight + Margin);
    }

    rebuildScaledBoxRects();
}

void AudioOverviewRenderer::paint(QPainter * painter)
{
    painter->fillRect(boundingRect(), Background);
    if (m_nodes.isEmpty() || static_cast<int>(m_logicalBoxRects.size()) != m_nodes.size()) {
        return;
    }

    painter->save();
    painter->translate(m_panX, m_panY);
    painter->scale(m_zoom, m_zoom);

    QFont titleFont;
    titleFont.setPixelSize(TitlePixelSize);
    titleFont.setBold(true);
    QFont chainFont;
    chainFont.setPixelSize(ChainPixelSize);
    QFont smallFont;
    smallFont.setPixelSize(SmallPixelSize);
    QFont badgeFont;
    badgeFont.setPixelSize(BadgePixelSize);
    badgeFont.setBold(true);
    const QFontMetricsF chainFm { chainFont };
    const QFontMetricsF badgeFm { badgeFont };

    const auto rectOf = [&](int index) {
        return m_logicalBoxRects.at(static_cast<size_t>(index));
    };

    const auto cellX = [&](int nodeIndex, int cellIndex) {
        const auto box { rectOf(nodeIndex) };
        const auto chain { m_nodes.at(nodeIndex).toMap()["chain"].toList() };
        qreal cursor { box.left() + BoxLeftInset + CellGap };
        for (int i = 0; i < chain.size() && i < cellIndex; i++) {
            cursor += cellWidth(chainFm, chain.at(i).toMap()) + CellGap;
        }
        return std::min(cursor, box.right());
    };

    const auto cellCenterX = [&](int nodeIndex, int cellIndex) {
        const auto box { rectOf(nodeIndex) };
        const auto chain { m_nodes.at(nodeIndex).toMap()["chain"].toList() };
        if (cellIndex < 0 || cellIndex >= chain.size()) {
            return box.center().x();
        }
        qreal cursor { box.left() + BoxLeftInset + CellGap };
        for (int i = 0; i < cellIndex; i++) {
            cursor += cellWidth(chainFm, chain.at(i).toMap()) + CellGap;
        }
        const qreal w { cellWidth(chainFm, chain.at(cellIndex).toMap()) };
        return std::min(cursor + w * 0.5, box.right() - 6.0);
    };

    const auto nodeTel = [&](int nodeIndex) {
        return nodeIndex >= 0 && nodeIndex < m_nodeTelemetry.size() ? m_nodeTelemetry.at(nodeIndex).toMap() : QVariantMap {};
    };

    // --- edges first, so the boxes sit on top of them -------------------------------------------
    const bool hovering { m_hoveredNode >= 0 };

    for (int edgeIndex = 0; edgeIndex < m_edges.size(); edgeIndex++) {
        const auto edge { m_edges.at(edgeIndex).toMap() };
        const auto kind { edge["kind"].toInt() };
        if (kind == EdgeSidechain && !m_showSidechains) {
            continue;
        }
        if (kind == EdgeModulation && !m_showModulation) {
            continue;
        }

        const auto from { edge["fromNode"].toInt() };
        const auto to { edge["toNode"].toInt() };
        if (from < 0 || to < 0 || from >= m_nodes.size() || to >= m_nodes.size()) {
            continue;
        }

        const bool lit { !hovering || m_highlightedEdges.contains(edgeIndex) };
        const auto fromBox { rectOf(from) };
        const auto toBox { rectOf(to) };
        const bool isSend { kind == EdgeSend };
        const bool isSidechain { kind == EdgeSidechain };
        const bool isModulation { kind == EdgeModulation };

        const auto edgeIdx { static_cast<size_t>(edgeIndex) };
        const qreal activeLevel { m_showPulses && edgeIdx < m_edgeLevels.size() ? m_edgeLevels[edgeIdx] : 0.0 };
        const qreal flashLevel { m_showPulses && edgeIdx < m_edgeFlashLevels.size() ? m_edgeFlashLevels[edgeIdx] : 0.0 };
        const qreal flashStrength { std::clamp(activeLevel * 0.75 + flashLevel * 0.65, 0.0, 1.0) };

        QPointF start { fromBox.right(), fromBox.center().y() };
        QPointF end { toBox.left(), toBox.center().y() };
        QPolygonF arrow;

        if (isSend) {
            start = QPointF { cellX(from, edge["tapCellIndex"].toInt()), fromBox.bottom() };
            arrow = QPolygonF { { end, end + QPointF { -6.0, -3.5 }, end + QPointF { -6.0, 3.5 } } };
        } else if (isSidechain || isModulation) {
            const int targetCell { edge["targetCellIndex"].toInt() };
            if (isSidechain) {
                start = QPointF { fromBox.right(), fromBox.bottom() - 14.0 };
            } else {
                start = QPointF { fromBox.right(), fromBox.center().y() };
            }
            if (targetCell >= 0) {
                const bool fromAbove { fromBox.center().y() <= toBox.center().y() };
                const qreal attachY { fromAbove ? toBox.top() : toBox.bottom() };
                end = QPointF { cellCenterX(to, targetCell), attachY };
                const qreal dy { fromAbove ? -6.0 : 6.0 };
                arrow = QPolygonF { { end, end + QPointF { -3.5, dy }, end + QPointF { 3.5, dy } } };
            } else {
                end = QPointF { toBox.left(), toBox.center().y() + (isModulation ? -10.0 : 10.0) };
                arrow = QPolygonF { { end, end + QPointF { -6.0, -3.5 }, end + QPointF { -6.0, 3.5 } } };
            }
        } else {
            arrow = QPolygonF { { end, end + QPointF { -6.0, -3.5 }, end + QPointF { -6.0, 3.5 } } };
        }

        QColor wireColor { LineColor };
        qreal baseWidth { 1.5 };
        if (isSend) {
            wireColor = m_accentColor;
            baseWidth = edge["isPadSend"].toBool() ? 1.25 : 1.05;
        } else if (isSidechain) {
            wireColor = SidechainColor;
            baseWidth = 1.2;
        } else if (isModulation) {
            wireColor = ModulationColor;
            baseWidth = 1.2;
        } else if (kind == EdgeDirectOut && m_nodes.at(from).toMap()["kind"].toInt() == KindSendEffect) {
            wireColor = m_accentColor;
            baseWidth = 1.2;
        } else {
            wireColor = nodePrimaryColor(m_nodes.at(from).toMap());
            wireColor.setAlpha(190);
        }

        if (hovering && lit) {
            wireColor = (isSidechain || isModulation) ? wireColor : m_accentColor;
            baseWidth += 0.9;
        }

        const qreal liveWidth { baseWidth + activeLevel * 1.6 + flashLevel * 1.2 };
        QColor strokeColor { dimmed(wireColor, hovering && !lit) };
        const bool flashWire { !(hovering && !lit) && m_showPulses && flashStrength > 0.03 };
        if (flashWire) {
            const QColor litBase { strokeColor.lighter(100 + static_cast<int>(activeLevel * 45.0)) };
            const qreal whiteMix { std::clamp(flashLevel * 0.55, 0.0, 0.65) };
            strokeColor = QColor::fromRgbF(
              litBase.redF() + (1.0 - litBase.redF()) * whiteMix,
              litBase.greenF() + (1.0 - litBase.greenF()) * whiteMix,
              litBase.blueF() + (1.0 - litBase.blueF()) * whiteMix,
              std::clamp(0.68 + flashStrength * 0.32, 0.68, 1.0));
        } else if ((isSidechain || isModulation) && !(hovering && lit)) {
            strokeColor.setAlpha(hovering ? DimAlpha : 155);
        }

        QPainterPath path;
        path.moveTo(start);
        if (isSend) {
            const qreal drop { std::max(start.y() + 18.0, end.y()) };
            path.lineTo(start.x(), drop);
            path.lineTo(end.x() - 10.0, drop);
            path.lineTo(end.x() - 10.0, end.y());
            path.lineTo(end);
        } else if (isSidechain || isModulation) {
            const int targetCell { edge["targetCellIndex"].toInt() };
            if (targetCell >= 0) {
                const qreal ctrlY { end.y() + (fromBox.center().y() <= toBox.center().y() ? -38.0 : 38.0) };
                path.cubicTo(QPointF { start.x() + 36.0, start.y() }, QPointF { end.x(), ctrlY }, end);
            } else {
                const qreal mid { (start.x() + end.x()) * 0.5 };
                const qreal bow { isModulation ? -18.0 : 18.0 };
                path.cubicTo(QPointF { mid, start.y() + bow }, QPointF { mid, end.y() + bow }, end);
            }
        } else {
            const qreal mid { (start.x() + end.x()) * 0.5 };
            path.cubicTo(QPointF { mid, start.y() }, QPointF { mid, end.y() }, end);
        }

        if (flashWire) {
            QColor glowColor { wireColor.lighter(135) };
            glowColor.setAlpha(std::clamp(static_cast<int>((activeLevel * 0.24 + flashLevel * 0.34) * 255.0), 0, 145));
            QPen glowPen { glowColor, liveWidth + 3.5 + flashLevel * 2.5 };
            glowPen.setCapStyle(Qt::RoundCap);
            glowPen.setJoinStyle(Qt::RoundJoin);
            painter->setPen(glowPen);
            painter->drawPath(path);
        }

        QPen pen { strokeColor, liveWidth };
        if (isSidechain) {
            pen.setStyle(Qt::DashLine);
        } else if (isModulation) {
            pen.setStyle(Qt::DotLine);
        }
        painter->setPen(pen);
        painter->drawPath(path);

        painter->setPen(Qt::NoPen);
        painter->setBrush(strokeColor);
        painter->drawPolygon(arrow);
        painter->setBrush(Qt::NoBrush);

        if (isSend) {
            painter->setFont(smallFont);
            painter->setPen(dimmed(m_accentColor, hovering && !lit));
            const auto customLabel { edge["label"].toString() };
            const auto label { !customLabel.isEmpty()
                                 ? customLabel
                                 : QString { "%1%2%" }
                                     .arg(edge["preFader"].toBool() ? "pre " : "")
                                     .arg(static_cast<int>(std::round(edge["amount"].toReal() * 100.0))) };
            painter->drawText(QPointF { start.x() + 4.0, start.y() + 12.0 }, label);
        } else if (isModulation && hovering && lit) {
            if (const auto paramLabel { edge["label"].toString() }; !paramLabel.isEmpty()) {
                painter->setFont(badgeFont);
                painter->setPen(ModulationColor);
                const auto midPt { path.pointAtPercent(0.5) };
                painter->drawText(QPointF { midPt.x() + 4.0, midPt.y() - 4.0 }, paramLabel);
            }
        }
    }

    // --- nodes ----------------------------------------------------------------------------------
    for (int i = 0; i < m_nodes.size(); i++) {
        const auto node { m_nodes.at(i).toMap() };
        const auto tel { nodeTel(i) };
        const auto box { rectOf(i) };
        const auto kind { node["kind"].toInt() };
        const bool lit { !hovering || m_highlightedNodes.contains(i) };
        const bool dim { hovering && !lit };
        const bool muted { !tel.isEmpty() ? tel["muted"].toBool() : node["muted"].toBool() };
        const bool soloSilenced { !tel.isEmpty() ? tel["soloSilenced"].toBool() : node["soloSilenced"].toBool() };
        const bool soloed { !tel.isEmpty() ? tel["soloed"].toBool() : node["soloed"].toBool() };
        const bool inactive { muted || soloSilenced };
        const bool clipping { m_showPulses && !tel.isEmpty() && tel["clipping"].toBool() };
        const float peakDb { !tel.isEmpty() ? tel["peakDb"].toFloat() : -120.0f };
        const double cpuPercent { !tel.isEmpty() ? tel["cpuPercent"].toDouble() : 0.0 };
        const qreal levelNorm { m_showPulses && !inactive ? dbToBar(peakDb) : 0.0 };

        QColor fill { BoxFill };
        if (kind == KindMaster) {
            fill = BoxFillMaster;
        } else if (kind == KindSubMixer) {
            fill = BoxFillSubMixer;
        } else if (kind == KindModulation) {
            fill = BoxFillModulation;
        }
        const QColor primaryCol { nodePrimaryColor(node) };
        const QColor borderCol { clipping ? ClipColor : (i == m_hoveredNode || kind == KindMaster ? m_accentColor : BoxBorder) };
        painter->setPen(QPen { dimmed(borderCol, dim), (i == m_hoveredNode || clipping) ? 1.7 : 1.0 });
        painter->setBrush(dimmed(fill, dim || inactive));
        painter->drawRoundedRect(box, 4.0, 4.0);
        painter->setBrush(Qt::NoBrush);

        // Left track/role color stripe clipped cleanly to box shape
        {
            QPainterPath clipPath;
            clipPath.addRoundedRect(box, 4.0, 4.0);
            painter->save();
            painter->setClipPath(clipPath);
            painter->setPen(Qt::NoPen);
            const auto trackIndices { node["trackIndices"].toList() };
            if (kind == KindDevice && !trackIndices.isEmpty()) {
                const qreal segH { box.height() / static_cast<qreal>(trackIndices.size()) };
                for (int ti = 0; ti < trackIndices.size(); ti++) {
                    painter->setBrush(dimmed(trackColor(trackIndices.at(ti).toInt()), dim || inactive));
                    painter->drawRect(QRectF { box.left(), box.top() + ti * segH, StripeWidth, segH + 0.5 });
                }
            } else {
                painter->setBrush(dimmed(primaryCol, dim || inactive));
                painter->drawRect(QRectF { box.left(), box.top(), StripeWidth, box.height() });
            }
            painter->restore();
        }

        // Top-right CPU / Mute / Solo / Clip badges
        qreal badgeRight { box.right() - HeaderPadding };
        const qreal badgeTop { box.top() + 5.0 };
        const qreal badgeH { 15.0 };
        painter->setFont(badgeFont);

        if (clipping) {
            const qreal r { 4.0 };
            painter->setPen(Qt::NoPen);
            painter->setBrush(dimmed(ClipColor, dim));
            painter->drawEllipse(QPointF { badgeRight - r, badgeTop + badgeH * 0.5 }, r, r);
            badgeRight -= r * 2.0 + 4.0;
        }
        if (m_showCpu && cpuPercent >= 0.1) {
            const auto cpuText { QString { "%1%" }.arg(cpuPercent, 0, 'f', cpuPercent >= 10.0 ? 0 : 1) };
            const qreal bw { badgeFm.horizontalAdvance(cpuText) + 8.0 };
            const QRectF bRect { badgeRight - bw, badgeTop, bw, badgeH };
            const QColor cpuCol { cpuPercent >= 40.0 ? ClipColor : (cpuPercent >= 15.0 ? WarnColor : SubtleText) };
            painter->setPen(QPen { dimmed(BoxBorder, dim), 1.0 });
            painter->setBrush(dimmed(CellFill, dim));
            painter->drawRoundedRect(bRect, 2.0, 2.0);
            painter->setPen(dimmed(cpuCol, dim));
            painter->drawText(bRect, Qt::AlignCenter, cpuText);
            badgeRight -= bw + 4.0;
        }
        if (muted || soloed || soloSilenced) {
            const QString tag { muted ? "M" : (soloed ? "S" : "s") };
            const qreal bw { 15.0 };
            const QRectF bRect { badgeRight - bw, badgeTop, bw, badgeH };
            const QColor tagCol { muted ? ClipColor : (soloed ? m_accentColor : SubtleText) };
            painter->setPen(QPen { dimmed(tagCol, dim), 1.0 });
            painter->setBrush(dimmed(CellFill, dim));
            painter->drawRoundedRect(bRect, 2.0, 2.0);
            painter->setPen(dimmed(tagCol, dim));
            painter->drawText(bRect, Qt::AlignCenter, tag);
            badgeRight -= bw + 4.0;
        }

        const qreal textLeft { box.left() + BoxLeftInset + HeaderPadding };
        painter->setFont(titleFont);
        painter->setPen(dimmed(kind == KindMaster ? m_accentColor : TextColor, dim || inactive));
        painter->drawText(QRectF { textLeft, box.top() + 5.0, std::max(10.0, badgeRight - textLeft), 18.0 },
                          Qt::AlignLeft | Qt::AlignVCenter, titleText(node));

        // Subtitle with track color dots for multi-track devices or SubMixer member dots
        const auto dotsList { kind == KindSubMixer ? node["memberTrackIndices"].toList() : node["trackIndices"].toList() };
        qreal notesLeft { textLeft };
        if (dotsList.size() > 1 || (kind == KindSubMixer && !dotsList.isEmpty())) {
            const qreal dotR { 3.2 };
            const qreal dotY { box.top() + 30.0 };
            painter->setPen(Qt::NoPen);
            for (int di = 0; di < std::min<int>(dotsList.size(), 6); di++) {
                painter->setBrush(dimmed(trackColor(dotsList.at(di).toInt()), dim || inactive));
                painter->drawEllipse(QPointF { notesLeft + dotR, dotY }, dotR, dotR);
                notesLeft += dotR * 2.0 + 3.0;
            }
            notesLeft += 3.0;
            painter->setBrush(Qt::NoBrush);
        }

        painter->setFont(smallFont);
        painter->setPen(dimmed(SubtleText, dim || inactive));
        if (const auto notes { notesText(node) }; !notes.isEmpty()) {
            painter->drawText(QRectF { notesLeft, box.top() + 23.0, std::max(10.0, box.right() - HeaderPadding - notesLeft), 14.0 },
                              Qt::AlignLeft | Qt::AlignVCenter, notes);
        }

        // Pad FX badge when Sampler / Drum Machine has active per-pad inserts
        if (const int padFx { node["padEffectCount"].toInt() }; padFx > 0) {
            const auto fxText { tr("+%1 pad FX").arg(padFx) };
            painter->setFont(badgeFont);
            const qreal bw { badgeFm.horizontalAdvance(fxText) + 8.0 };
            const QRectF fxRect { box.right() - HeaderPadding - bw, box.top() + 22.0, bw, 15.0 };
            painter->setPen(QPen { dimmed(BoxBorder, dim), 1.0 });
            painter->setBrush(dimmed(CellFill, dim));
            painter->drawRoundedRect(fxRect, 2.0, 2.0);
            painter->setPen(dimmed(SubtleText, dim));
            painter->drawText(fxRect, Qt::AlignCenter, fxText);
        }

        // Chain cells (also drawn on SendEffect when sendChainRack adds follow-up effects)
        const auto chain { node["chain"].toList() };
        const bool drawChain { kind != KindModulation && (kind != KindSendEffect || chain.size() > 1) };
        if (drawChain) {
            painter->setFont(chainFont);
            qreal cursor { box.left() + BoxLeftInset + CellGap };
            const qreal chainY { box.top() + HeaderHeight + 5.0 };
            for (const auto & cellVariant : chain) {
                const auto cell { cellVariant.toMap() };
                const auto cellKind { cell["kind"].toInt() };
                const qreal width { cellWidth(chainFm, cell) };
                const QRectF cellRect { cursor, chainY, width, CellHeight };

                if (cellKind == CellMeter || cellKind == CellClip || cellKind == CellSource) {
                    QColor tapCol { cellKind == CellSource ? primaryCol : SubtleText };
                    if (cellKind == CellClip && clipping) {
                        tapCol = ClipColor;
                    }
                    painter->setPen(QPen { dimmed(tapCol, dim), 1.0 });
                    painter->setBrush(dimmed(tapCol, dim));
                    painter->drawEllipse(cellRect.center(), cellKind == CellClip && clipping ? TapRadius + 1.2 : TapRadius, cellKind == CellClip && clipping ? TapRadius + 1.2 : TapRadius);
                    painter->setBrush(Qt::NoBrush);
                } else {
                    const bool isFader { cellKind == CellFader };
                    const bool cellEnabled { cell["enabled"].toBool() };
                    QPen cellPen { dimmed(isFader ? m_accentColor : BoxBorder, dim || !cellEnabled), isFader ? 1.4 : 1.0 };
                    if (!cellEnabled) {
                        cellPen.setStyle(Qt::DashLine);
                    }
                    painter->setPen(cellPen);
                    painter->setBrush(dimmed(CellFill, dim || !cellEnabled));
                    painter->drawRoundedRect(cellRect, 2.0, 2.0);
                    painter->setBrush(Qt::NoBrush);
                    painter->setPen(dimmed(isFader ? m_accentColor : TextColor, dim || !cellEnabled));
                    painter->drawText(cellRect, Qt::AlignCenter,
                                      isFader ? tr("FADER") : cell["label"].toString());
                }

                if (cursor > box.left() + BoxLeftInset + CellGap) {
                    painter->setPen(QPen { dimmed(LineColor, dim), 1.0 });
                    painter->drawLine(QPointF { cursor - CellGap, chainY + CellHeight * 0.5 },
                                      QPointF { cursor, chainY + CellHeight * 0.5 });
                }
                cursor += width + CellGap;
            }
        }

        // Bottom live activity / level bar
        if (m_showPulses && levelNorm > 0.01) {
            const qreal barW { (box.width() - BoxLeftInset - 8.0) * levelNorm };
            const QRectF barRect { box.left() + BoxLeftInset + 4.0, box.bottom() - 4.5, barW, 2.5 };
            QColor barCol { clipping ? ClipColor : primaryCol };
            if (dim) {
                barCol.setAlpha(DimAlpha);
            }
            painter->setPen(Qt::NoPen);
            painter->setBrush(barCol);
            painter->drawRoundedRect(barRect, 1.0, 1.0);
            painter->setBrush(Qt::NoBrush);
        }
    }

    painter->restore();
}

} // namespace noteahead
