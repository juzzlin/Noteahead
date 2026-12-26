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

#include "audio_take_test.hpp"

#include "../../domain/tracker/audio_take.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

namespace noteahead {

namespace {

//! 120 BPM, so that a line lasts 6000 frames and a pattern of 16 lines two seconds
constexpr AudioClipTiming Timing { 120.0, 4, 24 };
constexpr uint32_t SampleRate { 48000 };
constexpr uint64_t FramesPerLine { 6000 };

AudioTake makeTake(uint64_t lines, std::vector<AudioTake::Position> positions)
{
    AudioTake take;
    take.filePath = "/audio/bass.wav";
    take.name = "bass";
    take.frameCount = lines * FramesPerLine;
    take.sampleRate = SampleRate;
    take.positions = std::move(positions);
    return take;
}

} // namespace

void AudioTakeTest::test_splitAudioTake_shouldCutAtPatternBoundaries()
{
    const auto clips = splitAudioTake(makeTake(40, { { 3, 16 }, { 1, 8 }, { 3, 16 } }), Timing);
    QCOMPARE(clips.size(), size_t { 3 });
    const std::vector<size_t> patterns { 3, 1, 3 };
    const std::vector<uint64_t> lines { 16, 8, 16 };
    uint64_t frame = 0;
    for (size_t i = 0; i < clips.size(); i++) {
        QCOMPARE(clips.at(i).pattern, patterns.at(i));
        QCOMPARE(clips.at(i).clip.line, size_t { 0 });
        QCOMPARE(clips.at(i).clip.startFrame, static_cast<int64_t>(frame));
        QCOMPARE(clips.at(i).clip.frameCount, lines.at(i) * FramesPerLine);
        QCOMPARE(clips.at(i).clip.filePath, std::string { "/audio/bass.wav" });
        frame += clips.at(i).clip.frameCount;
    }
}

void AudioTakeTest::test_splitAudioTake_countIn_shouldBeLeftOut()
{
    auto take = makeTake(40, { { 0, 16 } });
    take.songStartSeconds = 2.0;
    const auto clips = splitAudioTake(take, Timing);
    QCOMPARE(clips.size(), size_t { 1 });
    QCOMPARE(clips.at(0).clip.startFrame, int64_t { 96000 });
    QCOMPARE(clips.at(0).clip.frameCount, 16 * FramesPerLine);
}

void AudioTakeTest::test_splitAudioTake_lateRecording_shouldStartLater()
{
    auto take = makeTake(16, { { 0, 16 } });
    take.songStartSeconds = -0.13; // One line and a bit over a tick
    const auto clips = splitAudioTake(take, Timing);
    QCOMPARE(clips.size(), size_t { 1 });
    QCOMPARE(clips.at(0).clip.line, size_t { 1 });
    QCOMPARE(clips.at(0).clip.delayTicks, size_t { 1 });
    // The tick is 125 + 5.2083 ms into the song, of which the file misses 130 ms
    QCOMPARE(clips.at(0).clip.startFrame, int64_t { 10 });
}

void AudioTakeTest::test_splitAudioTake_stopped_shouldEndTheClipThere()
{
    auto take = makeTake(32, { { 0, 16 }, { 1, 16 } });
    take.songSeconds = 1.0;
    const auto clips = splitAudioTake(take, Timing);
    QCOMPARE(clips.size(), size_t { 1 });
    QCOMPARE(clips.at(0).clip.frameCount, uint64_t { 48000 });
}

void AudioTakeTest::test_splitAudioTake_stoppedJustPastABoundary_shouldLeaveTheNextPatternAlone()
{
    auto take = makeTake(32, { { 0, 16 }, { 1, 16 } });
    take.songSeconds = 2.3;
    QCOMPARE(splitAudioTake(take, Timing).size(), size_t { 1 });
    take.songSeconds = 2.6;
    QCOMPARE(splitAudioTake(take, Timing).size(), size_t { 2 });
}

void AudioTakeTest::test_splitAudioTake_runningJustPastABoundary_shouldShowTheNextPattern()
{
    auto take = makeTake(17, { { 0, 16 }, { 1, 16 } });
    QCOMPARE(splitAudioTake(take, Timing).size(), size_t { 1 });
    take.isRunning = true;
    const auto clips = splitAudioTake(take, Timing);
    QCOMPARE(clips.size(), size_t { 2 });
    QCOMPARE(clips.at(1).clip.frameCount, FramesPerLine);
}

void AudioTakeTest::test_splitAudioTake_loop_shouldGiveAClipForEachRound()
{
    auto take = makeTake(40, { { 5, 16 } });
    take.loopTicks = 16 * 24 + 1;
    const auto clips = splitAudioTake(take, Timing);
    QCOMPARE(clips.size(), size_t { 3 });
    for (auto && clip : clips) {
        QCOMPARE(clip.pattern, size_t { 5 });
        QCOMPARE(clip.clip.line, size_t { 0 });
    }
    // The player's loop is a tick longer than the pattern
    QCOMPARE(clips.at(1).clip.startFrame, static_cast<int64_t>(16 * FramesPerLine + FramesPerLine / 24));
}

void AudioTakeTest::test_splitAudioTake_nothingRecorded_shouldGiveNoClips()
{
    QVERIFY(splitAudioTake(makeTake(0, { { 0, 16 } }), Timing).empty());
    QVERIFY(splitAudioTake(makeTake(16, {}), Timing).empty());
    auto take = makeTake(16, { { 0, 16 } });
    take.loopTicks = 385;
    take.songSeconds = -1.0;
    QVERIFY(splitAudioTake(take, Timing).empty());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_take_test, noteahead::AudioTakeTest)
