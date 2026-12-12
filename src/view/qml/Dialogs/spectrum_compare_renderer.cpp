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

#include "spectrum_compare_renderer.hpp"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>
#include <vector>

namespace noteahead {

namespace {

//! The range drawn, which is the range the analyzer reports bands over.
constexpr double MinHz = 25.0;
constexpr double MaxHz = 16000.0;

//! Room for the dB scale on the left and the frequency labels below.
constexpr double LeftMargin = 34.0;
constexpr double BottomMargin = 18.0;
constexpr double TopMargin = 18.0;
constexpr double RightMargin = 8.0;

QString frequencyLabel(double frequency)
{
    return frequency >= 1000.0
      ? QString { "%1k" }.arg(frequency / 1000.0, 0, 'f', frequency >= 10000.0 ? 0 : 1)
      : QString { "%1" }.arg(frequency, 0, 'f', 0);
}

QString cursorFrequencyText(double frequency)
{
    if (frequency < 1000.0) {
        return QString { "%1 Hz" }.arg(frequency, 0, 'f', 0);
    }
    return QString { "%1 kHz" }.arg(frequency / 1000.0, 0, 'f', frequency >= 10000.0 ? 1 : 2);
}

QString formatSignedDb(double db)
{
    const double normalized { std::abs(db) < 0.05 ? 0.0 : db };
    return QString { "%1%2 dB" }.arg(normalized > 0.0 ? QStringLiteral("+") : QString {}).arg(normalized, 0, 'f', 1);
}

} // namespace

SpectrumCompareRenderer::SpectrumCompareRenderer(QQuickItem * parent)
  : QQuickPaintedItem { parent }
{
}

void SpectrumCompareRenderer::setBands(const Bands & left, const Bands & right)
{
    if (m_left == left && m_right == right) {
        return;
    }

    m_left = left;
    m_right = right;
    updateCursorActive();
    update();
}

void SpectrumCompareRenderer::setNames(const QString & left, const QString & right)
{
    if (m_leftName == left && m_rightName == right) {
        return;
    }

    m_leftName = left;
    m_rightName = right;
    update();
}

int SpectrumCompareRenderer::dbRange() const
{
    return m_dbRange;
}

void SpectrumCompareRenderer::setDbRange(int dbRange)
{
    if (m_dbRange != dbRange) {
        m_dbRange = dbRange;
        emit dbRangeChanged();
        update();
    }
}

QColor SpectrumCompareRenderer::leftColor() const
{
    return m_leftColor;
}

void SpectrumCompareRenderer::setLeftColor(const QColor & color)
{
    if (m_leftColor != color) {
        m_leftColor = color;
        emit leftColorChanged();
        update();
    }
}

QColor SpectrumCompareRenderer::rightColor() const
{
    return m_rightColor;
}

void SpectrumCompareRenderer::setRightColor(const QColor & color)
{
    if (m_rightColor != color) {
        m_rightColor = color;
        emit rightColorChanged();
        update();
    }
}

double SpectrumCompareRenderer::position(double frequency)
{
    const double clamped = std::clamp(frequency, MinHz, MaxHz);
    return std::log(clamped / MinHz) / std::log(MaxHz / MinHz);
}

double SpectrumCompareRenderer::frequencyAt(double fraction)
{
    const double clamped { std::clamp(fraction, 0.0, 1.0) };
    return MinHz * std::pow(MaxHz / MinHz, clamped);
}

std::optional<double> SpectrumCompareRenderer::sampleLevel(const Bands & bands, double frequency)
{
    if (bands.empty()) {
        return std::nullopt;
    }
    if (bands.size() == 1) {
        if (std::abs(bands[0].first - frequency) < 0.1) {
            return static_cast<double>(bands[0].second);
        }
        return std::nullopt;
    }

    const double minFreq { bands.front().first };
    const double maxFreq { bands.back().first };
    if (frequency < minFreq * (1.0 - 1e-6) || frequency > maxFreq * (1.0 + 1e-6)) {
        return std::nullopt;
    }

    const double clampedFreq { std::clamp(frequency, minFreq, maxFreq) };
    const auto it = std::lower_bound(bands.begin(), bands.end(), clampedFreq, [](const auto & band, double target) {
        return band.first < target;
    });

    if (it == bands.begin()) {
        return static_cast<double>(bands.front().second);
    }
    if (it == bands.end()) {
        return static_cast<double>(bands.back().second);
    }

    const auto & upper { *it };
    const auto & lower { *std::prev(it) };
    const double f0 { lower.first };
    const double f1 { upper.first };
    const double db0 { static_cast<double>(lower.second) };
    const double db1 { static_cast<double>(upper.second) };

    if (f1 <= f0 || std::abs(clampedFreq - f0) < 1e-9) {
        return db0;
    }
    if (std::abs(clampedFreq - f1) < 1e-9) {
        return db1;
    }

    const double t { std::log(clampedFreq / f0) / std::log(f1 / f0) };
    return db0 + (db1 - db0) * t;
}

double SpectrumCompareRenderer::yForDb(double db, double plotHeight) const
{
    const double clampedDb { std::clamp(db, -static_cast<double>(m_dbRange), static_cast<double>(m_dbRange)) };
    return TopMargin + plotHeight * (0.5 - clampedDb / (2.0 * m_dbRange));
}

bool SpectrumCompareRenderer::cursorActive() const
{
    return m_cursorActive;
}

void SpectrumCompareRenderer::updateCursorActive()
{
    const double plotWidth { width() - LeftMargin - RightMargin };
    const double plotHeight { height() - TopMargin - BottomMargin };
    const bool active {
        m_hasCursor && plotWidth > 0.0 && plotHeight > 0.0
        && m_cursorY >= TopMargin && m_cursorY <= TopMargin + plotHeight
        && inspectAt(m_cursorX).has_value()
    };
    if (m_cursorActive != active) {
        m_cursorActive = active;
        emit cursorActiveChanged();
    }
}

void SpectrumCompareRenderer::setCursorPosition(double x, double y)
{
    if (m_hasCursor && std::abs(m_cursorX - x) < 0.25 && std::abs(m_cursorY - y) < 0.25) {
        return;
    }

    m_cursorX = x;
    m_cursorY = y;
    m_hasCursor = true;

    const bool wasActive { m_cursorActive };
    updateCursorActive();
    if (wasActive || m_cursorActive) {
        update();
    }
}

void SpectrumCompareRenderer::clearCursor()
{
    if (!m_hasCursor) {
        return;
    }

    const bool wasActive { m_cursorActive };
    m_hasCursor = false;
    m_cursorX = -1.0;
    m_cursorY = -1.0;
    updateCursorActive();
    if (wasActive) {
        update();
    }
}

std::optional<SpectrumCompareRenderer::CursorReading> SpectrumCompareRenderer::inspectAt(double x) const
{
    const double plotWidth { width() - LeftMargin - RightMargin };
    if (plotWidth <= 0.0 || x < LeftMargin || x > LeftMargin + plotWidth || (m_left.empty() && m_right.empty())) {
        return std::nullopt;
    }

    const double fraction { (x - LeftMargin) / plotWidth };
    const double frequency { frequencyAt(fraction) };
    const auto leftDb { sampleLevel(m_left, frequency) };
    const auto rightDb { sampleLevel(m_right, frequency) };
    if (!leftDb && !rightDb) {
        return std::nullopt;
    }

    CursorReading reading;
    reading.x = x;
    reading.frequency = frequency;
    reading.leftDb = leftDb;
    reading.rightDb = rightDb;
    if (leftDb && rightDb) {
        reading.differenceDb = *rightDb - *leftDb;
    }
    return reading;
}

void SpectrumCompareRenderer::paintGrid(QPainter * painter)
{
    const double plotWidth = width() - LeftMargin - RightMargin;
    const double plotHeight = height() - TopMargin - BottomMargin;
    if (plotWidth <= 0.0 || plotHeight <= 0.0) {
        return;
    }

    painter->setPen(QPen { QColor { "#3a3a3a" }, 1 });
    painter->setFont(QFont { painter->font().family(), 7 });

    // A line every 6 dB, and a brighter one at the centre: the difference is read off how far a bar
    // reaches, so the scale has to be there to read it against.
    for (int db = -m_dbRange; db <= m_dbRange; db += 6) {
        const double y = yForDb(static_cast<double>(db), plotHeight);
        painter->setPen(QPen { db == 0 ? QColor { "#666666" } : QColor { "#303030" }, 1 });
        painter->drawLine(QPointF { LeftMargin, y }, QPointF { LeftMargin + plotWidth, y });
        painter->setPen(QColor { "#888888" });
        painter->drawText(QRectF { 0.0, y - 7.0, LeftMargin - 4.0, 14.0 }, Qt::AlignRight | Qt::AlignVCenter, QString::number(db));
    }

    for (const double frequency : { 31.5, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 }) {
        const double x = LeftMargin + plotWidth * position(frequency);
        painter->setPen(QPen { QColor { "#303030" }, 1 });
        painter->drawLine(QPointF { x, TopMargin }, QPointF { x, TopMargin + plotHeight });
        painter->setPen(QColor { "#888888" });
        painter->drawText(QRectF { x - 18.0, TopMargin + plotHeight + 2.0, 36.0, BottomMargin - 2.0 },
                          Qt::AlignHCenter | Qt::AlignTop, frequencyLabel(frequency));
    }
}

void SpectrumCompareRenderer::paintCurve(QPainter * painter, const Bands & bands, const QColor & color)
{
    if (bands.size() < 2) {
        return;
    }

    const double plotWidth = width() - LeftMargin - RightMargin;
    const double plotHeight = height() - TopMargin - BottomMargin;

    QPainterPath path;
    for (size_t i = 0; i < bands.size(); i++) {
        const double x = LeftMargin + plotWidth * position(bands[i].first);
        const double y = yForDb(static_cast<double>(bands[i].second), plotHeight);
        if (!i) {
            path.moveTo(x, y);
        } else {
            path.lineTo(x, y);
        }
    }

    painter->setPen(QPen { color, 2 });
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path);
}

void SpectrumCompareRenderer::paintDifference(QPainter * painter)
{
    if (m_left.empty() || m_right.empty()) {
        return;
    }

    const double plotWidth = width() - LeftMargin - RightMargin;
    const double plotHeight = height() - TopMargin - BottomMargin;
    const double centreY = yForDb(0.0, plotHeight);

    // One bar per band the two files share. A band only one of them reaches has nothing to compare
    // against, so it is left out rather than drawn against zero.
    const double barWidth = std::max(2.0, plotWidth / static_cast<double>(m_left.size()) - 2.0);
    for (auto && band : m_left) {
        const auto it = std::find_if(m_right.begin(), m_right.end(), [&](auto && candidate) {
            return std::abs(candidate.first - band.first) < 0.1;
        });
        if (it == m_right.end()) {
            continue;
        }
        const double difference = static_cast<double>(it->second - band.second);
        const double x = LeftMargin + plotWidth * position(band.first);
        const double y = yForDb(difference, plotHeight);
        auto color = difference >= 0.0 ? m_rightColor : m_leftColor;
        color.setAlpha(110);
        painter->fillRect(QRectF { x - barWidth * 0.5, std::min(y, centreY), barWidth, std::abs(y - centreY) }, color);
    }
}

void SpectrumCompareRenderer::paintLegend(QPainter * painter)
{
    painter->setFont(QFont { painter->font().family(), 8 });
    const QFontMetrics metrics { painter->font() };

    double x = LeftMargin;
    const auto entry = [&](const QString & text, const QColor & color) {
        if (text.isEmpty()) {
            return;
        }
        painter->fillRect(QRectF { x, 4.0, 10.0, 3.0 }, color);
        painter->setPen(QColor { "#cccccc" });
        painter->drawText(QRectF { x + 14.0, 0.0, static_cast<double>(metrics.horizontalAdvance(text)) + 4.0, TopMargin }, Qt::AlignLeft | Qt::AlignVCenter, text);
        x += 14.0 + metrics.horizontalAdvance(text) + 16.0;
    };

    entry(m_leftName, m_leftColor);
    entry(m_rightName, m_rightColor);
}

void SpectrumCompareRenderer::paintCursor(QPainter * painter)
{
    if (!m_cursorActive) {
        return;
    }

    const auto reading { inspectAt(m_cursorX) };
    if (!reading) {
        return;
    }

    const double plotWidth { width() - LeftMargin - RightMargin };
    const double plotHeight { height() - TopMargin - BottomMargin };
    if (plotWidth <= 0.0 || plotHeight <= 0.0) {
        return;
    }

    painter->setPen(QPen { QColor { 204, 204, 204, 150 }, 1.0, Qt::DashLine });
    painter->drawLine(QPointF { reading->x, TopMargin }, QPointF { reading->x, TopMargin + plotHeight });

    const auto drawMarker = [&](const std::optional<double> & db, const QColor & color) {
        if (!db) {
            return;
        }
        painter->setPen(QPen { QColor { "#141414" }, 1.0 });
        painter->setBrush(color);
        painter->drawEllipse(QPointF { reading->x, yForDb(*db, plotHeight) }, 3.5, 3.5);
    };
    drawMarker(reading->leftDb, m_leftColor);
    drawMarker(reading->rightDb, m_rightColor);

    struct ReadoutLine
    {
        QString text;
        QColor color;
        bool bold = false;
    };

    std::vector<ReadoutLine> lines;
    lines.push_back({ cursorFrequencyText(reading->frequency), QColor { "#f0f0f0" }, true });
    if (reading->leftDb) {
        lines.push_back({ QString { "A: %1" }.arg(formatSignedDb(*reading->leftDb)), m_leftColor, false });
    }
    if (reading->rightDb) {
        lines.push_back({ QString { "B: %1" }.arg(formatSignedDb(*reading->rightDb)), m_rightColor, false });
    }
    if (reading->differenceDb) {
        const QColor diffColor { *reading->differenceDb >= 0.0 ? m_rightColor : m_leftColor };
        lines.push_back({ QString { "B - A: %1" }.arg(formatSignedDb(*reading->differenceDb)), diffColor, false });
    }

    QFont normalFont { painter->font().family(), 8 };
    QFont boldFont { normalFont };
    boldFont.setBold(true);
    const QFontMetrics normalMetrics { normalFont };
    const QFontMetrics boldMetrics { boldFont };

    int maxTextWidth { 0 };
    for (const auto & line : lines) {
        const auto & metrics { line.bold ? boldMetrics : normalMetrics };
        maxTextWidth = std::max(maxTextWidth, metrics.horizontalAdvance(line.text));
    }

    constexpr double padX = 7.0;
    constexpr double padY = 5.0;
    const double lineHeight { static_cast<double>(normalMetrics.height()) + 1.0 };
    const double boxWidth { static_cast<double>(maxTextWidth) + 2.0 * padX };
    const double boxHeight { static_cast<double>(lines.size()) * lineHeight + 2.0 * padY };

    double boxX { reading->x + 10.0 };
    if (boxX + boxWidth > LeftMargin + plotWidth - 2.0) {
        boxX = reading->x - boxWidth - 10.0;
    }
    boxX = std::clamp(boxX, LeftMargin + 2.0, std::max(LeftMargin + 2.0, LeftMargin + plotWidth - boxWidth - 2.0));
    const double boxY { std::clamp(m_cursorY - boxHeight * 0.5, TopMargin + 4.0, std::max(TopMargin + 4.0, TopMargin + plotHeight - boxHeight - 4.0)) };

    painter->setPen(QPen { QColor { "#555555" }, 1.0 });
    painter->setBrush(QColor { 20, 20, 20, 224 });
    painter->drawRoundedRect(QRectF { boxX, boxY, boxWidth, boxHeight }, 4.0, 4.0);

    for (size_t i = 0; i < lines.size(); i++) {
        painter->setFont(lines[i].bold ? boldFont : normalFont);
        painter->setPen(lines[i].color);
        painter->drawText(QRectF { boxX + padX, boxY + padY + static_cast<double>(i) * lineHeight, boxWidth - 2.0 * padX, lineHeight },
                          Qt::AlignLeft | Qt::AlignVCenter, lines[i].text);
    }
}

void SpectrumCompareRenderer::paint(QPainter * painter)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillRect(boundingRect(), QColor { "#1b1b1b" });

    paintGrid(painter);
    paintDifference(painter);
    paintCurve(painter, m_left, m_leftColor);
    paintCurve(painter, m_right, m_rightColor);
    paintLegend(painter);
    paintCursor(painter);
}

} // namespace noteahead
