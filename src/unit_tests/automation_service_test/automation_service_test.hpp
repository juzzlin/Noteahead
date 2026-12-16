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

#ifndef AUTOMATION_SERVICE_TEST_HPP
#define AUTOMATION_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class AutomationServiceTest : public QObject
{
    Q_OBJECT

private slots:

    void initTestCase();

    void test_addMidiCcAutomation_shouldAddAutomation();
    void test_deleteMidiCcAutomation_shouldDeleteAutomation();
    void test_addPitchBendAutomation_shouldAddAutomation();
    void test_deletePitchBendAutomation_shouldDeleteAutomation();
    void test_addParameterAutomation_shouldAddAutomation();
    void test_updateParameterAutomation_shouldReplaceIt();
    void test_deleteParameterAutomation_shouldDeleteAutomation();
    void test_parameterAutomationsByColumn_shouldFilterByLocation();
    void test_deletePatterns_shouldDeleteParameterAutomations();
    void test_addParameterAutomation_fromQml_shouldBuildTheAutomation();
    void test_hasAutomations_parameter_shouldReportItsLines();
    void test_automationCurves_parameter_shouldBeKnobPositions();

    void test_automationWeight_midiCc_shouldCalculateCorrectWeight();
    void test_hasAutomations_disabled_shouldReportNone();
    void test_automationCurves_midiCc_shouldFollowInterpolation();
    void test_automationCurves_outsideRange_shouldLeaveLinesUnset();
    void test_automationCurves_sineModulation_shouldOscillate();

    void test_setMidiCcAutomationCurve_shouldChangeTheRamp();
    void test_setPitchBendAutomationCurve_shouldChangeTheRamp();
    void test_setAutomationCurve_unknownId_shouldDoNothing();
    void test_automationCurves_severalAutomations_shouldStayApart();
    void test_automationWeight_pitchBendUp_shouldCalculateCorrectWeight();
    void test_automationWeight_pitchBendDown_shouldCalculateCorrectWeight();

    void test_renderToEventsByLine_shouldRenderToEvents();
    void test_renderToEventsByLine_disableAutomation_shouldNotRenderEvents();
    void test_renderMidiCcToEventsByLine_withModulation_shouldRenderModulatedEvents();
    void test_renderMidiCcToEventsByLine_withRandomModulation_shouldRenderModulatedEvents();
    void test_renderMidiCcToEventsByLine_withInvertedModulation_shouldRenderModulatedEvents();
    void test_renderMidiCcToEventsByLine_withOffset_shouldRenderOffsetEvents();
    void test_renderPitchBendToEventsByLine_withModulation_shouldRenderModulatedEvents();
    void test_renderMidiCcToEventsByColumn_withEventsPerBeatAndLineOffset_shouldSkipEvents();
    void test_renderPitchBendToEventsByColumn_eventsPerBeatUnset_shouldSendWholePercentOnceALine();
    void test_renderPitchBendToEventsByColumn_smooth_shouldSendEveryTickUnrounded();
    void test_renderPitchBendToEventsByColumn_smooth_shouldSkipStepsTooSmallToHear();
    void test_renderPitchBendToEventsByColumn_smooth_flat_shouldSendOnce();
    void test_renderPitchBendToEventsByColumn_eventsPerBeat_shouldStepOnLinesUnrounded();
    void test_renderPitchBendToEventsByLine_smooth_shouldBeUnrounded();
    void test_pitchBendData_value14_shouldRoundTripEveryMidiValue();
    void test_renderToEventsByColumn_parameter_drawn_shouldFollowNodes();
    void test_renderToEventsByColumn_parameter_drawn_shouldTakeModulation();
    void test_renderToEventsByColumn_midiCc_drawn_shouldFollowNodesRounded();
    void test_renderToEventsByColumn_pitchBend_drawn_shouldFollowNodesUnrounded();
    void test_renderToEventsByColumn_drawnWithoutNodes_shouldRampBetweenEnds();
    void test_setParameterAutomationDrawnCurve_shouldFitTheLinesAndTakeTheEnds();
    void test_addParameterAutomation_drawn_shouldStartFromTheRamp();
    void test_renderToEventsByColumn_shouldRenderToEvents();
    void test_renderToEventsByColumn_curve_shouldFollowCurve();
    void test_renderToEventsByColumn_shouldPruneRepeatingEvents();
    void test_renderToEventsByColumn_disableAutomation_shouldNotRenderEvents();
    void test_renderToEventsByColumn_parameter_shouldRenderEveryTick();
    void test_renderToEventsByColumn_parameter_shouldCarryTargetAndMode();
    void test_renderToEventsByColumn_parameter_eventsPerBeat_shouldStepOnLines();
    void test_renderToEventsByColumn_parameter_modulationOffset_shouldBePercentOfTravel();
    void test_renderToEventsByColumn_parameter_missingEffect_shouldRenderNothing();
    void test_renderToEventsByColumn_parameter_device_shouldReachTheDevice();
    void test_renderToEventsByColumn_parameter_missingDevice_shouldRenderNothing();

    void test_midiCcAutomationsAsVariantList_shouldCarryEveryParameter();
    void test_pitchBendAutomationsAsVariantList_shouldCarryEveryParameter();
    void test_pitchBendAutomationsAsVariantList_eventsPerBeatUnset_shouldBeMinusOne();
    void test_parameterAutomationsAsVariantList_shouldCarryEveryParameter();

    void test_relativeParameterAutomation_upTo200Percent_shouldRenderAndNormalizeOverlay();
    void test_halfSineModulation_shouldSwellAndReturnAcrossAllAutomationTypes();
    void test_xmlRoundTrip_halfSineAndRelativeBoost_shouldPreserveValuesAndOldProjects();
};

} // namespace noteahead

#endif // AUTOMATION_SERVICE_TEST_HPP
