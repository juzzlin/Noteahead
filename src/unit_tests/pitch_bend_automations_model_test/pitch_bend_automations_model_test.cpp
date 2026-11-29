// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "pitch_bend_automations_model_test.hpp"

#include "../../application/models/pitch_bend_automations_model.hpp"
#include "../../domain/midi/pitch_bend_automation.hpp"

#include "../../application/models/automation_curve_editor.hpp"
#include "unit_tests/runner/test_runner.hpp"
#include <QSignalSpy>
#include <QTest>

namespace noteahead {

void PitchBendAutomationsModelTest::test_addPitchBendAutomations_shouldAddAutomations()
{
    const AutomationLocation location { 1, 2, 3 };
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, location, interpolation, "Comment", true };

    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Column)), static_cast<quint64>(automation.location().column()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Comment)), automation.comment());
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Enabled)), automation.enabled());
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Id)), static_cast<quint64>(automation.id()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Line0)), static_cast<quint64>(automation.interpolation().line0));
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Line1)), static_cast<quint64>(automation.interpolation().line1));
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Pattern)), static_cast<quint64>(automation.location().pattern()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Track)), static_cast<quint64>(automation.location().track()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Value0)), automation.interpolation().value0);
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Value1)), automation.interpolation().value1);
}

void PitchBendAutomationsModelTest::test_requestPitchBendAutomations_shouldFilterAutomations()
{
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, { 1, 2, 3 }, interpolation, {} };

    PitchBendAutomationsModel model;
    QSignalSpy pitchBendAutomationsRequestedSpy { &model, &PitchBendAutomationsModel::pitchBendAutomationsRequested };
    model.requestPitchBendAutomationsByLine(1, 2, 3, 10);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 1);

    model.requestPitchBendAutomationsByLine(1, 2, 3, 23);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 2);

    model.requestPitchBendAutomationsByLine(1, 2, 3, 11);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 3);

    model.requestPitchBendAutomationsByLine(1, 2, 3, 15);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 4);

    model.requestPitchBendAutomationsByLine(1, 2, 3, 22);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 5);

    model.requestPitchBendAutomationsByColumn(1, 2, 3);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 6);

    model.requestPitchBendAutomationsByColumn(1, 2, 4);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 7);

    model.requestPitchBendAutomationsByColumn(2, 2, 3);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 8);

    model.requestPitchBendAutomationsByTrack(1, 2);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 9);

    model.requestPitchBendAutomationsByTrack(1, 3);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 10);

    model.requestPitchBendAutomationsByTrack(2, 2);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 11);

    model.requestPitchBendAutomationsByPattern(1);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 12);

    model.requestPitchBendAutomationsByPattern(2);
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 13);

    model.requestPitchBendAutomations();
    model.setPitchBendAutomations({ automation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(pitchBendAutomationsRequestedSpy.count(), 14);
}

void PitchBendAutomationsModelTest::test_setData_shouldUpdateAutomationData()
{
    using Role = PitchBendAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, location, interpolation, "Old Comment" };
    std::optional<PitchBendAutomation> updatedAutomation;
    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });
    QSignalSpy pitchBendAutomationChangedSpy { &model, &PitchBendAutomationsModel::pitchBendAutomationChanged };
    connect(&model, &PitchBendAutomationsModel::pitchBendAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });
    QModelIndex index = model.index(0);

    // Try setting a new comment
    const QString newComment = "New Comment";
    QVERIFY(model.setData(index, newComment, static_cast<int>(Role::Comment)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Comment)).toString(), newComment);
    QVERIFY(!model.setData(index, newComment, static_cast<int>(Role::Comment)));

    // Try setting enabled
    QVERIFY(model.setData(index, false, static_cast<int>(Role::Enabled)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Enabled)).toBool(), false);
    QVERIFY(model.setData(index, true, static_cast<int>(Role::Enabled)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Enabled)).toBool(), true);
    QVERIFY(!model.setData(index, true, static_cast<int>(Role::Enabled)));

    // Try setting new line0 and line1 values
    QVERIFY(model.setData(index, 123u, static_cast<int>(Role::Line0)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Line0)).toUInt(), 123u);
    QVERIFY(!model.setData(index, 123u, static_cast<int>(Role::Line0)));
    QVERIFY(model.setData(index, 321u, static_cast<int>(Role::Line1)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Line1)).toUInt(), 321u);
    QVERIFY(!model.setData(index, 321u, static_cast<int>(Role::Line1)));

    // Try setting new value0 and value1
    QVERIFY(model.setData(index, 75, static_cast<int>(Role::Value0)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Value0)).toInt(), 75);
    QVERIFY(!model.setData(index, 75, static_cast<int>(Role::Value0)));
    QVERIFY(model.setData(index, 25, static_cast<int>(Role::Value1)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Value1)).toInt(), 25);
    QVERIFY(!model.setData(index, 25, static_cast<int>(Role::Value1)));

    // These should not be settable
    QVERIFY(!model.setData(index, 8u, static_cast<int>(Role::Pattern)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Pattern)).toUInt(), automation.location().pattern());
    QVERIFY(!model.setData(index, 5u, static_cast<int>(Role::Track)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Track)).toUInt(), automation.location().track());
    QVERIFY(!model.setData(index, 2u, static_cast<int>(Role::Column)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Column)).toUInt(), automation.location().column());
    QVERIFY(!model.setData(index, 99u, static_cast<int>(Role::Id)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Id)).toUInt(), automation.id());

    // Verify that correct automation data gets emitted on apply
    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(pitchBendAutomationChangedSpy.count(), 1);
    QCOMPARE(updatedAutomation->comment(), model.data(index, static_cast<int>(Role::Comment)).toString());
    QCOMPARE(updatedAutomation->enabled(), model.data(index, static_cast<int>(Role::Enabled)).toBool());
    QCOMPARE(updatedAutomation->interpolation().line0, model.data(index, static_cast<int>(Role::Line0)).toUInt());
    QCOMPARE(updatedAutomation->interpolation().line1, model.data(index, static_cast<int>(Role::Line1)).toUInt());
    QCOMPARE(updatedAutomation->interpolation().value0, model.data(index, static_cast<int>(Role::Value0)).toInt());
    QCOMPARE(updatedAutomation->interpolation().value1, model.data(index, static_cast<int>(Role::Value1)).toInt());
    QCOMPARE(updatedAutomation->location().pattern(), model.data(index, static_cast<int>(Role::Pattern)).toUInt());
    QCOMPARE(updatedAutomation->location().track(), model.data(index, static_cast<int>(Role::Track)).toUInt());
    QCOMPARE(updatedAutomation->location().column(), model.data(index, static_cast<int>(Role::Column)).toUInt());
}

void PitchBendAutomationsModelTest::test_setData_shouldUpdateModulationData()
{
    using Role = PitchBendAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, location, interpolation, "Old Comment" };
    std::optional<PitchBendAutomation> updatedAutomation;
    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });
    QSignalSpy pitchBendAutomationChangedSpy { &model, &PitchBendAutomationsModel::pitchBendAutomationChanged };
    connect(&model, &PitchBendAutomationsModel::pitchBendAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });
    QModelIndex index = model.index(0);

    QVERIFY(model.setData(index, 10u, static_cast<int>(Role::Modulation_Cycles)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Cycles)).toUInt(), 10u);
    QVERIFY(!model.setData(index, 10u, static_cast<int>(Role::Modulation_Cycles)));

    QVERIFY(model.setData(index, 50.0f, static_cast<int>(Role::Modulation_Amplitude)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Amplitude)).toFloat(), 50.0f);
    QVERIFY(!model.setData(index, 50.0f, static_cast<int>(Role::Modulation_Amplitude)));

    QVERIFY(model.setData(index, true, static_cast<int>(Role::Modulation_Inverted)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Inverted)).toBool(), true);
    QVERIFY(!model.setData(index, true, static_cast<int>(Role::Modulation_Inverted)));

    QVERIFY(model.setData(index, 1, static_cast<int>(Role::Modulation_Type)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Type)).toInt(), 1);
    QVERIFY(!model.setData(index, 1, static_cast<int>(Role::Modulation_Type)));

    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(pitchBendAutomationChangedSpy.count(), 1);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Cycles)).toUInt(), static_cast<uint>(updatedAutomation->modulation().cycles));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Amplitude)).toFloat(), updatedAutomation->modulation().amplitude);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Inverted)).toBool(), updatedAutomation->modulation().inverted);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Type)).toInt(), static_cast<int>(updatedAutomation->modulation().type));
}

void PitchBendAutomationsModelTest::test_setData_shouldHandleNegativeValues()
{
    using Role = PitchBendAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 0, 0 };
    PitchBendAutomation automation { 42, location, interpolation, "" };

    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });
    QModelIndex index = model.index(0);

    // Try setting negative values
    QVERIFY(model.setData(index, -50, static_cast<int>(Role::Value0)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Value0)).toInt(), -50);

    QVERIFY(model.setData(index, -100, static_cast<int>(Role::Value1)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Value1)).toInt(), -100);
}

void PitchBendAutomationsModelTest::test_removeAt_shouldRemoveAutomationData()
{
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, { 1, 2, 3 }, interpolation, "Old Comment" };

    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });
    QSignalSpy PitchBendAutomationDeletedSpy { &model, &PitchBendAutomationsModel::pitchBendAutomationDeleted };

    model.removeAt(0);
    QCOMPARE(model.rowCount(), 0);

    model.applyAll();
    QCOMPARE(PitchBendAutomationDeletedSpy.count(), 1);
}

void PitchBendAutomationsModelTest::test_changeModulationType_shouldUpdateModulationType()
{
    using Role = PitchBendAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, location, interpolation, "Old Comment" };
    std::optional<PitchBendAutomation> updatedAutomation;
    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });
    QSignalSpy pitchBendAutomationChangedSpy { &model, &PitchBendAutomationsModel::pitchBendAutomationChanged };
    connect(&model, &PitchBendAutomationsModel::pitchBendAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });

    // Change to Random (1)
    model.changeModulationType(0, 1);
    QCOMPARE(model.data(model.index(0), static_cast<int>(Role::Modulation_Type)).toInt(), 1);

    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(pitchBendAutomationChangedSpy.count(), 1);
    QCOMPARE(static_cast<int>(updatedAutomation->modulation().type), 1);
}

void PitchBendAutomationsModelTest::test_setData_eventsPerBeat_shouldMapMinusOneToUnset()
{
    using Role = PitchBendAutomationsModel::DataRole;

    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ PitchBendAutomation { 42, { 1, 2, 3 }, { 11, 22, 33, 44 }, {} } });
    std::optional<PitchBendAutomation> updatedAutomation;
    connect(&model, &PitchBendAutomationsModel::pitchBendAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });
    const auto index = model.index(0);

    // Unset reads as -1, which is what the dialogs show as once a line
    QCOMPARE(model.data(index, static_cast<int>(Role::EventsPerBeat)).toInt(), -1);
    QVERIFY(!model.setData(index, -1, static_cast<int>(Role::EventsPerBeat)));

    QVERIFY(model.setData(index, 0, static_cast<int>(Role::EventsPerBeat)));
    QCOMPARE(model.data(index, static_cast<int>(Role::EventsPerBeat)).toInt(), 0);
    QVERIFY(model.setData(index, 2, static_cast<int>(Role::EventsPerBeat)));
    QVERIFY(model.setData(index, 1, static_cast<int>(Role::LineOffset)));
    QCOMPARE(model.data(index, static_cast<int>(Role::LineOffset)).toInt(), 1);

    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(updatedAutomation->eventsPerBeat(), std::optional<uint8_t> { 2 });
    QCOMPARE(updatedAutomation->lineOffset(), 1);

    QVERIFY(model.setData(index, -1, static_cast<int>(Role::EventsPerBeat)));
    model.applyAll();
    QVERIFY(!updatedAutomation->eventsPerBeat().has_value());
}

void PitchBendAutomationsModelTest::test_applyValues_shouldReplaceParametersButNotLocationOrEnabled()
{
    using Role = PitchBendAutomationsModel::DataRole;

    // Copying onto an automation changes what it does, not where it lives: an automation copied over
    // would otherwise jump to the column it was copied from.
    const AutomationLocation location { 1, 2, 3 };
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, -50, 50 };
    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ PitchBendAutomation { 42, location, interpolation, "Old comment" } });
    const auto index = model.index(0);
    QVERIFY(model.setData(index, false, static_cast<int>(Role::Enabled)));

    QSignalSpy replacedSpy { &model, &PitchBendAutomationsModel::automationReplaced };

    model.applyValues(0, QVariantMap { { "line0", 5 }, { "line1", 55 }, { "value0", -100 }, { "value1", 100 }, { "curve", static_cast<int>(Interpolator::CurveType::Exponential) }, { "modulationType", 1 }, { "modulationCycles", 4 }, { "eventsPerBeat", 0 }, { "lineOffset", 3 }, { "comment", "New comment" } });

    QCOMPARE(model.data(index, static_cast<int>(Role::Line0)).toUInt(), 5u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Line1)).toUInt(), 55u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Value0)).toInt(), -100);
    QCOMPARE(model.data(index, static_cast<int>(Role::Value1)).toInt(), 100);
    QCOMPARE(model.data(index, static_cast<int>(Role::Curve)).toInt(), static_cast<int>(Interpolator::CurveType::Exponential));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Type)).toInt(), 1);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Cycles)).toUInt(), 4u);
    QCOMPARE(model.data(index, static_cast<int>(Role::EventsPerBeat)).toInt(), 0);
    QCOMPARE(model.data(index, static_cast<int>(Role::LineOffset)).toInt(), 3);
    QCOMPARE(model.data(index, static_cast<int>(Role::Comment)).toString(), QString { "New comment" });

    QCOMPARE(model.data(index, static_cast<int>(Role::Pattern)).toUInt(), 1u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Track)).toUInt(), 2u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Column)).toUInt(), 3u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Enabled)).toBool(), false);

    QCOMPARE(replacedSpy.count(), 1);
    QCOMPARE(replacedSpy.at(0).at(0).toInt(), 0);
}

void PitchBendAutomationsModelTest::test_requestPitchBendAutomationsBySelection_shouldFilterByColumnsAndLines()
{
    // Column 3 of track 2 in pattern 1, over lines 11 to 22
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    PitchBendAutomation automation { 42, { 1, 2, 3 }, interpolation, {} };
    PitchBendAutomationsModel model;

    const auto rows = [&](quint64 pattern, quint64 track, quint64 minColumn, quint64 maxColumn, quint64 minLine, quint64 maxLine) {
        model.requestPitchBendAutomationsBySelection(pattern, track, minColumn, maxColumn, minLine, maxLine);
        model.setPitchBendAutomations({ automation });
        return model.rowCount();
    };

    // A selection over its column and any of its lines finds it, overlapping either end
    QCOMPARE(rows(1, 2, 3, 3, 11, 22), 1);
    QCOMPARE(rows(1, 2, 0, 5, 0, 11), 1);
    QCOMPARE(rows(1, 2, 2, 3, 22, 40), 1);
    QCOMPARE(rows(1, 2, 3, 4, 15, 16), 1);
    // Next to it on either axis does not
    QCOMPARE(rows(1, 2, 0, 2, 11, 22), 0);
    QCOMPARE(rows(1, 2, 4, 6, 11, 22), 0);
    QCOMPARE(rows(1, 2, 3, 3, 0, 10), 0);
    QCOMPARE(rows(1, 2, 3, 3, 23, 40), 0);
    // Nor another track or pattern
    QCOMPARE(rows(1, 3, 3, 3, 11, 22), 0);
    QCOMPARE(rows(2, 2, 3, 3, 11, 22), 0);
}

void PitchBendAutomationsModelTest::test_changeCurve_drawn_shouldStartFromTheRamp()
{
    PitchBendAutomation automation { 42, { 1, 2, 3 }, { 0, 8, -50, 25 }, {} };
    PitchBendAutomationsModel model;
    model.setPitchBendAutomations({ automation });

    model.changeCurve(0, static_cast<int>(Interpolator::CurveType::Drawn));

    const auto nodes = model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::DrawnCurve)).toList();
    QCOMPARE(AutomationCurveEditor::fromVariantList(nodes), AutomationCurve::ramp(0, -50, 8, 25));

    // And back: the nodes go with the curve
    model.changeCurve(0, static_cast<int>(Interpolator::CurveType::Linear));
    QVERIFY(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::DrawnCurve)).toList().isEmpty());
}

void PitchBendAutomationsModelTest::test_requestPitchBendAutomationById_shouldKeepOnlyThatAutomation()
{
    const PitchBendAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    const PitchBendAutomation first { 41, { 1, 2, 3 }, interpolation, {} };
    const PitchBendAutomation second { 42, { 1, 2, 3 }, interpolation, {} };
    PitchBendAutomationsModel model;
    QSignalSpy requestedSpy { &model, &PitchBendAutomationsModel::pitchBendAutomationsRequested };

    model.requestPitchBendAutomationById(42);
    model.setPitchBendAutomations({ first, second });

    QCOMPARE(requestedSpy.count(), 1);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), static_cast<int>(PitchBendAutomationsModel::DataRole::Id)).toULongLong(), quint64 { 42 });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(pitch_bend_automations_model_test, noteahead::PitchBendAutomationsModelTest)
