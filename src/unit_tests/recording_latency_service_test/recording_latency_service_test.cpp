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

#include "recording_latency_service_test.hpp"

#include "../../application/service/recording_latency_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../domain/dsp/metronome.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <sndfile.h>

namespace noteahead {

namespace {
using TimePoint = RecordingLatencyService::TimePoint;
constexpr double ReportedLatencySeconds { 0.010 };

//! Stands in for the player and the recorder, with a cable to input 2
struct Fixture
{
    std::shared_ptr<SettingsService> settingsService { std::make_shared<SettingsService>() };
    RecordingLatencyService service { settingsService };
    QString filePath;
    TimePoint captureStart;
    std::vector<TimePoint> clicks;

    Fixture()
    {
        // Settings of its own, as the tests run in parallel
        QCoreApplication::setApplicationName("recording_latency_service_test");
        settingsService->setRecordingLatencyCompensation(0);
        QObject::connect(&service, &RecordingLatencyService::startRecordingRequested, &service, [this](QString path) {
            filePath = path;
            captureStart = std::chrono::steady_clock::now();
        });
        QObject::connect(&service, &RecordingLatencyService::clickRequested, &service, [this](TimePoint time) {
            clicks.push_back(time);
        });
    }

    //! Writes what came in with the latency of each click in seconds, or without clicks
    void record(const std::vector<double> & latencies)
    {
        constexpr uint32_t sampleRate { 48000 };
        std::vector<float> samples(sampleRate * 6 * 2);
        for (size_t i = 0; i < latencies.size(); i++) {
            const auto seconds = std::chrono::duration<double>(clicks.at(i) - captureStart).count() + latencies[i];
            const auto first = static_cast<size_t>(seconds * sampleRate);
            std::vector<double> click(4800 * 2);
            Metronome metronome;
            metronome.startCountInAt(0, 1);
            metronome.render(click, 4800, sampleRate);
            for (size_t frame = 0; frame < 4800; frame++) {
                samples.at((first + frame) * 2 + 1) = static_cast<float>(click[frame * 2]);
            }
        }
        SndFileReader writer;
        AudioFileReader::Info info {};
        info.samplerate = sampleRate;
        info.channels = 2;
        info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_24;
        writer.open(filePath.toStdString(), AudioFileReader::Mode::Write, info);
        writer.writeFloat(samples);
        writer.close();
    }

    void measure(const std::vector<double> & latencies)
    {
        QSignalSpy stopSpy { &service, &RecordingLatencyService::stopRecordingRequested };
        service.start();
        service.beginClicks();
        QVERIFY(stopSpy.wait(10000));
        QCOMPARE(clicks.size(), size_t { 5 });
        QVERIFY(service.isMeasuring());
        record(latencies);
        service.finish(filePath, captureStart, ReportedLatencySeconds);
        QVERIFY(!service.isMeasuring());
        QVERIFY(!QFile::exists(filePath));
    }
};
} // namespace

void RecordingLatencyServiceTest::test_measurement_shouldTellTheCompensation()
{
    Fixture f;
    // One click lost
    f.measure({ 0.0271, 0.0270, 0.0272, 0.0271 });
    QCOMPARE(f.service.compensation(), std::optional<int> { 17 });
    QCOMPARE(f.settingsService->recordingLatencyCompensation(), 0);
    f.service.apply();
    QCOMPARE(f.settingsService->recordingLatencyCompensation(), 17);
    f.service.reset();
    QVERIFY(!f.service.hasResult());
}

void RecordingLatencyServiceTest::test_measurement_strayClicks_shouldNotMatter()
{
    Fixture f;
    f.measure({ 0.0271, 0.0363, 0.0272, 0.0150, 0.0270 });
    QCOMPARE(f.service.compensation(), std::optional<int> { 17 });
}

void RecordingLatencyServiceTest::test_measurement_unevenClicks_shouldFail()
{
    Fixture f;
    f.measure({ 0.027, 0.047, 0.030, 0.027, 0.060 });
    QVERIFY(!f.service.hasResult());
    QVERIFY(!f.service.text().isEmpty());
}

void RecordingLatencyServiceTest::test_measurement_silence_shouldFail()
{
    Fixture f;
    f.measure({});
    QVERIFY(!f.service.hasResult());
    QVERIFY(!f.service.text().isEmpty());
}

void RecordingLatencyServiceTest::test_cancel_shouldDropTheRecording()
{
    Fixture f;
    QSignalSpy stopSpy { &f.service, &RecordingLatencyService::stopRecordingRequested };
    f.service.start();
    f.service.cancel();
    QCOMPARE(stopSpy.count(), 1);
    QVERIFY(!f.service.isMeasuring());
    f.record({});
    // The recorder may have started only after it was canceled
    f.service.beginClicks();
    f.service.finish(f.filePath, f.captureStart, 0.0);
    QVERIFY(!QFile::exists(f.filePath));
    QVERIFY(f.clicks.empty());
    QVERIFY(!f.service.hasResult());
}

void RecordingLatencyServiceTest::test_refuse_shouldNotStopTheOtherRecording()
{
    Fixture f;
    QSignalSpy stopSpy { &f.service, &RecordingLatencyService::stopRecordingRequested };
    f.service.start();
    f.service.refuse("Busy");
    QCOMPARE(stopSpy.count(), 0);
    QVERIFY(!f.service.isMeasuring());
    QCOMPARE(f.service.text(), "Busy");
}

void RecordingLatencyServiceTest::test_finish_otherRecording_shouldLeaveItAlone()
{
    Fixture f;
    f.service.start();
    const auto ownFilePath = f.filePath;
    QTemporaryDir directory;
    f.filePath = directory.filePath("take.wav");
    f.record({});
    f.service.finish(f.filePath, f.captureStart, 0.0);
    QVERIFY(QFile::exists(f.filePath));
    QVERIFY(f.service.isMeasuring());
    QVERIFY(ownFilePath != f.filePath);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(recording_latency_service_test, noteahead::RecordingLatencyServiceTest)
