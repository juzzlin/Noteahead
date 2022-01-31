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

#ifndef WAVETABLE_SYNTH_DIALOG_MODEL_TEST_HPP
#define WAVETABLE_SYNTH_DIALOG_MODEL_TEST_HPP

#include <QObject>

namespace noteahead {

class WavetableSynthDialogModelTest : public QObject
{
    Q_OBJECT

private slots:
    void test_octave_changedOnTheDevice_shouldNotifyTheDialog();
    void test_parameterAutomation_announced_shouldRefreshTheDialog();
    void test_parametersChanged_shouldRefreshTheDialog();
    void test_ampVelocitySensitivity_shouldReachTheDevice();
    void test_presetNames_shouldListTheFactoryPatches();
    void test_loadPreset_factory_shouldApplyThePatch();
    void test_loadPreset_userPreset_shouldApplyTheStoredPatch();
    void test_lfoRateDivider_shouldReachTheDevice();
    void test_properties_shouldUpdateDevice();
    void test_deviceChange_shouldRefreshProperties();
    void test_reset_shouldRestoreDefaultValues();
    void test_properties_shouldEmitSignals();
    void test_voiceModes();
    void test_voiceMode_everyOfferedMode_shouldReachTheDevice();
    void test_modTarget_everyOfferedTarget_shouldReachTheDevice();
    void test_lfoTarget_everyOfferedTarget_shouldReachTheDevice();
    void test_lfo2Target_everyOfferedTarget_shouldReachTheDevice();
    void test_osc3_properties_shouldUpdateDeviceAndNotifyPreview();
    void test_lfo2_properties_shouldUpdateDevice();
    void test_lfo2_properties_shouldEmitSignals();
    void test_lfoEngagementProperties_shouldRoundTripThroughTheDevice();

    void test_sustain_properties_shouldEmitSignals();
    void test_curve_properties_shouldEmitSignals();
    void test_oscillatorPreview_positionChange_shouldNotifyPreview();
    void test_oscillatorPreview_wavetableChange_shouldReshapeThePicture();
    void test_oscSyncRing_properties_shouldUpdateDeviceAndNotifyPreview();
};

} // namespace noteahead

#endif // WAVETABLE_SYNTH_DIALOG_MODEL_TEST_HPP
