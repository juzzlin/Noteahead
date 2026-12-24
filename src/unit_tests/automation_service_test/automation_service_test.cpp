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

#include "automation_service_test.hpp"

#include "../../application/models/automation_curve_editor.hpp"
#include "../../application/position.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../domain/midi/midi_cc_automation.hpp"
#include "../../domain/midi/pitch_bend_automation.hpp"
#include "../../domain/tracker/interpolator.hpp"
#include "../../domain/tracker/parameter_automation.hpp"
#include "../../infra/xml/nahd_xml_reader.hpp"
#include "../../infra/xml/nahd_xml_writer.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/effects/auto_filter/auto_filter.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

Q_DECLARE_METATYPE(noteahead::Position)

namespace noteahead {

namespace {

//! A cutoff sweep over lines 2..10 of the given location.
ParameterAutomation cutoffSweep(size_t pattern, size_t track, size_t column)
{
    return ParameterAutomation { 0, AutomationLocation { pattern, track, column }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, { 2, 10, 0.25, 0.75 }, {}, {}, true };
}

//! An automation service whose parameter automations reach @p target under the id "effect-1", as
//! an effect, or "device-1", as a device.
void resolveTo(AutomationService & automationService, std::shared_ptr<ParameterAutomationTarget> target)
{
    automationService.setTargetResolver([target](const ParameterAutomation::Target & wanted) -> std::shared_ptr<ParameterAutomationTarget> {
        const bool isDevice = wanted.owner == ParameterAutomation::Target::Owner::Device;
        return wanted.ownerId == (isDevice ? "device-1" : "effect-1") ? target : nullptr;
    });
}

} // namespace

void AutomationServiceTest::initTestCase()
{
    qRegisterMetaType<noteahead::Position>("Position");
}

void AutomationServiceTest::test_addMidiCcAutomation_shouldAddAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    QSignalSpy lineDataChangedSpy { &automationService, &AutomationService::lineDataChanged };
    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 4;
    quint8 line1 = 12;
    quint8 value0 = 0;
    quint8 value1 = 100;
    const auto comment = "Comment";
    auto id = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, comment, true, 8, 0);
    QCOMPARE(id, 1);
    QCOMPARE(lineDataChangedSpy.count(), line1 - line0 + 1);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).size(), 1);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).controller(), controller);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).id(), 1);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line0, line0);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line1, line1);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value0, value0);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value1, value1);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line0).at(0).comment(), comment);

    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line1).size(), 1);
    QCOMPARE(automationService.midiCcAutomationsByLine(pattern, track, column, line1 + 1).size(), 0);
    QCOMPARE(automationService.midiCcAutomationsByColumn(pattern, track, column).size(), 1);
    QCOMPARE(automationService.midiCcAutomationsByColumn(pattern, track, column + 1).size(), 0);
    QCOMPARE(automationService.midiCcAutomationsByTrack(pattern, track).size(), 1);
    QCOMPARE(automationService.midiCcAutomationsByTrack(pattern, track).size(), 1);
    QCOMPARE(automationService.midiCcAutomationsByPattern(pattern).size(), 1);
    QCOMPARE(automationService.midiCcAutomationsByPattern(pattern + 1).size(), 0);
    QCOMPARE(automationService.midiCcAutomations().size(), 1);

    QVERIFY(automationService.hasAutomations(pattern, track, column, line0));
    QVERIFY(automationService.hasAutomations(pattern, track, column, line1));
    QVERIFY(automationService.hasAutomations(pattern, track, column, (line0 + line1) / 2));

    id = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, comment, true, 8, 0);
    QCOMPARE(id, 2);
    id = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, comment, true, 8, 0);
    QCOMPARE(id, 3);
}

void AutomationServiceTest::test_deleteMidiCcAutomation_shouldDeleteAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    automationService.addMidiCcAutomation(0, 0, 0, 0, 0, 1, 0, 1, {}, true, 8, 0);
    QVERIFY(!automationService.midiCcAutomations().empty());
    auto automation = automationService.midiCcAutomations().at(0);
    QSignalSpy lineDataChangedSpy { &automationService, &AutomationService::lineDataChanged };
    automationService.deleteMidiCcAutomation(automation);

    QVERIFY(automationService.midiCcAutomations().empty());
    QCOMPARE(lineDataChangedSpy.count(), automation.interpolation().line1 - automation.interpolation().line0 + 1);
}

void AutomationServiceTest::test_addPitchBendAutomation_shouldAddAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    QSignalSpy lineDataChangedSpy { &automationService, &AutomationService::lineDataChanged };
    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 line0 = 4;
    quint8 line1 = 12;
    int value0 = -100;
    int value1 = +100;
    const auto comment = "Pitch Bend Automation Test";

    auto id = automationService.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, comment);
    QCOMPARE(id, 1);
    QCOMPARE(lineDataChangedSpy.count(), line1 - line0 + 1);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).size(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).id(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line0, line0);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line1, line1);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value0, value0);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value1, value1);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).comment(), comment);

    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line1).size(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByLine(pattern, track, column, line1 + 1).size(), 0);
    QCOMPARE(automationService.pitchBendAutomationsByColumn(pattern, track, column).size(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByColumn(pattern, track, column + 1).size(), 0);
    QCOMPARE(automationService.pitchBendAutomationsByTrack(pattern, track).size(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByTrack(pattern, track).size(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByPattern(pattern).size(), 1);
    QCOMPARE(automationService.pitchBendAutomationsByPattern(pattern + 1).size(), 0);
    QCOMPARE(automationService.pitchBendAutomations().size(), 1);

    QVERIFY(automationService.hasAutomations(pattern, track, column, line0));
    QVERIFY(automationService.hasAutomations(pattern, track, column, line1));
    QVERIFY(automationService.hasAutomations(pattern, track, column, (line0 + line1) / 2));

    id = automationService.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, comment);
    QCOMPARE(id, 2);
    id = automationService.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, comment);
    QCOMPARE(id, 3);
}

void AutomationServiceTest::test_deletePitchBendAutomation_shouldDeleteAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    automationService.addPitchBendAutomation(0, 0, 0, 0, 1, 0, 1, {});
    QVERIFY(!automationService.pitchBendAutomations().empty());
    auto automation = automationService.pitchBendAutomations().at(0);
    QSignalSpy lineDataChangedSpy { &automationService, &AutomationService::lineDataChanged };
    automationService.deletePitchBendAutomation(automation);

    QVERIFY(automationService.pitchBendAutomations().empty());
    QCOMPARE(lineDataChangedSpy.count(), automation.interpolation().line1 - automation.interpolation().line0 + 1);
}

void AutomationServiceTest::test_addParameterAutomation_shouldAddAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    QSignalSpy lineDataChangedSpy { &automationService, &AutomationService::lineDataChanged };

    QCOMPARE(automationService.addParameterAutomation(cutoffSweep(0, 1, 0)), quint64 { 1 });
    QCOMPARE(automationService.addParameterAutomation(cutoffSweep(0, 1, 0)), quint64 { 2 });

    QCOMPARE(automationService.parameterAutomations().size(), size_t { 2 });
    QCOMPARE(automationService.parameterAutomations().at(0).target().parameter, std::string { "cutoff" });
    // Lines 2..10 of both
    QCOMPARE(lineDataChangedSpy.count(), 18);
}

void AutomationServiceTest::test_updateParameterAutomation_shouldReplaceIt()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(cutoffSweep(0, 0, 0));

    auto automation = automationService.parameterAutomations().at(0);
    automation.setMode(ParameterAutomation::Mode::Relative);
    automationService.updateParameterAutomation(automation);

    QCOMPARE(automationService.parameterAutomations().at(0).mode(), ParameterAutomation::Mode::Relative);
}

void AutomationServiceTest::test_deleteParameterAutomation_shouldDeleteAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(cutoffSweep(0, 0, 0));

    automationService.deleteParameterAutomation(automationService.parameterAutomations().at(0));

    QVERIFY(automationService.parameterAutomations().empty());
}

void AutomationServiceTest::test_parameterAutomationsByColumn_shouldFilterByLocation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(cutoffSweep(0, 1, 2));
    automationService.addParameterAutomation(cutoffSweep(0, 1, 3));
    automationService.addParameterAutomation(cutoffSweep(1, 1, 2));

    const auto automations = automationService.parameterAutomationsByColumn(0, 1, 2);

    QCOMPARE(automations.size(), size_t { 1 });
    QCOMPARE(automations.at(0).location(), (AutomationLocation { 0, 1, 2 }));
}

void AutomationServiceTest::test_deletePatterns_shouldDeleteParameterAutomations()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(cutoffSweep(0, 0, 0));
    automationService.addParameterAutomation(cutoffSweep(3, 0, 0));

    automationService.deletePatterns({ 3 });

    QCOMPARE(automationService.parameterAutomations().size(), size_t { 1 });
    QCOMPARE(automationService.parameterAutomations().at(0).location().pattern(), size_t { 0 });
}

void AutomationServiceTest::test_addParameterAutomation_fromQml_shouldBuildTheAutomation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const auto id = automationService.addParameterAutomation(1, 2, 3, "effect", "effect-1", "cutoff", static_cast<int>(ParameterAutomation::Mode::Relative), 4, 12, 0.25, 2.5, static_cast<int>(Interpolator::CurveType::EaseIn), "Sweep", 2, 1);
    automationService.addParameterModulation(id, static_cast<int>(ModulationParameters::ModulationType::Random), 3, 20.0f, 5.0f, true);

    const auto automation = automationService.parameterAutomations().at(0);
    QCOMPARE(automation.location(), (AutomationLocation { 1, 2, 3 }));
    QCOMPARE(automation.target().ownerId, std::string { "effect-1" });
    QCOMPARE(automation.target().parameter, std::string { "cutoff" });
    QCOMPARE(automation.mode(), ParameterAutomation::Mode::Relative);
    QCOMPARE(automation.interpolation().value0, 0.25);
    // Relative mode scales up to MaxRelativeScale (2.0 = 200%)
    QCOMPARE(automation.interpolation().value1, 2.0);
    QCOMPARE(automation.interpolation().curve, Interpolator::CurveType::EaseIn);
    QCOMPARE(automation.eventsPerBeat(), uint8_t { 2 });
    QCOMPARE(automation.lineOffset(), uint8_t { 1 });
    QCOMPARE(automation.modulation().type, ModulationParameters::ModulationType::Random);
    QCOMPARE(automation.modulation().amplitude, 20.0f);

    // Absolute mode still clamps to full travel (1.0)
    automationService.addParameterAutomation(1, 2, 3, "effect", "effect-1", "cutoff", static_cast<int>(ParameterAutomation::Mode::Absolute), 4, 12, 0.25, 1.5, static_cast<int>(Interpolator::CurveType::Linear), "Abs", 0, 0);
    QCOMPARE(automationService.parameterAutomations().at(1).interpolation().value1, 1.0);
}

void AutomationServiceTest::test_hasAutomations_parameter_shouldReportItsLines()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(cutoffSweep(0, 1, 0));

    QVERIFY(!automationService.hasAutomations(0, 1, 0, 1));
    QVERIFY(automationService.hasAutomations(0, 1, 0, 2));
    QVERIFY(automationService.hasAutomations(0, 1, 0, 10));
    QVERIFY(!automationService.hasAutomations(0, 1, 0, 11));
    QVERIFY(std::abs(automationService.automationWeight(0, 1, 0, 6) - 0.5) < 1.0e-9);
}

void AutomationServiceTest::test_automationCurves_parameter_shouldBeKnobPositions()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(cutoffSweep(0, 0, 0));

    const auto curves = automationService.automationCurves(0, 0, 0, 0, 10);

    QCOMPARE(curves.size(), size_t { 1 });
    QCOMPARE(curves.at(0).kind, AutomationService::AutomationKind::Parameter);
    QVERIFY(!curves.at(0).values.at(1).has_value());
    QCOMPARE(*curves.at(0).values.at(2), 0.25);
    QCOMPARE(*curves.at(0).values.at(10), 0.75);
}

void AutomationServiceTest::test_automationWeight_midiCc_shouldCalculateCorrectWeight()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 0;
    quint8 line1 = 16;
    quint8 value0 = 0;
    quint8 value1 = 127;

    automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);

    QCOMPARE(automationService.automationWeight(pattern, track, column, line0), 0);
    QVERIFY(std::fabs(automationService.automationWeight(pattern, track, column, (line0 + line1) / 2) - 0.5) < 0.01);
    QCOMPARE(automationService.automationWeight(pattern, track, column, line1), 1);
}

void AutomationServiceTest::test_hasAutomations_disabled_shouldReportNone()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    const auto midiCcId = automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 8, 0, 127, {}, false, 8, 0);
    const auto pitchBendId = automationService.addPitchBendAutomation(pattern, track, column, 0, 8, -100, 100, {}, false);
    QVERIFY(midiCcId);
    QVERIFY(pitchBendId);

    // A disabled automation is not there as far as the display is concerned. It used to still count,
    // which left the column tinted at weight zero, i.e. solid red, after switching it off.
    QVERIFY(!automationService.hasAutomations(pattern, track, column, 4));
    QCOMPARE(automationService.automationWeight(pattern, track, column, 4), 0.0);
    QVERIFY(automationService.automationCurves(pattern, track, column, 0, 8).empty());
}

void AutomationServiceTest::test_automationCurves_midiCc_shouldFollowInterpolation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 16, 0, 127, {}, true, 8, 0);

    const auto curves = automationService.automationCurves(pattern, track, column, 0, 16);
    QCOMPARE(curves.size(), size_t { 1 });
    QVERIFY(curves.at(0).kind != AutomationService::AutomationKind::PitchBend);
    QCOMPARE(curves.at(0).values.size(), size_t { 17 });

    // Normalized to 0..1 against the controller's own range, so both kinds share one axis
    QVERIFY(curves.at(0).values.at(0).has_value());
    QVERIFY(std::fabs(*curves.at(0).values.at(0) - 0.0) < 0.01);
    QVERIFY(std::fabs(*curves.at(0).values.at(8) - 0.5) < 0.01);
    QVERIFY(std::fabs(*curves.at(0).values.at(16) - 1.0) < 0.01);
}

void AutomationServiceTest::test_automationCurves_outsideRange_shouldLeaveLinesUnset()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    automationService.addMidiCcAutomation(pattern, track, column, 64, 4, 8, 0, 127, {}, true, 8, 0);

    // Lines the automation does not cover stay unset, which is what makes the drawn trace stop at
    // its ends rather than running to the edge of the pattern
    const auto curves = automationService.automationCurves(pattern, track, column, 0, 12);
    QCOMPARE(curves.size(), size_t { 1 });
    QVERIFY(!curves.at(0).values.at(0).has_value());
    QVERIFY(!curves.at(0).values.at(3).has_value());
    QVERIFY(curves.at(0).values.at(4).has_value());
    QVERIFY(curves.at(0).values.at(8).has_value());
    QVERIFY(!curves.at(0).values.at(9).has_value());
}

void AutomationServiceTest::test_automationCurves_sineModulation_shouldOscillate()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    // Flat interpolation at the mid point, so everything the curve does comes from the modulation
    const auto id = automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 32, 64, 64, {}, true, 8, 0);
    automationService.addMidiCcModulation(id, 0, 1, 50.0f, 0.0f, false); // One sine cycle at 50%

    const auto curves = automationService.automationCurves(pattern, track, column, 0, 32);
    QCOMPARE(curves.size(), size_t { 1 });
    const auto & values = curves.at(0).values;

    // A full cycle has to rise above the mid point and fall below it again
    double minimum = 1.0, maximum = 0.0;
    for (auto && value : values) {
        QVERIFY(value.has_value());
        minimum = std::min(minimum, *value);
        maximum = std::max(maximum, *value);
    }
    QVERIFY2(maximum > 0.6, qPrintable(QString { "Maximum %1" }.arg(maximum)));
    QVERIFY2(minimum < 0.4, qPrintable(QString { "Minimum %1" }.arg(minimum)));
}

void AutomationServiceTest::test_automationCurves_severalAutomations_shouldStayApart()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 8, 0, 127, {}, true, 8, 0);
    automationService.addMidiCcAutomation(pattern, track, column, 74, 0, 8, 127, 0, {}, true, 8, 0);
    automationService.addPitchBendAutomation(pattern, track, column, 0, 8, -100, 100, {}, true);

    // Each automation keeps its own trace instead of being averaged into one value per line
    const auto curves = automationService.automationCurves(pattern, track, column, 0, 8);
    QCOMPARE(curves.size(), size_t { 3 });
    QCOMPARE(curves.at(2).kind, AutomationService::AutomationKind::PitchBend);
    QVERIFY(std::fabs(*curves.at(0).values.at(0) - 0.0) < 0.01);
    QVERIFY(std::fabs(*curves.at(1).values.at(0) - 1.0) < 0.01);
    QVERIFY(std::fabs(*curves.at(2).values.at(0) - 0.0) < 0.01); // -100% maps to the left edge
    QVERIFY(std::fabs(*curves.at(2).values.at(4) - 0.5) < 0.01); // Centre
}

void AutomationServiceTest::test_automationWeight_pitchBendUp_shouldCalculateCorrectWeight()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 line0 = 0;
    quint8 line1 = 16;
    int value0 = 0;
    int value1 = 100;

    automationService.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, {});

    QVERIFY(std::fabs(automationService.automationWeight(pattern, track, column, line0) - 0.5) < 0.01);
    QVERIFY(std::fabs(automationService.automationWeight(pattern, track, column, (line0 + line1) / 2) - 0.75) < 0.01);
    QCOMPARE(automationService.automationWeight(pattern, track, column, line1), 1);
}

void AutomationServiceTest::test_automationWeight_pitchBendDown_shouldCalculateCorrectWeight()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 line0 = 0;
    quint8 line1 = 16;
    int value0 = 0;
    int value1 = -100;

    automationService.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, {});

    QVERIFY(std::fabs(automationService.automationWeight(pattern, track, column, line0) - 0.5) < 0.01);
    QVERIFY(std::fabs(automationService.automationWeight(pattern, track, column, (line0 + line1) / 2) - 0.25) < 0.01);
    QCOMPARE(automationService.automationWeight(pattern, track, column, line1), 0);
}

void AutomationServiceTest::test_renderToEventsByLine_shouldRenderToEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint8 controller = 64;
    quint8 line0 = 4;
    quint8 line1 = 12;
    quint8 value0 = 0;
    quint8 value1 = 100;
    for (size_t pattern = 0; pattern < 10; pattern++) {
        for (size_t track = 0; track < 8; track++) {
            for (size_t column = 0; column < 3; column++) {
                automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);
            }
        }
    }

    const auto tick = 666;
    for (size_t pattern = 0; pattern < 10; pattern++) {
        for (size_t track = 0; track < 8; track++) {
            for (size_t column = 0; column < 3; column++) {
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line0, tick).at(0)->type(), Event::Type::MidiCcData);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line0, tick).at(0)->tick(), tick);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line0, tick).at(0)->midiCcData()->track(), track);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line0, tick).at(0)->midiCcData()->column(), column);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line0, tick).at(0)->midiCcData()->controller(), controller);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line0, tick).at(0)->midiCcData()->value(), value0);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, (line0 + line1) / 2, tick).at(0)->midiCcData()->value(), (value0 + value1) / 2);
                QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, line1, tick).at(0)->midiCcData()->value(), value1);
            }
        }
    }
}

void AutomationServiceTest::test_renderToEventsByLine_disableAutomation_shouldNotRenderEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addMidiCcAutomation(0, 0, 0, 0, 0, 1, 0, 1, {}, true, 8, 0);
    QVERIFY(!automationService.renderToEventsByLine(0, 0, 0, 0, 0).empty());
    auto automation = automationService.midiCcAutomations().at(0);
    automation.setEnabled(false);
    automationService.updateMidiCcAutomation(automation);
    QVERIFY(automationService.renderToEventsByLine(0, 0, 0, 0, 0).empty());
}

void AutomationServiceTest::test_renderMidiCcToEventsByLine_withModulation_shouldRenderModulatedEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 0;
    quint8 line1 = 4;
    quint8 value0 = 64;
    quint8 value1 = 64;
    const auto automationId = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);
    automationService.addMidiCcModulation(automationId, 0, 1, 50.0f, 0.0f, false);

    const auto tick = 0;
    // Line 0: Base 64, Phase 0, Sine 0, Modulation 0
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 0, tick).at(0)->midiCcData()->value(), 64);
    // Line 1: Base 64, Phase 0.25, Sine 1, Modulation 0.5 * 127 = 63.5
    // 64 + 63.5 = 127.5 -> 128 (clamped to 127)
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 1, tick).at(0)->midiCcData()->value(), 127);
    // Line 2: Base 64, Phase 0.5, Sine 0, Modulation 0
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 2, tick).at(0)->midiCcData()->value(), 64);
    // Line 3: Base 64, Phase 0.75, Sine -1, Modulation -0.5 * 127 = -63.5
    // 64 - 63.5 = 0.5 -> 1
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 3, tick).at(0)->midiCcData()->value(), 1);
    // Line 4: Base 64, Phase 1, Sine 0, Modulation 0
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 4, tick).at(0)->midiCcData()->value(), 64);
}

void AutomationServiceTest::test_renderMidiCcToEventsByLine_withRandomModulation_shouldRenderModulatedEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 0;
    quint8 line1 = 4;
    quint8 value0 = 64;
    quint8 value1 = 64;
    // ID will be 1
    const auto automationId = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);
    // Type 1 = Random, 1 cycle, 100% amplitude
    automationService.addMidiCcModulation(automationId, 1, 1, 100.0f, 0.0f, false);

    const auto tick = 0;
    // For automationId = 1 and sampleIndex = 0, std::mt19937 seeded with 1:
    // first value from dist(-1, 1) is roughly -0.131538
    // value = 64 + (-0.131538) * 127 = 64 - 16.7 = 47.3 -> 47
    const auto val0 = automationService.renderToEventsByLine(pattern, track, column, 0, tick).at(0)->midiCcData()->value();
    QVERIFY(val0 != 64);

    // Should stay same for line 1, 2, 3 (within same cycle)
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 1, tick).at(0)->midiCcData()->value(), val0);
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 2, tick).at(0)->midiCcData()->value(), val0);
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 3, tick).at(0)->midiCcData()->value(), val0);

    // Return to 0 at the end (line 4, phase 1.0)
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 4, tick).at(0)->midiCcData()->value(), 64);
}

void AutomationServiceTest::test_renderMidiCcToEventsByLine_withInvertedModulation_shouldRenderModulatedEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 0;
    quint8 line1 = 4;
    quint8 value0 = 64;
    quint8 value1 = 64;
    const auto automationId = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);
    automationService.addMidiCcModulation(automationId, 0, 1, 50.0f, 0.0f, true);

    const auto tick = 0;
    // Line 0: Base 64, Phase 0, Sine 0, Modulation 0
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 0, tick).at(0)->midiCcData()->value(), 64);
    // Line 1: Base 64, Phase 0.25, Sine -1, Modulation -0.5 * 127 = -63.5
    // 64 - 63.5 = 0.5 -> 1
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 1, tick).at(0)->midiCcData()->value(), 1);
    // Line 2: Base 64, Phase 0.5, Sine 0, Modulation 0
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 2, tick).at(0)->midiCcData()->value(), 64);
    // Line 3: Base 64, Phase 0.75, Sine 1, Modulation 0.5 * 127 = 63.5
    // 64 + 63.5 = 127.5 -> 128 (clamped to 127)
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 3, tick).at(0)->midiCcData()->value(), 127);
    // Line 4: Base 64, Phase 1, Sine 0, Modulation 0
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 4, tick).at(0)->midiCcData()->value(), 64);
}

void AutomationServiceTest::test_renderMidiCcToEventsByLine_withOffset_shouldRenderOffsetEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 0;
    quint8 line1 = 4;
    quint8 value0 = 64;
    quint8 value1 = 64;
    const auto automationId = automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);

    // Test positive offset (+50%)
    automationService.addMidiCcModulation(automationId, 0, 0, 0.0f, 50.0f, false);
    const auto tick = 0;
    // 64 + 0.5 * 127 = 64 + 63.5 = 127.5 -> 128 (clamped to 127)
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 0, tick).at(0)->midiCcData()->value(), 127);

    // Test negative offset (-50%)
    automationService.addMidiCcModulation(automationId, 0, 0, 0.0f, -50.0f, false);
    // 64 - 0.5 * 127 = 64 - 63.5 = 0.5 -> 1
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 0, tick).at(0)->midiCcData()->value(), 1);
}

void AutomationServiceTest::test_renderPitchBendToEventsByLine_withModulation_shouldRenderModulatedEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 line0 = 0;
    quint8 line1 = 4;
    int value0 = 0;
    int value1 = 0;
    const auto automationId = automationService.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, {});
    automationService.addPitchBendModulation(automationId, 0, 1, 50.0f, 0.0f, false);

    const auto tick = 0;
    // Line 0: Base 0, Phase 0, Sine 0, Modulation 0 -> percentage 0 -> normalized 8192 / 16383
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 0, tick).at(0)->pitchBendData()->normalizedValue(), 8192.0 / 16383.0);
    // Line 1: Base 0, Phase 0.25, Sine 1, Modulation 0.5 * 100 = 50 -> percentage 50 -> normalized 12287 / 16383
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 1, tick).at(0)->pitchBendData()->normalizedValue(), 12287.0 / 16383.0);
    // Line 2: Base 0, Phase 0.5, Sine 0, Modulation 0 -> percentage 0 -> normalized 8192 / 16383
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 2, tick).at(0)->pitchBendData()->normalizedValue(), 8192.0 / 16383.0);
    // Line 3: Base 0, Phase 0.75, Sine -1, Modulation -0.5 * 100 = -50 -> percentage -50 -> normalized 4096 / 16383
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 3, tick).at(0)->pitchBendData()->normalizedValue(), 4096.0 / 16383.0);
    // Line 4: Base 0, Phase 1, Sine 0, Modulation 0 -> percentage 0 -> normalized 8192 / 16383
    QCOMPARE(automationService.renderToEventsByLine(pattern, track, column, 4, tick).at(0)->pitchBendData()->normalizedValue(), 8192.0 / 16383.0);
}

void AutomationServiceTest::test_renderMidiCcToEventsByColumn_withEventsPerBeatAndLineOffset_shouldSkipEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    // 0 to 15 lines (16 lines total)
    // linesPerBeat = 8.
    // eventsPerBeat = 1 -> should fire every 8 lines.
    // lineOffset = 0 -> lines 0, 8. And last line 15.
    automationService.addMidiCcAutomation(0, 0, 0, 1, 0, 15, 0, 100, {}, true, 1, 0);

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 1, 8);

    QCOMPARE(events.size(), 3);
    QCOMPARE(events.at(0)->tick(), 0);
    QCOMPARE(events.at(1)->tick(), 8);
    QCOMPARE(events.at(2)->tick(), 15);

    // Now change lineOffset to 7 -> lines 7, 15.
    auto automation = automationService.midiCcAutomations().at(0);
    automation.setLineOffset(7);
    automationService.updateMidiCcAutomation(automation);

    const auto events2 = automationService.renderToEventsByColumn(0, 0, 0, 0, 1, 8);
    QCOMPARE(events2.size(), 2);
    QCOMPARE(events2.at(0)->tick(), 7);
    QCOMPARE(events2.at(1)->tick(), 15);

    // Test max events per beat
    automation.setEventsPerBeat(8);
    automation.setLineOffset(0);
    automationService.updateMidiCcAutomation(automation);
    const auto events3 = automationService.renderToEventsByColumn(0, 0, 0, 0, 1, 8);
    QCOMPARE(events3.size(), 16);
}

void AutomationServiceTest::test_renderPitchBendToEventsByColumn_eventsPerBeatUnset_shouldSendWholePercentOnceALine()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    // 0 to 10 % over 4 lines, which falls between whole percents on lines 1 and 3
    automationService.addPitchBendAutomation(0, 0, 0, 0, 4, 0, 10, {});
    QVERIFY(!automationService.pitchBendAutomations().at(0).eventsPerBeat().has_value());

    const size_t ticksPerLine = 24;
    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, ticksPerLine, 4);

    QCOMPARE(events.size(), size_t { 5 });
    const std::vector<double> expected { 0, 3, 5, 8, 10 }; // 2.5 and 7.5 rounded away from zero
    for (size_t line = 0; line < events.size(); line++) {
        QCOMPARE(events.at(line)->tick(), line * ticksPerLine);
        QCOMPARE(events.at(line)->pitchBendData()->bend(), expected.at(line) / 100.0);
    }
}

void AutomationServiceTest::test_renderPitchBendToEventsByColumn_smooth_shouldSendEveryTickUnrounded()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    // A full sweep, far coarser per tick than the smallest step that is sent
    const auto id = automationService.addPitchBendAutomation(0, 0, 0, 1, 3, -100, 100, {});
    automationService.setPitchBendAutomationEventsPerBeat(id, 0, 0);

    const size_t tick = 100;
    const size_t ticksPerLine = 4;
    const auto events = automationService.renderToEventsByColumn(0, 0, 0, tick, ticksPerLine, 4);

    QCOMPARE(events.size(), size_t { 9 });
    for (size_t i = 0; i < events.size(); i++) {
        QCOMPARE(events.at(i)->type(), Event::Type::PitchBendData);
        QCOMPARE(events.at(i)->tick(), tick + ticksPerLine + i);
        QVERIFY(std::abs(events.at(i)->pitchBendData()->bend() - (-1.0 + static_cast<double>(i) / 4.0)) < 1.0e-12);
    }
}

void AutomationServiceTest::test_renderPitchBendToEventsByColumn_smooth_shouldSkipStepsTooSmallToHear()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    // 1 % over 64 lines of 24 ticks: 1/1536 % a tick, so a step of 1/4096 of the range (200/4096 %)
    // is reached only every 74 or so ticks
    const auto id = automationService.addPitchBendAutomation(0, 0, 0, 0, 64, 0, 1, {});
    automationService.setPitchBendAutomationEventsPerBeat(id, 0, 0);

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 4);

    // One at the start, one per smallest step and one at the end
    QVERIFY(events.size() >= 21);
    QVERIFY(events.size() <= 22);
    for (size_t i = 1; i + 1 < events.size(); i++) {
        QVERIFY(std::abs(events.at(i)->pitchBendData()->bend() - events.at(i - 1)->pitchBendData()->bend()) * 100.0 >= 200.0 / 4096.0);
    }
    QCOMPARE(events.back()->tick(), size_t { 64 * 24 });
    QCOMPARE(events.back()->pitchBendData()->bend(), 0.01);
}

void AutomationServiceTest::test_renderPitchBendToEventsByColumn_smooth_flat_shouldSendOnce()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addPitchBendAutomation(0, 0, 0, 0, 16, 50, 50, {});
    automationService.setPitchBendAutomationEventsPerBeat(id, 0, 0);

    QCOMPARE(automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 4).size(), size_t { 1 });
}

void AutomationServiceTest::test_renderPitchBendToEventsByColumn_eventsPerBeat_shouldStepOnLinesUnrounded()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addPitchBendAutomation(0, 0, 0, 0, 8, 0, 10, {});
    // One a beat of four lines, a line late: lines 1 and 5, and the last line 8
    automationService.setPitchBendAutomationEventsPerBeat(id, 1, 1);

    const size_t ticksPerLine = 6;
    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, ticksPerLine, 4);

    QCOMPARE(events.size(), size_t { 3 });
    QCOMPARE(events.at(0)->tick(), 1 * ticksPerLine);
    QCOMPARE(events.at(1)->tick(), 5 * ticksPerLine);
    QCOMPARE(events.at(2)->tick(), 8 * ticksPerLine);
    // 1.25 % and 6.25 %, not rounded to whole percents
    QCOMPARE(events.at(0)->pitchBendData()->bend(), 0.0125);
    QCOMPARE(events.at(1)->pitchBendData()->bend(), 0.0625);
    QCOMPARE(events.at(2)->pitchBendData()->bend(), 0.1);
}

void AutomationServiceTest::test_renderPitchBendToEventsByLine_smooth_shouldBeUnrounded()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addPitchBendAutomation(0, 0, 0, 0, 4, 0, 10, {});

    // Once a line by default, so whole percents as before
    QCOMPARE(automationService.renderToEventsByLine(0, 0, 0, 1, 0).at(0)->pitchBendData()->bend(), 0.03);

    automationService.setPitchBendAutomationEventsPerBeat(id, 0, 0);
    QCOMPARE(automationService.renderToEventsByLine(0, 0, 0, 1, 0).at(0)->pitchBendData()->bend(), 0.025);
}

void AutomationServiceTest::test_pitchBendData_value14_shouldRoundTripEveryMidiValue()
{
    for (uint16_t value = 0; value <= 16383; value++) {
        QCOMPARE(PitchBendData(0, 0, value).value14(), value);
    }
    QCOMPARE(PitchBendData(0, 0, -100.0).value14(), uint16_t { 0 });
    QCOMPARE(PitchBendData(0, 0, 0.0).value14(), uint16_t { 8192 });
    QCOMPARE(PitchBendData(0, 0, 100.0).value14(), uint16_t { 16383 });
    QCOMPARE(PitchBendData(0, 0, uint8_t { 0x40 }, uint8_t { 0x00 }).value14(), uint16_t { 8192 });
    // Held unquantized until sent
    QCOMPARE(PitchBendData(0, 0, 0.001).bend(), 0.00001);
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_drawn_shouldFollowNodes()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    resolveTo(automationService, std::make_shared<AutoFilter>());
    ParameterAutomation::InterpolationParameters interpolation { 0, 4, 0.0, 0.25, Interpolator::CurveType::Drawn };
    interpolation.drawnCurve = AutomationCurve { { { 0, 0.0 }, { 1, 1.0 }, { 4, 0.25 } } };
    automationService.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, interpolation, {}, {}, true });

    const size_t ticksPerLine = 2;
    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, ticksPerLine, 4);

    QCOMPARE(events.size(), size_t { 9 });
    for (size_t i = 0; i < events.size(); i++) {
        QCOMPARE(events.at(i)->tick(), i);
        QCOMPARE(events.at(i)->parameterData()->value(), interpolation.drawnCurve.valueAt(static_cast<double>(i) / ticksPerLine));
    }
    // Up to the peak a line in, then down again
    QCOMPARE(events.at(2)->parameterData()->value(), 1.0);
    QCOMPARE(events.at(8)->parameterData()->value(), 0.25);
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_drawn_shouldTakeModulation()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    resolveTo(automationService, std::make_shared<AutoFilter>());
    ParameterAutomation::InterpolationParameters interpolation { 0, 2, 0.5, 0.5, Interpolator::CurveType::Drawn };
    interpolation.drawnCurve = AutomationCurve { { { 0, 0.5 }, { 1, 0.7 }, { 2, 0.5 } } };
    automationService.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, interpolation, { ModulationParameters::ModulationType::SineWave, 0.f, 0.f, 10.f, false }, {}, true });

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 1, 4);

    QCOMPARE(events.size(), size_t { 3 });
    QVERIFY(std::abs(events.at(1)->parameterData()->value() - 0.8) < 1.0e-12);
}

void AutomationServiceTest::test_renderToEventsByColumn_midiCc_drawn_shouldFollowNodesRounded()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addMidiCcAutomation(0, 0, 0, 64, 0, 4, 0, 0, {}, true, 0, 0);
    auto automation = automationService.midiCcAutomations().at(0);
    auto interpolation = automation.interpolation();
    interpolation.curve = Interpolator::CurveType::Drawn;
    interpolation.drawnCurve = AutomationCurve { { { 0, 0 }, { 2, 101 }, { 4, 0 } } };
    automation.setInterpolation(interpolation);
    automationService.updateMidiCcAutomation(automation);

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 4);

    QCOMPARE(events.size(), size_t { 5 });
    const std::vector<int> expected { 0, 51, 101, 51, 0 }; // 50.5 rounded away from zero
    for (size_t line = 0; line < events.size(); line++) {
        QCOMPARE(static_cast<int>(events.at(line)->midiCcData()->value()), expected.at(line));
    }
}

void AutomationServiceTest::test_renderToEventsByColumn_pitchBend_drawn_shouldFollowNodesUnrounded()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addPitchBendAutomation(0, 0, 0, 0, 2, 0, 0, {});
    automationService.setPitchBendAutomationEventsPerBeat(id, 0, 0);
    auto automation = automationService.pitchBendAutomations().at(0);
    auto interpolation = automation.interpolation();
    interpolation.curve = Interpolator::CurveType::Drawn;
    interpolation.drawnCurve = AutomationCurve { { { 0, 0 }, { 0.5, 50.5 }, { 2, -100 } } };
    automation.setInterpolation(interpolation);
    automationService.updatePitchBendAutomation(automation);

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 4, 4);

    QCOMPARE(events.size(), size_t { 9 });
    QCOMPARE(events.at(1)->pitchBendData()->bend(), 0.2525);
    // The node between lines is reached on its own tick, not rounded to a whole percent
    QCOMPARE(events.at(2)->pitchBendData()->bend(), 0.505);
    QCOMPARE(events.back()->pitchBendData()->bend(), -1.0);
}

void AutomationServiceTest::test_renderToEventsByColumn_drawnWithoutNodes_shouldRampBetweenEnds()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addMidiCcAutomation(0, 0, 0, 64, 0, 4, 0, 100, {}, true, 0, 0);
    auto automation = automationService.midiCcAutomations().at(0);
    auto interpolation = automation.interpolation();
    interpolation.curve = Interpolator::CurveType::Drawn;
    automation.setInterpolation(interpolation);
    automationService.updateMidiCcAutomation(automation);

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 4);

    QCOMPARE(events.size(), size_t { 5 });
    QCOMPARE(static_cast<int>(events.at(2)->midiCcData()->value()), 50);
}

void AutomationServiceTest::test_renderToEventsByColumn_shouldRenderToEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    quint8 controller = 64;
    quint8 line0 = 4;
    quint8 line1 = 12;
    quint8 value0 = 0;
    quint8 value1 = 100;
    automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);

    const auto tick = 666;
    const auto ticksPerLine = 24;
    const auto events = automationService.renderToEventsByColumn(pattern, track, column, tick, ticksPerLine, 8);
    QCOMPARE(automationService.renderToEventsByColumn(pattern, track, column, tick, tick, 8).size(), line1 - line0 + 1);
    Interpolator interpolator {
        static_cast<size_t>(line0),
        static_cast<size_t>(line1),
        static_cast<double>(value0),
        static_cast<double>(value1)
    };
    for (size_t line = line0; line <= line1; line++) {
        const auto i = line - line0;
        QCOMPARE(events.at(i)->type(), Event::Type::MidiCcData);
        QCOMPARE(events.at(i)->tick(), tick + line * ticksPerLine);
        QCOMPARE(events.at(i)->midiCcData()->controller(), controller);
        QCOMPARE(events.at(i)->midiCcData()->value(), static_cast<uint8_t>(std::round(interpolator.getValue(line))));
        QCOMPARE(events.at(i)->midiCcData()->track(), track);
        QCOMPARE(events.at(i)->midiCcData()->column(), column);
    }
}

void AutomationServiceTest::test_renderToEventsByColumn_curve_shouldFollowCurve()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0;
    const quint64 track = 1;
    const quint64 column = 2;
    const quint8 controller = 64;
    const quint8 line0 = 0;
    const quint8 line1 = 8;
    const quint8 value0 = 0;
    const quint8 value1 = 100;
    automationService.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, {}, true, 8, 0);

    auto automation = automationService.midiCcAutomations().at(0);
    auto interpolation = automation.interpolation();
    interpolation.curve = Interpolator::CurveType::Exponential;
    automation.setInterpolation(interpolation);
    automationService.updateMidiCcAutomation(automation);

    const auto events = automationService.renderToEventsByColumn(pattern, track, column, 0, 24, 8);
    const Interpolator interpolator {
        static_cast<size_t>(line0),
        static_cast<size_t>(line1),
        static_cast<double>(value0),
        static_cast<double>(value1),
        Interpolator::CurveType::Exponential
    };
    QCOMPARE(events.size(), static_cast<size_t>(line1 - line0 + 1));
    for (size_t line = line0; line <= line1; line++) {
        const auto i = line - line0;
        QCOMPARE(events.at(i)->midiCcData()->value(), static_cast<uint8_t>(std::round(interpolator.getValue(line))));
    }
    // The midpoint of an exponential ramp sits well below the linear one
    QCOMPARE(events.at(4)->midiCcData()->value(), 25);
}

void AutomationServiceTest::test_renderToEventsByColumn_shouldPruneRepeatingEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    quint64 pattern = 0;
    quint64 track = 1;
    quint64 column = 2;
    automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 120, 10, 20, {}, true, 8, 0);

    const auto tick = 666;
    const auto ticksPerLine = 24;
    const auto events = automationService.renderToEventsByColumn(pattern, track, column, tick, ticksPerLine, 8);
    QCOMPARE(automationService.renderToEventsByColumn(pattern, track, column, tick, tick, 8).size(), 11);
}

void AutomationServiceTest::test_renderToEventsByColumn_disableAutomation_shouldNotRenderEvents()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addMidiCcAutomation(0, 0, 0, 0, 0, 1, 0, 1, {}, true, 8, 0);
    QVERIFY(!automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 8).empty());
    auto automation = automationService.midiCcAutomations().at(0);
    automation.setEnabled(false);
    automationService.updateMidiCcAutomation(automation);
    QVERIFY(automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 8).empty());
}

void AutomationServiceTest::test_setMidiCcAutomationCurve_shouldChangeTheRamp()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    const auto id = automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 16, 0, 127, {}, true, 8, 0);

    // Linear to begin with: the automation is born on the default curve, whatever the add call omits
    QVERIFY(std::fabs(*automationService.automationCurves(pattern, track, column, 0, 16).at(0).values.at(8) - 0.5) < 0.01);

    automationService.setMidiCcAutomationCurve(id, static_cast<int>(Interpolator::CurveType::Exponential));

    // An exponential ramp is below the linear one at the midpoint, and still pinned at both ends
    const auto values = automationService.automationCurves(pattern, track, column, 0, 16).at(0).values;
    QVERIFY2(*values.at(8) < 0.4, qPrintable(QString { "Midpoint %1" }.arg(*values.at(8))));
    QVERIFY(std::fabs(*values.at(0) - 0.0) < 0.01);
    QVERIFY(std::fabs(*values.at(16) - 1.0) < 0.01);
}

void AutomationServiceTest::test_setPitchBendAutomationCurve_shouldChangeTheRamp()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    const auto id = automationService.addPitchBendAutomation(pattern, track, column, 0, 16, -100, 100, {}, true);

    QVERIFY(std::fabs(*automationService.automationCurves(pattern, track, column, 0, 16).at(0).values.at(8) - 0.5) < 0.01);

    automationService.setPitchBendAutomationCurve(id, static_cast<int>(Interpolator::CurveType::Exponential));

    const auto values = automationService.automationCurves(pattern, track, column, 0, 16).at(0).values;
    QVERIFY2(*values.at(8) < 0.4, qPrintable(QString { "Midpoint %1" }.arg(*values.at(8))));
    QVERIFY(std::fabs(*values.at(0) - 0.0) < 0.01);
    QVERIFY(std::fabs(*values.at(16) - 1.0) < 0.01);
}

void AutomationServiceTest::test_setAutomationCurve_unknownId_shouldDoNothing()
{
    AutomationService automationService { std::make_shared<PropertyService>() };

    const quint64 pattern = 0, track = 1, column = 2;
    automationService.addMidiCcAutomation(pattern, track, column, 64, 0, 16, 0, 127, {}, true, 8, 0);

    automationService.setMidiCcAutomationCurve(12345, static_cast<int>(Interpolator::CurveType::Exponential));
    automationService.setPitchBendAutomationCurve(12345, static_cast<int>(Interpolator::CurveType::Exponential));

    // Still linear: an id that matches nothing must not fall through onto some other automation
    QVERIFY(std::fabs(*automationService.automationCurves(pattern, track, column, 0, 16).at(0).values.at(8) - 0.5) < 0.01);
}

void AutomationServiceTest::test_midiCcAutomationsAsVariantList_shouldCarryEveryParameter()
{
    // What the copy dialog reads. Everything the add form and the edit model apply has to be in it,
    // or copying an automation would quietly drop whichever parameter was left out.
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addMidiCcAutomation(3, 2, 1, 74, 4, 12, 0, 100, "Sweep", true, 4, 2);
    automationService.setMidiCcAutomationCurve(id, static_cast<int>(Interpolator::CurveType::Exponential));
    automationService.addMidiCcModulation(id, 1, 3, 50.0f, -10.0f, true);

    const auto list = automationService.midiCcAutomationsAsVariantList();
    QCOMPARE(list.size(), 1);
    const auto entry = list.at(0).toMap();

    QCOMPARE(entry.value("pattern").toUInt(), 3u);
    QCOMPARE(entry.value("track").toUInt(), 2u);
    QCOMPARE(entry.value("column").toUInt(), 1u);
    QCOMPARE(entry.value("controller").toInt(), 74);
    QCOMPARE(entry.value("line0").toUInt(), 4u);
    QCOMPARE(entry.value("line1").toUInt(), 12u);
    QCOMPARE(entry.value("value0").toInt(), 0);
    QCOMPARE(entry.value("value1").toInt(), 100);
    QCOMPARE(entry.value("curve").toInt(), static_cast<int>(Interpolator::CurveType::Exponential));
    QCOMPARE(entry.value("eventsPerBeat").toInt(), 4);
    QCOMPARE(entry.value("lineOffset").toInt(), 2);
    QCOMPARE(entry.value("modulationType").toInt(), 1);
    QCOMPARE(entry.value("modulationCycles").toInt(), 3);
    QCOMPARE(entry.value("modulationAmplitude").toFloat(), 50.0f);
    QCOMPARE(entry.value("modulationOffset").toFloat(), -10.0f);
    QCOMPARE(entry.value("modulationInverted").toBool(), true);
    QCOMPARE(entry.value("comment").toString(), QString { "Sweep" });
}

void AutomationServiceTest::test_pitchBendAutomationsAsVariantList_shouldCarryEveryParameter()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addPitchBendAutomation(3, 2, 1, 4, 12, -100, 100, "Dive", true);
    automationService.setPitchBendAutomationCurve(id, static_cast<int>(Interpolator::CurveType::Logarithmic));
    automationService.addPitchBendModulation(id, 1, 3, 50.0f, -10.0f, true);
    automationService.setPitchBendAutomationEventsPerBeat(id, 2, 1);

    const auto list = automationService.pitchBendAutomationsAsVariantList();
    QCOMPARE(list.size(), 1);
    const auto entry = list.at(0).toMap();

    QCOMPARE(entry.value("pattern").toUInt(), 3u);
    QCOMPARE(entry.value("track").toUInt(), 2u);
    QCOMPARE(entry.value("column").toUInt(), 1u);
    QCOMPARE(entry.value("line0").toUInt(), 4u);
    QCOMPARE(entry.value("line1").toUInt(), 12u);
    QCOMPARE(entry.value("value0").toInt(), -100);
    QCOMPARE(entry.value("value1").toInt(), 100);
    QCOMPARE(entry.value("curve").toInt(), static_cast<int>(Interpolator::CurveType::Logarithmic));
    QCOMPARE(entry.value("modulationType").toInt(), 1);
    QCOMPARE(entry.value("modulationCycles").toInt(), 3);
    QCOMPARE(entry.value("modulationAmplitude").toFloat(), 50.0f);
    QCOMPARE(entry.value("modulationOffset").toFloat(), -10.0f);
    QCOMPARE(entry.value("modulationInverted").toBool(), true);
    QCOMPARE(entry.value("comment").toString(), QString { "Dive" });

    QCOMPARE(entry.value("eventsPerBeat").toInt(), 2);
    QCOMPARE(entry.value("lineOffset").toInt(), 1);

    // Pitch bend has no controller, so none is offered
    QVERIFY(!entry.contains("controller"));
}

void AutomationServiceTest::test_pitchBendAutomationsAsVariantList_eventsPerBeatUnset_shouldBeMinusOne()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addPitchBendAutomation(0, 0, 0, 0, 4, 0, 100, {});

    QCOMPARE(automationService.pitchBendAutomationsAsVariantList().at(0).toMap().value("eventsPerBeat").toInt(), -1);
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_shouldRenderEveryTick()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    resolveTo(automationService, std::make_shared<AutoFilter>());
    // Lines 1..3, 0 to 1
    automationService.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, { 1, 3, 0.0, 1.0 }, {}, {}, true });

    const size_t tick = 100;
    const size_t ticksPerLine = 4;
    const auto events = automationService.renderToEventsByColumn(0, 0, 0, tick, ticksPerLine, 4);

    // Every tick from the first line to the last, not one event per line.
    QCOMPARE(events.size(), size_t { 9 });
    for (size_t i = 0; i < events.size(); i++) {
        QCOMPARE(events.at(i)->type(), Event::Type::ParameterData);
        QCOMPARE(events.at(i)->tick(), tick + ticksPerLine + i);
        QVERIFY(std::abs(events.at(i)->parameterData()->value() - static_cast<double>(i) / 8.0) < 1.0e-12);
    }
    // Ends exactly where it was written to
    QCOMPARE(events.back()->parameterData()->value(), 1.0);
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_shouldCarryTargetAndMode()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto filter = std::make_shared<AutoFilter>();
    resolveTo(automationService, filter);
    automationService.addParameterAutomation({ 0, AutomationLocation { 0, 2, 1 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Relative, { 0, 1, 1.0, 0.5 }, {}, {}, true });

    const auto events = automationService.renderToEventsByColumn(0, 2, 1, 0, 2, 4);

    QVERIFY(!events.empty());
    const auto data = events.front()->parameterData();
    QVERIFY(data.has_value());
    QCOMPARE(data->target().lock(), std::static_pointer_cast<ParameterAutomationTarget>(filter));
    QCOMPARE(data->parameter(), std::string { "cutoff" });
    QCOMPARE(data->mode(), ParameterAutomation::Mode::Relative);
    QCOMPARE(data->track(), size_t { 2 });
    QCOMPARE(data->column(), size_t { 1 });
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_eventsPerBeat_shouldStepOnLines()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    resolveTo(automationService, std::make_shared<AutoFilter>());
    ParameterAutomation automation { 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, { 0, 8, 0.0, 1.0 }, {}, {}, true };
    automation.setEventsPerBeat(2);
    automationService.addParameterAutomation(automation);

    const size_t ticksPerLine = 6;
    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, ticksPerLine, 4);

    // Two a beat of four lines: lines 0, 2, 4, 6 and 8, each on its line's first tick.
    QCOMPARE(events.size(), size_t { 5 });
    for (size_t i = 0; i < events.size(); i++) {
        QCOMPARE(events.at(i)->tick(), i * 2 * ticksPerLine);
    }
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_modulationOffset_shouldBePercentOfTravel()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    resolveTo(automationService, std::make_shared<AutoFilter>());
    ModulationParameters modulation;
    modulation.offset = 10.0f;
    automationService.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, { 0, 1, 0.5, 0.5 }, modulation, {}, true });

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 4, 4);

    QVERIFY(!events.empty());
    QVERIFY(std::abs(events.front()->parameterData()->value() - 0.6) < 1.0e-9);
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_missingEffect_shouldRenderNothing()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "gone", "cutoff" }, ParameterAutomation::Mode::Absolute, { 0, 4, 0.0, 1.0 }, {}, {}, true });

    // Neither without a resolver nor with one that cannot find the effect
    QVERIFY(automationService.renderToEventsByColumn(0, 0, 0, 0, 4, 4).empty());
    resolveTo(automationService, std::make_shared<AutoFilter>());
    QVERIFY(automationService.renderToEventsByColumn(0, 0, 0, 0, 4, 4).empty());
}

void AutomationServiceTest::test_parameterAutomationsAsVariantList_shouldCarryEveryParameter()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addParameterAutomation(1, 2, 3, "effect", "effect-1", "cutoff", static_cast<int>(ParameterAutomation::Mode::Relative), 4, 12, 0.125, 0.875, static_cast<int>(Interpolator::CurveType::EaseOut), "Sweep", 2, 1);
    automationService.addParameterModulation(id, static_cast<int>(ModulationParameters::ModulationType::Random), 3, 20.0f, 5.0f, true);

    const auto list = automationService.parameterAutomationsAsVariantList();

    QCOMPARE(list.size(), qsizetype { 1 });
    const auto entry = list.at(0).toMap();
    QCOMPARE(entry["owner"].toString(), QString { "effect" });
    QCOMPARE(entry["ownerId"].toString(), QString { "effect-1" });
    QCOMPARE(entry["parameter"].toString(), QString { "cutoff" });
    QCOMPARE(entry["mode"].toInt(), static_cast<int>(ParameterAutomation::Mode::Relative));
    QCOMPARE(entry["pattern"].toULongLong(), quint64 { 1 });
    QCOMPARE(entry["line0"].toULongLong(), quint64 { 4 });
    QCOMPARE(entry["line1"].toULongLong(), quint64 { 12 });
    // Positions, not rounded to whole numbers the way the MIDI kinds' values are
    QCOMPARE(entry["value0"].toDouble(), 0.125);
    QCOMPARE(entry["value1"].toDouble(), 0.875);
    QCOMPARE(entry["curve"].toInt(), static_cast<int>(Interpolator::CurveType::EaseOut));
    QCOMPARE(entry["eventsPerBeat"].toInt(), 2);
    QCOMPARE(entry["lineOffset"].toInt(), 1);
    QCOMPARE(entry["modulationType"].toInt(), static_cast<int>(ModulationParameters::ModulationType::Random));
    QCOMPARE(entry["modulationAmplitude"].toFloat(), 20.0f);
    QVERIFY(entry["modulationInverted"].toBool());
    QCOMPARE(entry["comment"].toString(), QString { "Sweep" });
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_device_shouldReachTheDevice()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto synth = std::make_shared<SynthDevice>("Synth");
    resolveTo(automationService, synth);
    automationService.addParameterAutomation(0, 0, 0, "device", "device-1", "lpfCutoff", static_cast<int>(ParameterAutomation::Mode::Absolute), 0, 2, 0.0, 1.0, 0, {}, 0, 0);

    const auto events = automationService.renderToEventsByColumn(0, 0, 0, 0, 4, 4);

    QCOMPARE(events.size(), size_t { 9 });
    const auto data = events.front()->parameterData();
    QCOMPARE(data->target().lock(), std::static_pointer_cast<ParameterAutomationTarget>(synth));
    QCOMPARE(data->parameter(), std::string { "lpfCutoff" });
}

void AutomationServiceTest::test_renderToEventsByColumn_parameter_missingDevice_shouldRenderNothing()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    resolveTo(automationService, std::make_shared<SynthDevice>("Synth"));
    // Aimed at a device that is not there: the device id of the resolver is "device-1"
    automationService.addParameterAutomation(0, 0, 0, "device", "gone", "lpfCutoff", static_cast<int>(ParameterAutomation::Mode::Absolute), 0, 2, 0.0, 1.0, 0, {}, 0, 0);
    // Nor does an effect id find a device, or the other way round
    automationService.addParameterAutomation(0, 0, 0, "effect", "device-1", "lpfCutoff", static_cast<int>(ParameterAutomation::Mode::Absolute), 0, 2, 0.0, 1.0, 0, {}, 0, 0);

    QVERIFY(automationService.renderToEventsByColumn(0, 0, 0, 0, 4, 4).empty());
}

void AutomationServiceTest::test_setParameterAutomationDrawnCurve_shouldFitTheLinesAndTakeTheEnds()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto id = automationService.addParameterAutomation(0, 0, 0, "device", "device-1", "lpfCutoff", static_cast<int>(ParameterAutomation::Mode::Absolute), 0, 4, 0.0, 1.0, 0, {}, 0, 0);

    // Drawn in the add form over more lines than it was then added with
    const AutomationCurve drawn { { { 0, 0.2 }, { 2, 0.9 }, { 6, 0.0 } } };
    automationService.setParameterAutomationDrawnCurve(id, AutomationCurveEditor::toVariantList(drawn));

    const auto interpolation = automationService.parameterAutomations().at(0).interpolation();
    QCOMPARE(interpolation.curve, Interpolator::CurveType::Drawn);
    QCOMPARE(interpolation.drawnCurve.nodes().size(), size_t { 3 });
    QCOMPARE(interpolation.drawnCurve.nodes().back().line, 4.0);
    QCOMPARE(interpolation.value0, 0.2);
    QCOMPARE(interpolation.value1, drawn.valueAt(4));
}

void AutomationServiceTest::test_addParameterAutomation_drawn_shouldStartFromTheRamp()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    automationService.addParameterAutomation(0, 0, 0, "device", "device-1", "lpfCutoff", static_cast<int>(ParameterAutomation::Mode::Absolute), 2, 10, 0.25, 0.75, static_cast<int>(Interpolator::CurveType::Drawn), {}, 0, 0);

    QCOMPARE(automationService.parameterAutomations().at(0).interpolation().drawnCurve, AutomationCurve::ramp(2, 0.25, 10, 0.75));
}

void AutomationServiceTest::test_relativeParameterAutomation_upTo200Percent_shouldRenderAndNormalizeOverlay()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto effect { std::make_shared<AutoFilter>() };
    automationService.setTargetResolver([effect](const auto &) { return effect; });

    // Relative sweep from 100% (1.0) up to 200% (2.0), plus HalfSine boost on top
    automationService.addParameterAutomation(0, 0, 0, "effect", "effect-1", "cutoff", static_cast<int>(ParameterAutomation::Mode::Relative), 0, 4, 1.0, 2.0, static_cast<int>(Interpolator::CurveType::Linear), {}, 0, 0);

    const auto events { automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 4) };
    QVERIFY(!events.empty());
    QVERIFY(std::abs(events.front()->parameterData()->value() - 1.0) < 1.0e-6);
    QVERIFY(std::abs(events.back()->parameterData()->value() - 2.0) < 1.0e-6);

    // Editor overlay normalizes 0..200% into 0..1 (100% -> 0.5, 200% -> 1.0)
    const auto curves { automationService.automationCurves(0, 0, 0, 0, 4) };
    QCOMPARE(curves.size(), size_t { 1 });
    QVERIFY(std::abs(*curves.at(0).values.at(0) - 0.5) < 1.0e-6);
    QVERIFY(std::abs(*curves.at(0).values.at(2) - 0.75) < 1.0e-6);
    QVERIFY(std::abs(*curves.at(0).values.at(4) - 1.0) < 1.0e-6);
}

void AutomationServiceTest::test_halfSineModulation_shouldSwellAndReturnAcrossAllAutomationTypes()
{
    AutomationService automationService { std::make_shared<PropertyService>() };
    const auto effect { std::make_shared<AutoFilter>() };
    automationService.setTargetResolver([effect](const auto &) { return effect; });

    // 1. Parameter automation: Relative 100% + HalfSine (1 cycle, +50% amplitude -> 100% -> 150% -> 100%)
    const auto paramId { automationService.addParameterAutomation(0, 0, 0, "effect", "effect-1", "cutoff", static_cast<int>(ParameterAutomation::Mode::Relative), 0, 4, 1.0, 1.0, static_cast<int>(Interpolator::CurveType::Linear), {}, 4, 0) };
    automationService.addParameterModulation(paramId, static_cast<int>(ModulationParameters::ModulationType::HalfSine), 1, 50.0f, 0.0f, false);
    const auto paramEvents { automationService.renderToEventsByColumn(0, 0, 0, 0, 24, 4) };
    QCOMPARE(paramEvents.size(), size_t { 5 });
    QVERIFY(std::abs(paramEvents.at(0)->parameterData()->value() - 1.0) < 1.0e-6);
    QVERIFY(std::abs(paramEvents.at(2)->parameterData()->value() - 1.5) < 1.0e-6);
    QVERIFY(std::abs(paramEvents.at(4)->parameterData()->value() - 1.0) < 1.0e-6);

    // 2. MIDI CC automation: 2 HalfSine cycles + inverted dip
    const auto ccId { automationService.addMidiCcAutomation(0, 0, 0, 74, 0, 4, 60, 60, {}, true, 0, 0) };
    automationService.addMidiCcModulation(ccId, static_cast<int>(ModulationParameters::ModulationType::HalfSine), 2, 20.0f, 0.0f, false);
    const auto ccEvents { automationService.renderToEventsByLine(0, 0, 0, 1, 0) };
    QVERIFY(ccEvents.size() >= 1);
    int ccAtPeak { -1 };
    int ccAtMidZero { -1 };
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 1, 0)) {
        if (e->type() == Event::Type::MidiCcData) {
            ccAtPeak = e->midiCcData()->value();
        }
    }
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 2, 0)) {
        if (e->type() == Event::Type::MidiCcData) {
            ccAtMidZero = e->midiCcData()->value();
        }
    }
    QVERIFY(ccAtPeak > 60);
    QCOMPARE(ccAtMidZero, 60);

    // Inverted HalfSine dips smoothly below baseline and returns
    automationService.addMidiCcModulation(ccId, static_cast<int>(ModulationParameters::ModulationType::HalfSine), 1, 20.0f, 0.0f, true);
    int ccDipPeak { -1 };
    int ccDipEnd { -1 };
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 2, 0)) {
        if (e->type() == Event::Type::MidiCcData) {
            ccDipPeak = e->midiCcData()->value();
        }
    }
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 4, 0)) {
        if (e->type() == Event::Type::MidiCcData) {
            ccDipEnd = e->midiCcData()->value();
        }
    }
    QVERIFY(ccDipPeak < 60);
    QCOMPARE(ccDipEnd, 60);

    // 3. Pitch Bend automation: 1 HalfSine cycle rises and returns cleanly
    const auto pbId { automationService.addPitchBendAutomation(0, 0, 0, 0, 4, 0, 0, {}, true) };
    automationService.addPitchBendModulation(pbId, static_cast<int>(ModulationParameters::ModulationType::HalfSine), 1, 50.0f, 0.0f, false);
    int pbStart { -999 };
    int pbMid { -999 };
    int pbEnd { -999 };
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 0, 0)) {
        if (e->type() == Event::Type::PitchBendData) {
            pbStart = static_cast<int>(std::lround(e->pitchBendData()->bend() * 100.0));
        }
    }
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 2, 0)) {
        if (e->type() == Event::Type::PitchBendData) {
            pbMid = static_cast<int>(std::lround(e->pitchBendData()->bend() * 100.0));
        }
    }
    for (const auto & e : automationService.renderToEventsByLine(0, 0, 0, 4, 0)) {
        if (e->type() == Event::Type::PitchBendData) {
            pbEnd = static_cast<int>(std::lround(e->pitchBendData()->bend() * 100.0));
        }
    }
    QCOMPARE(pbStart, 0);
    QCOMPARE(pbMid, 50);
    QCOMPARE(pbEnd, 0);
}

void AutomationServiceTest::test_xmlRoundTrip_halfSineAndRelativeBoost_shouldPreserveValuesAndOldProjects()
{
    ParameterAutomation paramOut {
        1,
        AutomationLocation { 0, 1, 2 },
        { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" },
        ParameterAutomation::Mode::Relative,
        { 0, 8, 1.0, 1.85, Interpolator::CurveType::Linear },
        { ModulationParameters::ModulationType::HalfSine, 1.0f, 40.0f, 0.0f, true },
        "Swell",
        true
    };
    MidiCcAutomation ccOut {
        2,
        AutomationLocation { 0, 1, 0 },
        74,
        { 0, 8, 32, 96, Interpolator::CurveType::Linear },
        { ModulationParameters::ModulationType::HalfSine, 2.0f, 25.0f, 0.0f, false },
        {},
        true
    };
    PitchBendAutomation pbOut {
        3,
        AutomationLocation { 0, 1, 0 },
        { 0, 8, -20, 20, Interpolator::CurveType::Linear },
        { ModulationParameters::ModulationType::HalfSine, 1.0f, 30.0f, 0.0f, false },
        {},
        true
    };

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartDocument();
    writer.writeStartElement("Root");
    paramOut.serializeToXml(writer);
    ccOut.serializeToXml(writer);
    pbOut.serializeToXml(writer);
    writer.writeEndElement();
    writer.writeEndDocument();

    QVERIFY(xml.contains("HalfSine"));

    NahdXmlReader reader { xml };
    ParameterAutomation::ParameterAutomationU paramIn;
    MidiCcAutomation::MidiCcAutomationU ccIn;
    PitchBendAutomation::PitchBendAutomationU pbIn;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            if (reader.name() == Constants::NahdXml::xmlKeyParameterAutomation()) {
                paramIn = ParameterAutomation::deserializeFromXml(reader);
            } else if (reader.name() == Constants::NahdXml::xmlKeyMidiCcAutomation()) {
                ccIn = MidiCcAutomation::deserializeFromXml(reader);
            } else if (reader.name() == Constants::NahdXml::xmlKeyPitchBendAutomation()) {
                pbIn = PitchBendAutomation::deserializeFromXml(reader);
            }
        }
    }

    QVERIFY(paramIn && ccIn && pbIn);
    QCOMPARE(paramIn->mode(), ParameterAutomation::Mode::Relative);
    QCOMPARE(paramIn->interpolation().value0, 1.0);
    QVERIFY(std::abs(paramIn->interpolation().value1 - 1.85) < 1.0e-6);
    QCOMPARE(paramIn->modulation().type, ModulationParameters::ModulationType::HalfSine);
    QVERIFY(paramIn->modulation().inverted);
    QCOMPARE(ccIn->modulation().type, ModulationParameters::ModulationType::HalfSine);
    QCOMPARE(pbIn->modulation().type, ModulationParameters::ModulationType::HalfSine);

    // Verify legacy SineWave and Random XML still parse identically
    const QString legacyXml { R"(<?xml version="1.0"?><Root><ParameterAutomation eventsPerBeat="0" lineOffset="0" comment="" enabled="true" mode="relative"><Target owner="effect" ownerId="effect-1" parameterName="cutoff"/><Location pattern="0" track="0" column="0"/><Interpolation line0="0" line1="4" value0="0.25" value1="1"/><Modulation type="SineWave" cycles="2" amplitude="10" offset="0" inverted="false"/></ParameterAutomation></Root>)" };
    NahdXmlReader legacyReader { legacyXml };
    bool parsedLegacy { false };
    while (!legacyReader.atEnd()) {
        legacyReader.readNext();
        if (legacyReader.isStartElement() && legacyReader.name() == Constants::NahdXml::xmlKeyParameterAutomation()) {
            const auto legacyIn { ParameterAutomation::deserializeFromXml(legacyReader) };
            QCOMPARE(legacyIn->mode(), ParameterAutomation::Mode::Relative);
            QCOMPARE(legacyIn->interpolation().value0, 0.25);
            QCOMPARE(legacyIn->interpolation().value1, 1.0);
            QCOMPARE(legacyIn->modulation().type, ModulationParameters::ModulationType::SineWave);
            parsedLegacy = true;
            break;
        }
    }
    QVERIFY(parsedLegacy);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(automation_service_test, noteahead::AutomationServiceTest)
