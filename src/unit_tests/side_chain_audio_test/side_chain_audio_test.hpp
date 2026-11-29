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

#ifndef SIDE_CHAIN_AUDIO_TEST_HPP
#define SIDE_CHAIN_AUDIO_TEST_HPP

#include <QObject>

namespace noteahead {

class SideChainAudioTest : public QObject
{
    Q_OBJECT

private slots:
    void test_audioEngine_sendEffect_addedAfterTheTempo_shouldStillFollowIt();
    void test_audioEngine_sendDelay_quietBus_shouldStillReturnItsEchoes();
    void test_audioEngine_sendEffect_sideChain_shouldFollowTheNamedDevice();
    void test_audioEngine_sendEffectSolo_shouldPlayOnlyTheReturn();
    void test_audioEngine_sendEffect_sideChain_noSource_shouldListenToTheBus();
    void test_audioEngine_masterEffect_sideChain_shouldFollowTheNamedDevice();
    void test_audioEngine_insertDynamicEq_sideChain_shouldFollowTheNamedDevice();
    void test_audioEngine_clearDevice_shouldStopFeedingItsSideChain();
    void test_audioEngine_idleDevice_shouldLetItsMetersFallBack();
    void test_audioEngine_rebuildProcessingGraph_shouldCorrectlySortIndependentDevices();
    void test_audioEngine_rebuildProcessingGraph_shouldCorrectlySortDependentDevices();
    void test_audioEngine_process_runtimeSidechainChange_shouldRebuildGraph();
    void test_audioEngine_rebuildProcessingGraph_shouldHandleCircularDependencyGracefully();
    void test_audioEngine_silentDeviceWithEngagedDucker_shouldKeepProcessingUntilItReleases();
    void test_audioEngine_silentDeviceWithIdleDucker_shouldStillFollowItsSideChain();
    void test_audioEngine_silentDeviceWithStereoFieldMeter_shouldKeepMeasuringTheSilence();
    void test_audioEngine_silentDeviceWithRta_shouldKeepMeasuringTheSilence();
    void test_audioEngine_serialAndExclusive_shouldProduceIdenticalOutput();
    void test_audioEngine_sendEffectAddedAfterProcess_shouldBeApplied();
    void test_audioEngine_sendEffectRackDisabled_shouldStopTheSendEffects();
    void test_audioEngine_sendEffectDisabled_shouldReturnNothing();
    void test_compressorEffect_process_shouldApplySidechainGainReduction();
    void test_compressorEffect_sideChainLpf_bypass_shouldPreserveGainReduction();
    void test_compressorEffect_sideChainLpf_lowCutoff_shouldAttenuateAcDetectorSignal();
    void test_compressorEffect_sideChainLpf_serialization_shouldPreserveValue();
    void test_compressorEffect_sideChainHpfAndAutoRelease_serialization_shouldPreserveValues();
    void test_audioEngine_reverbSendUpdatedAfterProcess_shouldRefreshSnapshot();
};

} // namespace noteahead

#endif // SIDE_CHAIN_AUDIO_TEST_HPP
