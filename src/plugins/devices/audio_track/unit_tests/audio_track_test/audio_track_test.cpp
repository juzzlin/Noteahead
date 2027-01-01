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

#include "audio_track_test.hpp"

#include "../../audio_track_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

constexpr uint32_t SampleRate = 48000;
//! Longer than the player's fades
constexpr size_t FadeFrames = 200;

AudioClipPlayer::SourceS constantSource(size_t frames, float left, float right, uint32_t sampleRate = SampleRate)
{
    auto source = std::make_shared<AudioClipSource>();
    source->channels = 2;
    source->sampleRate = sampleRate;
    for (size_t i = 0; i < frames; i++) {
        source->samples.push_back(left);
        source->samples.push_back(right);
    }
    return source;
}

std::vector<double> render(Device & device, uint32_t frames, uint64_t startFrame = 0)
{
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    AudioContext context { std::span(buffer), frames, SampleRate };
    context.startFrame = startFrame;
    device.renderBlock(context);
    return buffer;
}

bool isNear(double value, double expected)
{
    return std::abs(value - expected) < 1.0e-6;
}

} // namespace

void AudioTrackTest::test_playAudioClip_shouldPlayTheStretchAtItsOwnLevel()
{
    AudioTrackDevice device { "Audio Track" };
    QVERIFY(!device.hasActiveAudioClips());
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.5f, -0.25f), 0, 1000, 1.0 });
    QVERIFY(device.hasActiveAudioClips());

    const auto buffer = render(device, 2000);
    QVERIFY(isNear(buffer[0], 0.5));
    QVERIFY(isNear(buffer[1], -0.25));
    QVERIFY(isNear(buffer[999 * 2], 0.5));
    QVERIFY(isNear(buffer[(1000 + FadeFrames) * 2], 0.0));
    QVERIFY(!device.hasActiveAudioClips());
}

void AudioTrackTest::test_playAudioClip_startBeforeTheFile_shouldPlaySilenceFirst()
{
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.5f, -0.25f), -100, 1100, 1.0 });

    const auto buffer = render(device, 2000);
    QVERIFY(isNear(buffer[0], 0.0));
    QVERIFY(isNear(buffer[99 * 2], 0.0));
    QVERIFY(isNear(buffer[100 * 2], 0.5));
    QVERIFY(isNear(buffer[1099 * 2 + 1], -0.25));
    QVERIFY(isNear(buffer[(1100 + FadeFrames) * 2], 0.0));
}

void AudioTrackTest::test_playAudioClip_fades_shouldRampTheLevel()
{
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.5f, -0.25f), 0, 2000, 1.0, 1000, 500 });

    const auto buffer = render(device, 3000);
    QVERIFY(isNear(buffer[0], 0.0));
    QVERIFY(isNear(buffer[500 * 2], 0.25));
    QVERIFY(isNear(buffer[1200 * 2], 0.5));
    QVERIFY(isNear(buffer[1750 * 2], 0.25));
    // Silent from its end on, though the file goes on
    QVERIFY(isNear(buffer[2000 * 2], 0.0));
    QVERIFY(isNear(buffer[2050 * 2], 0.0));
}

void AudioTrackTest::test_playAudioClip_mono_shouldPlayOnBothSides()
{
    auto source = std::make_shared<AudioClipSource>();
    source->channels = 1;
    source->sampleRate = SampleRate;
    source->samples.assign(100, 0.5f);
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, source, 0, 100, 1.0 });
    const auto buffer = render(device, 50);
    QVERIFY(isNear(buffer[20], 0.5));
    QVERIFY(isNear(buffer[21], 0.5));
}

void AudioTrackTest::test_playAudioClip_otherSampleRate_shouldKeepTheLength()
{
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, constantSource(1000, 0.5f, 0.5f, SampleRate / 2), 0, 1000, 1.0 });
    const auto buffer = render(device, 3000);
    QVERIFY(isNear(buffer[1900 * 2], 0.5));
    QVERIFY(isNear(buffer[2001 * 2], 0.0));
}

void AudioTrackTest::test_playAudioClip_sameColumn_shouldReplaceTheClip()
{
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.5f, 0.5f), 0, 4000, 1.0 });
    render(device, 100);
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.1f, 0.1f), 0, 4000, 1.0 });
    QVERIFY(isNear(render(device, 1000)[FadeFrames * 2], 0.1));
    // Another column plays along instead
    device.playAudioClip({ { 0, 1 }, constantSource(4000, 0.2f, 0.2f), 0, 4000, 1.0 });
    QVERIFY(isNear(render(device, 1000)[FadeFrames * 2], 0.3));
}

void AudioTrackTest::test_scheduledAudioClip_shouldStartOnItsFrame()
{
    AudioTrackDevice device { "Audio Track" };
    Device::ScheduledEvent event;
    event.type = Device::ScheduledEvent::Type::AudioClipStart;
    event.frame = 1100;
    event.audioClip = { { 0, 0 }, constantSource(1000, 0.5f, 0.5f), 0, 1000, 1.0 };
    device.scheduleMidiEvent(event);
    const auto buffer = render(device, 512, 1000);
    QVERIFY(isNear(buffer[99 * 2], 0.0));
    QVERIFY(isNear(buffer[100 * 2], 0.5));
}

void AudioTrackTest::test_stopAudioClips_shouldFadeOut()
{
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.5f, 0.5f), 0, 4000, 1.0 });
    render(device, 100);
    device.stopAudioClips();
    const auto buffer = render(device, 1000);
    QVERIFY(isNear(buffer[0], 0.5));
    QVERIFY(buffer[60 * 2] > 0.0 && buffer[60 * 2] < 0.5);
    QVERIFY(isNear(buffer[FadeFrames * 2], 0.0));
    QVERIFY(!device.hasActiveAudioClips());
}

void AudioTrackTest::test_setAudioClipMuted_unmuted_shouldPlayOnFromWhereItWouldBe()
{
    auto source = std::make_shared<AudioClipSource>();
    source->channels = 1;
    source->sampleRate = SampleRate;
    for (size_t i = 0; i < 4000; i++) {
        source->samples.push_back(static_cast<float>(i) / 4000.0f);
    }
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, source, 0, 4000, 1.0 });
    render(device, 1000);

    device.setAudioClipMuted({ 0, 0 }, true);
    auto buffer = render(device, 1000);
    QVERIFY(buffer[60 * 2] > 0.0 && buffer[60 * 2] < 1060.0 / 4000.0);
    QVERIFY(isNear(buffer[FadeFrames * 2], 0.0));
    QVERIFY(device.hasActiveAudioClips());

    device.setAudioClipMuted({ 0, 1 }, false); // Another column
    QVERIFY(isNear(render(device, 500)[499 * 2], 0.0));

    device.setAudioClipMuted({ 0, 0 }, false);
    buffer = render(device, 1000);
    QVERIFY(isNear(buffer[0], 0.0));
    QVERIFY(isNear(buffer[FadeFrames * 2], static_cast<double>(source->samples.at(2500 + FadeFrames))));
}

void AudioTrackTest::test_setAudioClipMuted_scheduled_shouldStartMuted()
{
    AudioTrackDevice device { "Audio Track" };
    Device::ScheduledEvent event;
    event.type = Device::ScheduledEvent::Type::AudioClipStart;
    event.frame = 100;
    event.audioClip = { { 0, 0 }, constantSource(4000, 0.5f, 0.5f), 0, 4000, 1.0 };
    device.scheduleMidiEvent(event);
    device.setAudioClipMuted({ 0, 0 }, true);
    const auto buffer = render(device, 512);
    QVERIFY(std::ranges::all_of(buffer, [](double sample) { return isNear(sample, 0.0); }));
    device.setAudioClipMuted({ 0, 0 }, false);
    QVERIFY(isNear(render(device, 512, 512)[FadeFrames * 2], 0.5));
}

void AudioTrackTest::test_resetAudio_shouldSilenceAtOnce()
{
    AudioTrackDevice device { "Audio Track" };
    device.playAudioClip({ { 0, 0 }, constantSource(4000, 0.5f, 0.5f), 0, 4000, 1.0 });
    device.resetAudio();
    QVERIFY(!device.hasActiveAudioClips());
    QVERIFY(isNear(render(device, 10)[0], 0.0));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_track_test, noteahead::AudioTrackTest)
