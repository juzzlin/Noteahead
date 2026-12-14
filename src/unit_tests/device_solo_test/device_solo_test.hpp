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

#ifndef DEVICE_SOLO_TEST_HPP
#define DEVICE_SOLO_TEST_HPP

#include <QObject>

namespace noteahead {

class DeviceSoloTest : public QObject
{
    Q_OBJECT

private slots:
    void test_solo_singleDevice_shouldSilenceOthersWithRamp();
    void test_solo_unsolo_shouldRampBackWithoutAStep();
    void test_solo_multipleDevices_shouldBeAdditive();
    void test_solo_explicitMute_shouldWinOverSolo();
    void test_solo_subMixer_shouldPlayMembersAndRespectExplicitMute();
    void test_solo_subMixerMember_shouldPlayThroughSubMixerAndSilenceSiblings();
    void test_solo_nestedSubMixer_shouldIsolateMemberAndInnerGroup();
    void test_solo_sends_shouldKeepSoloedSendsAndSilenceNonSoloedSendsAndSideChain();
    void test_solo_nonAudioDevice_shouldNotTriggerOrBeSilenced();
    void test_solo_outputMeter_shouldStillReadWhenSoloSilenced();
    void test_solo_resetAudio_shouldStartSilencedAtZero();
    void test_solo_muteBypassed_shouldBeHeardWithoutClearingSolo();
    void test_setSoloed_shouldSignalOnlyOnChange();
    void test_serializeToXml_shouldKeepSoloAndOmitUnsoloed();
    void test_adoptChannelStripFrom_shouldTakeSolo();
    void test_deviceService_invertSoloAndInvertMuteAndClearSolos();
};

} // namespace noteahead

#endif // DEVICE_SOLO_TEST_HPP
