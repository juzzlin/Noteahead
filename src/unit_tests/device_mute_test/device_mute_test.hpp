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

#ifndef DEVICE_MUTE_TEST_HPP
#define DEVICE_MUTE_TEST_HPP

#include <QObject>

namespace noteahead {

class DeviceMuteTest : public QObject
{
    Q_OBJECT

private slots:
    void test_mute_master_shouldRampToSilence();
    void test_mute_unmute_shouldRampBackWithoutAStep();
    void test_mute_whileIdle_shouldFinishRampingBeforeTheNextNote();
    void test_mute_sends_shouldSilenceTheSendBus();
    void test_mute_sendsPreFader_shouldSilenceTheSendBus();
    void test_mute_sideChain_shouldStopKeying();
    void test_mute_subMixerMember_shouldLeaveTheGroup();
    void test_mute_outputMeter_shouldStillRead();
    void test_muteBypassed_shouldBeHeard();
    void test_resetAudio_muted_shouldStartSilent();
    void test_setMuted_shouldSignalOnlyOnChange();
    void test_serializeToXml_shouldKeepTheMuteAndOmitUnmuted();
    void test_adoptChannelStripFrom_shouldTakeTheMute();
};

} // namespace noteahead

#endif // DEVICE_MUTE_TEST_HPP
