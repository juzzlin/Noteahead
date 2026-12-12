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

#ifndef RTA_RENDERER_HPP
#define RTA_RENDERER_HPP

#include <QQuickPaintedItem>

#include <QElapsedTimer>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace noteahead {

class RtaRenderer : public QQuickPaintedItem
{
    Q_OBJECT

    Q_PROPERTY(int dbRange READ dbRange WRITE setDbRange NOTIFY dbRangeChanged)
    Q_PROPERTY(bool showPinkNoise READ showPinkNoise WRITE setShowPinkNoise NOTIFY showPinkNoiseChanged)
    Q_PROPERTY(float pinkNoiseLevel READ pinkNoiseLevel WRITE setPinkNoiseLevel NOTIFY pinkNoiseLevelChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY accentColorChanged)
    //! The level at the top of the plot, in dB. The plot reaches dbRange below it.
    Q_PROPERTY(int topDb READ topDb WRITE setTopDb NOTIFY topDbChanged)
    //! The frequencies at the plot's edges, for a zoomed view. 20 Hz to 20 kHz by default.
    Q_PROPERTY(double minFrequency READ minFrequency WRITE setMinFrequency NOTIFY frequencyRangeChanged)
    Q_PROPERTY(double maxFrequency READ maxFrequency WRITE setMaxFrequency NOTIFY frequencyRangeChanged)
    //! A line through the band centres with the area under it filled, as the equalizers draw their
    //! spectrum, rather than bars.
    Q_PROPERTY(bool graphStyle READ graphStyle WRITE setGraphStyle NOTIFY graphStyleChanged)
    //! The top follows the loudest band rather than staying where it was set: it rises at once to
    //! a louder peak and falls only once the peaks have stayed lower for AutoTopHoldSeconds, so that
    //! the scale holds between drum hits. Frozen while nothing plays. The range is left alone.
    Q_PROPERTY(bool autoTop READ autoTop WRITE setAutoTop NOTIFY autoTopChanged)

public:
    //! Maximum body width in pixels when stretched in the Performance Panel.
    static constexpr int MaxPanelWidth = 1600;

    explicit RtaRenderer(QQuickItem * parent = nullptr);

    //! The levels to draw, one per bar, in dB.
    //!
    //! Taken as a vector straight from the analyzer rather than through a QML list: this is called
    //! sixty times a second on up to 128 bars, and boxing every one of them into a QVariant on the
    //! way through the engine costs more than drawing them does.
    //! Returns true when the levels or fitted top changed and a repaint was scheduled.
    bool setBandLevels(const std::vector<float> & levels);

    //! Where the bars sit, as normalised log-frequency spans, and which layout they came from.
    //! Returns true when the layout changed and a repaint was scheduled.
    bool setBandLayout(const std::vector<std::pair<float, float>> & positions, uint32_t generation);

    //! The layout generation last handed to setBandLayout(), so the caller can skip sending one
    //! that has not moved.
    uint32_t layoutGeneration() const;

    int dbRange() const;
    void setDbRange(int dbRange);

    bool showPinkNoise() const;
    void setShowPinkNoise(bool show);

    float pinkNoiseLevel() const;
    void setPinkNoiseLevel(float level);

    QColor accentColor() const;
    void setAccentColor(const QColor & color);

    int topDb() const;
    void setTopDb(int topDb);

    double minFrequency() const;
    void setMinFrequency(double hz);
    double maxFrequency() const;
    void setMaxFrequency(double hz);

    bool graphStyle() const;
    void setGraphStyle(bool graph);

    bool autoTop() const;
    void setAutoTop(bool autoTop);

    //! Fits the top to @p loudestDb, the loudest band now, at @p nowSeconds on any steady clock.
    //! setBandLevels() calls this while autoTop is on; public for the tests.
    void fitTop(float loudestDb, double nowSeconds);

    //! The frequency under @p x, in item coordinates, for zooming around the cursor.
    Q_INVOKABLE double frequencyAt(qreal x) const;
    //! Whether @p x is on the dB scale left of the plot.
    Q_INVOKABLE bool isOnDbScale(qreal x) const;

    void paint(QPainter * painter) override;

signals:
    void dbRangeChanged();
    void showPinkNoiseChanged();
    void pinkNoiseLevelChanged();
    void accentColorChanged();
    void topDbChanged();
    void frequencyRangeChanged();
    void graphStyleChanged();
    void autoTopChanged();

private:
    static constexpr qreal LeftMargin { 42.0 };
    static constexpr qreal RightMargin { 8.0 };
    static constexpr qreal TopMargin { 6.0 };
    static constexpr qreal BottomMargin { 22.0 };

    //! The axis the band positions are given on, and the widest the view zooms out to
    static constexpr double FullMinFrequency { 20.0 };
    static constexpr double FullMaxFrequency { 20000.0 };

    //! The span the graph averages each band over. Light: a 1/24-octave analysis keeps most of
    //! its detail, while neighbouring bands stop jumping against each other.
    static constexpr double GraphSmoothingOctaves { 1.0 / 12.0 };

    //! How far below 0 dBFS the warning colour starts, as a share of the plot's range
    static constexpr float WarningSpanShare { 0.1f };

    //! Room left above the loudest band when the top is fitted, and the step it is fitted to: the
    //! grid's, so the lines and their labels stay round numbers
    static constexpr float AutoTopHeadroomDb { 3.0f };
    static constexpr int AutoTopStepDb { 6 };
    //! How long the peaks have to stay lower before the top comes down to them
    static constexpr double AutoTopHoldSeconds { 2.0 };
    //! Below this nothing is playing, and the top is left where it is
    static constexpr float AutoTopSilenceDb { -90.0f };
    //! The same limits as moving the top by hand
    static constexpr int MinTopDb { -60 };
    static constexpr int MaxTopDb { 12 };

    static QColor barColor(float levelDb, float floorDb, float topDb, const QColor & accent);
    //! Where @p freq falls across the plot, 0..1 at the current zoom.
    double frequencyPosition(double freq) const;
    //! Where a band position, 0..1 of the full 20 Hz to 20 kHz axis, falls at the current zoom.
    double zoomedPosition(double fullPosition) const;
    //! The levels with neighbours averaged in power over GraphSmoothingOctaves, for the graph.
    std::vector<float> smoothedLevels() const;

    std::vector<float> m_bands;
    std::vector<std::pair<float, float>> m_bandPositions;
    uint32_t m_layoutGeneration = 0;
    int m_dbRange = 60;
    bool m_showPinkNoise = true;
    float m_pinkNoiseLevel = -18.0f;
    QColor m_accentColor { 0, 180, 255 };
    int m_topDb { 0 };
    double m_minFrequency { 20.0 };
    double m_maxFrequency { 20000.0 };
    bool m_graphStyle { false };
    bool m_autoTop { false };
    //! Since when the peaks have stayed a step or more below the top, and the highest top they
    //! would have asked for in that time
    std::optional<double> m_lowSince;
    int m_lowTopDb { 0 };
    QElapsedTimer m_clock;
};

} // namespace noteahead

#endif // RTA_RENDERER_HPP
