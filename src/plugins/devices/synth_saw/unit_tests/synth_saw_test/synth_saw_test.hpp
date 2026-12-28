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

#ifndef SYNTH_SAW_TEST_HPP
#define SYNTH_SAW_TEST_HPP

#include <QObject>

namespace noteahead {

class SynthSawTest : public QObject
{
    Q_OBJECT

private slots:
    void test_sallenKeyFilter_shouldAttenuateHighFrequenciesAndStayStableUnderResonance();
    void test_oscillatorModels_shouldProduceDistinctZeroDcBoundedWaveformsAndMorphSmoothly();
    void test_polyphonyAndUnison_shouldRenderStereoBalancedAudioAndReleaseCleanly();
    void test_glide_polyMonoAndLegato_shouldSweepPitchSmoothly();
    void test_panSpread_polyMonoAndLiveUpdate_shouldSpreadVoicesSymmetrically();
    void test_lfoSyncAndDelayFade_shouldFollowBpmDivisionsAndDelayVibrato();
    void test_filterModelsAndModulation_shouldAffectOutputWithoutInstability();
    void test_presetsDialogModelAndXmlSerialization_shouldRoundTrip();
    void test_envelopeParameterDisplays_shouldUseCubicMilliseconds();
    void test_envLink_shouldInitializeMirrorRenderAndSerialize();
};

} // namespace noteahead

#endif // SYNTH_SAW_TEST_HPP
