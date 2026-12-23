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

#include "note_column_renderer_test.hpp"

#include "../../application/models/note_column_line_container_helper.hpp"
#include "../../application/models/note_column_model.hpp"
#include "../../application/service/audio_clip_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../application/service/util_service.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../domain/tracker/line.hpp"
#include "../../infra/data_service.hpp"
#include "../../view/qml/Editor/note_column_renderer.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QImage>
#include <QPainter>
#include <QSignalSpy>
#include <QTest>

#include <set>

namespace noteahead {

using Values = std::vector<std::optional<double>>;
using Runs = std::vector<std::pair<size_t, size_t>>;

namespace {

constexpr int imageWidth = 80;
constexpr int imageHeight = 320;
constexpr int visibleLines = 32;
constexpr int rowHeight = imageHeight / visibleLines;

//! Rows carrying a pixel of the curve colour, after painting one automation over the given lines.
//!
//! Painted into an image rather than asserted through the geometry, because the defect this guards
//! against was a run of one point producing a perfectly valid but entirely invisible polyline.
std::set<int> paintedCurveRows(quint64 line0, quint64 line1)
{
    const auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    const auto selectionService = std::make_shared<SelectionService>();
    const auto settingsService = std::make_shared<SettingsService>();
    const auto editorService = std::make_shared<EditorService>(selectionService, settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>());
    const auto utilService = std::make_shared<UtilService>();
    const auto helper = std::make_shared<NoteColumnLineContainerHelper>(automationService, editorService, selectionService, settingsService, utilService);

    NoteColumnModel model { { 0, 0, 0 }, editorService, helper, settingsService };
    NoteColumnModel::LineList lines;
    for (int i = 0; i < 10; i++) {
        lines.push_back(std::make_shared<Line>(static_cast<size_t>(i)));
    }
    model.setColumnData(lines);

    // Flat at mid level, so the trace sits well inside the column and away from the margins
    automationService->addMidiCcAutomation(0, 0, 0, 64, line0, line1, 64, 64, {}, true, 8, 0);

    NoteColumnRenderer renderer;
    renderer.setWidth(imageWidth);
    renderer.setHeight(imageHeight);
    renderer.setVisibleLines(visibleLines);
    renderer.setModel(&model);
    renderer.setAutomationDisplayMode(static_cast<int>(Constants::AutomationDisplayMode::Curve));
    renderer.setAutomationCurveColors(QVariantList { QColor { "#00ff00" } });

    QImage image { imageWidth, imageHeight, QImage::Format_ARGB32 };
    image.fill(Qt::black);
    QPainter painter { &image };
    renderer.paint(&painter);
    painter.end();

    // The note text is drawn in greys, so only a pixel that is green and nothing else is the curve
    std::set<int> rows;
    for (int y = 0; y < image.height(); y++) {
        for (int x = 0; x < image.width(); x++) {
            const auto pixel = image.pixel(x, y);
            if (qGreen(pixel) > 60 && qRed(pixel) < 60 && qBlue(pixel) < 60) {
                rows.insert(y / rowHeight);
            }
        }
    }
    return rows;
}

//! Row the given line lands on: the model shifts the lines down by the position bar.
int rowForLine(int line)
{
    const EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(),
                                        std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    return line + static_cast<int>(editorService.positionBarLine());
}

//! A column with one flat MIDI CC automation at mid level over lines 2 to 8, in a renderer ready to
//! be asked what is under a point.
struct CurveColumn
{
    std::shared_ptr<AutomationService> automationService { std::make_shared<AutomationService>(std::make_shared<PropertyService>()) };
    std::shared_ptr<SelectionService> selectionService { std::make_shared<SelectionService>() };
    std::shared_ptr<SettingsService> settingsService { std::make_shared<SettingsService>() };
    std::shared_ptr<EditorService> editorService { std::make_shared<EditorService>(selectionService, settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>()) };
    std::shared_ptr<NoteColumnLineContainerHelper> helper { std::make_shared<NoteColumnLineContainerHelper>(automationService, editorService, selectionService, settingsService, std::make_shared<UtilService>()) };
    NoteColumnModel model { { 0, 0, 0 }, editorService, helper, settingsService };
    NoteColumnRenderer renderer;
    quint64 automationId { 0 };

    CurveColumn()
    {
        NoteColumnModel::LineList lines;
        for (int i = 0; i < 10; i++) {
            lines.push_back(std::make_shared<Line>(static_cast<size_t>(i)));
        }
        model.setColumnData(lines);
        automationId = automationService->addMidiCcAutomation(0, 0, 0, 64, 2, 8, 64, 64, {}, true, 8, 0);
        renderer.setWidth(imageWidth);
        renderer.setHeight(imageHeight);
        renderer.setVisibleLines(visibleLines);
        renderer.setModel(&model);
        renderer.setAutomationDisplayMode(static_cast<int>(Constants::AutomationDisplayMode::Curve));
    }

    //! Where the trace crosses the given line: the renderer insets the value axis by its margin.
    QPointF traceAt(int line) const
    {
        const double margin = std::min(4.0, imageWidth / 8.0);
        const double x = margin + 64.0 / 127.0 * (imageWidth - 2.0 * margin);
        return { x, (rowForLine(line) + 0.5) * rowHeight };
    }
};

} // namespace

void NoteColumnRendererTest::test_valueRuns_allUnset_shouldFindNothing()
{
    QVERIFY(NoteColumnRenderer::valueRuns(Values(4)).empty());
}

void NoteColumnRendererTest::test_valueRuns_allSet_shouldFindOneRun()
{
    const Values values { 0.0, 0.25, 0.5, 1.0 };

    const auto runs = NoteColumnRenderer::valueRuns(values);

    QCOMPARE(runs, (Runs { { 0, 3 } }));
}

void NoteColumnRendererTest::test_valueRuns_singleValue_shouldFindRunOfOne()
{
    // What a single-line automation collapses to. It has no segment to draw, so the renderer has to
    // tell it apart from a longer run instead of handing it to drawPolyline, which would paint nothing.
    const Values values { std::nullopt, 0.5, std::nullopt };

    const auto runs = NoteColumnRenderer::valueRuns(values);

    QCOMPARE(runs, (Runs { { 1, 1 } }));
}

void NoteColumnRendererTest::test_valueRuns_singleValueAtStart_shouldFindRunOfOne()
{
    // A longer automation scrolled so that only its last row is on screen clips to this
    const Values values { 0.5, std::nullopt, std::nullopt };

    const auto runs = NoteColumnRenderer::valueRuns(values);

    QCOMPARE(runs, (Runs { { 0, 0 } }));
}

void NoteColumnRendererTest::test_valueRuns_singleValueAtEnd_shouldFindRunOfOne()
{
    const Values values { std::nullopt, std::nullopt, 0.5 };

    const auto runs = NoteColumnRenderer::valueRuns(values);

    QCOMPARE(runs, (Runs { { 2, 2 } }));
}

void NoteColumnRendererTest::test_valueRuns_gap_shouldSplitIntoRuns()
{
    // The gap has to break the run, so a stretch the automation does not reach stays a gap on screen
    const Values values { 0.0, 0.5, std::nullopt, 1.0, 0.75 };

    const auto runs = NoteColumnRenderer::valueRuns(values);

    QCOMPARE(runs, (Runs { { 0, 1 }, { 3, 4 } }));
}

void NoteColumnRendererTest::test_valueRuns_empty_shouldFindNothing()
{
    QVERIFY(NoteColumnRenderer::valueRuns({}).empty());
}

void NoteColumnRendererTest::test_paint_singleLineAutomation_shouldDrawMarkOnItsRow()
{
    const auto rows = paintedCurveRows(4, 4);

    // An automation on one line used to paint nothing: one point makes no polyline segment
    QCOMPARE(rows, (std::set<int> { rowForLine(4) }));
}

void NoteColumnRendererTest::test_paint_multiLineAutomation_shouldDrawTrace()
{
    const auto rows = paintedCurveRows(4, 7);

    QCOMPARE(*rows.begin(), rowForLine(4));
    QCOMPARE(*rows.rbegin(), rowForLine(7));
}

void NoteColumnRendererTest::test_automationCurveAt_onTrace_shouldFindAutomation()
{
    CurveColumn column;
    const auto point = column.traceAt(5);

    const auto curve = column.renderer.automationCurveAt(point.x(), point.y());

    QCOMPARE(curve.value("id").toULongLong(), column.automationId);
    QCOMPARE(curve.value("kind").toInt(), static_cast<int>(AutomationService::AutomationKind::MidiCc));
}

void NoteColumnRendererTest::test_automationCurveAt_awayFromTrace_shouldFindNothing()
{
    CurveColumn column;
    const auto point = column.traceAt(5);

    // Beside the trace on a line it covers, and on the trace's x on a line it does not reach
    QVERIFY(column.renderer.automationCurveAt(1.0, point.y()).isEmpty());
    QVERIFY(column.renderer.automationCurveAt(point.x(), column.traceAt(0).y()).isEmpty());
}

void NoteColumnRendererTest::test_automationCurveAt_tintMode_shouldFindNothing()
{
    // No curve is drawn in Tint mode, so there is nothing to click on
    CurveColumn column;
    column.renderer.setAutomationDisplayMode(static_cast<int>(Constants::AutomationDisplayMode::Tint));
    const auto point = column.traceAt(5);

    QVERIFY(column.renderer.automationCurveAt(point.x(), point.y()).isEmpty());
}

void NoteColumnRendererTest::test_setHoverPosition_onTrace_shouldHoverCurve()
{
    CurveColumn column;
    QSignalSpy spy { &column.renderer, &NoteColumnRenderer::automationCurveHoveredChanged };
    const auto point = column.traceAt(5);

    column.renderer.setHoverPosition(point.x(), point.y());
    column.renderer.setHoverPosition(point.x(), column.traceAt(6).y());

    // Moving along the same curve is no change, so it must not signal again
    QVERIFY(column.renderer.automationCurveHovered());
    QCOMPARE(spy.count(), 1);
}

void NoteColumnRendererTest::test_setHoverPosition_awayFromTrace_shouldClearHover()
{
    CurveColumn column;
    const auto point = column.traceAt(5);
    column.renderer.setHoverPosition(point.x(), point.y());

    column.renderer.setHoverPosition(1.0, point.y());

    QVERIFY(!column.renderer.automationCurveHovered());
}

void NoteColumnRendererTest::test_setAutomationDisplayMode_tint_shouldClearHover()
{
    CurveColumn column;
    const auto point = column.traceAt(5);
    column.renderer.setHoverPosition(point.x(), point.y());

    column.renderer.setAutomationDisplayMode(static_cast<int>(Constants::AutomationDisplayMode::Tint));

    QVERIFY(!column.renderer.automationCurveHovered());
}

void NoteColumnRendererTest::test_rowPaintData_shouldMatchModelRoles()
{
    CurveColumn column;

    NoteData noteOn;
    noteOn.setAsNoteOn(60, 100);
    noteOn.setDelay(5);
    noteOn.setPan(64);

    NoteData noteOff;
    noteOff.setAsNoteOff();

    NoteData panOnly;
    panOnly.setPan(32);

    const NoteColumnModel::LineList lines {
        std::make_shared<Line>(0),
        std::make_shared<Line>(1, noteOn),
        std::make_shared<Line>(2, noteOff),
        std::make_shared<Line>(3, panOnly)
    };

    NoteData ghostNoteOn;
    ghostNoteOn.setAsNoteOn(64, 90);
    const NoteColumnModel::LineList prevLines {
        std::make_shared<Line>(0),
        std::make_shared<Line>(1, ghostNoteOn)
    };
    const NoteColumnModel::LineList nextLines {
        std::make_shared<Line>(0),
        std::make_shared<Line>(1, noteOff)
    };

    column.model.setColumnData(lines);
    column.model.setGhostData(prevLines, nextLines);
    column.model.setLineFocused(1, 2);

    bool sawGhostRow = false;
    bool sawFocusedRow = false;
    bool sawActiveRow = false;

    for (int row = 0; row < column.model.rowCount(); row++) {
        const QModelIndex idx = column.model.index(row, 0);
        const auto paintData = column.model.rowPaintData(row);

        QCOMPARE(paintData.isVirtualRow, column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::IsVirtualRow)).toBool());
        QCOMPARE(paintData.isGhostRow, column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::IsGhostRow)).toBool());

        if (!paintData.isVirtualRow || paintData.isGhostRow) {
            QCOMPARE(paintData.bgColor, qvariant_cast<QColor>(column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::Color))));
            QCOMPARE(paintData.lineText, column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::Line)).toString());
            const QString noteText = column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::Note)).toString();
            QCOMPARE(paintData.hasNote, noteText != "" && noteText != "---");
            QCOMPARE(paintData.isFocused, column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::IsFocused)).toBool());
            QCOMPARE(paintData.lineColumn, column.model.data(idx, static_cast<int>(NoteColumnModel::DataRole::LineColumn)).toInt());

            sawGhostRow = sawGhostRow || paintData.isGhostRow;
            sawActiveRow = sawActiveRow || !paintData.isVirtualRow;
            sawFocusedRow = sawFocusedRow || paintData.isFocused;
        }
    }

    QVERIFY(sawGhostRow);
    QVERIFY(sawActiveRow);
    QVERIFY(sawFocusedRow);

    QImage first { imageWidth, imageHeight, QImage::Format_ARGB32 };
    first.fill(Qt::black);
    QPainter p1 { &first };
    column.renderer.paint(&p1);
    p1.end();

    QImage second { imageWidth, imageHeight, QImage::Format_ARGB32 };
    second.fill(Qt::black);
    QPainter p2 { &second };
    column.renderer.paint(&p2);
    p2.end();

    QCOMPARE(first, second);
}

void NoteColumnRendererTest::test_audioClip_shouldBeDrawnFromItsStartToItsEnd()
{
    CurveColumn column;
    const auto audioClipService = std::make_shared<AudioClipService>(column.editorService);
    column.model.setAudioClipService(audioClipService);
    column.renderer.setAudioClipColor(QColor { "#0000ff" });

    // Three lines, starting halfway through line 2. The file is missing, which draws the block alone.
    AudioClip clip;
    clip.id = 7;
    clip.filePath = "/nonexistent/take.wav";
    clip.line = 2;
    clip.delayTicks = column.editorService->ticksPerLine() / 2;
    clip.sampleRate = 48000;
    clip.frameCount = static_cast<uint64_t>(3 * clip.framesPerLine(static_cast<double>(column.editorService->beatsPerMinute()), column.editorService->linesPerBeat()));
    column.editorService->setAudioClips({ 0, 0, 0 }, { clip });

    const auto yOf = [](double line) { return (rowForLine(0) + line) * rowHeight; };
    QCOMPARE(column.renderer.audioClipAt(yOf(2.4)), quint64 { 0 });
    QCOMPARE(column.renderer.audioClipAt(yOf(2.6)), quint64 { 7 });
    QCOMPARE(column.renderer.audioClipAt(yOf(5.4)), quint64 { 7 });
    QCOMPARE(column.renderer.audioClipAt(yOf(5.6)), quint64 { 0 });

    QCOMPARE(column.renderer.audioClipPartAt(yOf(2.5) + 1.0), static_cast<int>(AudioClipPart::Start));
    QCOMPARE(column.renderer.audioClipPartAt(yOf(4.0)), static_cast<int>(AudioClipPart::Body));
    QCOMPARE(column.renderer.audioClipPartAt(yOf(5.5) - 1.0), static_cast<int>(AudioClipPart::End));

    QImage image { imageWidth, imageHeight, QImage::Format_ARGB32 };
    image.fill(Qt::black);
    QPainter painter { &image };
    column.renderer.paint(&painter);
    painter.end();

    const auto blueAt = [&](double line) { return qBlue(image.pixel(1, static_cast<int>(yOf(line)))) - qRed(image.pixel(1, static_cast<int>(yOf(line)))); };
    QVERIFY(blueAt(2.2) < 10);
    QVERIFY(blueAt(2.7) > 20);
    QVERIFY(blueAt(5.2) > 20);
    QVERIFY(blueAt(5.7) < 10);
}

} // namespace noteahead

NOTEAHEAD_GUI_TEST_MAIN(note_column_renderer_test, noteahead::NoteColumnRendererTest)
