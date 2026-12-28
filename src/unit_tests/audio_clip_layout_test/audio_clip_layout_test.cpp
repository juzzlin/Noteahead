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

#include "audio_clip_layout_test.hpp"

#include "../../domain/tracker/audio_clip_layout.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

namespace noteahead {

namespace {

//! 120 BPM, so that a line lasts 6000 frames
constexpr AudioClipTiming Timing { 120.0, 4, 24 };
constexpr AudioClipTiming FasterTiming { 180.0, 4, 24 };
constexpr uint64_t FramesPerLine { 6000 };

const PatternPositionList Positions { { 0, 16 }, { 1, 16 }, { 2, 16 }, { 3, 16 } };

AudioClip makeClip(uint64_t id, int64_t startFrame, uint64_t lines)
{
    AudioClip clip;
    clip.id = id;
    clip.filePath = "/audio/bass.wav";
    clip.name = "bass";
    clip.startFrame = startFrame;
    clip.frameCount = lines * FramesPerLine;
    clip.sampleRate = 48000;
    return clip;
}

//! The clip over the positions, with ids of their own
std::map<size_t, AudioClipList> spread(const AudioClip & clip)
{
    std::map<size_t, AudioClipList> clips;
    auto id = clip.id;
    for (auto [pattern, piece] : spreadAudioClip(clip, Positions, Timing)) {
        piece.id = id++;
        clips[pattern] = { piece };
    }
    return clips;
}

} // namespace

void AudioClipLayoutTest::test_spreadAudioClip_shouldCutAtPatternBoundaries()
{
    auto clip = makeClip(1, 0, 40);
    clip.line = 8;
    clip.fadeInFrames = 100;
    clip.fadeOutFrames = 200;

    const auto pieces = spreadAudioClip(clip, { { 3, 16 }, { 1, 8 }, { 5, 64 }, { 6, 64 } }, Timing);

    QCOMPARE(pieces.size(), size_t { 3 });
    QCOMPARE(pieces.at(0).pattern, size_t { 3 });
    QCOMPARE(pieces.at(0).clip.line, size_t { 8 });
    QCOMPARE(pieces.at(0).clip.frameCount, 8 * FramesPerLine);
    QCOMPARE(pieces.at(0).clip.fadeInFrames, uint64_t { 100 });
    QCOMPARE(pieces.at(0).clip.fadeOutFrames, uint64_t { 0 });
    QCOMPARE(pieces.at(1).clip.line, size_t { 0 });
    QCOMPARE(pieces.at(1).clip.startFrame, static_cast<int64_t>(8 * FramesPerLine));
    QCOMPARE(pieces.at(1).clip.frameCount, 8 * FramesPerLine);
    QCOMPARE(pieces.at(2).clip.frameCount, 24 * FramesPerLine);
    QCOMPARE(pieces.at(2).clip.fadeInFrames, uint64_t { 0 });
    QCOMPARE(pieces.at(2).clip.fadeOutFrames, uint64_t { 200 });
}

void AudioClipLayoutTest::test_spreadAudioClip_noRoom_lastShouldKeepTheRest()
{
    const auto pieces = spreadAudioClip(makeClip(1, 0, 40), { { 0, 16 }, { 1, 16 } }, Timing);

    QCOMPARE(pieces.size(), size_t { 2 });
    QCOMPARE(pieces.at(1).clip.frameCount, 24 * FramesPerLine);
}

void AudioClipLayoutTest::test_isAudioClipCut_shouldAllowForRounding()
{
    auto clip = makeClip(1, 0, 16);
    QVERIFY(!isAudioClipCut(clip, 16, Timing));
    clip.frameCount += 10;
    QVERIFY(!isAudioClipCut(clip, 16, Timing));
    clip.frameCount += FramesPerLine;
    QVERIFY(isAudioClipCut(clip, 16, Timing));
}

void AudioClipLayoutTest::test_refitAudioClips_faster_shouldPlayOnOverTheNextPattern()
{
    const auto clips = spread(makeClip(1, 0, 32));

    const auto refit = refitAudioClips(clips, Positions, Timing, FasterTiming, 100);

    QVERIFY(!refit.isCut);
    QCOMPARE(refit.clips.size(), size_t { 3 });
    // A line lasts 4000 frames now
    QCOMPARE(refit.clips.at(0).at(0).frameCount, uint64_t { 64000 });
    QCOMPARE(refit.clips.at(1).at(0).startFrame, int64_t { 64000 });
    QCOMPARE(refit.clips.at(1).at(0).frameCount, uint64_t { 64000 });
    QCOMPARE(refit.clips.at(2).at(0).startFrame, int64_t { 128000 });
    QCOMPARE(refit.clips.at(2).at(0).frameCount, 32 * FramesPerLine - 128000);
    QCOMPARE(refit.clips.at(2).at(0).id, uint64_t { 100 });
}

void AudioClipLayoutTest::test_refitAudioClips_backAndForth_shouldRestoreTheClips()
{
    const auto clips = spread(makeClip(1, 0, 32));

    auto changed = clips;
    for (auto && [pattern, patternClips] : refitAudioClips(clips, Positions, Timing, FasterTiming, 100).clips) {
        changed[pattern] = patternClips;
    }
    for (auto && [pattern, patternClips] : refitAudioClips(changed, Positions, FasterTiming, Timing, 200).clips) {
        changed[pattern] = patternClips;
    }
    std::erase_if(changed, [](auto && item) { return item.second.empty(); });

    QVERIFY(changed == clips);
}

void AudioClipLayoutTest::test_refitAudioClips_noNextPattern_shouldKeepTheRestAndTell()
{
    const PatternPositionList positions { { 0, 16 }, { 1, 16 } };

    const auto refit = refitAudioClips(spread(makeClip(1, 0, 32)), positions, Timing, FasterTiming, 100);

    QVERIFY(refit.isCut);
    QCOMPARE(refit.clips.size(), size_t { 2 });
    QCOMPARE(refit.clips.at(1).at(0).frameCount, 32 * FramesPerLine - 64000);
}

void AudioClipLayoutTest::test_refitAudioClips_nextPatternInUse_shouldLeaveItAlone()
{
    auto clips = spread(makeClip(1, 0, 32));
    auto other = makeClip(50, 0, 4);
    other.filePath = "/audio/other.wav";
    clips[2] = { other };

    const auto refit = refitAudioClips(clips, Positions, Timing, FasterTiming, 100);

    QVERIFY(refit.isCut);
    QVERIFY(!refit.clips.contains(2));
}

void AudioClipLayoutTest::test_refitAudioClips_clipAlone_shouldStay()
{
    const auto refit = refitAudioClips({ { 0, { makeClip(1, 0, 16) } } }, Positions, Timing, FasterTiming, 100);

    QVERIFY(refit.clips.empty());
    QVERIFY(!refit.isCut);
}

void AudioClipLayoutTest::test_refitAudioClips_patternsPlayedTwice_shouldRefitOnce()
{
    const PatternPositionList positions { { 0, 16 }, { 1, 16 }, { 0, 16 }, { 1, 16 }, { 0, 16 } };

    const auto refit = refitAudioClips(spread(makeClip(1, 0, 32)), positions, Timing, FasterTiming, 100);

    QCOMPARE(refit.clips.at(0).size(), size_t { 1 });
    QCOMPARE(refit.clips.at(1).size(), size_t { 1 });
    QCOMPARE(refit.clips.at(1).at(0).startFrame, int64_t { 64000 });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_clip_layout_test, noteahead::AudioClipLayoutTest)
