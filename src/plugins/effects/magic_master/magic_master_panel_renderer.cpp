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

#include "magic_master_panel_renderer.hpp"

#include "magic_master.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "magic_master_keys.hpp"

#include <QFontMetricsF>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {
// The meter dialogs' colours, so that the element reads like the meters beside it
const QColor dangerColor { "#ff4444" };
const QColor troughColor { "#1a1a1a" };
const QColor textColor { "#888888" };
const QColor valueColor { "#dddddd" };
const QColor offColor { "#444444" };
//! The gain reduction the bar is full at, as in the dialog
const double maxGainReductionDb = 24.0;
//! The reduction or move at which a stage's light is fully lit
const double fullActivityDb = 3.0;
const double barWidth = 16.0;
//! At or below this a loudness or peak reading has nothing to show
const double silentDb = -69.5;

double activityOf(double db)
{
    return std::clamp(std::abs(db) / fullActivityDb, 0.0, 1.0);
}

bool isOn(const MagicMaster & magicMaster, const QString & key)
{
    const auto parameter = magicMaster.parameter(key.toStdString());
    return !parameter || parameter->get().shownValue() >= 0.5f;
}

QString signedDb(double db)
{
    return (db >= 0.0 ? "+" : "") + QString::number(db, 'f', 1);
}
} // namespace

MagicMasterPanelRenderer::MagicMasterPanelRenderer(QQuickItem * parent)
  : QQuickPaintedItem { parent }
{
    setAntialiasing(true);
}

QColor MagicMasterPanelRenderer::accentColor() const
{
    return m_accentColor;
}

void MagicMasterPanelRenderer::setAccentColor(const QColor & color)
{
    if (m_accentColor != color) {
        m_accentColor = color;
        emit accentColorChanged();
        update();
    }
}

const MagicMasterPanelRenderer::Reading & MagicMasterPanelRenderer::reading() const
{
    return m_reading;
}

bool MagicMasterPanelRenderer::truePeak() const
{
    return m_reading.truePeak;
}

void MagicMasterPanelRenderer::setReading(const Reading & reading)
{
    if (m_reading != reading) {
        const bool truePeakChange = m_reading.truePeak != reading.truePeak;
        m_reading = reading;
        if (truePeakChange) {
            emit truePeakChanged();
        }
        update();
    }
}

MagicMasterPanelRenderer::Reading MagicMasterPanelRenderer::readingOf(const MagicMaster & magicMaster)
{
    namespace C = Constants::NahdXml;
    Reading reading;
    reading.shortTermLufs = magicMaster.shortTermLufs();
    reading.integratedLufs = magicMaster.integratedLufs();
    reading.truePeakHoldDb = magicMaster.truePeakHoldDb();
    if (const auto ceiling = magicMaster.parameter(C::xmlKeyCeiling().toStdString()); ceiling) {
        reading.ceilingDb = static_cast<double>(ceiling->get().xmlValue()) / 100.0;
    }
    reading.truePeak = magicMaster.truePeakEnabled();
    reading.boostDb = magicMaster.limiterBoostDb();
    const double clipperDb = std::abs(magicMaster.clipperReductionDb());
    const double limiterDb = std::abs(magicMaster.limiterReductionDb());
    reading.gainReductionDb = clipperDb + limiterDb;
    reading.calibrated = magicMaster.isCalibrated();

    double multibandDb = 0.0;
    for (int band = 0; band < 3; band++) {
        multibandDb = std::max(multibandDb, static_cast<double>(std::abs(magicMaster.multibandReductionDb(band))));
    }
    const double eqDb = std::max(std::abs(magicMaster.autoEqMaxMoveDb()), std::abs(magicMaster.resonanceCutDb()));
    // The dialog's six stages, in the same order. Stage names stay in English, as audio jargon does.
    reading.stages = { {
      { "Sub", isOn(magicMaster, C::xmlKeySubCleanEnabled()), 1.0 },
      { "Glue", isOn(magicMaster, C::xmlKeyMultibandEnabled()), activityOf(multibandDb) },
      { "EQ", isOn(magicMaster, C::xmlKeyEqEnabled()), activityOf(eqDb) },
      { "Stereo", isOn(magicMaster, C::xmlKeyStereoEnabled()), 1.0 },
      { "Clip", isOn(magicMaster, C::xmlKeyClipperEnabled()), activityOf(clipperDb) },
      { "Limit", isOn(magicMaster, C::xmlKeyLimiterEnabled()), activityOf(limiterDb) },
    } };
    return reading;
}

void MagicMasterPanelRenderer::paint(QPainter * painter)
{
    auto font = painter->font();
    font.setPointSizeF(8.0);
    painter->setFont(font);
    const QFontMetricsF metrics { font };
    const double lineHeight = metrics.height();
    const double stageHeight = lineHeight + 4;

    const QRectF readoutArea { 0, 0, width() - barWidth - 8, height() - stageHeight - 4 };
    if (readoutArea.width() <= 0 || readoutArea.height() <= 0) {
        return;
    }

    // The readouts, one per line, as many as there is room for
    const QString truePeakUnit = m_reading.truePeak ? "dBTP" : "dBFS";
    const bool overCeiling = m_reading.truePeakHoldDb > m_reading.ceilingDb + 0.1;

    struct Row
    {
        QString label;
        QString value;
        QColor color;
    };

    const std::array<Row, 5> rows { {
      { "S", m_reading.shortTermLufs <= silentDb ? "---" : QString::number(m_reading.shortTermLufs, 'f', 1) + " LUFS", valueColor },
      { "I", m_reading.integratedLufs <= silentDb ? "---" : QString::number(m_reading.integratedLufs, 'f', 1) + " LUFS", valueColor },
      { "TP", m_reading.truePeakHoldDb <= silentDb ? "---" : signedDb(m_reading.truePeakHoldDb) + " " + truePeakUnit, overCeiling ? dangerColor : valueColor },
      { tr("Boost"), signedDb(m_reading.boostDb) + " dB", m_accentColor },
      { {}, m_reading.calibrated ? tr("Calibrated") : tr("Live"), m_reading.calibrated ? m_accentColor : textColor },
    } };
    const double labelWidth = metrics.horizontalAdvance(tr("Boost")) + 6;
    // One column while all the rows fit, else two, row by row, so that the panel at its shortest
    // still shows the loudness and the true peak side by side
    const size_t fittingRows = static_cast<size_t>(std::max(1.0, std::floor(readoutArea.height() / lineHeight)));
    const size_t columns = fittingRows >= rows.size() ? 1 : 2;
    const size_t rowsNeeded = (rows.size() + columns - 1) / columns;
    const double rowHeight = std::max(lineHeight, std::min(lineHeight * 1.4, readoutArea.height() / static_cast<double>(rowsNeeded)));
    const double columnWidth = readoutArea.width() / static_cast<double>(columns);
    // Row by row in two columns: S and TP first, the Live mark last
    const std::array<size_t, 5> order = columns == 1 ? std::array<size_t, 5> { 0, 1, 2, 3, 4 } : std::array<size_t, 5> { 0, 2, 1, 3, 4 };
    for (size_t i = 0; i < rows.size(); i++) {
        const auto & row = rows.at(order.at(i));
        const double x = static_cast<double>(i % columns) * columnWidth;
        const double y = static_cast<double>(i / columns) * rowHeight;
        if (y + lineHeight > readoutArea.bottom()) {
            break;
        }
        const double rowLabelWidth = row.label.isEmpty() ? 0.0 : (columns == 1 ? labelWidth : metrics.horizontalAdvance(row.label) + 6);
        painter->setPen(textColor);
        painter->drawText(QRectF { x, y, rowLabelWidth, rowHeight }, Qt::AlignLeft | Qt::AlignVCenter, row.label);
        painter->setPen(row.color);
        painter->drawText(QRectF { x + rowLabelWidth, y, columnWidth - rowLabelWidth, rowHeight }, Qt::AlignLeft | Qt::AlignVCenter, row.value);
    }

    // The gain reduction, hanging from the top as in the dialog
    const QRectF trough { width() - barWidth, lineHeight + 2, barWidth, readoutArea.height() - 2 * lineHeight - 4 };
    painter->setPen(textColor);
    painter->drawText(QRectF { trough.left() - 8, 0, trough.width() + 16, lineHeight }, Qt::AlignHCenter | Qt::AlignTop, "GR");
    if (trough.height() > 0) {
        painter->fillRect(trough, troughColor);
        const double fraction = std::clamp(m_reading.gainReductionDb / maxGainReductionDb, 0.0, 1.0);
        painter->fillRect(QRectF { trough.left() + 2, trough.top(), trough.width() - 4, fraction * trough.height() }, m_accentColor);
    }
    painter->setPen(m_accentColor);
    painter->drawText(QRectF { trough.left() - 12, trough.bottom() + 2, trough.width() + 24, lineHeight }, Qt::AlignHCenter | Qt::AlignTop, QString::number(-m_reading.gainReductionDb, 'f', 1));

    // A light per stage along the bottom: dark when off, brighter the harder the stage works
    const double gap = 3.0;
    const double stageWidth = (width() - gap * static_cast<double>(StageCount - 1)) / static_cast<double>(StageCount);
    const double stageTop = height() - stageHeight;
    for (size_t i = 0; i < StageCount; i++) {
        const auto & stage = m_reading.stages.at(i);
        const QRectF cell { static_cast<double>(i) * (stageWidth + gap), stageTop, stageWidth, stageHeight };
        painter->fillRect(cell, troughColor);
        const double alpha = 0.25 + 0.75 * std::clamp(stage.activity, 0.0, 1.0);
        if (stage.enabled) {
            auto fill = m_accentColor;
            fill.setAlphaF(static_cast<float>(alpha));
            painter->fillRect(cell.adjusted(1, 1, -1, -1), fill);
        }
        // Dark on a brightly lit light, light on a dim one
        painter->setPen(stage.enabled ? (alpha > 0.6 ? troughColor : valueColor) : offColor);
        painter->drawText(cell, Qt::AlignCenter, metrics.elidedText(stage.label, Qt::ElideRight, cell.width() - 2));
    }
}

} // namespace noteahead
