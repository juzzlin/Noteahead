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
constexpr qreal RowWiringRatio = 0.20;
constexpr qreal RowGap = 18.0 + RowHeight * RowWiringRatio;
constexpr qreal ColumnWiringRatio = 0.20;
constexpr qreal HeaderHeight = 38.0;
constexpr qreal CellHeight = 26.0;
constexpr qreal SendChainCellHeight = 34.0;

constexpr int TitlePixelSize = 14;
constexpr int ChainPixelSize = 12;
constexpr int SmallPixelSize = 11;
constexpr int BadgePixelSize = 10;
constexpr qreal CellGap = 4.0;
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

qreal cellWidth(const QFontMetricsF & fm, const QFontMetricsF & summaryFm, const QVariantMap & cell)
{
    switch (cell["kind"].toInt()) {
    case CellSource:
    case CellMeter:
    case CellClip:
        return 0.0;
    case CellFader:
        return std::max(46.0, fm.horizontalAdvance("FADER") + 12.0);
    default: {
        const qreal labelW { fm.horizontalAdvance(cell["label"].toString()) + 14.0 };
        const auto summary { cell["summary"].toString() };
        const qreal sumW { summary.isEmpty() ? 0.0 : summaryFm.horizontalAdvance(summary) + 14.0 };
        return std::clamp(std::max(labelW, sumW), 44.0, 196.0);
    }
    }
}

qreal cellHeightForNode(int kind)
{
    return kind == KindSendEffect ? SendChainCellHeight : CellHeight;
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
    m_noteAnims.clear();
    m_noteAnimsSeeded = false;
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

QVariantMap AudioOverviewRenderer::hitTest(qreal x, qreal y) const
{
    const int nodeIndex { nodeAt(x, y) };
    int cellIndex { -1 };
    if (nodeIndex >= 0 && m_zoom > 0.0 && static_cast<size_t>(nodeIndex) < m_logicalCellRects.size()) {
        const QPointF logical { (x - m_panX) / m_zoom, (y - m_panY) / m_zoom };
        const auto & cellRects { m_logicalCellRects.at(static_cast<size_t>(nodeIndex)) };
        const auto chain = m_nodes.at(nodeIndex).toMap()["chain"].toList();
        const int count { static_cast<int>(std::min(cellRects.size(), static_cast<size_t>(chain.size()))) };
        for (int ci = 0; ci < count; ci++) {
            if (cellRects.at(static_cast<size_t>(ci)).contains(logical)
                && chain.at(ci).toMap()["kind"].toInt() == CellInsert) {
                cellIndex = ci;
                break;
            }
        }
    }
    return {
        { QStringLiteral("nodeIndex"), nodeIndex },
        { QStringLiteral("cellIndex"), cellIndex },
    };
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

    if (m_noteAnims.size() != static_cast<size_t>(m_nodes.size())) {
        m_noteAnims.assign(static_cast<size_t>(m_nodes.size()), NoteAnim {});
    }

    bool anyNoteAnim { false };
    for (int i = 0; i < m_nodes.size(); i++) {
        const auto tel { i < m_nodeTelemetry.size() ? m_nodeTelemetry.at(i).toMap() : QVariantMap {} };
        const auto note { tel["lastNote"].toString() };
        const quint64 serial { tel["lastNoteSerial"].toULongLong() };
        auto & anim { m_noteAnims[static_cast<size_t>(i)] };
        if (!m_noteAnimsSeeded) {
            anim.serial = serial;
            anim.text = note;
            anim.progress = 0.0;
        } else if (serial > 0 && serial != anim.serial && !note.isEmpty()) {
            anim.serial = serial;
            anim.text = note;
            anim.progress = 1.0;
            anyNoteAnim = true;
        } else if (anim.progress > 0.0) {
            anim.progress = std::max(0.0, anim.progress - 0.065);
            if (anim.progress > 0.0) {
                anyNoteAnim = true;
            }
        }
    }
    m_noteAnimsSeeded = true;

    if (changed) {
        emit nodeTelemetryChanged();
    }
    if (anyNoteAnim || (changed && !m_showPulses)) {
        update();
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

int AudioOverviewRenderer::hoveredCell() const
{
    return m_hoveredCell;
}

void AudioOverviewRenderer::setHoveredCell(int cellIndex)
{
    if (m_hoveredCell != cellIndex) {
        m_hoveredCell = cellIndex;
        emit hoveredCellChanged();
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
    const auto trackIndices = node["trackIndices"].toList();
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
    m_logicalCellRects.clear();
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
    QFont summaryFont;
    summaryFont.setPixelSize(BadgePixelSize);
    const QFontMetricsF summaryFm { summaryFont };

    qreal maxBoxWidth { 0.0 };
    std::map<int, std::pair<int, int>> columnRowRange;
    for (int i = 0; i < m_nodes.size(); i++) {
        const auto node { m_nodes.at(i).toMap() };
        const auto kind { node["kind"].toInt() };
        const auto chain = node["chain"].toList();
        qreal width { BoxLeftInset + CellGap };
        const bool drawChain { kind != KindModulation && (kind != KindSendEffect || chain.size() > 1) };
        if (drawChain) {
            for (const auto & cellVariant : chain) {
                const qreal cw { cellWidth(fm, summaryFm, cellVariant.toMap()) };
                if (cw > 0.0) {
                    width += cw + CellGap;
                }
            }
        } else if (kind == KindSendEffect) {
            if (const auto summary { node["summary"].toString() }; !summary.isEmpty()) {
                width = std::max(width, std::min(260.0, BoxLeftInset + smallFm.horizontalAdvance(summary) + 2.0 * HeaderPadding));
            }
        }
        const qreal noteReserve { (kind == KindDevice || kind == KindSubMixer || kind == KindModulation) ? 44.0 : 0.0 };
        width = std::max(width, BoxLeftInset + titleFm.horizontalAdvance(titleText(node)) + 2.0 * HeaderPadding + 52.0);
        width = std::max(width, BoxLeftInset + smallFm.horizontalAdvance(notesText(node)) + 2.0 * HeaderPadding + noteReserve);
        if (const int padFx { node["padEffectCount"].toInt() }; padFx > 0) {
            width = std::max(width, BoxLeftInset + 180.0);
        }
        width = std::max(width, 148.0);
        maxBoxWidth = std::max(maxBoxWidth, width);
        const auto column { node["column"].toInt() };
        const auto row { node["row"].toInt() };
        if (const auto it { columnRowRange.find(column) }; it != columnRowRange.end()) {
            it->second.first = std::min(it->second.first, row);
            it->second.second = std::max(it->second.second, row);
        } else {
            columnRowRange[column] = { row, row };
        }
    }

    const qreal columnStride { maxBoxWidth * (1.0 + ColumnWiringRatio) };
    const qreal boxInsetX { (columnStride - maxBoxWidth) * 0.5 };
    std::map<int, qreal> columnX;
    qreal x { Margin };
    for (const auto & [column, range] : columnRowRange) {
        (void)range;
        columnX[column] = x + boxInsetX;
        x += columnStride;
    }
    m_logicalWidth = columnRowRange.empty() ? 0.0 : x + Margin;

    std::map<int, qreal> columnHeight;
    qreal maxColumnHeight { 0.0 };
    for (const auto & [column, range] : columnRowRange) {
        const int rows { range.second - range.first + 1 };
        const qreal height { static_cast<qreal>(rows) * RowHeight + static_cast<qreal>(std::max(0, rows - 1)) * RowGap };
        columnHeight[column] = height;
        maxColumnHeight = std::max(maxColumnHeight, height);
    }
    std::map<int, qreal> columnTopY;
    for (const auto & [column, height] : columnHeight) {
        columnTopY[column] = Margin + (maxColumnHeight - height) * 0.5;
    }
    m_logicalHeight = maxColumnHeight > 0.0 ? maxColumnHeight + 2.0 * Margin : 0.0;

    for (int i = 0; i < m_nodes.size(); i++) {
        const auto node { m_nodes.at(i).toMap() };
        const auto column { node["column"].toInt() };
        const auto row { node["row"].toInt() };
        const int baseRow { columnRowRange.contains(column) ? columnRowRange[column].first : 0 };
        const qreal topY { columnTopY.contains(column) ? columnTopY[column] : Margin };
        const qreal boxY { topY + static_cast<qreal>(row - baseRow) * (RowHeight + RowGap) };
        const QRectF box {
            columnX.contains(column) ? columnX[column] : Margin,
            boxY,
            maxBoxWidth,
            RowHeight
        };
        m_logicalBoxRects.push_back(box);

        std::vector<QRectF> cellRects;
        const auto kind { node["kind"].toInt() };
        const auto chain = node["chain"].toList();
        const bool drawChain { kind != KindModulation && (kind != KindSendEffect || chain.size() > 1) };
        if (drawChain) {
            qreal cursor { box.left() + BoxLeftInset + CellGap };
            const qreal chainY { box.top() + HeaderHeight + 5.0 };
            const qreal cellH { cellHeightForNode(kind) };
            for (const auto & cellVariant : chain) {
                const qreal w { cellWidth(fm, summaryFm, cellVariant.toMap()) };
                if (w > 0.0) {
                    cellRects.emplace_back(cursor, chainY, w, cellH);
                    cursor += w + CellGap;
                } else {
                    cellRects.emplace_back();
                }
            }
        }
        m_logicalCellRects.push_back(std::move(cellRects));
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
    QFont labelFont;
    labelFont.setPixelSize(SmallPixelSize);
    QFont smallFont;
    smallFont.setPixelSize(SmallPixelSize);
    QFont badgeFont;
    badgeFont.setPixelSize(BadgePixelSize);
    badgeFont.setBold(true);
    QFont summaryFont;
    summaryFont.setPixelSize(BadgePixelSize);
    QFont noteFont;
    noteFont.setPixelSize(SmallPixelSize);
    noteFont.setBold(true);
    const QFontMetricsF chainFm { chainFont };
    const QFontMetricsF labelFm { labelFont };
    const QFontMetricsF smallFm { smallFont };
    const QFontMetricsF badgeFm { badgeFont };
    const QFontMetricsF summaryFm { summaryFont };
    const QFontMetricsF noteFm { noteFont };

    const auto rectOf = [&](int index) {
        return m_logicalBoxRects.at(static_cast<size_t>(index));
    };

    const auto cellX = [&](int nodeIndex, int cellIndex) {
        const auto box { rectOf(nodeIndex) };
        const auto chain = m_nodes.at(nodeIndex).toMap()["chain"].toList();
        qreal cursor { box.left() + BoxLeftInset + CellGap };
        for (int i = 0; i < chain.size() && i < cellIndex; i++) {
            const qreal w { cellWidth(chainFm, summaryFm, chain.at(i).toMap()) };
            if (w > 0.0) {
                cursor += w + CellGap;
            }
        }
        return std::min(cursor, box.right() - 10.0);
    };

    const auto cellCenterX = [&](int nodeIndex, int cellIndex) {
        const auto box { rectOf(nodeIndex) };
        const auto chain = m_nodes.at(nodeIndex).toMap()["chain"].toList();
        if (cellIndex < 0 || cellIndex >= chain.size()) {
            return box.center().x();
        }
        qreal cursor { box.left() + BoxLeftInset + CellGap };
        for (int i = 0; i < cellIndex; i++) {
            const qreal w { cellWidth(chainFm, summaryFm, chain.at(i).toMap()) };
            if (w > 0.0) {
                cursor += w + CellGap;
            }
        }
        const qreal w { cellWidth(chainFm, summaryFm, chain.at(cellIndex).toMap()) };
        if (w <= 0.0) {
            return box.center().x();
        }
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
            const qreal drop { start.y() + 14.0 };
            const qreal gutterX { end.x() - 12.0 };
            path.lineTo(start.x(), drop);
            path.lineTo(gutterX, drop);
            path.lineTo(gutterX, end.y());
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
            const auto trackIndices = node["trackIndices"].toList();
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
            const auto clipText { tr("CLIP") };
            const qreal bw { badgeFm.horizontalAdvance(clipText) + 8.0 };
            const QRectF bRect { badgeRight - bw, badgeTop, bw, badgeH };
            painter->setPen(QPen { dimmed(ClipColor, dim), 1.0 });
            painter->setBrush(dimmed(CellFill, dim));
            painter->drawRoundedRect(bRect, 2.0, 2.0);
            painter->setPen(dimmed(ClipColor, dim));
            painter->drawText(bRect, Qt::AlignCenter, clipText);
            badgeRight -= bw + 4.0;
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

        const qreal textRight { box.right() - HeaderPadding };

        // Pad FX badge when Sampler / Drum Machine has active per-pad inserts
        qreal padFxReserved { 0.0 };
        if (const int padFx { node["padEffectCount"].toInt() }; padFx > 0) {
            const auto fxText { tr("+%1 pad FX").arg(padFx) };
            painter->setFont(badgeFont);
            const qreal bw { badgeFm.horizontalAdvance(fxText) + 8.0 };
            const QRectF fxRect { textRight - bw, box.top() + 22.0, bw, 15.0 };
            painter->setPen(QPen { dimmed(BoxBorder, dim), 1.0 });
            painter->setBrush(dimmed(CellFill, dim));
            painter->drawRoundedRect(fxRect, 2.0, 2.0);
            painter->setPen(dimmed(SubtleText, dim));
            painter->drawText(fxRect, Qt::AlignCenter, fxText);
            padFxReserved = bw + 4.0;
        }

        // Latest played note with shrink animation on the right of the subtitle row
        qreal noteReserved { padFxReserved };
        if (static_cast<size_t>(i) < m_noteAnims.size()) {
            const auto & anim { m_noteAnims[static_cast<size_t>(i)] };
            if (anim.progress > 0.01 && !anim.text.isEmpty()) {
                const qreal p { anim.progress };
                const qreal scale { 0.72 + 0.68 * p };
                const qreal alpha { std::clamp(p * 1.35, 0.0, 1.0) };
                const qreal pw { noteFm.horizontalAdvance(anim.text) + 10.0 };
                const qreal ph { 16.0 };
                const qreal anchorX { textRight - padFxReserved - pw * 0.5 };
                const qreal anchorY { box.top() + 29.0 };
                painter->save();
                painter->translate(anchorX, anchorY);
                painter->scale(scale, scale);
                painter->setOpacity(alpha * (dim ? 0.35 : 1.0));
                const QRectF pillRect { -pw * 0.5, -ph * 0.5, pw, ph };
                painter->setPen(QPen { primaryCol, 1.2 });
                painter->setBrush(QColor { "#1c1c22" });
                painter->drawRoundedRect(pillRect, 3.0, 3.0);
                painter->setFont(noteFont);
                painter->setPen(TextColor);
                painter->drawText(pillRect, Qt::AlignCenter, anim.text);
                painter->restore();
                noteReserved += pw + 6.0;
            }
        }

        painter->setFont(smallFont);
        painter->setPen(dimmed(SubtleText, dim || inactive));
        if (const auto notes { notesText(node) }; !notes.isEmpty()) {
            const qreal availNotesW { std::max(10.0, textRight - noteReserved - textLeft) };
            painter->drawText(QRectF { textLeft, box.top() + 23.0, availNotesW, 14.0 },
                              Qt::AlignLeft | Qt::AlignVCenter,
                              smallFm.elidedText(notes, Qt::ElideRight, availNotesW));
        }

        // Chain cells (or single send summary when a SendEffect has no follow-up chain)
        const auto chain = node["chain"].toList();
        const bool drawChain { kind != KindModulation && (kind != KindSendEffect || chain.size() > 1) };
        if (drawChain) {
            qreal cursor { box.left() + BoxLeftInset + CellGap };
            const qreal chainY { box.top() + HeaderHeight + 5.0 };
            const qreal cellH { cellHeightForNode(kind) };
            bool hasVisibleCell { false };
            for (int ci = 0; ci < chain.size(); ci++) {
                const auto cell { chain.at(ci).toMap() };
                const auto cellKind { cell["kind"].toInt() };
                const qreal width { cellWidth(chainFm, summaryFm, cell) };
                if (width <= 0.0) {
                    continue;
                }
                const QRectF cellRect { cursor, chainY, width, cellH };
                const bool isFader { cellKind == CellFader };
                const bool cellEnabled { cell["enabled"].toBool() };
                const bool cellHovered { i == m_hoveredNode && ci == m_hoveredCell && cellKind == CellInsert };
                QPen cellPen {
                    cellHovered ? m_accentColor : dimmed(isFader ? m_accentColor : BoxBorder, dim || !cellEnabled),
                    cellHovered ? 1.6 : (isFader ? 1.4 : 1.0)
                };
                if (!cellEnabled) {
                    cellPen.setStyle(Qt::DashLine);
                }
                painter->setPen(cellPen);
                painter->setBrush(cellHovered ? QColor { "#2a2a30" } : dimmed(CellFill, dim || !cellEnabled));
                painter->drawRoundedRect(cellRect, 2.0, 2.0);
                painter->setBrush(Qt::NoBrush);

                if (isFader) {
                    painter->setFont(chainFont);
                    painter->setPen(dimmed(m_accentColor, dim || !cellEnabled));
                    painter->drawText(cellRect, Qt::AlignCenter, tr("FADER"));
                } else {
                    const auto label { cell["label"].toString() };
                    const auto summary { cell["summary"].toString() };
                    if (summary.isEmpty()) {
                        painter->setFont(labelFont);
                        painter->setPen(dimmed(TextColor, dim || !cellEnabled));
                        painter->drawText(cellRect.adjusted(4.0, 0.0, -4.0, 0.0),
                                          Qt::AlignCenter,
                                          labelFm.elidedText(label, Qt::ElideRight, std::max(8.0, width - 8.0)));
                    } else {
                        const QRectF nameRect { cellRect.left() + 4.0, cellRect.top() + 2.0, std::max(8.0, width - 8.0), cellRect.height() * 0.48 };
                        const QRectF sumRect { cellRect.left() + 4.0, cellRect.top() + cellRect.height() * 0.50, std::max(8.0, width - 8.0), cellRect.height() * 0.45 };
                        painter->setFont(labelFont);
                        painter->setPen(dimmed(TextColor, dim || !cellEnabled));
                        painter->drawText(nameRect, Qt::AlignCenter,
                                          labelFm.elidedText(label, Qt::ElideRight, nameRect.width()));
                        painter->setFont(summaryFont);
                        painter->setPen(dimmed(SubtleText, dim || !cellEnabled));
                        painter->drawText(sumRect, Qt::AlignCenter,
                                          summaryFm.elidedText(summary, Qt::ElideRight, sumRect.width()));
                    }
                }

                if (hasVisibleCell) {
                    painter->setPen(QPen { dimmed(LineColor, dim), 1.0 });
                    painter->drawLine(QPointF { cursor - CellGap, chainY + cellH * 0.5 },
                                      QPointF { cursor, chainY + cellH * 0.5 });
                }
                cursor += width + CellGap;
                hasVisibleCell = true;
            }
        } else if (kind == KindSendEffect) {
            if (const auto summary { node["summary"].toString() }; !summary.isEmpty()) {
                painter->setFont(smallFont);
                painter->setPen(dimmed(SubtleText, dim || inactive));
                const qreal availW { std::max(10.0, textRight - textLeft) };
                painter->drawText(QRectF { textLeft, box.top() + HeaderHeight + 8.0, availW, 28.0 },
                                  Qt::AlignLeft | Qt::AlignVCenter,
                                  smallFm.elidedText(summary, Qt::ElideRight, availW));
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
