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

#include "audio_clip_service_test.hpp"

#include "../../application/service/audio_clip_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../../infra/data_service.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

#include <sndfile.h>

namespace noteahead {

namespace {

std::shared_ptr<EditorService> makeEditorService()
{
    return std::make_shared<EditorService>(std::make_shared<SelectionService>(), std::make_shared<SettingsService>(),
                                           std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>());
}

//! With a pattern of 64 lines that lasts 8 seconds
std::shared_ptr<EditorService> makeEditorServiceWithLongPattern()
{
    const auto editorService = makeEditorService();
    editorService->setLinesPerBeat(4);
    return editorService;
}

//! A stereo file: silence, and then the left at 0.5 and the right at -0.25, a thousand frames each
QString writeAudioFile(const QTemporaryDir & directory)
{
    const auto filePath = directory.filePath("bass take.wav");
    std::vector<float> samples(4000, 0.0f);
    for (size_t frame = 1000; frame < 2000; frame++) {
        samples[frame * 2] = 0.5f;
        samples[frame * 2 + 1] = -0.25f;
    }
    SndFileReader writer;
    AudioFileReader::Info info;
    info.samplerate = 48000;
    info.channels = 2;
    info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
    writer.open(filePath.toStdString(), AudioFileReader::Mode::Write, info);
    writer.writeFloat(samples);
    writer.close();
    return filePath;
}

//! @p periods of 4 seconds at 8 kHz, half of the long pattern
QString writeLongAudioFile(const QTemporaryDir & directory, size_t periods)
{
    const auto filePath = directory.filePath("song.wav");
    SndFileReader writer;
    AudioFileReader::Info info;
    info.samplerate = 8000;
    info.channels = 1;
    info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
    writer.open(filePath.toStdString(), AudioFileReader::Mode::Write, info);
    writer.writeFloat(std::vector<float>(periods * 32000, 0.5f));
    writer.close();
    return filePath;
}

AudioClip makeClip(uint64_t id, size_t line, size_t delayTicks)
{
    AudioClip clip;
    clip.id = id;
    clip.filePath = "/audio/bass.wav";
    clip.name = "bass";
    clip.line = line;
    clip.delayTicks = delayTicks;
    clip.frameCount = 4800;
    clip.sampleRate = 48000;
    return clip;
}

} // namespace

void AudioClipServiceTest::test_importAudioClip_shouldPlaceTheFileAtTheCursor()
{
    const QTemporaryDir directory;
    const auto filePath = writeAudioFile(directory);
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->requestPosition(0, 1, 0, 8, 0);

    service.importAudioClip(QUrl::fromLocalFile(filePath));

    const auto clips = editorService->audioClips({ 0, 1, 0 });
    QCOMPARE(clips.size(), size_t { 1 });
    QCOMPARE(clips.at(0).line, size_t { 8 });
    QCOMPARE(clips.at(0).name, std::string { "bass take" });
    QCOMPARE(clips.at(0).frameCount, uint64_t { 2000 });
    QCOMPARE(clips.at(0).sampleRate, uint32_t { 48000 });
}

void AudioClipServiceTest::test_importAudioClip_notAudio_shouldReportAnError()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    QSignalSpy errorSpy { &service, &AudioClipService::errorTextRequested };

    service.importAudioClip(QUrl::fromLocalFile(directory.filePath("missing.wav")));

    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
}

void AudioClipServiceTest::test_importAudioClip_longerThanThePattern_shouldAsk()
{
    const QTemporaryDir directory;
    const auto fileUrl = QUrl::fromLocalFile(writeLongAudioFile(directory, 5));
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };
    QSignalSpy questionSpy { &service, &AudioClipService::importLengthQuestionRequested };

    service.importAudioClip(fileUrl);

    QCOMPARE(questionSpy.count(), 1);
    QCOMPARE(questionSpy.at(0).at(0).toUrl(), fileUrl);
    QVERIFY(questionSpy.at(0).at(1).toString().contains("0:20"));
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());

    service.importAudioClipToPattern(fileUrl);
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).size(), size_t { 1 });
    QCOMPARE(editorService->songLength(), quint64 { 1 });
}

void AudioClipServiceTest::test_importAudioClipOverPatterns_shouldAddPatternsInOneUndo()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };

    service.importAudioClipOverPatterns(QUrl::fromLocalFile(writeLongAudioFile(directory, 5)));

    // 20 seconds over patterns of 8
    const auto check = [&] {
        QCOMPARE(editorService->songLength(), quint64 { 3 });
        for (quint64 position = 0; position < 3; position++) {
            QCOMPARE(editorService->patternAtSongPosition(position), position);
            QCOMPARE(editorService->lineCount(position), quint64 { 64 });
            const auto clips = editorService->audioClips({ position, 0, 0 });
            QCOMPARE(clips.size(), size_t { 1 });
            QCOMPARE(clips.at(0).startFrame, static_cast<int64_t>(position * 64000));
            QCOMPARE(clips.at(0).frameCount, uint64_t { position < 2 ? 64000u : 32000u });
        }
    };
    check();

    editorService->undo();
    QCOMPARE(editorService->songLength(), quint64 { 1 });
    QCOMPARE(editorService->patternIndices().size(), size_t { 1 });
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
    QVERIFY(!editorService->canUndo());

    editorService->redo();
    check();
}

void AudioClipServiceTest::test_importAudioClipOverPatterns_undoInANewPattern_shouldLeaveIt()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };
    service.importAudioClipOverPatterns(QUrl::fromLocalFile(writeLongAudioFile(directory, 5)));
    editorService->setSongPosition(2);
    QCOMPARE(editorService->currentPattern(), quint64 { 2 });

    editorService->undo();

    QCOMPARE(editorService->songPosition(), quint64 { 0 });
    QCOMPARE(editorService->currentPattern(), quint64 { 0 });
}

void AudioClipServiceTest::test_importAudioClipOverPatterns_existingPatterns_shouldBeUsed()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };
    editorService->setPatternAtSongPosition(1, 7);
    editorService->setPatternAtSongPosition(2, 5);
    editorService->setSkipped(1, true);
    editorService->setSongPosition(0);

    service.importAudioClipOverPatterns(QUrl::fromLocalFile(writeLongAudioFile(directory, 3)));

    QCOMPARE(editorService->songLength(), quint64 { 3 });
    QVERIFY(editorService->audioClips({ 7, 0, 0 }).empty());
    QCOMPARE(editorService->audioClips({ 5, 0, 0 }).size(), size_t { 1 });
}

void AudioClipServiceTest::test_importAudioClipOverPatterns_repeatedPattern_shouldGiveWayToACopy()
{
    const QTemporaryDir directory;
    const auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    const auto editorService = std::make_shared<EditorService>(std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), automationService, std::make_shared<DataService>());
    editorService->setLinesPerBeat(4);
    AudioClipService service { editorService };
    editorService->setPatternAtSongPosition(1, 1);
    editorService->setPatternAtSongPosition(2, 0);
    editorService->setPatternAtSongPosition(3, 1);
    NoteData noteData { 1, 0 };
    noteData.setAsNoteOn(60, 100);
    editorService->song()->setNoteDataAtPosition(noteData, { 1, 1, 0, 4, 0 });
    editorService->song()->setAudioClips(1, 1, 0, { makeClip(1, 8, 0) });
    automationService->addMidiCcAutomation(1, 1, 0, 7, 0, 8, 0, 127, "", 8, 0);
    editorService->setSongPosition(0);

    service.importAudioClipOverPatterns(QUrl::fromLocalFile(writeLongAudioFile(directory, 3)));

    QCOMPARE(editorService->patternAtSongPosition(0), quint64 { 2 });
    QCOMPARE(editorService->patternAtSongPosition(1), quint64 { 3 });
    QCOMPARE(editorService->patternAtSongPosition(2), quint64 { 0 });
    QCOMPARE(editorService->patternAtSongPosition(3), quint64 { 1 });
    // The copy is what is edited now
    QCOMPARE(editorService->currentPattern(), quint64 { 2 });
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
    QVERIFY(editorService->audioClips({ 1, 0, 0 }).empty());
    QCOMPARE(editorService->audioClips({ 3, 0, 0 }).size(), size_t { 1 });
    // What the pattern had is in its copy
    QCOMPARE(editorService->song()->noteDataAtPosition({ 3, 1, 0, 4, 0 })->note(), std::optional<uint8_t> { 60 });
    QCOMPARE(editorService->audioClips({ 3, 1, 0 }).size(), size_t { 1 });
    QCOMPARE(automationService->midiCcAutomationsByPattern(3).size(), size_t { 1 });
    std::set<uint64_t> ids;
    size_t clipCount = 0;
    editorService->song()->visitAudioClips([&](AudioClip & clip) { ids.insert(clip.id); clipCount++; });
    QCOMPARE(clipCount, size_t { 4 });
    QCOMPARE(ids.size(), clipCount);

    editorService->undo();
    QCOMPARE(editorService->patternAtSongPosition(0), quint64 { 0 });
    QCOMPARE(editorService->patternAtSongPosition(1), quint64 { 1 });
    QCOMPARE(editorService->currentPattern(), quint64 { 0 });
    QCOMPARE(editorService->patternIndices().size(), size_t { 2 });
    QVERIFY(automationService->midiCcAutomationsByPattern(3).empty());
}

void AudioClipServiceTest::test_importAudioClip_trackCannotPlay_shouldNotImport()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };
    service.setTrackPreparer([](quint64) { return false; });

    service.importAudioClip(QUrl::fromLocalFile(writeAudioFile(directory)));

    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
}

void AudioClipServiceTest::test_continueAudioClip_shouldPlayOnOverTheNextPatterns()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };
    service.importAudioClipToPattern(QUrl::fromLocalFile(writeLongAudioFile(directory, 3)));
    const auto id = editorService->audioClips({ 0, 0, 0 }).at(0).id;
    QVERIFY(service.canContinueAudioClip(0, 0, id));

    service.continueAudioClip(0, 0, id);

    QCOMPARE(editorService->songLength(), quint64 { 2 });
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).size(), size_t { 1 });
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).at(0).frameCount, uint64_t { 64000 });
    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).startFrame, int64_t { 64000 });
    QVERIFY(!service.canContinueAudioClip(0, 0, id));
}

void AudioClipServiceTest::test_tempo_audioOverPatterns_shouldRefitInOneUndo()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorServiceWithLongPattern();
    AudioClipService service { editorService };
    service.importAudioClipOverPatterns(QUrl::fromLocalFile(writeLongAudioFile(directory, 4)));
    const auto tempo = editorService->beatsPerMinute();
    QSignalSpy statusSpy { editorService.get(), &EditorService::statusTextRequested };

    editorService->setBeatsPerMinute(tempo * 2);

    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).startFrame, int64_t { 32000 });
    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).frameCount, uint64_t { 96000 });
    QCOMPARE(statusSpy.count(), 1);

    editorService->undo();
    QCOMPARE(editorService->beatsPerMinute(), tempo);
    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).startFrame, int64_t { 64000 });
}

void AudioClipServiceTest::test_deleteAudioClip_shouldBeUndoable()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 4, writeAudioFile(directory)));
    const auto clips = editorService->audioClips({ 0, 0, 0 });
    QSignalSpy changedSpy { editorService.get(), &EditorService::audioClipsChanged };

    service.deleteAudioClip(0, 0, clips.at(0).id);
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());

    editorService->undo();
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), clips);

    editorService->undo();
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
    QCOMPARE(changedSpy.count(), 3);
}

void AudioClipServiceTest::test_pasteAudioClip_shouldStartAtTheCursorKeepingItsOffset()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 7) });
    QVERIFY(!service.hasClipToPaste());

    service.copyAudioClip(0, 0, 1);
    QVERIFY(service.hasClipToPaste());
    editorService->requestPosition(0, 1, 0, 16, 0);
    service.pasteAudioClip();

    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 7) }));
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }), (AudioClipList { makeClip(2, 16, 7) }));

    editorService->undo();
    QVERIFY(editorService->audioClips({ 0, 1, 0 }).empty());
}

void AudioClipServiceTest::test_cutAudioClip_shouldBePastable()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 0) });

    service.cutAudioClip(0, 0, 1);
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
    editorService->requestPosition(0, 0, 0, 8, 0);
    service.pasteAudioClip();

    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).size(), size_t { 1 });
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).at(0).line, size_t { 8 });
}

void AudioClipServiceTest::test_dragAudioClip_shouldShowTheClipAndChangeTheSongAtTheEnd()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 7) });
    QSignalSpy shownSpy { &service, &AudioClipService::shownAudioClipsChanged };

    service.beginAudioClipDrag(0, 0, 1, static_cast<int>(AudioClipPart::Body));
    service.dragAudioClip(0.2, false);
    QCOMPARE(shownSpy.count(), 0);
    service.dragAudioClip(3.0, false);
    QCOMPARE(shownSpy.count(), 1);
    QCOMPARE(service.shownAudioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 7, 7) }));
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 7) }));

    service.endAudioClipDrag();
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 7, 7) }));
    editorService->undo();
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 7) }));
}

void AudioClipServiceTest::test_dragAudioClip_overAnother_shouldBringItBack()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    const AudioClipList clips { makeClip(1, 4, 0), makeClip(2, 8, 0) };
    editorService->setAudioClips({ 0, 0, 0 }, clips);

    // Dropped on the other clip it would replace it, but dragged past it does not
    service.beginAudioClipDrag(0, 0, 1, static_cast<int>(AudioClipPart::Body));
    service.dragAudioClip(4.0, false);
    QCOMPARE(service.shownAudioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 8, 0) }));
    service.dragAudioClip(8.0, false);
    service.endAudioClipDrag();
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(2, 8, 0), makeClip(1, 12, 0) }));
}

void AudioClipServiceTest::test_dragAudioClip_cancelled_shouldChangeNothing()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 0) });

    service.beginAudioClipDrag(0, 0, 1, static_cast<int>(AudioClipPart::Body));
    service.dragAudioClip(4.0, false);
    service.cancelAudioClipDrag();
    service.endAudioClipDrag();

    QCOMPARE(service.shownAudioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 0) }));
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 0) }));
}

void AudioClipServiceTest::test_moveAudioClipToCursor_shouldKeepItsOffset()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 7) });
    editorService->requestPosition(0, 1, 0, 20, 0);

    service.moveAudioClipToCursor(0, 0, 1);

    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 20, 7) }));
}

void AudioClipServiceTest::test_audioClipNudge_end_shouldNudgeTheTakeInOneUndo()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setCurrentPattern(1);
    editorService->setCurrentPattern(0);
    auto rest = makeClip(2, 0, 0);
    rest.startFrame = 4800;
    auto other = makeClip(3, 0, 0);
    other.filePath = "/audio/other.wav";
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 0) });
    editorService->setAudioClips({ 1, 0, 0 }, { rest });
    editorService->setAudioClips({ 1, 1, 0 }, { other });

    service.beginAudioClipNudge(0, 0, 1);
    service.showAudioClipNudge(-20);
    service.showAudioClipNudge(-10);
    service.endAudioClipNudge();

    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).startFrame, int64_t { 4800 + 480 });
    QVERIFY(editorService->audioClips({ 0, 0, 0 }) != (AudioClipList { makeClip(1, 4, 0) }));
    QCOMPARE(editorService->audioClips({ 1, 1, 0 }), (AudioClipList { other }));

    editorService->undo();
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 0) }));
    QCOMPARE(editorService->audioClips({ 1, 0, 0 }), (AudioClipList { rest }));
}

void AudioClipServiceTest::test_audioClipNudge_shown_shouldNotChangeTheSong()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    const AudioClipList clips { makeClip(1, 4, 0) };
    editorService->setAudioClips({ 0, 0, 0 }, clips);
    editorService->setIsModified(false);
    QSignalSpy shownSpy { &service, &AudioClipService::shownAudioClipsChanged };

    service.beginAudioClipNudge(0, 0, 1);
    service.showAudioClipNudge(-10);

    QCOMPARE(shownSpy.count(), 1);
    QVERIFY(service.shownAudioClips({ 0, 0, 0 }) != clips);
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), clips);

    service.showAudioClipNudge(0);
    QCOMPARE(service.shownAudioClips({ 0, 0, 0 }), clips);

    service.showAudioClipNudge(25);
    service.cancelAudioClipNudge();

    QCOMPARE(service.shownAudioClips({ 0, 0, 0 }), clips);
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), clips);
    QVERIFY(!editorService->isModified());
}

void AudioClipServiceTest::test_audioClipNudge_patternChangedMeanwhile_shouldNudgeTheSameTake()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setCurrentPattern(1);
    editorService->setCurrentPattern(0);
    const AudioClipList clips { makeClip(1, 4, 0) };
    editorService->setAudioClips({ 0, 0, 0 }, clips);

    service.beginAudioClipNudge(0, 0, 1);
    service.showAudioClipNudge(-10);
    const auto shown = service.shownAudioClips({ 0, 0, 0 });
    editorService->setCurrentPattern(1);
    service.endAudioClipNudge();

    QVERIFY(shown != clips);
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), shown);
}

void AudioClipServiceTest::test_autoTrimAudioClip_shouldTrimTheSilence()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 4, writeAudioFile(directory)));
    const auto clip = editorService->audioClips({ 0, 0, 0 }).at(0);

    service.autoTrimAudioClip(0, 0, clip.id);

    // The sound starts at frame 1000, and is kept 5 ms and at most a tick of silence before it
    const auto trimmed = editorService->audioClips({ 0, 0, 0 }).at(0);
    const auto framesPerTick = clip.framesPerLine(static_cast<double>(editorService->beatsPerMinute()), editorService->linesPerBeat()) / static_cast<double>(editorService->ticksPerLine());
    QVERIFY(trimmed.startFrame <= 1000 - 240);
    QVERIFY(static_cast<double>(trimmed.startFrame) > 1000 - 240 - framesPerTick - 1);
    QCOMPARE(trimmed.startFrame + static_cast<int64_t>(trimmed.frameCount), int64_t { 2000 });
    const auto ticks = (trimmed.line - clip.line) * editorService->ticksPerLine() + trimmed.delayTicks;
    QVERIFY(std::abs(static_cast<double>(ticks) * framesPerTick - static_cast<double>(trimmed.startFrame)) < 1.0);
}

void AudioClipServiceTest::test_normalizeAudioClip_shouldGiveTheRecordingOneGain()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    const auto filePath = writeAudioFile(directory);
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 4, filePath));
    QVERIFY(service.addAudioClip({ 0, 1, 0 }, 4, filePath));
    // The one has the silent half only, the other the half that peaks at 0.5
    auto silent = editorService->audioClips({ 0, 0, 0 });
    silent.at(0).frameCount = 1000;
    editorService->setAudioClips({ 0, 0, 0 }, silent);

    service.normalizeAudioClip(0, 0, silent.at(0).id);

    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).at(0).gainTenths, 0);
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }).at(0).gainTenths, 0);

    // A peak at 0.5 is where it is to be, so what the gain was does not matter
    auto clips = editorService->audioClips({ 0, 1, 0 });
    clips.at(0).gainTenths = 70;
    editorService->setAudioClips({ 0, 1, 0 }, clips);
    service.normalizeAudioClip(0, 0, silent.at(0).id);
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }).at(0).gainTenths, 0);
    editorService->undo();
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }).at(0).gainTenths, 70);
}

void AudioClipServiceTest::test_setAudioClipLevels_shouldFadeTheOneClipOnly()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 0) });
    editorService->setAudioClips({ 0, 1, 0 }, { makeClip(2, 4, 0) });

    service.setAudioClipLevels(0, 0, 1, -35, true, 10, 20);
    auto clip = editorService->audioClips({ 0, 0, 0 }).at(0);
    QCOMPARE(clip.gainTenths, -35);
    QCOMPARE(clip.fadeInFrames, uint64_t { 480 });
    QCOMPARE(clip.fadeOutFrames, uint64_t { 960 });
    auto expected = makeClip(2, 4, 0);
    expected.gainTenths = -35;
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }), (AudioClipList { expected }));

    const auto levels = service.audioClipLevels(0, 0, 1);
    QCOMPARE(levels.value("gainTenths").toInt(), -35);
    QCOMPARE(levels.value("fadeInMs").toInt(), 10);
    QCOMPARE(levels.value("fadeOutMs").toInt(), 20);
    QCOMPARE(levels.value("durationMs").toInt(), 100);
    QVERIFY(levels.value("hasOtherClips").toBool());
    QVERIFY(levels.value("hasOneGain").toBool());

    service.setAudioClipLevels(0, 0, 1, 20, false, 0, 0);
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).at(0).gainTenths, 20);
    QVERIFY(!service.audioClipLevels(0, 0, 1).value("hasOneGain").toBool());
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }), (AudioClipList { expected }));
}

void AudioClipServiceTest::test_pasteColumn_shouldBringTheClips()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 7) });
    editorService->setAudioClips({ 0, 1, 0 }, { makeClip(2, 0, 0) });

    editorService->requestPosition(0, 0, 0, 0, 0);
    editorService->requestColumnCopy();
    editorService->requestPosition(0, 1, 0, 0, 0);
    editorService->requestColumnPaste();

    // With an id of its own, in the place of what was there
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }), (AudioClipList { makeClip(3, 4, 7) }));
    editorService->undo();
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }), (AudioClipList { makeClip(2, 0, 0) }));
}

void AudioClipServiceTest::test_pastePattern_shouldBringTheClips()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 7) });
    editorService->setAudioClips({ 0, 1, 0 }, { makeClip(2, 60, 0) });
    editorService->requestPosition(0, 0, 0, 0, 0);
    editorService->requestPatternCopy();

    editorService->setCurrentPattern(1);
    editorService->requestPatternPaste();

    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).size(), size_t { 1 });
    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).line, size_t { 4 });
    QCOMPARE(editorService->audioClips({ 1, 0, 0 }).at(0).delayTicks, size_t { 7 });
    QCOMPARE(editorService->audioClips({ 1, 1, 0 }).at(0).line, size_t { 60 });
    std::set<uint64_t> ids;
    for (auto && [pattern, track] : { std::pair { 0, 0 }, std::pair { 0, 1 }, std::pair { 1, 0 }, std::pair { 1, 1 } }) {
        ids.insert(editorService->audioClips({ static_cast<quint64>(pattern), static_cast<quint64>(track), 0 }).at(0).id);
    }
    QCOMPARE(ids.size(), size_t { 4 });
}

void AudioClipServiceTest::test_cutPattern_shouldTakeTheClipsInOneUndo()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 7) });
    editorService->setAudioClips({ 0, 1, 0 }, { makeClip(2, 8, 0) });

    editorService->requestPatternCut();
    QVERIFY(editorService->audioClips({ 0, 0, 0 }).empty());
    QVERIFY(editorService->audioClips({ 0, 1, 0 }).empty());

    editorService->undo();
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }), (AudioClipList { makeClip(1, 4, 7) }));
    QCOMPARE(editorService->audioClips({ 0, 1, 0 }), (AudioClipList { makeClip(2, 8, 0) }));
}

void AudioClipServiceTest::test_pasteColumnAllPatterns_shouldBringTheClipsOfEachPattern()
{
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    editorService->setCurrentPattern(1);
    editorService->setAudioClips({ 0, 0, 0 }, { makeClip(1, 4, 0) });
    editorService->setAudioClips({ 1, 0, 0 }, { makeClip(2, 8, 0) });
    editorService->requestPosition(1, 0, 0, 0, 0);
    editorService->requestColumnCopyAllPatterns();
    editorService->requestPosition(1, 1, 0, 0, 0);
    editorService->requestColumnPasteAllPatterns();

    QCOMPARE(editorService->audioClips({ 0, 1, 0 }).at(0).line, size_t { 4 });
    QCOMPARE(editorService->audioClips({ 1, 1, 0 }).at(0).line, size_t { 8 });
}

void AudioClipServiceTest::test_waveform_shouldHaveTheExtremesOfAllChannels()
{
    const QTemporaryDir directory;
    AudioClipService service { makeEditorService() };
    const auto filePath = writeAudioFile(directory).toStdString();
    QSignalSpy changedSpy { &service, &AudioClipService::waveformsChanged };

    QVERIFY(!service.waveform(filePath));
    QVERIFY(changedSpy.wait());

    const auto waveform = service.waveform(filePath);
    QVERIFY(waveform);
    const auto silence = waveform->peak(0.0, 800.0);
    QVERIFY(silence);
    QCOMPARE(silence->max, 0.0f);
    const auto tone = waveform->peak(1200.0, 1800.0);
    QVERIFY(tone);
    QCOMPARE(tone->max, 0.5f);
    QCOMPARE(tone->min, -0.25f);
    QVERIFY(!waveform->peak(3000.0, 4000.0));
}

void AudioClipServiceTest::test_waveform_missingFile_shouldHaveNoPeaks()
{
    const QTemporaryDir directory;
    AudioClipService service { makeEditorService() };
    const auto filePath = directory.filePath("missing.wav").toStdString();
    QSignalSpy changedSpy { &service, &AudioClipService::waveformsChanged };

    QVERIFY(!service.waveform(filePath));
    QVERIFY(changedSpy.wait());

    const auto waveform = service.waveform(filePath);
    QVERIFY(waveform);
    QVERIFY(waveform->peaks.empty());
}

void AudioClipServiceTest::test_audioMeterLevel_shouldFollowTheAudioOnTheLine()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    const auto filePath = writeAudioFile(directory);
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 4, filePath));
    QSignalSpy changedSpy { &service, &AudioClipService::waveformsChanged };
    QCOMPARE(service.audioMeterLevel(0, 0, 0, 4, 1.0), 0.0);
    QVERIFY(changedSpy.wait());

    // The file peaks at 0.5, which is -6 dB of the 60 dB the meter covers
    const auto level = service.audioMeterLevel(0, 0, 0, 4, 1.0);
    QVERIFY(std::abs(level - (1.0 - 6.02 / 60.0)) < 0.001);
    QVERIFY(std::abs(service.audioMeterLevel(0, 0, 0, 4, 0.1) - (level - 20.0 / 60.0)) < 0.001);
    QCOMPARE(service.audioMeterLevel(0, 0, 0, 4, 0.0), 0.0);
    QCOMPARE(service.audioMeterLevel(0, 0, 0, 3, 1.0), 0.0);
    QCOMPARE(service.audioMeterLevel(0, 0, 0, 5, 1.0), 0.0);
    QCOMPARE(service.audioMeterLevel(0, 1, 0, 4, 1.0), 0.0);

    auto clips = editorService->audioClips({ 0, 0, 0 });
    clips.at(0).gainTenths = -200;
    editorService->setAudioClips({ 0, 0, 0 }, clips);
    QVERIFY(std::abs(service.audioMeterLevel(0, 0, 0, 4, 1.0) - (level - 20.0 / 60.0)) < 0.001);
}

void AudioClipServiceTest::test_save_audioFileDeleted_shouldPlayTheAudioInTheProject()
{
    const QTemporaryDir directory;
    const auto project = directory.filePath("song.nahd");
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    const auto audioFile = writeAudioFile(directory);
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 0, audioFile));
    const auto clip = editorService->audioClips({ 0, 0, 0 }).at(0);

    editorService->saveAs(project);
    QCOMPARE(editorService->audioClips({ 0, 0, 0 }).at(0), clip);
    QVERIFY(QFile::remove(audioFile));

    const auto otherEditorService = makeEditorService();
    otherEditorService->load(project);
    const auto loaded = otherEditorService->audioClips({ 0, 0, 0 }).at(0);
    QCOMPARE(loaded.name, clip.name);
    QCOMPARE(loaded.frameCount, clip.frameCount);

    SndFileReader reader;
    AudioFileReader::Info info;
    QVERIFY(reader.open(loaded.filePath, AudioFileReader::Mode::Read, info));
    QCOMPARE(info.frames, 2000);
    QCOMPARE(info.samplerate, 48000);
    std::vector<float> samples(4000);
    QCOMPARE(reader.readFloat(samples), 2000);
    QVERIFY(std::abs(samples.at(1500 * 2) - 0.5f) < 1.0e-4f);
    QVERIFY(std::abs(samples.at(1500 * 2 + 1) + 0.25f) < 1.0e-4f);
}

void AudioClipServiceTest::test_save_sameFileNames_shouldKeepThemApart()
{
    const QTemporaryDir directory;
    const QTemporaryDir otherDirectory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 0, writeAudioFile(directory)));
    QVERIFY(service.addAudioClip({ 0, 1, 0 }, 0, writeAudioFile(otherDirectory)));
    // Both clips of one file, on the other hand, share it
    QVERIFY(service.addAudioClip({ 0, 1, 0 }, 32, writeAudioFile(otherDirectory)));
    QCOMPARE(editorService->audioClipFilesToEmbed().size(), size_t { 2 });

    const auto otherEditorService = makeEditorService();
    otherEditorService->fromXml(editorService->toXml());

    QCOMPARE(otherEditorService->audioClipFilesToEmbed().size(), size_t { 2 });
    const auto first = otherEditorService->audioClips({ 0, 0, 0 }).at(0).filePath;
    const auto second = otherEditorService->audioClips({ 0, 1, 0 }).at(0).filePath;
    QVERIFY(first != second);
    QVERIFY(QFile::exists(QString::fromStdString(first)));
    QVERIFY(QFile::exists(QString::fromStdString(second)));
}

void AudioClipServiceTest::test_save_repeated_shouldKeepTheProjectTheSame()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 0, writeAudioFile(directory)));
    const auto xml = editorService->toXml();
    QCOMPARE(editorService->toXml(), xml);

    // Nor does loading it change the names or the audio
    const auto otherEditorService = makeEditorService();
    otherEditorService->fromXml(xml);
    QCOMPARE(otherEditorService->toXml(), xml);
}

void AudioClipServiceTest::test_missingFile_shouldBeReportedOnce()
{
    const QTemporaryDir directory;
    const auto project = directory.filePath("song.nahd");
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    QSignalSpy errorSpy { &service, &AudioClipService::errorTextRequested };
    const auto audioFile = writeAudioFile(directory);
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 0, audioFile));
    editorService->saveAs(project);
    QCOMPARE(errorSpy.count(), 0);

    QVERIFY(QFile::remove(audioFile));
    editorService->saveAs(project);
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(errorSpy.at(0).at(0).toString().contains(audioFile));
    editorService->saveAs(project);
    QCOMPARE(errorSpy.count(), 1);

    editorService->load(project);
    QCOMPARE(errorSpy.count(), 2);
    QVERIFY(errorSpy.at(1).at(0).toString().contains(audioFile));
}

void AudioClipServiceTest::test_save_missingFile_shouldKeepItsPath()
{
    const QTemporaryDir directory;
    const auto editorService = makeEditorService();
    AudioClipService service { editorService };
    const auto audioFile = writeAudioFile(directory);
    QVERIFY(service.addAudioClip({ 0, 0, 0 }, 0, audioFile));
    QVERIFY(QFile::remove(audioFile));
    editorService->saveAs(directory.filePath("song.nahd"));

    // Relative to the project, so that the file is found if it turns up beside it
    const QTemporaryDir otherDirectory;
    const auto movedProject = otherDirectory.filePath("song.nahd");
    QVERIFY(QFile::copy(directory.filePath("song.nahd"), movedProject));
    const auto otherEditorService = makeEditorService();
    otherEditorService->load(movedProject);
    QCOMPARE(QString::fromStdString(otherEditorService->audioClips({ 0, 0, 0 }).at(0).filePath), otherDirectory.filePath("bass take.wav"));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(audio_clip_service_test, noteahead::AudioClipServiceTest)
