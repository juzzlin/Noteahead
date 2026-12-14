// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "keyboard_service_test.hpp"

#include "../../application/service/application_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/keyboard_service.hpp"
#include "../../application/service/note_recording_service.hpp"
#include "../../application/service/player_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../domain/midi/midi_note_data.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/data_service.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace noteahead {

namespace {

// Keeps the settings written by this test process out of the user scope shared by all
// processes. Without it, concurrent runs of this binary (parallel CI workspaces) race on the
// same settings file.
QTemporaryDir & settingsDirectory()
{
    static QTemporaryDir directory;
    return directory;
}

} // namespace

class MockApplicationService : public ApplicationService
{
public:
    bool editMode() const override
    {
        return m_editMode;
    }

    void setEditMode(bool editMode) override
    {
        m_editMode = editMode;
        emit editModeChanged(m_editMode);
    }

    void toggleEditMode() override
    {
        setEditMode(!m_editMode);
    }

    void requestLiveNoteOn(quint8, quint8, quint8) override
    {
        MidiNoteData data;
        emit liveNoteOnRequested(nullptr, data);
    }

    void requestLiveNoteOff(quint8, quint8) override
    {
        MidiNoteData data;
        emit liveNoteOffRequested(nullptr, data);
    }

    void requestLiveNoteOnAtCurrentPosition() override
    {
        emit liveNoteOnAtCurrentPositionRequested(nullptr);
    }

    void requestLiveNoteOffAtCurrentPosition() override
    {
        emit liveNoteOffAtCurrentPositionRequested(nullptr);
    }

private:
    bool m_editMode = false;
};

namespace {

class MockEditorService : public EditorService
{
public:
    Position position() const override
    {
        return m_position;
    }

    void setMockPosition(const Position & position)
    {
        m_position = position;
    }

    void requestScroll(int steps) override
    {
        m_position.line += steps;
    }

    quint64 linesPerBeat() const override
    {
        return 4;
    }

    bool isAtNoteColumn() const override
    {
        return m_isAtNoteColumn;
    }

    void setMockIsAtNoteColumn(bool val)
    {
        m_isAtNoteColumn = val;
    }

    bool isAtVelocityColumn() const override
    {
        return m_isAtVelocityColumn;
    }

    void setMockIsAtVelocityColumn(bool val)
    {
        m_isAtVelocityColumn = val;
    }

    bool isAtDelayColumn() const override
    {
        return m_isAtDelayColumn;
    }

    void setMockIsAtDelayColumn(bool val)
    {
        m_isAtDelayColumn = val;
    }

    bool isAtPanColumn() const override
    {
        return m_isAtPanColumn;
    }

    void setMockIsAtPanColumn(bool val)
    {
        m_isAtPanColumn = val;
    }

    bool requestNoteOnAtCurrentPosition(quint8, quint8, quint8) override
    {
        return true;
    }

    bool requestNoteOffAtCurrentPosition() override
    {
        m_noteOffRequested = true;
        return true;
    }

    bool requestDigitSetAtCurrentPosition(quint8 digit) override
    {
        m_digitSet = digit;
        return true;
    }

    bool requestPosition(quint64, quint64, quint64, qint64, quint64) override
    {
        return true;
    }

    bool requestPanClearAtCurrentPosition() override
    {
        m_panCleared = true;
        return true;
    }

    std::optional<quint8> digitSet() const
    {
        return m_digitSet;
    }

    bool panCleared() const
    {
        return m_panCleared;
    }

    bool noteOffRequested() const
    {
        return m_noteOffRequested;
    }

    void setNoteOffRequested(bool val)
    {
        m_noteOffRequested = val;
    }

private:
    Position m_position;
    bool m_isAtNoteColumn = true;
    bool m_isAtVelocityColumn = false;
    bool m_isAtDelayColumn = false;
    bool m_isAtPanColumn = false;
    std::optional<quint8> m_digitSet;
    bool m_panCleared = false;
    bool m_noteOffRequested = false;
};

class MockPlayerService : public PlayerService
{
public:
    MockPlayerService()
      : PlayerService { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
    {
    }

    bool isPlaying() const override
    {
        return m_isPlaying;
    }

    bool play() override
    {
        m_isPlaying = true;
        emit isPlayingChanged();
        return true;
    }

    void stop() override
    {
        m_isPlaying = false;
        emit isPlayingChanged();
    }

private:
    bool m_isPlaying = false;
};

} // namespace

class MockSelectionService : public SelectionService
{
public:
    void clear() override
    {
        m_cleared = true;
    }

    bool cleared() const
    {
        return m_cleared;
    }

private:
    bool m_cleared = false;
};

class MockSettingsService : public SettingsService
{
public:
    int step() const override
    {
        return 1;
    }

    int velocity() const override
    {
        return 100;
    }
};

void KeyboardServiceTest::initTestCase()
{
    QCoreApplication::setOrganizationName("NoteaheadTest");
    QCoreApplication::setApplicationName("KeyboardServiceTest");

    QVERIFY(settingsDirectory().isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory().path());

    qRegisterMetaType<MidiNoteData>("MidiNoteData");
    qRegisterMetaType<MidiNoteData>("MidiNoteDataCR");
}

void KeyboardServiceTest::cleanupTestCase()
{
    QSettings settings {};
    settings.clear();
}

void KeyboardServiceTest::test_activeOctave_shouldUpdateAndEmitSignal()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    QSignalSpy spy { &keyboardService, &KeyboardService::activeOctaveChanged };

    keyboardService.setActiveOctave(5);
    QCOMPARE(keyboardService.activeOctave(), 5);
    QCOMPARE(spy.count(), 1);
}

void KeyboardServiceTest::test_handleKeyPressed_Up_shouldScrollEditor()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    Position pos {};
    pos.line = 10;
    editorService->setMockPosition(pos);

    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Up, Qt::NoModifier, false));
    QCOMPARE(editorService->position().line, quint64 { 9 });
}

void KeyboardServiceTest::test_handleKeyPressed_Space_shouldTogglePlayback()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    QVERIFY(!playerService->isPlaying());
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Space, Qt::NoModifier, false));
    QVERIFY(playerService->isPlaying());

    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Space, Qt::NoModifier, false));
    QVERIFY(!playerService->isPlaying());
}

void KeyboardServiceTest::test_handleKeyPressed_Escape_shouldToggleEditMode()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    QVERIFY(!applicationService->editMode());
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Escape, Qt::NoModifier, false));
    QVERIFY(applicationService->editMode());

    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Escape, Qt::NoModifier, false));
    QVERIFY(!applicationService->editMode());
}

void KeyboardServiceTest::test_handleKeyPressed_Note_shouldTriggerNoteOn()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(true);

    QSignalSpy spy { applicationService.get(), &ApplicationService::liveNoteOnRequested };

    // Z key is C in the current octave (default 3)
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Z, Qt::NoModifier, false));

    QCOMPARE(spy.count(), 1);
}

void KeyboardServiceTest::test_handleKeyReleased_Note_shouldTriggerNoteOff()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    QSignalSpy spy { applicationService.get(), &ApplicationService::liveNoteOffRequested };

    QVERIFY(!keyboardService.handleKeyReleased(Qt::Key_Z, Qt::NoModifier, false));

    QCOMPARE(spy.count(), 1);
}

void KeyboardServiceTest::test_handleKeyPressed_Digit_shouldSetDelay_whenAtDelayColumn()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(false);
    editorService->setMockIsAtDelayColumn(true);

    // Press '5' key
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_5, Qt::NoModifier, false));

    QVERIFY(editorService->digitSet().has_value());
    QCOMPARE(*editorService->digitSet(), quint8 { 5 });
}

void KeyboardServiceTest::test_handleKeyReleased_DigitThatIsANoteKey_shouldStopTheNoteAtTheCursor_whenAtVelocityColumn()
{
    // '0' is a note key as well as a digit. It played the note under the cursor, so its release has
    // to stop that note rather than the one '0' plays on a note column.
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(false);
    editorService->setMockIsAtVelocityColumn(true);

    QSignalSpy positionOffSpy { applicationService.get(), &ApplicationService::liveNoteOffAtCurrentPositionRequested };
    QSignalSpy keyOffSpy { applicationService.get(), &ApplicationService::liveNoteOffRequested };

    keyboardService.handleKeyPressed(Qt::Key_0, Qt::NoModifier, false);
    keyboardService.handleKeyReleased(Qt::Key_0, Qt::NoModifier, false);

    QCOMPARE(positionOffSpy.count(), 1);
    QCOMPARE(keyOffSpy.count(), 0);
}

void KeyboardServiceTest::test_handleKeyPressed_Delete_shouldClearDelay_whenAtDelayColumn()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(false);
    editorService->setMockIsAtDelayColumn(true);

    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Delete, Qt::NoModifier, false));

    QVERIFY(editorService->digitSet().has_value());
    QCOMPARE(*editorService->digitSet(), quint8 { 0 });
}

void KeyboardServiceTest::test_handleKeyPressed_Digit_shouldSetPan_whenAtPanColumn()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(false);
    editorService->setMockIsAtPanColumn(true);

    // Press '5' key
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_5, Qt::NoModifier, false));

    QVERIFY(editorService->digitSet().has_value());
    QCOMPARE(*editorService->digitSet(), quint8 { 5 });
}

void KeyboardServiceTest::test_handleKeyPressed_Delete_shouldClearPan_whenAtPanColumn()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(false);
    editorService->setMockIsAtPanColumn(true);

    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Delete, Qt::NoModifier, false));

    // Cleared, not zeroed. Zero is hard left: a value like any other, which the note would go on
    // imposing on the column. Only clearing gives back "this note says nothing about pan", which is
    // what the name of this test asked for all along.
    QVERIFY2(editorService->panCleared(), "Delete on the pan column did not clear the pan");
    QVERIFY2(!editorService->digitSet().has_value(), "Delete on the pan column wrote a digit instead of clearing");
}

void KeyboardServiceTest::test_handleKeyPressed_Note_shouldIgnoreRepeatDuringPlayback()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(true);
    playerService->play();

    QSignalSpy spy { applicationService.get(), &ApplicationService::liveNoteOnRequested };

    // Initial press (not a repeat)
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Z, Qt::NoModifier, false));
    QCOMPARE(spy.count(), 1);

    // Repeat press
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Z, Qt::NoModifier, true));
    QCOMPARE(spy.count(), 1); // Should still be 1
}

void KeyboardServiceTest::test_handleKeyPressed_NoteOff_shouldIgnoreRepeatDuringPlayback()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    playerService->play();

    // Initial press (not a repeat)
    editorService->setNoteOffRequested(false);
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_A, Qt::NoModifier, false));
    QVERIFY(editorService->noteOffRequested());

    // Repeat press
    editorService->setNoteOffRequested(false);
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_A, Qt::NoModifier, true));
    QVERIFY(!editorService->noteOffRequested());
}

void KeyboardServiceTest::test_handleKeyPressed_Digit_shouldIgnoreRepeatDuringPlayback()
{
    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto selectionService = std::make_shared<MockSelectionService>();
    const auto settingsService = std::make_shared<MockSettingsService>();

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService };

    applicationService->setEditMode(true);
    editorService->setMockIsAtNoteColumn(false);
    editorService->setMockIsAtDelayColumn(true);
    playerService->play();

    // Initial press (not a repeat)
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_5, Qt::NoModifier, false));
    QVERIFY(editorService->digitSet().has_value());
    QCOMPARE(*editorService->digitSet(), quint8 { 5 });

    // Repeat press
    editorService->setMockIsAtDelayColumn(true); // reset state if needed, though it's already true
    // I need a way to clear digitSet in mock
    // Actually I'll just check if it's NOT changed
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_6, Qt::NoModifier, true));
    QCOMPARE(*editorService->digitSet(), quint8 { 5 }); // Still 5
}

void KeyboardServiceTest::test_handleKeyPressed_ChordWithNoteRecordingService_shouldSpreadColumnsAndScrollOnRelease()
{
    QSettings settings {};
    settings.clear();

    const auto applicationService = std::make_shared<MockApplicationService>();
    const auto selectionService = std::make_shared<SelectionService>();
    const auto settingsService = std::make_shared<SettingsService>();
    settingsService->setStep(2);
    settingsService->setAutoAddColumnsOnStepRecording(true);
    const auto propertyService = std::make_shared<PropertyService>();
    const auto automationService = std::make_shared<AutomationService>(propertyService);
    const auto dataService = std::make_shared<DataService>();
    const auto editorService = std::make_shared<EditorService>(selectionService, settingsService, automationService, dataService);
    const auto playerService = std::make_shared<MockPlayerService>();
    const auto noteRecordingService = std::make_shared<NoteRecordingService>(editorService, settingsService);

    KeyboardService keyboardService { applicationService, editorService, playerService, selectionService, settingsService, noteRecordingService };
    applicationService->setEditMode(true);

    // Hold Z (C) + E-note key C (E), plus an auto-repeat of Z which must be ignored
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Z, Qt::NoModifier, false));
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_Z, Qt::NoModifier, true));
    QVERIFY(keyboardService.handleKeyPressed(Qt::Key_C, Qt::NoModifier, false));

    QCOMPARE(editorService->columnCount(0), quint64 { 2 });
    QCOMPARE(editorService->position().line, quint64 { 0 });
    QVERIFY(editorService->song()->noteDataAtPosition(Position { 0, 0, 0, 0, 0 })->type() == NoteData::Type::NoteOn);
    QVERIFY(editorService->song()->noteDataAtPosition(Position { 0, 0, 1, 0, 0 })->type() == NoteData::Type::NoteOn);

    // Releasing first key does not scroll yet
    keyboardService.handleKeyReleased(Qt::Key_Z, Qt::NoModifier, false);
    QCOMPARE(editorService->position().line, quint64 { 0 });

    // Releasing second key finishes the chord and scrolls by step
    keyboardService.handleKeyReleased(Qt::Key_C, Qt::NoModifier, false);
    QCOMPARE(editorService->position().line, quint64 { 2 });
    QCOMPARE(editorService->position().column, quint64 { 0 });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(keyboard_service_test, noteahead::KeyboardServiceTest)
