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

#include "audio_capture_clock_test.hpp"

#include "../../infra/audio/audio_capture_clock.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

namespace noteahead {

using namespace std::chrono_literals;

void AudioCaptureClockTest::test_start_withoutBlocks_shouldBeUnknown()
{
    AudioCaptureClock clock;
    QVERIFY(!clock.start());
    clock.addBlock(AudioCaptureClock::TimePoint { 1s }, 480, 48000);
    QVERIFY(clock.start());
    clock.reset();
    QVERIFY(!clock.start());
}

void AudioCaptureClockTest::test_start_burstyBlocks_shouldFollowTheEarliest()
{
    AudioCaptureClock clock;
    const AudioCaptureClock::TimePoint start { 100s };
    // Blocks of 10 ms, handed over four at a time as the fourth is ready, and the first burst late
    for (int block = 0; block < 100; block++) {
        const auto burst = (block / 4 + 1) * 40ms;
        clock.addBlock(start + burst + (block < 4 ? 15ms : 0ms), 480, 48000);
    }
    QCOMPARE(*clock.start(), start);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_capture_clock_test, noteahead::AudioCaptureClockTest)
