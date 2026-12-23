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
#include "../../domain/tracker/audio_clip_editing.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

namespace noteahead {

namespace {

//! 120 BPM and four lines to the beat: a line lasts 125 ms, which at 48 kHz is 6000 frames
const AudioClipTiming Timing { 120.0, 4, 24 };
constexpr uint64_t FramesPerLine { 6000 };
constexpr int64_t FramesPerTick { 250 };
constexpr size_t PatternTicks { 16 * 24 };

AudioClip makeClip(uint64_t id, size_t line, uint64_t lines)
{
    AudioClip clip;
    clip.id = id;
    clip.line = line;
    clip.frameCount = lines * FramesPerLine;
    clip.sampleRate = 48000;
    return clip;
}

//! The frame of the file heard at the start of the pattern, were the clip to reach there
int64_t audioOrigin(const AudioClip & clip)
{
    return clip.startFrame - static_cast<int64_t>(Timing.startTick(clip)) * FramesPerTick;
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

void AudioClipTest::test_draggedAudioClip_body_shouldMoveByWholeLines()
{
    auto clip = makeClip(1, 4, 2);
    clip.delayTicks = 7;

    const auto dragged = draggedAudioClip(clip, { AudioClipPart::Body, 2.6, false }, Timing, PatternTicks, {});

    auto expected = clip;
    expected.line = 7;
    QCOMPARE(dragged, expected);
}

void AudioClipTest::test_draggedAudioClip_body_free_shouldMoveByTicks()
{
    const auto dragged = draggedAudioClip(makeClip(1, 4, 2), { AudioClipPart::Body, -0.25, true }, Timing, PatternTicks, {});

    auto expected = makeClip(1, 3, 2);
    expected.delayTicks = 18;
    QCOMPARE(dragged, expected);
}

void AudioClipTest::test_draggedAudioClip_body_shouldStayInThePattern()
{
    const auto clip = makeClip(1, 4, 2);

    QCOMPARE(draggedAudioClip(clip, { AudioClipPart::Body, -100.0, false }, Timing, PatternTicks, {}).line, size_t { 0 });
    QCOMPARE(draggedAudioClip(clip, { AudioClipPart::Body, 100.0, false }, Timing, PatternTicks, {}).line, size_t { 15 });
    QCOMPARE(Timing.startTick(draggedAudioClip(clip, { AudioClipPart::Body, -100.0, true }, Timing, PatternTicks, {})), size_t { 0 });
    QCOMPARE(Timing.startTick(draggedAudioClip(clip, { AudioClipPart::Body, 100.0, true }, Timing, PatternTicks, {})), PatternTicks - 1);
}

void AudioClipTest::test_draggedAudioClip_start_shouldKeepTheAudioInPlace()
{
    auto clip = makeClip(1, 4, 4);
    clip.startFrame = 3 * FramesPerLine;

    const auto later = draggedAudioClip(clip, { AudioClipPart::Start, 1.0, false }, Timing, PatternTicks, {});
    auto expected = makeClip(1, 5, 3);
    expected.startFrame = 4 * FramesPerLine;
    QCOMPARE(later, expected);

    const auto earlier = draggedAudioClip(clip, { AudioClipPart::Start, -0.5, true }, Timing, PatternTicks, {});
    QCOMPARE(Timing.startTick(earlier), size_t { 3 * 24 + 12 });
    QCOMPARE(audioOrigin(earlier), audioOrigin(clip));
    QCOMPARE(earlier.frameCount, clip.frameCount + FramesPerLine / 2);
}

void AudioClipTest::test_draggedAudioClip_start_shouldNotPassTheFileOrTheEnd()
{
    auto clip = makeClip(1, 4, 4);
    clip.startFrame = FramesPerLine;

    const auto earliest = draggedAudioClip(clip, { AudioClipPart::Start, -4.0, false }, Timing, PatternTicks, {});
    QCOMPARE(earliest.line, size_t { 3 });
    QCOMPARE(earliest.startFrame, int64_t { 0 });

    const auto latest = draggedAudioClip(clip, { AudioClipPart::Start, 9.0, false }, Timing, PatternTicks, {});
    QCOMPARE(Timing.startTick(latest), size_t { 8 * 24 - 1 });
    QCOMPARE(latest.frameCount, static_cast<uint64_t>(FramesPerTick));
}

void AudioClipTest::test_draggedAudioClip_end_shouldSnapToLines()
{
    auto clip = makeClip(1, 4, 2);
    clip.frameCount += 100; // Ends just past line 6

    const auto shorter = draggedAudioClip(clip, { AudioClipPart::End, -0.9, false }, Timing, PatternTicks, 100000);
    QCOMPARE(shorter, makeClip(1, 4, 1));
    const auto longer = draggedAudioClip(clip, { AudioClipPart::End, 2.0, false }, Timing, PatternTicks, 100000);
    QCOMPARE(longer, makeClip(1, 4, 4));
}

void AudioClipTest::test_draggedAudioClip_end_shouldNotPassTheFileOrThePattern()
{
    const auto clip = makeClip(1, 12, 2);

    QCOMPARE(draggedAudioClip(clip, { AudioClipPart::End, 50.0, false }, Timing, PatternTicks, 1000000), makeClip(1, 12, 4));
    QCOMPARE(draggedAudioClip(clip, { AudioClipPart::End, 50.0, false }, Timing, PatternTicks, 15000).frameCount, uint64_t { 15000 });
    // Nothing tells how long a file that is missing was
    QCOMPARE(draggedAudioClip(clip, { AudioClipPart::End, 50.0, false }, Timing, PatternTicks, {}), clip);
    QCOMPARE(draggedAudioClip(clip, { AudioClipPart::End, -50.0, false }, Timing, PatternTicks, {}).frameCount, static_cast<uint64_t>(FramesPerTick));
}

void AudioClipTest::test_draggedAudioClip_barelyMoved_shouldChangeNothing()
{
    auto clip = makeClip(1, 4, 2);
    clip.delayTicks = 7;
    clip.startFrame = 5000;
    for (const auto part : { AudioClipPart::Body, AudioClipPart::Start, AudioClipPart::End }) {
        QCOMPARE(draggedAudioClip(clip, { part, 0.3, false }, Timing, PatternTicks, 100000), clip);
    }
}

void AudioClipTest::test_nudgedAudioClips_shouldMoveTheAudioExactly()
{
    // 3 ms is 144 frames, less than a tick. The file starts where the clip does, so what comes
    // before it is silence.
    const auto clip = makeClip(1, 4, 2);

    const auto earlier = nudgedAudioClips({ clip }, clip.filePath, -0.003, Timing, PatternTicks, 2);
    QCOMPARE(earlier.size(), size_t { 1 });
    QCOMPARE(audioOrigin(earlier.at(0)), audioOrigin(clip) + 144);
    QCOMPARE(Timing.startTick(earlier.at(0)), size_t { 4 * 24 - 1 });
    QCOMPARE(earlier.at(0).startFrame, int64_t { 144 } - FramesPerTick);
    QCOMPARE(earlier.at(0).startFrame + static_cast<int64_t>(earlier.at(0).frameCount), static_cast<int64_t>(clip.frameCount));

    const auto later = nudgedAudioClips({ clip }, clip.filePath, 0.003, Timing, PatternTicks, 2);
    QCOMPARE(audioOrigin(later.at(0)), audioOrigin(clip) - 144);
    QCOMPARE(later.at(0).startFrame + static_cast<int64_t>(later.at(0).frameCount), static_cast<int64_t>(clip.frameCount));
}

void AudioClipTest::test_nudgedAudioClips_acrossPatterns_shouldStaySeamless()
{
    const auto first = makeClip(1, 4, 12);
    auto second = makeClip(2, 0, 4);
    second.startFrame = 12 * FramesPerLine;

    for (const double seconds : { -0.0127, 0.0127 }) {
        const auto nudgedFirst = nudgedAudioClips({ first }, first.filePath, seconds, Timing, PatternTicks, 3).at(0);
        const auto nudgedSecond = nudgedAudioClips({ second }, second.filePath, seconds, Timing, PatternTicks, 3).at(0);
        QCOMPARE(nudgedFirst.startFrame + static_cast<int64_t>(nudgedFirst.frameCount), nudgedSecond.startFrame);
        QCOMPARE(Timing.startTick(nudgedSecond), size_t { 0 });
        QCOMPARE(static_cast<int64_t>(Timing.startTick(nudgedFirst)) * FramesPerTick + static_cast<int64_t>(nudgedFirst.frameCount), static_cast<int64_t>(PatternTicks) * FramesPerTick);
    }
}

void AudioClipTest::test_nudgedAudioClips_otherFile_shouldKeepItsRoom()
{
    auto other = makeClip(2, 6, 2);
    other.filePath = "/audio/other.wav";

    const auto clips = nudgedAudioClips({ makeClip(1, 4, 2), other }, {}, 0.01, Timing, PatternTicks, 3);

    QCOMPARE(clips.size(), size_t { 2 });
    QCOMPARE(clips.at(1), other);
    QCOMPARE(static_cast<int64_t>(Timing.startTick(clips.at(0))) * FramesPerTick + static_cast<int64_t>(clips.at(0).frameCount), static_cast<int64_t>(6 * FramesPerLine));
}

void AudioClipTest::test_findSound_shouldLeaveOutTheSilence()
{
    // Stereo, with noise under the floor. The sound starts on the right and ends on the left.
    std::vector<float> samples(200, 0.001f);
    samples[31] = -0.5f;
    samples[100] = 0.25f;

    const auto sound = findSound(samples, 2, 0.5f);
    QVERIFY(sound);
    QCOMPARE(sound->firstFrame, size_t { 15 });
    QCOMPARE(sound->endFrame, size_t { 51 });
    // All of it is quiet next to the rest of the recording, but not on its own
    QVERIFY(!findSound(std::span { samples }.first(20), 2, 0.5f));
    QVERIFY(findSound(std::span { samples }.first(20), 2, 0.001f));
}

void AudioClipTest::test_findSound_silent_shouldFindNothing()
{
    const std::vector<float> samples(100, 0.0f);
    QVERIFY(!findSound(samples, 1, 0.0f));
    QVERIFY(!findSound({}, 1, 1.0f));
}

void AudioClipTest::test_trimmedAudioClip_shouldKeepTheAudioInPlace()
{
    const auto clip = makeClip(1, 4, 4);

    // The lead-in is 240 frames, so the start goes to the tick at or before 7000 - 240
    const auto trimmed = trimmedAudioClip(clip, { 7000, 20000 }, Timing);
    QCOMPARE(trimmed.startFrame, int64_t { 27 } * FramesPerTick);
    QCOMPARE(audioOrigin(trimmed), audioOrigin(clip));
    QCOMPARE(trimmed.startFrame + static_cast<int64_t>(trimmed.frameCount), int64_t { 20000 });

    QCOMPARE(trimmedAudioClip(clip, { 100, clip.frameCount }, Timing), clip);
}

void AudioClipTest::test_placeAudioClip_overAFade_shouldTakeThatPartOfIt()
{
    auto clip = makeClip(1, 0, 8);
    clip.fadeInFrames = 3 * FramesPerLine;
    clip.fadeOutFrames = 3 * FramesPerLine;

    const auto clips = placeAudioClip({ clip }, makeClip(2, 2, 4), Timing, 3);
    QCOMPARE(clips.size(), size_t { 3 });
    QCOMPARE(clips.at(0).fadeInFrames, 3 * FramesPerLine);
    QCOMPARE(clips.at(0).fadeOutFrames, uint64_t { 0 });
    QCOMPARE(clips.at(2).fadeInFrames, uint64_t { 0 });
    QCOMPARE(clips.at(2).fadeOutFrames, 3 * FramesPerLine);
}

void AudioClipTest::test_normalizingGainTenths_shouldReachTheTarget()
{
    QCOMPARE(normalizingGainTenths(1.0f), std::optional { -60 });
    QCOMPARE(normalizingGainTenths(0.1f), std::optional { 140 });
    QCOMPARE(normalizingGainTenths(0.0001f), std::optional { MaxAudioClipGainTenths });
    QVERIFY(!normalizingGainTenths(0.0f));

    AudioClip clip;
    QCOMPARE(clip.gain(), 1.0);
    clip.gainTenths = 200;
    QVERIFY(std::abs(clip.gain() - 10.0) < 1.0e-9);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_clip_test, noteahead::AudioClipTest)
