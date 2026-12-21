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

#ifndef AUDIO_OVERVIEW_CONTROLLER_HPP
#define AUDIO_OVERVIEW_CONTROLLER_HPP

#include "../../application/service/audio_overview_service.hpp"

#include <QObject>
#include <QVariantList>

#include <memory>

namespace noteahead {

class EffectRackController;

//! Hands the Audio Overview's graph and live telemetry to QML.
//!
//! Thin on purpose: the graph and its layout are the service's, and everything here is translation.
//! The one thing it adds is resolving an effect's raw type to the name the gallery shows, which it
//! can do and the service cannot -- that list lives in a controller, and a service must not reach up
//! into the view.
class AudioOverviewController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList nodes READ nodes NOTIFY graphChanged)
    Q_PROPERTY(QVariantList edges READ edges NOTIFY graphChanged)
    Q_PROPERTY(int columnCount READ columnCount NOTIFY graphChanged)
    Q_PROPERTY(int rowCount READ rowCount NOTIFY graphChanged)
    Q_PROPERTY(QVariantList nodeTelemetry READ nodeTelemetry NOTIFY telemetryChanged)
    Q_PROPERTY(QVariantList edgeTelemetry READ edgeTelemetry NOTIFY telemetryChanged)

public:
    using AudioOverviewServiceS = std::shared_ptr<AudioOverviewService>;
    using EffectRackControllerS = std::shared_ptr<EffectRackController>;

    AudioOverviewController(AudioOverviewServiceS audioOverviewService, EffectRackControllerS effectRackController, QObject * parent = nullptr);
    ~AudioOverviewController() override;

    //! Rebuilds from the current devices. Nothing is cached, so this is also how the view refreshes.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setLiveActive(bool active);
    Q_INVOKABLE void pollTelemetry();

    QVariantList nodes() const;
    QVariantList edges() const;
    int columnCount() const;
    int rowCount() const;
    QVariantList nodeTelemetry() const;
    QVariantList edgeTelemetry() const;

signals:
    void graphChanged();
    void telemetryChanged();

    //! The view asking for a node's own editor. Routed through UiService in QML rather than opened
    //! from here, which is how every other dialog in the application is reached.
    void deviceOpenRequested(int slotIndex);
    void masterEffectsOpenRequested();
    void effectOpenRequested(QString effectType, int slotIndex);
    void effectSendsOpenRequested(const QString & deviceName);

public slots:
    void openNode(int nodeIndex, int cellIndex = -1);

private:
    QString effectDisplayName(const QString & type, const QString & typeId) const;

    AudioOverviewServiceS m_audioOverviewService;
    EffectRackControllerS m_effectRackController;

    AudioOverviewService::Graph m_graph;
    QVariantList m_nodes;
    QVariantList m_edges;
    int m_columnCount { 0 };
    int m_rowCount { 0 };
    QVariantList m_nodeTelemetry;
    QVariantList m_edgeTelemetry;
};

} // namespace noteahead

#endif // AUDIO_OVERVIEW_CONTROLLER_HPP
