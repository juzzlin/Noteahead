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

#include "rta_renderer.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <optional>

namespace noteahead {

RtaRenderer::RtaRenderer(QQuickItem * parent)
  : QQuickPaintedItem { parent }
{
    m_clock.start();
}

bool RtaRenderer::setBandLevels(const std::vector<float> & levels)
{
    const bool bandsChanged { m_bands != levels };
    if (bandsChanged) {
        m_bands = levels;
    }

    const int previousTopDb { m_topDb };
    if (m_autoTop && !levels.empty()) {
        fitTop(std::ranges::max(levels), static_cast<double>(m_clock.elapsed()) / 1000.0);
    }

    if (bandsChanged) {
        update();
    }

    return bandsChanged || m_topDb != previousTopDb;
}

bool RtaRenderer::setBandLayout(const std::vector<std::pair<float, float>> & positions, uint32_t generation)
{
    if (m_bandPositions == positions && m_layoutGeneration == generation) {
        return false;
    }

    m_bandPositions = positions;
    m_layoutGeneration = generation;
    update();
    return true;
}

uint32_t RtaRenderer::layoutGeneration() const
{
    return m_layoutGeneration;
}

int RtaRenderer::dbRange() const
{
    return m_dbRange;
}

void RtaRenderer::setDbRange(int dbRange)
{
    if (m_dbRange != dbRange) {
        m_dbRange = dbRange;
        emit dbRangeChanged();
        update();
    }
}

bool RtaRenderer::showPinkNoise() const
{
    return m_showPinkNoise;
}

void RtaRenderer::setShowPinkNoise(bool show)
{
    if (m_showPinkNoise != show) {
        m_showPinkNoise = show;
        emit showPinkNoiseChanged();
        update();
    }
}

float RtaRenderer::pinkNoiseLevel() const
{
    return m_pinkNoiseLevel;
}

void RtaRenderer::setPinkNoiseLevel(float level)
{
    if (!qFuzzyCompare(m_pinkNoiseLevel, level)) {
        m_pinkNoiseLevel = level;
        emit pinkNoiseLevelChanged();
        update();
    }
}

QColor RtaRenderer::accentColor() const
{
    return m_accentColor;
}

void RtaRenderer::setAccentColor(const QColor & color)
{
    if (m_accentColor != color) {
        m_accentColor = color;
        emit accentColorChanged();
        update();
    }
}

int RtaRenderer::topDb() const
{
    return m_topDb;
}

void RtaRenderer::setTopDb(int topDb)
{
    if (m_topDb != topDb) {
        m_topDb = topDb;
        emit topDbChanged();
        update();
    }
}

double RtaRenderer::minFrequency() const
{
    return m_minFrequency;
}

void RtaRenderer::setMinFrequency(double hz)
{
    hz = std::clamp(hz, FullMinFrequency, FullMaxFrequency);
    if (m_minFrequency != hz) {
        m_minFrequency = hz;
        emit frequencyRangeChanged();
        update();
    }
}

double RtaRenderer::maxFrequency() const
{
    return m_maxFrequency;
}

void RtaRenderer::setMaxFrequency(double hz)
{
    hz = std::clamp(hz, FullMinFrequency, FullMaxFrequency);
    if (m_maxFrequency != hz) {
        m_maxFrequency = hz;
        emit frequencyRangeChanged();
        update();
    }
}

bool RtaRenderer::graphStyle() const
{
    return m_graphStyle;
}

void RtaRenderer::setGraphStyle(bool graph)
{
    if (m_graphStyle != graph) {
        m_graphStyle = graph;
        emit graphStyleChanged();
        update();
    }
}

bool RtaRenderer::autoTop() const
{
    return m_autoTop;
}

void RtaRenderer::setAutoTop(bool autoTop)
{
    if (m_autoTop != autoTop) {
        m_autoTop = autoTop;
        // Starts from where the top is, and from no history of it
        m_lowSince.reset();
        emit autoTopChanged();
    }
}

void RtaRenderer::fitTop(float loudestDb, double nowSeconds)
{
    if (loudestDb < AutoTopSilenceDb) {
        // Nothing playing: what came before is not lowered by the gap
        m_lowSince.reset();
        return;
    }
    const auto snapped = static_cast<int>(std::ceil((loudestDb + AutoTopHeadroomDb) / static_cast<float>(AutoTopStepDb))) * AutoTopStepDb;
    const int wanted = std::clamp(snapped, MinTopDb, MaxTopDb);
    if (wanted > m_topDb) {
        m_lowSince.reset();
        setTopDb(wanted);
    } else if (wanted <= m_topDb - AutoTopStepDb) {
        if (!m_lowSince) {
            m_lowSince = nowSeconds;
            m_lowTopDb = wanted;
        } else {
            m_lowTopDb = std::max(m_lowTopDb, wanted);
            if (nowSeconds - *m_lowSince >= AutoTopHoldSeconds) {
                m_lowSince.reset();
                setTopDb(m_lowTopDb);
            }
        }
    } else {
        // A peak that reaches the top keeps it there
        m_lowSince.reset();
    }
}

double RtaRenderer::frequencyAt(qreal x) const
{
    const qreal plotW = width() - LeftMargin - RightMargin;
    const double t = plotW > 0.0 ? std::clamp((x - LeftMargin) / plotW, 0.0, 1.0) : 0.0;
    return m_minFrequency * std::pow(m_maxFrequency / m_minFrequency, t);
}

bool RtaRenderer::isOnDbScale(qreal x) const
{
    return x < LeftMargin;
}

double RtaRenderer::frequencyPosition(double freq) const
{
    if (m_maxFrequency <= m_minFrequency) {
        return 0.0;
    }
    return std::log(std::max(freq, 1.0) / m_minFrequency) / std::log(m_maxFrequency / m_minFrequency);
}

double RtaRenderer::zoomedPosition(double fullPosition) const
{
    return frequencyPosition(FullMinFrequency * std::pow(FullMaxFrequency / FullMinFrequency, fullPosition));
}

std::vector<float> RtaRenderer::smoothedLevels() const
{
    // Averaged in power over a fixed span of octaves around each band, as an analyzer smooths its
    // trace: a band much narrower than that span gets its neighbours' share, one wider is left alone
    const size_t count = m_bands.size();
    if (m_bandPositions.size() != count) {
        return m_bands;
    }
    const double halfSpan = GraphSmoothingOctaves * 0.5 / std::log2(FullMaxFrequency / FullMinFrequency);
    std::vector<double> powers(count);
    std::vector<double> centres(count);
    for (size_t i = 0; i < count; i++) {
        powers.at(i) = std::pow(10.0, static_cast<double>(m_bands.at(i)) / 10.0);
        centres.at(i) = (static_cast<double>(m_bandPositions.at(i).first) + static_cast<double>(m_bandPositions.at(i).second)) * 0.5;
    }
    std::vector<float> smoothed(count);
    size_t from = 0;
    size_t to = 0;
    double sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        while (to < count && centres.at(to) <= centres.at(i) + halfSpan) {
            sum += powers.at(to);
            to++;
        }
        while (centres.at(from) < centres.at(i) - halfSpan) {
            sum -= powers.at(from);
            from++;
        }
        smoothed.at(i) = static_cast<float>(10.0 * std::log10(std::max(sum / static_cast<double>(to - from), 1.0e-20)));
    }
    return smoothed;
}

// Dark accent at low levels → full accent at medium → near-white approaching 0 dBFS.
QColor RtaRenderer::barColor(float levelDb, float floorDb, float topDb, const QColor & accent)
{
    const float t = std::clamp((levelDb - floorDb) / (topDb - floorDb), 0.0f, 1.0f);
    const float bright = 0.15f + 0.85f * t;
    // The warning is about full scale, wherever the top of the plot has been moved to
    const float warningFloor = -WarningSpanShare * (topDb - floorDb);
    if (levelDb < warningFloor) {
        return QColor(
          static_cast<int>(accent.red() * bright),
          static_cast<int>(accent.green() * bright),
          static_cast<int>(accent.blue() * bright));
    }
    // Near 0 dBFS: blend to bright white-red warning
    const float s = std::clamp((levelDb - warningFloor) / -warningFloor, 0.0f, 1.0f);
    return QColor(
      static_cast<int>(accent.red() * bright + s * (255 - accent.red() * bright)),
      static_cast<int>(accent.green() * bright * (1.0f - s * 0.8f)),
      static_cast<int>(accent.blue() * bright * (1.0f - s)));
}

void RtaRenderer::paint(QPainter * painter)
{
    const int B = static_cast<int>(m_bands.size());
    const qreal W = width();
    const qreal H = height();
    if (B == 0) {
        painter->fillRect(boundingRect(), QColor("#111111"));
        return;
    }

    const float topDb = static_cast<float>(m_topDb);
    const float floorDb = topDb - static_cast<float>(m_dbRange);

    const qreal plotX = LeftMargin;
    const qreal plotY = TopMargin;
    const qreal plotW = W - LeftMargin - RightMargin;
    const qreal plotH = H - TopMargin - BottomMargin;

    const auto dbToY = [&](float db) {
        const float t = std::clamp((db - floorDb) / (topDb - floorDb), 0.0f, 1.0f);
        return plotY + plotH * (1.0f - t);
    };

    // Background
    painter->fillRect(QRectF(0, 0, W, H), QColor("#111111"));
    painter->fillRect(QRectF(plotX, plotY, plotW, plotH), QColor("#1a1a1a"));

    QFont labelFont;
    labelFont.setPixelSize(10);
    labelFont.setFamily("monospace");
    painter->setFont(labelFont);
    const QFontMetricsF fm { labelFont };

    // dB grid lines: every 6 dB for -30/-45, every 10 dB for -60/-80, on multiples of the step so
    // that moving the top moves the lines with the levels
    const int gridStep = (m_dbRange <= 45) ? 6 : 10;
    const int firstLine = static_cast<int>(std::floor(static_cast<double>(m_topDb) / gridStep)) * gridStep;
    // Every line, but a label only on every line there is height for, as on a short panel
    int labelEvery = 1;
    while (plotH * labelEvery * gridStep / m_dbRange < fm.height() && labelEvery * gridStep < m_dbRange) {
        labelEvery *= 2;
    }
    for (int db = firstLine; db >= m_topDb - m_dbRange; db -= gridStep) {
        const qreal y = dbToY(static_cast<float>(db));
        const QColor gridColor = (db == 0) ? QColor("#555555") : QColor("#303030");
        painter->setPen(QPen(gridColor, 1));
        painter->drawLine(QPointF(plotX, y), QPointF(plotX + plotW, y));
        if ((firstLine - db) / gridStep % labelEvery != 0) {
            continue;
        }
        // dB label
        const QString label = QString::number(db);
        painter->setPen(QColor("#888888"));
        painter->drawText(QRectF(0, y - fm.height() * 0.5, LeftMargin - 4, fm.height()),
                          Qt::AlignRight | Qt::AlignVCenter, label);
    }

    // Frequency grid lines
    // The optional marks are left out, line and label, where their label would run into a
    // neighbour's, as on a narrow panel or zoomed out; zoomed in they fill the axis.
    struct GridMark
    {
        double frequency;
        const char * label;
        bool optional;
        //! Only offered zoomed in, so the full axis keeps the marks it always had
        bool zoomOnly;
    };

    static const GridMark allMarks[] = {
        { 20, "20", false, false }, { 30, "30", true, false }, { 40, "40", true, true }, { 50, "50", false, false }, { 60, "60", true, false }, { 70, "70", true, true }, { 80, "80", true, true }, { 100, "100", false, false }, { 150, "150", true, true }, { 200, "200", false, false }, { 300, "300", true, true }, { 400, "400", true, true }, { 500, "500", false, false }, { 700, "700", true, true }, { 1000, "1k", false, false }, { 1500, "1.5k", true, true }, { 2000, "2k", false, false }, { 3000, "3k", true, true }, { 4000, "4k", true, true }, { 5000, "5k", false, false }, { 7000, "7k", true, true }, { 10000, "10k", false, false }, { 15000, "15k", true, true }, { 20000, "20k", false, false }
    };
    const bool zoomed = m_maxFrequency / m_minFrequency < FullMaxFrequency / FullMinFrequency * 0.99;
    std::vector<GridMark> gridMarks;
    for (auto && mark : allMarks) {
        if (const double t = frequencyPosition(mark.frequency); t >= -1.0e-6 && t <= 1.0 + 1.0e-6 && (zoomed || !mark.zoomOnly)) {
            gridMarks.push_back(mark);
        }
    }
    const qreal minLabelGap = fm.horizontalAdvance(' ');
    const auto labelSpan = [&](const GridMark & mark) {
        const qreal x = plotX + frequencyPosition(mark.frequency) * plotW;
        const qreal lw = fm.horizontalAdvance(QString::fromLatin1(mark.label));
        return std::pair { x - lw * 0.5, x + lw * 0.5 };
    };
    // Walked left to right against the last mark drawn, so that a dropped optional one does not
    // keep its neighbour out
    std::vector<bool> drawn(gridMarks.size(), false);
    for (size_t i = 0; i < gridMarks.size(); i++) {
        drawn.at(i) = !gridMarks.at(i).optional;
    }
    std::optional<qreal> lastRight;
    for (size_t i = 0; i < gridMarks.size(); i++) {
        const auto [left, right] = labelSpan(gridMarks.at(i));
        if (gridMarks.at(i).optional) {
            const auto nextFixed = std::find_if(gridMarks.begin() + static_cast<std::ptrdiff_t>(i) + 1, gridMarks.end(), [](const GridMark & mark) { return !mark.optional; });
            const bool clearOfPrevious = !lastRight || *lastRight + minLabelGap <= left;
            const bool clearOfNext = nextFixed == gridMarks.end() || right + minLabelGap <= labelSpan(*nextFixed).first;
            drawn.at(i) = clearOfPrevious && clearOfNext;
        }
        if (drawn.at(i)) {
            lastRight = right;
        }
    }
    for (size_t i = 0; i < gridMarks.size(); i++) {
        if (!drawn.at(i)) {
            continue;
        }
        const GridMark & mark = gridMarks.at(i);
        const qreal x = plotX + frequencyPosition(mark.frequency) * plotW;
        painter->setPen(QPen(QColor("#2a2a2a"), 1));
        painter->drawLine(QPointF(x, plotY), QPointF(x, plotY + plotH));
        // Frequency label below, kept inside the item at either end
        const QString lbl = QString::fromLatin1(mark.label);
        const qreal lw = fm.horizontalAdvance(lbl);
        const qreal lx = std::clamp(x - lw * 0.5, 0.0, W - lw - 1.0);
        painter->setPen(QColor("#666666"));
        painter->drawText(QRectF(lx, plotY + plotH + 3, lw + 2, fm.height()), lbl);
    }

    // Use per-band log-frequency positions when available, else equal spacing.
    const bool hasPositions = (static_cast<int>(m_bandPositions.size()) == B);
    const auto bandLo = [&](int b) {
        return plotX + (hasPositions ? zoomedPosition(m_bandPositions[b].first) : zoomedPosition(static_cast<double>(b) / B)) * plotW;
    };
    const auto bandHi = [&](int b) {
        return plotX + (hasPositions ? zoomedPosition(m_bandPositions[b].second) : zoomedPosition(static_cast<double>(b + 1) / B)) * plotW;
    };

    painter->setClipRect(QRectF(plotX, plotY, plotW, plotH));
    if (m_graphStyle) {
        // As the equalizers draw their spectrum: a line through the band centres, filled below
        const auto levels = smoothedLevels();
        QPainterPath line;
        for (int b = 0; b < B; b++) {
            const qreal x = (bandLo(b) + bandHi(b)) * 0.5;
            const qreal y = dbToY(levels.at(static_cast<size_t>(b)));
            if (b == 0) {
                line.moveTo(x, y);
            } else {
                line.lineTo(x, y);
            }
        }
        QPainterPath area = line;
        area.lineTo((bandLo(B - 1) + bandHi(B - 1)) * 0.5, plotY + plotH);
        area.lineTo((bandLo(0) + bandHi(0)) * 0.5, plotY + plotH);
        area.closeSubpath();
        QColor fill = m_accentColor;
        fill.setAlpha(60);
        painter->fillPath(area, fill);
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(QPen { m_accentColor, 1.5 });
        painter->drawPath(line);
        painter->setRenderHint(QPainter::Antialiasing, false);
    } else {
        for (int b = 0; b < B; b++) {
            const qreal xLo = bandLo(b);
            const qreal xHi = bandHi(b);
            if (xHi < plotX || xLo > plotX + plotW) {
                continue;
            }
            const float levelDb = std::clamp(m_bands[b], floorDb, topDb);
            const qreal barY = dbToY(levelDb);
            const qreal barW = std::max(1.0, xHi - xLo - 1.0);
            painter->fillRect(QRectF(xLo, barY, barW, plotY + plotH - barY), barColor(m_bands[b], floorDb, topDb, m_accentColor));
        }
    }
    painter->setClipping(false);

    // Pink noise reference lines
    if (m_showPinkNoise) {
        // Flat line: what pink noise actually looks like on an octave-band analyzer
        {
            const qreal y = dbToY(m_pinkNoiseLevel);
            QPen flatPen(QColor("#cc55cc"), 1, Qt::DashLine);
            flatPen.setDashPattern({ 6, 4 });
            painter->setPen(flatPen);
            painter->drawLine(QPointF(plotX, y), QPointF(plotX + plotW, y));
            const QString label = QString("pink %1 dB").arg(static_cast<int>(m_pinkNoiseLevel));
            painter->setPen(QColor("#cc55cc"));
            painter->drawText(QPointF(plotX + 4, y - 3), label);
        }

        // Sloped line: -1.0 dB/octave mixing reference anchored at m_pinkNoiseLevel @ 1 kHz (matches MagicMaster & MixAdvisor on constant-Q octave bands)
        {
            // level(f) = m_pinkNoiseLevel - 1 * log2(f / 1000)
            const float dbLeft = m_pinkNoiseLevel - 1.0f * static_cast<float>(std::log2(m_minFrequency / 1000.0));
            const float dbRight = m_pinkNoiseLevel - 1.0f * static_cast<float>(std::log2(m_maxFrequency / 1000.0));
            painter->setClipRect(QRectF(plotX, plotY, plotW, plotH));
            QPen slopePen(QColor("#cc55cc"), 1, Qt::DotLine);
            painter->setPen(slopePen);
            painter->drawLine(QPointF(plotX, dbToY(dbLeft)), QPointF(plotX + plotW, dbToY(dbRight)));
            painter->setClipping(false);

            // Label near the 1 kHz anchor point, when it is in view
            if (const double t = frequencyPosition(1000.0); t >= 0.0 && t <= 1.0) {
                painter->setPen(QColor("#cc55cc"));
                painter->drawText(QPointF(plotX + t * plotW + 4, dbToY(m_pinkNoiseLevel) - 3), "-1.0 dB/oct");
            }
        }
    }

    // Plot border
    painter->setPen(QPen(QColor("#444444"), 1));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(QRectF(plotX, plotY, plotW, plotH));
}

} // namespace noteahead
