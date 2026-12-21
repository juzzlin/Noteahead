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

#ifndef AUDIO_OVERVIEW_SERVICE_TEST_HPP
#define AUDIO_OVERVIEW_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class AudioOverviewServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_chain_preInserts_shouldPutTheFaderBeforeTheInserts();
    void test_chain_postInserts_shouldPutTheFaderAfterTheInserts();

    void test_sendTap_postFader_shouldLeaveFromTheEndOfTheChain();
    void test_sendTap_preFader_shouldLeaveAfterTheInsertsWhateverTheFaderPosition();

    void test_subMixerMember_shouldRouteThroughTheGroupAndKeepItsSends();
    void test_ranking_shouldPlaceGroupsRightOfMembersAndMasterLast();
    void test_emptyProject_shouldStillHaveAMaster();
    void test_rows_movedSlots_shouldFollowTheRackOrder();

    // The controller is thin translation, but the effect-name lookup in it has a trap worth
    // pinning: the gallery keys some effects by type string and others by id.
    void test_controller_shouldResolveEffectNamesRegisteredByEitherKey();

    void test_trackIndices_shouldCollectSingleAndMultiTrackAssignments();
    void test_subMixer_emptyAndMemberTrackIndices_shouldClassifyAsSubMixer();
    void test_sendChainRack_shouldAppendFollowUpEffectsToSendNode();
    void test_perPadSends_shouldEmitConcisePadSendEdges();
    void test_sidechains_shouldConnectAcrossDevicePadSubMixerSendAndMaster();
    void test_modulation_shouldClassifyAsModulationAndConnectToTargets();
    void test_liveTelemetry_andAudioEngineSendMasterMeters_shouldTrackAndDecay();
    void test_openNode_shouldTargetClickedEffectOrRack();
    void test_lastPlayedNote_andEffectSummaries_shouldPopulateTelemetryAndNodes();
    void test_layoutOptimizer_shouldUntangleCrossedSubMixerAndSendConnections();
    void test_layoutOptimizer_shouldPullSidechainPairAdjacent();
};

} // namespace noteahead

#endif // AUDIO_OVERVIEW_SERVICE_TEST_HPP
