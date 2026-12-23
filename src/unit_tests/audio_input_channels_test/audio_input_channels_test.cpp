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

#include "audio_input_channels_test.hpp"

#include "../../infra/audio/audio_input_channels.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

namespace noteahead {

namespace {

std::vector<int32_t> select(const std::vector<int32_t> & interleaved, uint32_t available, AudioInputChannels channels)
{
    std::vector<int32_t> scratch;
    const auto selected = selectInputChannels(interleaved, available, channels, scratch);
    return { selected.begin(), selected.end() };
}

} // namespace

void AudioInputChannelsTest::test_selectInputChannels_shouldPickTheInput()
{
    const std::vector<int32_t> block { 1, -1, 2, -2, 3, -3 };
    QCOMPARE(select(block, 2, AudioInputChannels::Stereo), block);
    QCOMPARE(select(block, 2, AudioInputChannels::Input1), (std::vector<int32_t> { 1, 2, 3 }));
    QCOMPARE(select(block, 2, AudioInputChannels::Input2), (std::vector<int32_t> { -1, -2, -3 }));
    QCOMPARE(recordedChannelCount(AudioInputChannels::Stereo, 2), 2u);
    QCOMPARE(recordedChannelCount(AudioInputChannels::Input2, 2), 1u);
}

void AudioInputChannelsTest::test_selectInputChannels_singleInput_shouldGiveItWhateverIsAsked()
{
    const std::vector<int32_t> block { 1, 2, 3 };
    for (auto && channels : { AudioInputChannels::Stereo, AudioInputChannels::Input1, AudioInputChannels::Input2 }) {
        QCOMPARE(select(block, 1, channels), block);
        QCOMPARE(recordedChannelCount(channels, 1), 1u);
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_input_channels_test, noteahead::AudioInputChannelsTest)
