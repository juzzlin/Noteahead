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

#ifndef MAGIC_MASTER_PANEL_RENDERER_HPP
#define MAGIC_MASTER_PANEL_RENDERER_HPP

#include <QColor>
#include <QQuickPaintedItem>
#include <QString>

#include <array>

namespace noteahead {

class MagicMaster;

//! Magic Master's Performance Panel element: loudness, true peak, the limiter's boost and gain
//! reduction, and a light for each stage of the chain. Holds no effect: whoever reads one hands the
//! reading in, and the element is redrawn only when it changes.
class MagicMasterPanelRenderer : public QQuickPaintedItem
{
    Q_OBJECT

    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY accentColorChanged)
    //! Whether the ceiling is a true peak one, for the unit the Ceiling knob reads out in
    Q_PROPERTY(bool truePeak READ truePeak NOTIFY truePeakChanged)

public:
    struct Stage
    {
        QString label;
        bool enabled = false;
        //! How hard the stage works, 0..1, for the stages that report it; 1 for the others
        double activity = 0.0;

        bool operator==(const Stage &) const = default;
    };

    static constexpr size_t StageCount = 6;

    struct Reading
    {
        double shortTermLufs = -70.0;
        double integratedLufs = -70.0;
        double truePeakHoldDb = -70.0;
        double ceilingDb = 0.0;
        bool truePeak = true;
        double boostDb = 0.0;
        //! Clipper and limiter together, as a positive number
        double gainReductionDb = 0.0;
        bool calibrated = false;
        //! In the order of the chain
        std::array<Stage, StageCount> stages {};

        bool operator==(const Reading &) const = default;
    };

    explicit MagicMasterPanelRenderer(QQuickItem * parent = nullptr);

    QColor accentColor() const;
    void setAccentColor(const QColor & color);

    bool truePeak() const;

    const Reading & reading() const;
    void setReading(const Reading & reading);

    //! What @p magicMaster shows on the panel now.
    static Reading readingOf(const MagicMaster & magicMaster);

    void paint(QPainter * painter) override;

signals:
    void accentColorChanged();
    void truePeakChanged();

private:
    QColor m_accentColor { "#00aaff" };
    Reading m_reading;
};

} // namespace noteahead

#endif // MAGIC_MASTER_PANEL_RENDERER_HPP
