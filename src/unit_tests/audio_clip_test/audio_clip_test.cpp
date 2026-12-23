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

#include "audio_clip_test.hpp"

#include "../../domain/tracker/audio_clip.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

namespace noteahead {

namespace {

//! 120 BPM and four lines to the beat: a line lasts 125 ms, which at 48 kHz is 6000 frames
const AudioClipTiming Timing { 120.0, 4, 24 };
constexpr uint64_t FramesPerLine { 6000 };

AudioClip makeClip(uint64_t id, size_t line, uint64_t lines)
{
    AudioClip clip;
    clip.id = id;
    clip.line = line;
    clip.frameCount = lines * FramesPerLine;
    clip.sampleRate = 48000;
    return clip;
}

} // namespace

void AudioClipTest::test_framesPerLine_shouldFollowTheTempo()
{
    const auto clip = makeClip(1, 0, 1);

    QCOMPARE(clip.framesPerLine(120.0, 4), 6000.0);
    QCOMPARE(clip.framesPerLine(60.0, 4), 12000.0);
}

void AudioClipTest::test_placeAudioClip_apart_shouldKeepBothInOrder()
{
    const auto clips = placeAudioClip({ makeClip(1, 8, 4) }, makeClip(2, 4, 4), Timing, 3);

    // The one ends on the very line the other starts on, which is not an overlap
    QCOMPARE(clips, (AudioClipList { makeClip(2, 4, 4), makeClip(1, 8, 4) }));
}

void AudioClipTest::test_placeAudioClip_overTheEnd_shouldTrimTheEnd()
{
    const auto clips = placeAudioClip({ makeClip(1, 0, 8) }, makeClip(2, 6, 4), Timing, 3);

    QCOMPARE(clips, (AudioClipList { makeClip(1, 0, 6), makeClip(2, 6, 4) }));
}

void AudioClipTest::test_placeAudioClip_overTheStart_shouldTrimTheStart()
{
    const auto clips = placeAudioClip({ makeClip(1, 4, 8) }, makeClip(2, 2, 4), Timing, 3);

    auto tail = makeClip(1, 6, 6);
    tail.startFrame = 2 * FramesPerLine;
    QCOMPARE(clips, (AudioClipList { makeClip(2, 2, 4), tail }));
}

void AudioClipTest::test_placeAudioClip_inTheMiddle_shouldSplit()
{
    const auto clips = placeAudioClip({ makeClip(1, 0, 8) }, makeClip(2, 2, 3), Timing, 3);

    auto tail = makeClip(3, 5, 3);
    tail.startFrame = 5 * FramesPerLine;
    QCOMPARE(clips, (AudioClipList { makeClip(1, 0, 2), makeClip(2, 2, 3), tail }));
}

void AudioClipTest::test_placeAudioClip_overTheWhole_shouldRemove()
{
    const auto clips = placeAudioClip({ makeClip(1, 2, 2) }, makeClip(2, 0, 8), Timing, 3);

    QCOMPARE(clips, (AudioClipList { makeClip(2, 0, 8) }));
}

void AudioClipTest::test_placeAudioClip_endingBetweenTicks_shouldStartTheRestOnTheNextTick()
{
    // A tick is 250 frames
    auto newClip = makeClip(2, 0, 2);
    newClip.frameCount += 100;

    const auto clips = placeAudioClip({ makeClip(1, 0, 4) }, newClip, Timing, 3);

    auto tail = makeClip(1, 2, 2);
    tail.delayTicks = 1;
    tail.startFrame = 2 * FramesPerLine + 250;
    tail.frameCount = 2 * FramesPerLine - 250;
    QCOMPARE(clips, (AudioClipList { newClip, tail }));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_clip_test, noteahead::AudioClipTest)
