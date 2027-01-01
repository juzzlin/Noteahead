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

#include "audio_clip_recording_service_test.hpp"

#include "../../application/service/audio_clip_recording_service.hpp"
#include "../../application/service/audio_clip_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/audio_track/audio_track_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <sndfile.h>

namespace noteahead {

namespace {

using TimePoint = AudioClipRecordingService::TimePoint;
using namespace std::chrono_literals;

struct Fixture
{
    std::shared_ptr<SettingsService> settingsService { std::make_shared<SettingsService>() };
    std::shared_ptr<EditorService> editorService { std::make_shared<EditorService>(std::make_shared<SelectionService>(), settingsService,
                                                                                   std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>()) };
    std::shared_ptr<DeviceService> deviceService { std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>()) };
    std::shared_ptr<AudioClipService> clipService { std::make_shared<AudioClipService>(editorService) };
    AudioClipRecordingService service { editorService, deviceService, settingsService, clipService };
    QTemporaryDir directory;

    Fixture()
    {
        // Settings of its own, as the tests run in parallel
        QCoreApplication::setApplicationName("audio_clip_recording_service_test");
        settingsService->setRecordingEnabled(false);
        settingsService->setRecordingLatencyCompensation(0);
        editorService->setBeatsPerMinute(120);
        editorService->setLinesPerBeat(4);
    }

    QString writeAudioFile(const QString & name, double seconds)
    {
        const auto filePath = directory.filePath(name);
        SndFileReader writer;
        AudioFileReader::Info info {};
        info.samplerate = 48000;
        info.channels = 1;
        info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_24;
        writer.open(filePath.toStdString(), AudioFileReader::Mode::Write, info);
        writer.writeFloat(std::vector<float>(static_cast<size_t>(seconds * 48000), 0.5f));
        writer.close();
        return filePath;
    }

    double patternSeconds() const
    {
        return static_cast<double>(editorService->lineCount(0)) / 8.0;
    }

    //! Peaks of so many seconds at 48 kHz
    static WaveformPeakList peaks(double seconds)
    {
        return WaveformPeakList(static_cast<size_t>(seconds * 48000 / WaveformPeakCollector::FramesPerPeak), { -0.5f, 0.5f });
    }

    quint64 patternTicks() const
    {
        return editorService->lineCount(0) * editorService->ticksPerLine();
    }
};

} // namespace

void AudioClipRecordingServiceTest::test_arm_trackWithoutInstrument_shouldAddAnAudioTrackDevice()
{
    Fixture f;
    f.service.arm(2, 0, AudioInputChannels::Input1);
    QVERIFY(f.service.isArmed(2, 0));
    QVERIFY(!f.service.isArmed(1, 0));
    QVERIFY(f.settingsService->recordingEnabled());
    QVERIFY(std::dynamic_pointer_cast<AudioTrackDevice>(f.deviceService->device(size_t { 0 })));
    QCOMPARE(f.editorService->instrument(2)->midiAddress().portName(), Constants::internalDevicePortPrefix() + " 1");

    f.service.disarm();
    QVERIFY(!f.service.armedColumn());
    QVERIFY(!f.settingsService->recordingEnabled());

    // The device is there already
    f.service.arm(2, 0, AudioInputChannels::Input1);
    QVERIFY(!f.deviceService->device(size_t { 1 }));
}

void AudioClipRecordingServiceTest::test_arm_externalInstrument_shouldKeepItAndAddADeviceForTheClips()
{
    Fixture f;
    f.editorService->setInstrumentPortName(0, "USB MIDI 1");
    QSignalSpy spy { &f.service, &AudioClipRecordingService::errorTextRequested };
    QVERIFY(f.service.arm(0, 0, AudioInputChannels::Input1));
    QVERIFY(f.service.isArmed(0, 0));
    QCOMPARE(spy.count(), 0);
    const auto devicePort = Constants::internalDevicePortPrefix() + " 1";
    QCOMPARE(f.editorService->instrumentPortName(0), QString { "USB MIDI 1" });
    QCOMPARE(f.editorService->audioPortName(0), devicePort);
    QVERIFY(f.editorService->isTrackOnPort(0, devicePort));
    QVERIFY(std::dynamic_pointer_cast<AudioTrackDevice>(f.deviceService->device(size_t { 0 })));

    // The device is there already
    QVERIFY(f.service.arm(0, 0, AudioInputChannels::Input1));
    QVERIFY(!f.deviceService->device(size_t { 1 }));
}

void AudioClipRecordingServiceTest::test_armNewColumn_shouldAddAColumnAndMoveThere()
{
    Fixture f;
    f.editorService->setInstrumentPortName(0, "USB MIDI 1");
    const auto columnCount = f.editorService->columnCount(0);
    QVERIFY(f.service.armNewColumn(0, static_cast<int>(AudioInputChannels::Input1)));
    QCOMPARE(f.editorService->columnCount(0), columnCount + 1);
    const auto column = f.editorService->columnIndices(0).back();
    QVERIFY(f.service.isArmed(0, column));
    QCOMPARE(f.editorService->position().column, column);
    QCOMPARE(f.editorService->instrumentPortName(0), QString { "USB MIDI 1" });
}

void AudioClipRecordingServiceTest::test_finishTake_delayedTrack_shouldPlayWhereItWasHeard()
{
    // A clip on a track delayed by 250 ms, two lines at 120 BPM and 4 lines per beat, plays two
    // lines late, and so did the notes that were recorded
    Fixture f;
    f.editorService->setInstrumentPortName(0, "USB MIDI 1");
    const auto instrument = std::make_shared<Instrument>(*f.editorService->instrument(0));
    auto settings = instrument->settings();
    settings.timing.delay = 250ms;
    instrument->setSettings(settings);
    f.editorService->setInstrument(0, instrument);
    f.service.arm(0, 0, AudioInputChannels::Input1);
    QCOMPARE(f.editorService->song()->audioClipDelayTicks(0, 0), 2 * f.editorService->ticksPerLine());

    const auto filePath = f.writeAudioFile("take.wav", 2.0);
    const TimePoint start { 10s };
    f.service.beginRun(0, false);
    f.service.beginTake(filePath);
    f.service.setRunTimeline(start, f.patternTicks());
    f.service.endTake(start + 2s, false);
    f.service.finishTake(filePath, start, 0.0);
    const auto clips = f.editorService->audioClips({ 0, 0, 0 });
    QCOMPARE(clips.size(), size_t { 1 });
    QCOMPARE(clips.front().line, size_t { 0 });
    QCOMPARE(clips.front().startFrame, int64_t { 12000 });
}

void AudioClipRecordingServiceTest::test_arm_recordingAlreadyEnabled_shouldLeaveItEnabled()
{
    Fixture f;
    f.settingsService->setRecordingEnabled(true);
    f.service.arm(0, 0, AudioInputChannels::Input1);
    f.service.disarm();
    QVERIFY(f.settingsService->recordingEnabled());
    f.settingsService->setRecordingEnabled(false);
}

void AudioClipRecordingServiceTest::test_recordingTurnedOff_shouldDisarm()
{
    Fixture f;
    QVERIFY(f.service.arm(0, 0, AudioInputChannels::Input1));
    f.settingsService->setRecordingEnabled(false);
    QVERIFY(!f.service.armedColumn());
    QVERIFY(!f.settingsService->recordingEnabled());
}

void AudioClipRecordingServiceTest::test_armNewTrack_shouldAddATrackAndMoveThere()
{
    Fixture f;
    f.editorService->setInstrumentPortName(0, "USB MIDI 1");
    // Wider than the view, so that the new track starts out of it
    while (f.editorService->columnCount(0) <= f.editorService->visibleUnitCount()) {
        f.editorService->requestNewColumn(0);
    }
    const auto trackCount = f.editorService->trackCount();
    QVERIFY(f.service.armNewTrack(static_cast<int>(AudioInputChannels::Input2)));
    QCOMPARE(f.editorService->trackCount(), trackCount + 1);
    QVERIFY(f.service.armedColumn());
    const auto track = f.service.armedColumn()->first;
    QCOMPARE(f.editorService->trackIndices().at(1), track);
    QCOMPARE(f.editorService->position().track, track);
    QVERIFY(f.editorService->isColumnVisible(track, 0));
    QVERIFY(!f.editorService->trackName(track).isEmpty());
    QVERIFY(f.deviceService->isInternalDevice(f.editorService->instrument(track)->midiAddress().portName()));
    QCOMPARE(f.service.inputChannels(), AudioInputChannels::Input2);
}

void AudioClipRecordingServiceTest::test_armNewTrack_rackFull_shouldAddNoTrack()
{
    Fixture f;
    for (size_t slot = 0; slot < Constants::deviceRackSize(); slot++) {
        f.deviceService->addDevice(slot, std::make_shared<AudioTrackDevice>((Constants::internalDevicePortPrefix() + " " + QString::number(slot + 1)).toStdString()));
    }
    const auto trackCount = f.editorService->trackCount();
    QSignalSpy spy { &f.service, &AudioClipRecordingService::errorTextRequested };
    QVERIFY(!f.service.armNewTrack(static_cast<int>(AudioInputChannels::Input1)));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(f.editorService->trackCount(), trackCount);
    QVERIFY(!f.service.armedColumn());
}

void AudioClipRecordingServiceTest::test_finishTake_shouldPlaceAClipOnEachPattern()
{
    Fixture f;
    f.editorService->setSongLength(2);
    f.editorService->setPatternAtSongPosition(1, 1);
    f.service.arm(1, 0, AudioInputChannels::Input1);

    // The recording starts a second ahead of the song, which is heard and played 50 ms late
    const TimePoint captureStart { 100s };
    const auto songStart = captureStart + 1s;
    const auto filePath = f.writeAudioFile("take.wav", 2 * f.patternSeconds() + 2.0);
    QSignalSpy startSpy { &f.service, &AudioClipRecordingService::startRecordingRequested };
    f.service.beginRun(0, false);
    f.service.beginTake(filePath);
    QCOMPARE(startSpy.count(), 1);
    QCOMPARE(f.service.takeColumn(), (std::optional<AudioClipRecordingService::ColumnId> { { 1, 0 } }));
    f.service.setRunTimeline(songStart, 2 * f.patternTicks() + 1);
    const auto songEnd = songStart + std::chrono::duration_cast<TimePoint::duration>(std::chrono::duration<double>(2 * f.patternSeconds()));
    f.service.endTake(songEnd - 40ms, false);
    f.service.finishTake(filePath, captureStart, 0.05);

    const auto patternFrames = static_cast<uint64_t>(f.patternSeconds() * 48000);
    const auto first = f.editorService->audioClips({ 0, 1, 0 });
    const auto second = f.editorService->audioClips({ 1, 1, 0 });
    QCOMPARE(first.size(), size_t { 1 });
    QCOMPARE(second.size(), size_t { 1 });
    QCOMPARE(first.at(0).startFrame, int64_t { 50400 });
    QCOMPARE(first.at(0).frameCount, patternFrames);
    QCOMPARE(second.at(0).startFrame, static_cast<int64_t>(50400 + patternFrames));
    QCOMPARE(second.at(0).frameCount, patternFrames);
    QVERIFY(first.at(0).id != second.at(0).id);

    // One take, one undo
    f.editorService->undo();
    QVERIFY(f.editorService->audioClips({ 0, 1, 0 }).empty());
    QVERIFY(f.editorService->audioClips({ 1, 1, 0 }).empty());
}

void AudioClipRecordingServiceTest::test_finishTake_loop_shouldKeepTheLastRound()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    const TimePoint start { 100s };
    const auto filePath = f.writeAudioFile("take.wav", 3 * f.patternSeconds());
    f.service.beginRun(0, true);
    f.service.beginTake(filePath);
    f.service.setRunTimeline(start, f.patternTicks() + 1);
    const auto stop = start + std::chrono::duration_cast<TimePoint::duration>(std::chrono::duration<double>(2.5 * f.patternSeconds()));
    f.service.endTake(stop, true);
    f.service.finishTake(filePath, start, 0.0);

    // The third round reached the middle, so the rest of the pattern is still the second
    const auto clips = f.editorService->audioClips({ 0, 0, 0 });
    QCOMPARE(clips.size(), size_t { 2 });
    const auto patternFrames = static_cast<int64_t>(f.patternSeconds() * 48000);
    QVERIFY(clips.at(0).startFrame > 2 * patternFrames);
    QVERIFY(clips.at(1).startFrame > patternFrames && clips.at(1).startFrame < 2 * patternFrames);
    QVERIFY(clips.at(0).id != clips.at(1).id);
}

void AudioClipRecordingServiceTest::test_finishTake_stoppedInCountIn_shouldRemoveTheFile()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    const TimePoint start { 100s };
    const auto filePath = f.writeAudioFile("take.wav", 1.0);
    f.service.beginRun(0, false);
    f.service.beginTake(filePath);
    f.service.setRunTimeline(start + 2s, f.patternTicks() + 1);
    f.service.endTake(start + 1s, false);
    f.service.finishTake(filePath, start, 0.0);
    QVERIFY(f.editorService->audioClips({ 0, 0, 0 }).empty());
    QVERIFY(!QFile::exists(filePath));
}

void AudioClipRecordingServiceTest::test_finishTake_otherRecording_shouldBeIgnored()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    f.service.beginRun(0, false);
    const auto filePath = f.writeAudioFile("pad.wav", 1.0);
    f.service.finishTake(filePath, TimePoint { 1s }, 0.0);
    QVERIFY(QFile::exists(filePath));
    QVERIFY(f.editorService->audioClips({ 0, 0, 0 }).empty());
}

void AudioClipRecordingServiceTest::test_updateTake_shouldShowTheTakeAsItGrows()
{
    Fixture f;
    f.editorService->setSongLength(2);
    f.editorService->setPatternAtSongPosition(1, 1);
    f.service.arm(1, 0, AudioInputChannels::Input1);
    const TimePoint captureStart { 100s };
    const auto filePath = f.writeAudioFile("take.wav", 2 * f.patternSeconds() + 1.0);
    QSignalSpy shownSpy { f.clipService.get(), &AudioClipService::recordingShown };
    f.service.beginRun(0, false);
    f.service.beginTake(filePath);

    // Counting in
    f.service.updateTake(filePath, f.peaks(0.4), captureStart, 48000, 0.0);
    QVERIFY(f.clipService->shownAudioClips({ 0, 1, 0 }).empty());
    QCOMPARE(shownSpy.count(), 0);

    // The song starts after 0.4 seconds, and 0.8 of it have been recorded
    f.service.setRunTimeline(captureStart + 400ms, 2 * f.patternTicks() + 1);
    f.service.updateTake(filePath, f.peaks(0.8), captureStart, 48000, 0.0);
    auto shown = f.clipService->shownAudioClips({ 0, 1, 0 });
    QCOMPARE(shown.size(), size_t { 1 });
    QCOMPARE(shown.at(0).startFrame, int64_t { 19200 });
    QCOMPARE(shown.at(0).frameCount, uint64_t { 38400 });
    QCOMPARE(f.clipService->waveform(filePath.toStdString())->peaks.size(), f.peaks(1.2).size());
    QCOMPARE(shownSpy.count(), 1);
    QCOMPARE(shownSpy.at(0).at(0).toULongLong(), 1ull);
    // Only shown
    QVERIFY(f.editorService->audioClips({ 0, 1, 0 }).empty());

    // A moment into the next pattern, which is shown even though it would not be kept
    f.service.updateTake(filePath, f.peaks(f.patternSeconds() - 0.7), captureStart, 48000, 0.0);
    QCOMPARE(f.clipService->shownAudioClips({ 1, 1, 0 }).size(), size_t { 1 });

    // The song has it from here on, and what was drawn stays until the file has been read
    f.service.finishTake(filePath, captureStart, 0.0);
    shown = f.clipService->shownAudioClips({ 0, 1, 0 });
    QCOMPARE(shown.size(), size_t { 1 });
    QCOMPARE(shown, f.editorService->audioClips({ 0, 1, 0 }));
    QVERIFY(f.clipService->waveform(filePath.toStdString()));
    QTRY_VERIFY(f.clipService->waveform(filePath.toStdString())->peaks.size() > f.peaks(f.patternSeconds() + 0.6).size());

    // Late for a take that is over
    f.service.updateTake(filePath, f.peaks(1.0), captureStart, 48000, 0.0);
    QCOMPARE(f.clipService->shownAudioClips({ 0, 1, 0 }), f.editorService->audioClips({ 0, 1, 0 }));
}

void AudioClipRecordingServiceTest::test_updateTake_stoppedInCountIn_shouldShowNothingAfter()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    const TimePoint start { 100s };
    const auto filePath = f.writeAudioFile("take.wav", 1.0);
    f.service.beginRun(0, false);
    f.service.beginTake(filePath);
    f.service.setRunTimeline(start + 2s, f.patternTicks() + 1);
    f.service.updateTake(filePath, f.peaks(1.0), start, 48000, 0.0);
    f.service.endTake(start + 1s, false);
    f.service.finishTake(filePath, start, 0.0);
    QVERIFY(f.clipService->shownAudioClips({ 0, 0, 0 }).empty());
}

void AudioClipRecordingServiceTest::test_failTake_shouldShowNothing()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    const TimePoint start { 100s };
    f.service.beginRun(0, false);
    f.service.beginTake("take.wav");
    f.service.setRunTimeline(start, f.patternTicks() + 1);
    f.service.updateTake("take.wav", f.peaks(1.0), start, 48000, 0.0);
    QCOMPARE(f.clipService->shownAudioClips({ 0, 0, 0 }).size(), size_t { 1 });
    f.service.failTake();
    QVERIFY(f.clipService->shownAudioClips({ 0, 0, 0 }).empty());
    f.service.updateTake("take.wav", f.peaks(1.0), start, 48000, 0.0);
    QVERIFY(f.clipService->shownAudioClips({ 0, 0, 0 }).empty());
}

void AudioClipRecordingServiceTest::test_beginRun_tailStillRecording_shouldStopItFirst()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    QSignalSpy stopSpy { &f.service, &AudioClipRecordingService::stopRecordingRequested };
    f.service.beginRun(0, false);
    f.service.beginTake("first.wav");
    f.service.endTake(TimePoint { 1s }, false);
    QCOMPARE(stopSpy.count(), 0);
    f.service.beginRun(0, false);
    QCOMPARE(stopSpy.count(), 1);
    QVERIFY(!f.service.takeColumn());
    f.service.beginTake("second.wav");
    QVERIFY(f.service.takeColumn());
}

void AudioClipRecordingServiceTest::test_arm_input_shouldBeRecordedAndRemembered()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input2);
    QCOMPARE(f.service.inputChannels(), AudioInputChannels::Input2);
    QVERIFY(!f.service.isStereo());
    QVERIFY(f.service.armedText().endsWith("input 2"));
    QCOMPARE(SettingsService {}.recordingInputChannels(), AudioInputChannels::Input2);

    // Another input on the armed column
    f.service.arm(0, 0, AudioInputChannels::Stereo);
    QVERIFY(f.service.isArmed(0, 0));
    std::optional<AudioInputChannels> recorded;
    connect(&f.service, &AudioClipRecordingService::startRecordingRequested, this, [&](QString, AudioInputChannels channels) { recorded = channels; });
    f.service.beginRun(0, false);
    f.service.beginTake("take.wav");
    QCOMPARE(recorded, std::optional { AudioInputChannels::Stereo });
}

void AudioClipRecordingServiceTest::test_songChanged_shouldDisarm()
{
    Fixture f;
    f.service.arm(0, 0, AudioInputChannels::Input1);
    f.editorService->initialize();
    QVERIFY(!f.service.armedColumn());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_clip_recording_service_test, noteahead::AudioClipRecordingServiceTest)
