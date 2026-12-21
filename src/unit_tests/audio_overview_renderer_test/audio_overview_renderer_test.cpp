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

#include "audio_overview_renderer_test.hpp"

#include "../../view/qml/Dialogs/audio_overview_renderer.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QImage>
#include <QPainter>
#include <QSignalSpy>
#include <QTest>
#include <QVariantMap>

namespace noteahead {

namespace {

QVariantList sampleNodes()
{
    return {
        QVariantMap {
          { "kind", 0 },
          { "slot", 0 },
          { "name", QStringLiteral("Synth") },
          { "column", 0 },
          { "row", 0 },
        },
        QVariantMap {
          { "kind", 2 },
          { "slot", 0 },
          { "name", QStringLiteral("Master") },
          { "column", 1 },
          { "row", 0 },
        },
    };
}

QVariantList sampleEdges()
{
    return {
        QVariantMap {
          { "kind", 0 },
          { "fromNode", 0 },
          { "toNode", 1 },
        },
    };
}

QImage renderToImage(AudioOverviewRenderer & renderer, int width = 600, int height = 300)
{
    renderer.setSize({ static_cast<qreal>(width), static_cast<qreal>(height) });
    QImage image { width, height, QImage::Format_ARGB32 };
    image.fill(Qt::black);
    QPainter painter { &image };
    renderer.paint(&painter);
    painter.end();
    return image;
}

} // namespace

void AudioOverviewRendererTest::test_nodeAt_withPanAndZoom_shouldMapViewportCoordinatesToNodes()
{
    AudioOverviewRenderer renderer;
    renderer.setNodes(sampleNodes());
    const auto rects = renderer.boxRects();
    QCOMPARE(rects.size(), 2);

    const auto rect0 { rects.at(0).toMap() };
    const auto rect1 { rects.at(1).toMap() };
    const qreal cx0 { rect0["x"].toReal() + rect0["width"].toReal() * 0.5 };
    const qreal cy0 { rect0["y"].toReal() + rect0["height"].toReal() * 0.5 };
    const qreal cx1 { rect1["x"].toReal() + rect1["width"].toReal() * 0.5 };
    const qreal cy1 { rect1["y"].toReal() + rect1["height"].toReal() * 0.5 };

    // Default pan (0, 0) and zoom (1.0)
    QCOMPARE(renderer.nodeAt(cx0, cy0), 0);
    QCOMPARE(renderer.nodeAt(cx1, cy1), 1);
    QCOMPARE(renderer.nodeAt(0.0, 0.0), -1);

    // Negative and positive panning shifts in both X and Y
    renderer.setPanX(-40.0);
    renderer.setPanY(25.0);
    QCOMPARE(renderer.nodeAt(cx0 - 40.0, cy0 + 25.0), 0);
    QCOMPARE(renderer.nodeAt(cx1 - 40.0, cy1 + 25.0), 1);
    QCOMPARE(renderer.nodeAt(rect0["x"].toReal() - 40.0 - 1.0, cy0 + 25.0), -1);
    QCOMPARE(renderer.nodeAt(-200.0, -200.0), -1);

    // Zoomed in (2.0) with diagonal pan
    renderer.setZoom(2.0);
    renderer.setPanX(80.0);
    renderer.setPanY(-15.0);
    QCOMPARE(renderer.nodeAt(cx0 * 2.0 + 80.0, cy0 * 2.0 - 15.0), 0);
    QCOMPARE(renderer.nodeAt(cx1 * 2.0 + 80.0, cy1 * 2.0 - 15.0), 1);
    QCOMPARE(renderer.nodeAt(10.0, 10.0), -1);

    // Zoomed out (0.5)
    renderer.setZoom(0.5);
    renderer.setPanX(12.0);
    renderer.setPanY(18.0);
    QCOMPARE(renderer.nodeAt(cx0 * 0.5 + 12.0, cy0 * 0.5 + 18.0), 0);
    QCOMPARE(renderer.nodeAt(cx1 * 0.5 + 12.0, cy1 * 0.5 + 18.0), 1);
}

void AudioOverviewRendererTest::test_hitTest_shouldIdentifyInsertCellsAcrossPanAndZoom()
{
    QVariantList cells;
    cells << QVariantMap { { "kind", 3 }, { "label", QStringLiteral("Reverb") }, { "enabled", true } };
    cells << QVariantMap { { "kind", 3 }, { "label", QStringLiteral("Gain") }, { "enabled", true } };

    QVariantList nodes;
    nodes << QVariantMap {
        { "kind", 3 },
        { "slot", 0 },
        { "name", QStringLiteral("Reverb") },
        { "column", 0 },
        { "row", 0 },
        { "chain", cells },
    };

    AudioOverviewRenderer renderer;
    renderer.setNodes(nodes);

    // First cell of column 0 / row 0 sits at logical x=[28..68+], y=[61..87]
    const qreal cell0X { 40.0 };
    const qreal cell0Y { 74.0 };
    const auto hit0 { renderer.hitTest(cell0X, cell0Y) };
    QCOMPARE(hit0["nodeIndex"].toInt(), 0);
    QCOMPARE(hit0["cellIndex"].toInt(), 0);

    // Node header inside box returns nodeIndex 0, cellIndex -1
    const auto headerHit { renderer.hitTest(40.0, 32.0) };
    QCOMPARE(headerHit["nodeIndex"].toInt(), 0);
    QCOMPARE(headerHit["cellIndex"].toInt(), -1);

    // With pan & zoom applied, hitTest maps viewport coordinates accurately
    renderer.setZoom(1.5);
    renderer.setPanX(30.0);
    renderer.setPanY(-12.0);
    const auto zoomedHit { renderer.hitTest(cell0X * 1.5 + 30.0, cell0Y * 1.5 - 12.0) };
    QCOMPARE(zoomedHit["nodeIndex"].toInt(), 0);
    QCOMPARE(zoomedHit["cellIndex"].toInt(), 0);
}

void AudioOverviewRendererTest::test_edgeTelemetry_flashEnvelope_shouldAttackOnTransientAndDecayToIdle()
{
    AudioOverviewRenderer renderer;
    renderer.setNodes(sampleNodes());
    renderer.setEdges(sampleEdges());

    QSignalSpy spy { &renderer, &AudioOverviewRenderer::edgeTelemetryChanged };
    const auto idleImage { renderToImage(renderer) };

    // Sharp transient onset flashes the wire brighter than idle
    renderer.setEdgeTelemetry({ 0.85 });
    QCOMPARE(spy.count(), 1);
    const auto flashImage { renderToImage(renderer) };
    QVERIFY(flashImage != idleImage);

    // Decay down to idle returns wire appearance cleanly to idle state
    for (int i = 0; i < 40; i++) {
        renderer.setEdgeTelemetry({ 0.0 });
    }
    const auto decayedImage { renderToImage(renderer) };
    QCOMPARE(decayedImage, idleImage);

    // Disabling pulses keeps the wire unlit even with live telemetry
    renderer.setShowPulses(false);
    renderer.setEdgeTelemetry({ 0.9 });
    QCOMPARE(renderToImage(renderer), idleImage);
}

void AudioOverviewRendererTest::test_noteAnimation_shouldTriggerOnNewSerialAndDecayBackToIdle()
{
    AudioOverviewRenderer renderer;
    renderer.setNodes(sampleNodes());

    // Initial telemetry seeds serial without flashing existing pre-open notes
    QVariantList seedTel;
    seedTel << QVariantMap { { "lastNote", QStringLiteral("C-4") }, { "lastNoteSerial", 3 } };
    seedTel << QVariantMap {};
    renderer.setNodeTelemetry(seedTel);
    const auto idleImage { renderToImage(renderer) };

    // A new played note (incremented serial) renders the animated note badge
    QVariantList hitTel;
    hitTel << QVariantMap { { "lastNote", QStringLiteral("E-4") }, { "lastNoteSerial", 4 } };
    hitTel << QVariantMap {};
    renderer.setNodeTelemetry(hitTel);
    const auto activeImage { renderToImage(renderer) };
    QVERIFY(activeImage != idleImage);

    // After ~20 telemetry frames the shrink/fade animation returns cleanly to idle
    for (int i = 0; i < 20; i++) {
        renderer.setNodeTelemetry(hitTel);
    }
    const auto decayedImage { renderToImage(renderer) };
    QCOMPARE(decayedImage, idleImage);
}

} // namespace noteahead

NOTEAHEAD_GUI_TEST_MAIN(audio_overview_renderer_test, noteahead::AudioOverviewRendererTest)
