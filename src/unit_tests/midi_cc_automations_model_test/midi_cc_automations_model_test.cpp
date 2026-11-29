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

#include "midi_cc_automations_model_test.hpp"

#include "../../application/models/midi_cc_automations_model.hpp"
#include "../../domain/midi/midi_cc_automation.hpp"

#include "../../application/models/automation_curve_editor.hpp"
#include "unit_tests/runner/test_runner.hpp"
#include <QSignalSpy>
#include <QTest>

namespace noteahead {

void MidiCcAutomationsModelTest::test_addMidiCcAutomations_shouldAddAutomations()
{
    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, location, 7, interpolation, "Comment", true };

    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Column)), static_cast<quint64>(midiCcAutomation.location().column()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Comment)), midiCcAutomation.comment());
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Controller)), midiCcAutomation.controller());
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Enabled)), midiCcAutomation.enabled());
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Id)), static_cast<quint64>(midiCcAutomation.id()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Line0)), static_cast<quint64>(midiCcAutomation.interpolation().line0));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Line1)), static_cast<quint64>(midiCcAutomation.interpolation().line1));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Pattern)), static_cast<quint64>(midiCcAutomation.location().pattern()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Track)), static_cast<quint64>(midiCcAutomation.location().track()));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Value0)), static_cast<quint64>(midiCcAutomation.interpolation().value0));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Value1)), static_cast<quint64>(midiCcAutomation.interpolation().value1));
}

void MidiCcAutomationsModelTest::test_requestMidiCcAutomations_shouldFilterAutomations()
{
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, { 1, 2, 3 }, 7, interpolation, {} };

    MidiCcAutomationsModel model;
    QSignalSpy midiCcAutomationsRequestedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationsRequested };
    model.requestMidiCcAutomationsByLine(1, 2, 3, 10);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 1);

    model.requestMidiCcAutomationsByLine(1, 2, 3, 23);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 2);

    model.requestMidiCcAutomationsByLine(1, 2, 3, 11);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 3);

    model.requestMidiCcAutomationsByLine(1, 2, 3, 15);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 4);

    model.requestMidiCcAutomationsByLine(1, 2, 3, 22);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 5);

    model.requestMidiCcAutomationsByColumn(1, 2, 3);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 6);

    model.requestMidiCcAutomationsByColumn(1, 2, 4);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 7);

    model.requestMidiCcAutomationsByColumn(2, 2, 3);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 8);

    model.requestMidiCcAutomationsByTrack(1, 2);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 9);

    model.requestMidiCcAutomationsByTrack(1, 3);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 10);

    model.requestMidiCcAutomationsByTrack(2, 2);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 11);

    model.requestMidiCcAutomationsByPattern(1);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 12);

    model.requestMidiCcAutomationsByPattern(2);
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 13);

    model.requestMidiCcAutomations();
    model.setMidiCcAutomations({ midiCcAutomation });
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(midiCcAutomationsRequestedSpy.count(), 14);
}

void MidiCcAutomationsModelTest::test_setData_shouldUpdateAutomationData()
{
    using Role = MidiCcAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, location, 7, interpolation, "Old Comment" };
    std::optional<MidiCcAutomation> updatedAutomation;
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    QSignalSpy midiCcAutomationChangedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationChanged };
    connect(&model, &MidiCcAutomationsModel::midiCcAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });
    QModelIndex index = model.index(0);

    // Try setting a new comment
    const QString newComment = "New Comment";
    QVERIFY(model.setData(index, newComment, static_cast<int>(Role::Comment)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Comment)).toString(), newComment);
    QVERIFY(!model.setData(index, newComment, static_cast<int>(Role::Comment)));

    // Try setting a new controller value
    const int newController = 99;
    QVERIFY(model.setData(index, newController, static_cast<int>(Role::Controller)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Controller)).toInt(), newController);
    QVERIFY(!model.setData(index, newController, static_cast<int>(Role::Controller)));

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
    QVERIFY(model.setData(index, 75u, static_cast<int>(Role::Value0)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Value0)).toUInt(), 75u);
    QVERIFY(!model.setData(index, 75u, static_cast<int>(Role::Value0)));
    QVERIFY(model.setData(index, 25u, static_cast<int>(Role::Value1)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Value1)).toUInt(), 25u);
    QVERIFY(!model.setData(index, 25u, static_cast<int>(Role::Value1)));

    // These should not be settable
    QVERIFY(!model.setData(index, 8u, static_cast<int>(Role::Pattern)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Pattern)).toUInt(), midiCcAutomation.location().pattern());
    QVERIFY(!model.setData(index, 5u, static_cast<int>(Role::Track)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Track)).toUInt(), midiCcAutomation.location().track());
    QVERIFY(!model.setData(index, 2u, static_cast<int>(Role::Column)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Column)).toUInt(), midiCcAutomation.location().column());
    QVERIFY(!model.setData(index, 99u, static_cast<int>(Role::Id)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Id)).toUInt(), midiCcAutomation.id());

    // Verify that correct automation data gets emitted on apply
    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(midiCcAutomationChangedSpy.count(), 1);
    QCOMPARE(updatedAutomation->comment(), model.data(index, static_cast<int>(Role::Comment)).toString());
    QCOMPARE(updatedAutomation->controller(), model.data(index, static_cast<int>(Role::Controller)).toInt());
    QCOMPARE(updatedAutomation->enabled(), model.data(index, static_cast<int>(Role::Enabled)).toBool());
    QCOMPARE(updatedAutomation->interpolation().line0, model.data(index, static_cast<int>(Role::Line0)).toUInt());
    QCOMPARE(updatedAutomation->interpolation().line1, model.data(index, static_cast<int>(Role::Line1)).toUInt());
    QCOMPARE(updatedAutomation->interpolation().value0, model.data(index, static_cast<int>(Role::Value0)).toUInt());
    QCOMPARE(updatedAutomation->interpolation().value1, model.data(index, static_cast<int>(Role::Value1)).toUInt());
    QCOMPARE(updatedAutomation->location().pattern(), model.data(index, static_cast<int>(Role::Pattern)).toUInt());
    QCOMPARE(updatedAutomation->location().track(), model.data(index, static_cast<int>(Role::Track)).toUInt());
    QCOMPARE(updatedAutomation->location().column(), model.data(index, static_cast<int>(Role::Column)).toUInt());
}

void MidiCcAutomationsModelTest::test_setData_shouldUpdateModulationData()
{
    using Role = MidiCcAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, location, 7, interpolation, "Old Comment" };
    std::optional<MidiCcAutomation> updatedAutomation;
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    QSignalSpy midiCcAutomationChangedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationChanged };
    connect(&model, &MidiCcAutomationsModel::midiCcAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });
    QModelIndex index = model.index(0);

    QVERIFY(model.setData(index, 10, static_cast<int>(Role::Modulation_Cycles)));
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Cycles)).toInt(), 10);
    QVERIFY(!model.setData(index, 10, static_cast<int>(Role::Modulation_Cycles)));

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
    QCOMPARE(midiCcAutomationChangedSpy.count(), 1);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Cycles)).toUInt(), updatedAutomation->modulation().cycles);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Amplitude)).toFloat(), updatedAutomation->modulation().amplitude);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Inverted)).toBool(), updatedAutomation->modulation().inverted);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Type)).toInt(), static_cast<int>(updatedAutomation->modulation().type));
}

void MidiCcAutomationsModelTest::test_setData_shouldUpdateOutputSettings()
{
    using Role = MidiCcAutomationsModel::DataRole;
    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, location, 7, interpolation, "Old Comment" };
    std::optional<MidiCcAutomation> updatedAutomation;
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    QSignalSpy midiCcAutomationChangedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationChanged };
    connect(&model, &MidiCcAutomationsModel::midiCcAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });

    const auto index = model.index(0);
    QVERIFY(model.setData(index, 4, static_cast<int>(Role::EventsPerBeat)));
    QVERIFY(model.setData(index, 2, static_cast<int>(Role::LineOffset)));

    model.applyAll();

    QCOMPARE(midiCcAutomationChangedSpy.count(), 1);
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(updatedAutomation->eventsPerBeat(), 4);
    QCOMPARE(updatedAutomation->lineOffset(), 2);
    QCOMPARE(model.data(index, static_cast<int>(Role::EventsPerBeat)).toUInt(), 4);
    QCOMPARE(model.data(index, static_cast<int>(Role::LineOffset)).toUInt(), 2);
}

void MidiCcAutomationsModelTest::test_removeAt_shouldRemoveAutomationData()
{
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, { 1, 2, 3 }, 7, interpolation, "Old Comment" };

    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    QSignalSpy midiCcAutomationDeletedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationDeleted };

    model.removeAt(0);
    QCOMPARE(model.rowCount(), 0);

    model.applyAll();
    QCOMPARE(midiCcAutomationDeletedSpy.count(), 1);
}

void MidiCcAutomationsModelTest::test_changeModulationType_shouldUpdateModulationType()
{
    using Role = MidiCcAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, location, 7, interpolation, "Old Comment" };
    std::optional<MidiCcAutomation> updatedAutomation;
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    QSignalSpy midiCcAutomationChangedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationChanged };
    connect(&model, &MidiCcAutomationsModel::midiCcAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });

    // Change to Random (1)
    model.changeModulationType(0, 1);
    QCOMPARE(model.data(model.index(0), static_cast<int>(Role::Modulation_Type)).toInt(), 1);

    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(midiCcAutomationChangedSpy.count(), 1);
    QCOMPARE(static_cast<int>(updatedAutomation->modulation().type), 1);
}

void MidiCcAutomationsModelTest::test_changeController_shouldUpdateController()
{
    using Role = MidiCcAutomationsModel::DataRole;

    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation midiCcAutomation { 42, location, 7, interpolation, "Old Comment" };
    std::optional<MidiCcAutomation> updatedAutomation;
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    QSignalSpy midiCcAutomationChangedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationChanged };
    connect(&model, &MidiCcAutomationsModel::midiCcAutomationChanged, this, [&updatedAutomation](auto && automation) {
        updatedAutomation = automation;
    });

    // Change controller to 10
    model.changeController(0, 10);
    QCOMPARE(model.data(model.index(0), static_cast<int>(Role::Controller)).toInt(), 10);

    model.applyAll();
    QVERIFY(updatedAutomation.has_value());
    QCOMPARE(midiCcAutomationChangedSpy.count(), 1);
    QCOMPARE(updatedAutomation->controller(), 10);
}

void MidiCcAutomationsModelTest::test_applyValues_shouldReplaceParametersButNotLocationOrEnabled()
{
    using Role = MidiCcAutomationsModel::DataRole;

    // Copying onto an automation changes what it does, not where it lives: an automation copied over
    // would otherwise jump to the column it was copied from.
    const AutomationLocation location { 1, 2, 3 };
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ MidiCcAutomation { 42, location, 7, interpolation, "Old comment" } });
    const auto index = model.index(0);
    QVERIFY(model.setData(index, false, static_cast<int>(Role::Enabled)));

    QSignalSpy replacedSpy { &model, &MidiCcAutomationsModel::automationReplaced };

    model.applyValues(0, QVariantMap { { "controller", 99 }, { "line0", 5 }, { "line1", 55 }, { "value0", 1 }, { "value1", 127 }, { "curve", static_cast<int>(Interpolator::CurveType::Exponential) }, { "lineOffset", 3 }, { "modulationType", 1 }, { "modulationCycles", 4 }, { "comment", "New comment" } });

    QCOMPARE(model.data(index, static_cast<int>(Role::Controller)).toInt(), 99);
    QCOMPARE(model.data(index, static_cast<int>(Role::Line0)).toUInt(), 5u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Line1)).toUInt(), 55u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Value0)).toInt(), 1);
    QCOMPARE(model.data(index, static_cast<int>(Role::Value1)).toInt(), 127);
    QCOMPARE(model.data(index, static_cast<int>(Role::Curve)).toInt(), static_cast<int>(Interpolator::CurveType::Exponential));
    QCOMPARE(model.data(index, static_cast<int>(Role::LineOffset)).toUInt(), 3u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Type)).toInt(), 1);
    QCOMPARE(model.data(index, static_cast<int>(Role::Modulation_Cycles)).toUInt(), 4u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Comment)).toString(), QString { "New comment" });

    QCOMPARE(model.data(index, static_cast<int>(Role::Pattern)).toUInt(), 1u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Track)).toUInt(), 2u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Column)).toUInt(), 3u);
    QCOMPARE(model.data(index, static_cast<int>(Role::Enabled)).toBool(), false);

    // The edit delegate re-reads its controls off this, having set them once rather than bound them
    QCOMPARE(replacedSpy.count(), 1);
    QCOMPARE(replacedSpy.at(0).at(0).toInt(), 0);
}

void MidiCcAutomationsModelTest::test_requestMidiCcAutomationsBySelection_shouldFilterByColumnsAndLines()
{
    // Column 3 of track 2 in pattern 1, over lines 11 to 22
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    MidiCcAutomation automation { 42, { 1, 2, 3 }, 7, interpolation, {} };
    MidiCcAutomationsModel model;

    const auto rows = [&](quint64 pattern, quint64 track, quint64 minColumn, quint64 maxColumn, quint64 minLine, quint64 maxLine) {
        model.requestMidiCcAutomationsBySelection(pattern, track, minColumn, maxColumn, minLine, maxLine);
        model.setMidiCcAutomations({ automation });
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

void MidiCcAutomationsModelTest::test_setData_drawnCurve_shouldRoundTheEndsIntoTheValues()
{
    MidiCcAutomation midiCcAutomation { 42, { 1, 2, 3 }, 7, { 0, 8, 0, 0 }, {} };
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });

    const AutomationCurve curve { { { 0, 63.6 }, { 4, 127 }, { 8, 12.2 } } };
    QVERIFY(model.setData(model.index(0), AutomationCurveEditor::toVariantList(curve), static_cast<int>(MidiCcAutomationsModel::DataRole::DrawnCurve)));

    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Curve)).toInt(), static_cast<int>(Interpolator::CurveType::Drawn));
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Value0)).toInt(), 64);
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Value1)).toInt(), 12);
}

void MidiCcAutomationsModelTest::test_setData_line1_drawn_shouldMoveTheEndValueAndAnnounceIt()
{
    MidiCcAutomation midiCcAutomation { 42, { 1, 2, 3 }, 7, { 0, 8, 0, 0 }, {} };
    MidiCcAutomationsModel model;
    model.setMidiCcAutomations({ midiCcAutomation });
    const AutomationCurve curve { { { 0, 0 }, { 4, 100 }, { 8, 0 } } };
    QVERIFY(model.setData(model.index(0), AutomationCurveEditor::toVariantList(curve), static_cast<int>(MidiCcAutomationsModel::DataRole::DrawnCurve)));
    QSignalSpy dataChangedSpy { &model, &MidiCcAutomationsModel::dataChanged };

    QVERIFY(model.setData(model.index(0), 6, static_cast<int>(MidiCcAutomationsModel::DataRole::Line1)));

    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Value1)).toInt(), 50);
    QCOMPARE(dataChangedSpy.count(), 1);
    const auto roles = dataChangedSpy.at(0).at(2).value<QList<int>>();
    QVERIFY(roles.isEmpty() || roles.contains(static_cast<int>(MidiCcAutomationsModel::DataRole::Value1)));
}

void MidiCcAutomationsModelTest::test_requestMidiCcAutomationById_shouldKeepOnlyThatAutomation()
{
    const MidiCcAutomation::InterpolationParameters interpolation { 11, 22, 33, 44 };
    const MidiCcAutomation first { 41, { 1, 2, 3 }, 7, interpolation, {} };
    const MidiCcAutomation second { 42, { 1, 2, 3 }, 7, interpolation, {} };
    MidiCcAutomationsModel model;
    QSignalSpy requestedSpy { &model, &MidiCcAutomationsModel::midiCcAutomationsRequested };

    model.requestMidiCcAutomationById(42);
    model.setMidiCcAutomations({ first, second });

    QCOMPARE(requestedSpy.count(), 1);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), static_cast<int>(MidiCcAutomationsModel::DataRole::Id)).toULongLong(), quint64 { 42 });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(midi_cc_automations_model_test, noteahead::MidiCcAutomationsModelTest)
