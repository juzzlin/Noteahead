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

#include "recording_latency_test.hpp"

#include "../../domain/dsp/metronome.hpp"
#include "../../domain/dsp/recording_latency.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <random>

namespace noteahead {

namespace {
//! Half a second of noise and an offset, with a click if @p clickFrame is given
std::vector<float> recording(uint32_t sampleRate, std::optional<uint32_t> clickFrame, double gain, double noise)
{
    const uint32_t frameCount = sampleRate / 2;
    std::vector<double> stereo(static_cast<size_t>(frameCount) * 2);
    if (clickFrame) {
        Metronome metronome;
        metronome.startCountInAt(*clickFrame, 1);
        metronome.render(stereo, frameCount, sampleRate);
    }
    std::mt19937 generator { 1 };
    std::uniform_real_distribution<double> distribution { -noise, noise };
    std::vector<float> result(frameCount);
    for (size_t i = 0; i < frameCount; i++) {
        result[i] = static_cast<float>(stereo[i * 2] * gain + distribution(generator) + 0.01);
    }
    return result;
}
} // namespace

void RecordingLatencyTest::test_findClickSeconds_shouldFindTheStart_data()
{
    QTest::addColumn<uint32_t>("sampleRate");
    QTest::addColumn<double>("gain");
    QTest::addColumn<double>("noise");
    QTest::newRow("clean") << 48000u << 1.0 << 0.0;
    QTest::newRow("44.1 kHz") << 44100u << 1.0 << 0.0;
    QTest::newRow("192 kHz") << 192000u << 1.0 << 0.001;
    QTest::newRow("quiet") << 48000u << 0.05 << 0.002;
    QTest::newRow("inverted") << 48000u << -0.5 << 0.002;
    QTest::newRow("noisy") << 48000u << 0.3 << 0.05;
}

void RecordingLatencyTest::test_findClickSeconds_shouldFindTheStart()
{
    QFETCH(uint32_t, sampleRate);
    QFETCH(double, gain);
    QFETCH(double, noise);
    const uint32_t clickFrame = sampleRate / 5 + 123;
    const auto found = findClickSeconds(recording(sampleRate, clickFrame, gain, noise), sampleRate);
    QVERIFY(found);
    QVERIFY(std::abs(*found - static_cast<double>(clickFrame) / sampleRate) < 0.0001);
}

void RecordingLatencyTest::test_findClickSeconds_noClick_shouldFindNothing()
{
    QVERIFY(!findClickSeconds({}, 48000));
    QVERIFY(!findClickSeconds(recording(48000, {}, 1.0, 0.0), 48000));
    QVERIFY(!findClickSeconds(recording(48000, {}, 1.0, 0.3), 48000));

    // A steady tone of the same pitch is not a click
    std::vector<float> tone(24000);
    for (size_t i = 0; i < tone.size(); i++) {
        tone[i] = static_cast<float>(0.5 * std::sin(2.0 * M_PI * 1500.0 * static_cast<double>(i) / 48000.0));
    }
    QVERIFY(!findClickSeconds(tone, 48000));
}

void RecordingLatencyTest::test_findClickDelays_shouldTellHowLateEachClickIs()
{
    const auto samples = recording(48000, 9600, 0.5, 0.001); // At 0.2 s
    const auto late = findClickDelays(samples, 48000, std::vector<double> { 0.15 });
    QCOMPARE(late.size(), size_t { 1 });
    QVERIFY(std::abs(late.front() - 0.05) < 0.0001);

    const auto early = findClickDelays(samples, 48000, std::vector<double> { 0.21 });
    QCOMPARE(early.size(), size_t { 1 });
    QVERIFY(std::abs(early.front() + 0.01) < 0.0001);

    // Out of the range, or of the recording
    QVERIFY(findClickDelays(samples, 48000, std::vector<double> { 0.45, 3.0, -2.0 }).empty());
}

void RecordingLatencyTest::test_recordingLatency_shouldBeTheMiddleOne()
{
    QVERIFY(!recordingLatency({}));
    const auto latency = recordingLatency({ 0.012, 0.010, 0.011 });
    QVERIFY(latency);
    QCOMPARE(latency->seconds, 0.011);
    QVERIFY(std::abs(latency->spreadSeconds - 0.002) < 1e-9);
    QCOMPARE(latency->agreeingCount, size_t { 3 });

    const auto withStray = recordingLatency({ 0.010, 0.011, 0.020, 0.010, 0.011 });
    QCOMPARE(withStray->seconds, 0.011);
    QCOMPARE(withStray->agreeingCount, size_t { 4 });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(recording_latency_test, noteahead::RecordingLatencyTest)
