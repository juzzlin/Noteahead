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

#ifndef PROPERTY_SERVICE_TEST_HPP
#define PROPERTY_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class PropertyServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_automationTargets_everySynth_shouldOfferItsControls();
    void test_automationTargets_sampler_shouldListEachLoadedPad();
    void test_automationTargets_drumSynth_shouldListEachDrum();
    void test_availableMidiControllers_shouldReturnCorrectControllers();
    void test_getAvailableMidiControllers_withInternalDevice_shouldReturnDeviceSpecificControllers();
    void test_getAvailableMidiControllers_internalDevice_shouldCarryDeviceRanges();
    void test_valueRange_internalDeviceFader_shouldExtendPastMidi1();
    void test_automationTargets_shouldListDevicesThenEffects();
    void test_automationTargets_device_shouldOfferOnlyDescribedParameters();
    void test_automationTargets_deviceWithoutDescriptions_shouldOfferItsChannelStrip();
    void test_automationParameter_device_shouldFindIt();
    void test_automationTargetsForPort_shouldOfferOnlyTheDeviceAndItsEffects();
    void test_automationTargetsForPort_externalPort_shouldBeEmpty();
    void test_targetsOfPort_internalPort_shouldFlagTheDeviceAndItsEffects();
    void test_targetsOfPort_midiTarget_shouldFlagItsPortOnly();
    void test_targetsOfPort_emptyPort_shouldFlagNothing();
    void test_automationTargets_autoFilter_shouldDescribeItsParameters();
    void test_automationTargets_parameterWithoutDisplay_shouldBePercentOfTravel();
    void test_automationParameter_missing_shouldBeEmpty();
    void test_modulationTargets_shouldAddTheSongsMidiDestinations();
};

} // namespace noteahead

#endif // PROPERTY_SERVICE_TEST_HPP
