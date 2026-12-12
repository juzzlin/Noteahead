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

#include "key_service_test.hpp"

#include "../../application/models/note_column_model.hpp"
#include "../../application/models/note_column_model_handler.hpp"
#include "../../application/position.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/key_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../application/service/song_overview_builder.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../view/controllers/song_overview_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <vector>

namespace noteahead {

namespace {

using Chord = std::vector<uint8_t>;

constexpr uint8_t C4 = 48;
const Chord CMajor { C4, C4 + 4, C4 + 7 };
const Chord FMajor { C4 + 5, C4 + 9, C4 + 12 };
const Chord GMajor { C4 + 7, C4 + 11, C4 + 14 };
const Chord DMajor { C4 + 2, C4 + 6, C4 + 9 };

void writeChords(Song & song, size_t patternIndex, const std::vector<Chord> & chords)
{
    if (!song.hasPattern(patternIndex)) {
        song.createPattern(patternIndex);
    }
    const size_t linesPerChord = song.lineCount(patternIndex) / chords.size();
    for (size_t chordIndex = 0; chordIndex < chords.size(); chordIndex++) {
        for (size_t voice = 0; voice < chords.at(chordIndex).size(); voice++) {
            song.noteDataAtPosition({ .pattern = patternIndex, .track = voice, .column = 0, .line = chordIndex * linesPerChord })->setAsNoteOn(chords.at(chordIndex).at(voice), 100);
        }
    }
}

//! C major for two positions, then G major for two.
void writeModulatingSong(Song & song)
{
    writeChords(song, 0, { CMajor, FMajor, GMajor, CMajor });
    writeChords(song, 1, { GMajor, CMajor, DMajor, GMajor });
    for (size_t position = 0; position < 4; position++) {
        song.setPatternAtSongPosition(position, position < 2 ? 0 : 1);
    }
    song.setLength(4);
}

//! Keeps the setting to itself rather than in the user's settings.
class MockSettingsService : public SettingsService
{
public:
    bool spellNotesByKey() const override
    {
        return m_spellNotesByKey;
    }

    void setSpellNotesByKey(bool enabled) override
    {
        if (m_spellNotesByKey != enabled) {
            m_spellNotesByKey = enabled;
            emit spellNotesByKeyChanged();
        }
    }

private:
    bool m_spellNotesByKey = false;
};

const Chord AbMajor { C4 + 8, C4 + 12, C4 + 15 };
const Chord DbMajor { C4 + 1, C4 + 5, C4 + 8 };
const Chord EbMajor { C4 + 3, C4 + 7, C4 + 10 };

const MusicalKey CMajorKey { 0, MusicalKey::Mode::Major };
const MusicalKey GMajorKey { 7, MusicalKey::Mode::Major };

} // namespace

void KeyServiceTest::test_update_shouldDetectTheSongsKeys()
{
    const auto editorService = std::make_shared<EditorService>();
    writeModulatingSong(*editorService->song());
    KeyService keyService { editorService, nullptr };
    QSignalSpy keysChanged { &keyService, &KeyService::keysChanged };

    keyService.update();

    QCOMPARE(keysChanged.count(), 1);
    QCOMPARE(keyService.keyChanges().size(), size_t { 2 });

    // Nothing new, nothing announced
    keyService.update();
    QCOMPARE(keysChanged.count(), 1);
}

void KeyServiceTest::test_keyAtPosition_shouldFollowTheLastChange()
{
    const auto editorService = std::make_shared<EditorService>();
    writeModulatingSong(*editorService->song());
    KeyService keyService { editorService, nullptr };
    keyService.update();

    QVERIFY(keyService.keyAtPosition(0) == CMajorKey);
    QVERIFY(keyService.keyAtPosition(1) == CMajorKey);
    QVERIFY(keyService.keyAtPosition(2) == GMajorKey);
    QVERIFY(keyService.keyAtPosition(3) == GMajorKey);
}

void KeyServiceTest::test_keyAtTick_shouldFollowThePosition()
{
    const auto editorService = std::make_shared<EditorService>();
    const auto song = editorService->song();
    writeModulatingSong(*song);
    KeyService keyService { editorService, nullptr };
    keyService.update();

    const size_t ticksPerPosition = song->lineCount(0) * song->ticksPerLine();
    QVERIFY(keyService.keyAtTick(0) == CMajorKey);
    QVERIFY(keyService.keyAtTick(2 * ticksPerPosition + 1) == GMajorKey);
}

void KeyServiceTest::test_noteEdit_shouldUpdateKeys()
{
    // Edits through the editor are picked up without anyone asking
    const auto editorService = std::make_shared<EditorService>();
    KeyService keyService { editorService, nullptr };
    QSignalSpy keysChanged { &keyService, &KeyService::keysChanged };

    writeModulatingSong(*editorService->song());
    emit editorService->songChanged();

    QVERIFY(keysChanged.wait(1000));
    QCOMPARE(keyService.keyChanges().size(), size_t { 2 });
}

void KeyServiceTest::test_overview_keyChanges_shouldMarkRows()
{
    Song song;
    writeModulatingSong(song);
    auto overview = SongOverview::build(song);

    overview.setKeyChanges({ { .position = 0, .key = CMajorKey, .confidence = 1.0 }, { .position = 2, .key = std::nullopt, .confidence = 0.0 } });

    QCOMPARE(overview.rows.at(0).keyChange, std::optional<std::string> { "C" });
    QVERIFY(!overview.rows.at(1).keyChange.has_value());
    QCOMPARE(overview.rows.at(2).keyChange, std::optional<std::string> { "" });
    QVERIFY(!overview.rows.at(3).keyChange.has_value());
}

void KeyServiceTest::test_keyForPattern_shouldPreferTheCurrentPosition()
{
    // Pattern 0 plays in C at position 0, and in G at position 3 among G's
    const auto editorService = std::make_shared<EditorService>();
    const auto song = editorService->song();
    writeChords(*song, 0, { CMajor, FMajor, GMajor, CMajor });
    writeChords(*song, 1, { GMajor, CMajor, DMajor, GMajor });
    const std::vector<size_t> playOrder { 0, 0, 1, 1, 1 };
    for (size_t position = 0; position < playOrder.size(); position++) {
        song->setPatternAtSongPosition(position, playOrder.at(position));
    }
    song->setLength(playOrder.size());
    KeyService keyService { editorService, nullptr };
    keyService.update();

    QVERIFY(keyService.keyForPattern(1, 3) == GMajorKey);
    // Not played at position 1: its first position decides
    QVERIFY(keyService.keyForPattern(1, 1) == GMajorKey);
    QVERIFY(keyService.keyForPattern(0, 4) == CMajorKey);
}

void KeyServiceTest::test_keyForPattern_notPlayed_shouldBeNone()
{
    const auto editorService = std::make_shared<EditorService>();
    writeModulatingSong(*editorService->song());
    writeChords(*editorService->song(), 2, { CMajor });
    KeyService keyService { editorService, nullptr };
    keyService.update();

    QVERIFY(!keyService.keyForPattern(2, 0).has_value());
}

void KeyServiceTest::test_spellingKey_settingOff_shouldBeNone()
{
    const auto editorService = std::make_shared<EditorService>();
    writeModulatingSong(*editorService->song());
    const auto settingsService = std::make_shared<MockSettingsService>();
    KeyService keyService { editorService, nullptr, settingsService };
    keyService.update();

    QVERIFY(!keyService.spellingKeyAtPosition(0).has_value());
    QVERIFY(!keyService.spellingKeyForPattern(0, 0).has_value());

    settingsService->setSpellNotesByKey(true);

    QVERIFY(keyService.spellingKeyAtPosition(0) == CMajorKey);
    QVERIFY(keyService.spellingKeyForPattern(1, 0) == GMajorKey);
}

void KeyServiceTest::test_spellingKey_settingToggled_shouldAnnounce()
{
    const auto editorService = std::make_shared<EditorService>();
    const auto settingsService = std::make_shared<MockSettingsService>();
    KeyService keyService { editorService, nullptr, settingsService };
    QSignalSpy spellingChanged { &keyService, &KeyService::spellingChanged };

    settingsService->setSpellNotesByKey(true);

    QCOMPARE(spellingChanged.count(), 1);
}

void KeyServiceTest::test_noteColumnModelHandler_settingOn_shouldWriteFlats()
{
    // A Db in Ab major is written as one, once the setting is on
    const auto editorService = std::make_shared<EditorService>();
    const auto song = editorService->song();
    writeChords(*song, 0, { AbMajor, DbMajor, EbMajor, AbMajor });
    song->setLength(1);
    const auto settingsService = std::make_shared<MockSettingsService>();
    const auto keyService = std::make_shared<KeyService>(editorService, nullptr, settingsService);
    keyService->update();
    NoteColumnModelHandler handler { editorService, std::make_shared<SelectionService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), settingsService, keyService };
    // Track 0 plays Ab, Db, Eb, Ab: the Db is on the line of the second chord
    const auto model = handler.columnModel(0, 0, 0);
    const auto dbLine = static_cast<int>(song->lineCount(0) / 4 + editorService->positionBarLine());
    const auto lineText = [&] { return model->data(model->index(dbLine, 0), static_cast<int>(NoteColumnModel::DataRole::Line)).toString(); };
    QVERIFY(lineText().startsWith("C#4"));

    settingsService->setSpellNotesByKey(true);

    QVERIFY(lineText().startsWith("Db4"));
}

void KeyServiceTest::test_songOverviewController_stripTarget_shouldDescribeThePosition()
{
    const auto editorService = std::make_shared<EditorService>();
    const auto song = editorService->song();
    writeModulatingSong(*song);
    song->setPatternName(1, "Verse");
    const auto keyService = std::make_shared<KeyService>(editorService, nullptr);
    keyService->update();
    SongOverviewController controller { editorService, nullptr, nullptr, nullptr, keyService };
    controller.setActive(true);

    const auto changeTarget = controller.targetAt(2, -1, 0.0, 0.0, 0.0);
    QVERIFY(changeTarget["isStrip"].toBool());
    const auto changeText = changeTarget["stripToolTip"].toString();
    QVERIFY(changeText.contains("Position 2"));
    QVERIFY(changeText.contains("Pattern 1: Verse"));
    QVERIFY(changeText.contains(QString { "Lines: %1" }.arg(song->lineCount(1))));
    QVERIFY(changeText.contains("Key: G, from this position"));

    const auto laterText = controller.targetAt(3, -1, 0.0, 0.0, 0.0)["stripToolTip"].toString();
    QVERIFY(laterText.contains("Key: G"));
    QVERIFY(!laterText.contains("from this position"));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(key_service_test, noteahead::KeyServiceTest)
