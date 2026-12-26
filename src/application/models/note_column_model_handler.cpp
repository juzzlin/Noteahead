#include "note_column_model_handler.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../position.hpp"
#include "../service/automation_service.hpp"
#include "../service/editor_service.hpp"
#include "../service/key_service.hpp"
#include "../service/selection_service.hpp"
#include "../service/settings_service.hpp"
#include "../service/util_service.hpp"
#include "note_column_line_container_helper.hpp"
#include "note_column_model.hpp"

namespace noteahead {

static const auto TAG = "NoteColumnModelHandler";

NoteColumnModelHandler::NoteColumnModelHandler(EditorServiceS editorService, SelectionServiceS selectionService, AutomationServiceS automationService, SettingsServiceS settingsService, KeyServiceS keyService, AudioClipServiceS audioClipService, QObject * parent)
  : QObject { parent }
  , m_editorService { editorService }
  , m_selectionService { selectionService }
  , m_automationService { automationService }
  , m_helper { std::make_unique<NoteColumnLineContainerHelper>(
      m_automationService, m_editorService, m_selectionService, settingsService, std::make_unique<UtilService>()) }
  , m_settingsService { settingsService }
  , m_keyService { std::move(keyService) }
  , m_audioClipService { std::move(audioClipService) }
{
    connect(m_automationService.get(), &AutomationService::lineDataChanged, this, &NoteColumnModelHandler::updateIndexHighlightAtPosition);

    connect(m_editorService.get(), &EditorService::currentLineCountChanged, this, &NoteColumnModelHandler::updateCurrentLineCount);
    connect(m_editorService.get(), &EditorService::lineDataChanged, this, &NoteColumnModelHandler::updateIndexHighlightAtPosition);
    connect(m_editorService.get(), &EditorService::noteDataAtPositionChanged, this, &NoteColumnModelHandler::updateNoteDataAtPosition);
    connect(m_editorService.get(), &EditorService::positionChanged, this, &NoteColumnModelHandler::updatePosition);
    connect(m_editorService.get(), &EditorService::currentPatternChanged, this, &NoteColumnModelHandler::updateGhostData);
    connect(m_editorService.get(), &EditorService::songPositionChanged, this, &NoteColumnModelHandler::updateGhostData);
    connect(m_editorService.get(), &EditorService::songLengthChanged, this, &NoteColumnModelHandler::updateGhostData);
    connect(m_editorService.get(), &EditorService::skippedChanged, this, &NoteColumnModelHandler::updateGhostData);
    connect(m_settingsService.get(), &SettingsService::patternPeekEnabledChanged, this, &NoteColumnModelHandler::updateGhostData);
    // The key a pattern is written by follows the keys, the setting, and which of its positions is current
    connect(m_editorService.get(), &EditorService::songPositionChanged, this, &NoteColumnModelHandler::updateSpellingKeys);
    if (m_keyService) {
        connect(m_keyService.get(), &KeyService::spellingChanged, this, &NoteColumnModelHandler::updateSpellingKeys);
    }

    if (m_audioClipService) {
        connect(m_audioClipService.get(), &AudioClipService::waveformsChanged, this, &NoteColumnModelHandler::updateAudioClips);
        connect(m_audioClipService.get(), &AudioClipService::shownAudioClipsChanged, this, &NoteColumnModelHandler::updateAudioClips);
        connect(m_audioClipService.get(), &AudioClipService::recordingShown, this, &NoteColumnModelHandler::updateColumnAudioClips);
        connect(m_editorService.get(), &EditorService::audioClipsChanged, this, &NoteColumnModelHandler::updateAudioClips);
        // The tempo is what says how many lines a clip covers
        connect(m_editorService.get(), &EditorService::beatsPerMinuteChanged, this, &NoteColumnModelHandler::updateAudioClips);
        connect(m_editorService.get(), &EditorService::linesPerBeatChanged, this, &NoteColumnModelHandler::updateAudioClips);
    }

    connect(m_selectionService.get(), &SelectionService::selectionCleared, this, &NoteColumnModelHandler::updateIndexHighlightRange);
    connect(m_selectionService.get(), &SelectionService::selectionChanged, this, &NoteColumnModelHandler::updateIndexHighlightRange);
}

void NoteColumnModelHandler::updateCurrentLineCount()
{
    updatePattern(m_editorService->position().pattern);
}

NoteColumnModelHandler::ColumnAddress NoteColumnModelHandler::positionToColumnAddress(const Position & position) const
{
    return {
        position.pattern, position.track, position.column
    };
}

std::optional<quint64> NoteColumnModelHandler::neighborSongPosition(quint64 songPosition, int direction, quint64 songLength) const
{
    // Walk the play order toward the song boundary (no wraparound) until a non-skipped position is found.
    // Returns nothing when there is no such neighbor, so the offset area stays black at the song edges.
    if (direction < 0) {
        for (quint64 position = songPosition; position > 0;) {
            if (!m_editorService->isSkipped(--position)) {
                return position;
            }
        }
        return std::nullopt;
    }
    for (quint64 position = songPosition + 1; position < songLength; position++) {
        if (!m_editorService->isSkipped(position)) {
            return position;
        }
    }
    return std::nullopt;
}

void NoteColumnModelHandler::applyGhostData(NoteColumnModelP model, const ColumnAddress & address) const
{
    const auto [pattern, track, column] = address;
    const auto songPosition = m_editorService->songPosition();
    const auto songLength = m_editorService->songLength();

    // The neighbor's pattern index rides along with its lines: the offset areas draw its automation
    // as well as its notes, and resolving the index is what this already does to fetch the lines.
    struct Ghost
    {
        EditorService::LineList lines;
        NoteColumnModel::PatternIndex pattern;
    };

    const auto ghost = [this, track, column](std::optional<quint64> neighborPosition) {
        if (!m_settingsService->patternPeekEnabled() || !neighborPosition.has_value()) {
            return Ghost {};
        }
        const auto pattern = m_editorService->patternAtSongPosition(*neighborPosition);
        return Ghost { m_editorService->columnData({ pattern, track, column }), pattern };
    };
    const auto previous = ghost(neighborSongPosition(songPosition, -1, songLength));
    const auto next = ghost(neighborSongPosition(songPosition, 1, songLength));
    model->setGhostData(previous.lines, next.lines, previous.pattern, next.pattern);
}

void NoteColumnModelHandler::updateGhostData()
{
    const auto currentPattern = m_editorService->currentPattern();
    for (auto && [address, model] : m_noteColumnModels) {
        if (std::get<0>(address) == currentPattern) {
            applyGhostData(model, address);
        }
    }
}

void NoteColumnModelHandler::updateIndexHighlightAtPosition(const Position & position)
{
    if (const auto columnAddress = positionToColumnAddress(position); m_noteColumnModels.contains(columnAddress)) {
        m_noteColumnModels.at(columnAddress)->updateIndexHighlightAtPosition(position.line);
    }
}

void NoteColumnModelHandler::updateIndexHighlightRange(const Position & startPosition, const Position & endPosition)
{
    for (size_t column = std::min(startPosition.column, endPosition.column); column <= std::max(startPosition.column, endPosition.column); column++) {
        auto currentStartPosition = startPosition;
        currentStartPosition.column = column;
        if (const auto columnAddress = positionToColumnAddress(currentStartPosition); m_noteColumnModels.contains(columnAddress)) {
            m_noteColumnModels.at(columnAddress)->updateIndexHighlightRange(startPosition.line, endPosition.line);
        }
    }
}

void NoteColumnModelHandler::updateNoteDataAtPosition(const Position & position)
{
    if (const auto columnAddress = positionToColumnAddress(position); m_noteColumnModels.contains(columnAddress)) {
        m_noteColumnModels.at(columnAddress)->updateNoteDataAtPosition(position.line);
    }
}

void NoteColumnModelHandler::updatePosition(const Position & newPosition, const Position & oldPosition)
{
    if (const auto columnAddress = positionToColumnAddress(oldPosition); m_noteColumnModels.contains(columnAddress)) {
        m_noteColumnModels.at(columnAddress)->setLineUnfocused(oldPosition.line);
    }

    if (const auto columnAddress = positionToColumnAddress(newPosition); m_noteColumnModels.contains(columnAddress)) {
        m_noteColumnModels.at(columnAddress)->setLineFocused(newPosition.line, newPosition.lineColumn);
    }
}

QAbstractListModel * NoteColumnModelHandler::columnModel(quint64 pattern, quint64 track, quint64 column)
{
    if (const auto columnAddress = ColumnAddress { pattern, track, column }; !m_noteColumnModels.contains(columnAddress)) {
        juzzlin::L(TAG).debug() << "Creating note column model for pattern=" << pattern << ", track=" << track << ", column=" << column;
        const auto model = new NoteColumnModel { columnAddress, m_editorService, m_helper, m_settingsService, this };
        model->setAudioClipService(m_audioClipService);
        connectColumnModel(model);
        model->setColumnData(m_editorService->columnData(columnAddress));

        const auto currentPos = m_editorService->position();
        if (currentPos.pattern == pattern && currentPos.track == track && currentPos.column == column) {
            model->setLineFocused(currentPos.line, currentPos.lineColumn);
        }

        if (m_editorService->currentPattern() == pattern) {
            applyGhostData(model, columnAddress);
        }
        model->setSpellingKey(spellingKey(pattern));

        m_noteColumnModels[columnAddress] = model;
        return model;
    } else {
        return m_noteColumnModels.at(columnAddress);
    }
}

std::optional<MusicalKey> NoteColumnModelHandler::spellingKey(quint64 pattern) const
{
    return m_keyService ? m_keyService->spellingKeyForPattern(pattern, m_editorService->songPosition()) : std::nullopt;
}

void NoteColumnModelHandler::updateSpellingKeys()
{
    for (auto && [address, model] : m_noteColumnModels) {
        model->setSpellingKey(spellingKey(std::get<0>(address)));
    }
}

void NoteColumnModelHandler::updateAudioClips()
{
    for (auto && [address, model] : m_noteColumnModels) {
        model->updateAudioClips();
    }
}

void NoteColumnModelHandler::updateColumnAudioClips(quint64 trackIndex, quint64 columnIndex)
{
    for (auto && [address, model] : m_noteColumnModels) {
        if (std::get<1>(address) == trackIndex && std::get<2>(address) == columnIndex) {
            model->updateAudioClips();
        }
    }
}

void NoteColumnModelHandler::connectColumnModel(NoteColumnModelP noteColumnModel)
{
    connect(m_editorService.get(), &EditorService::linesPerBeatChanged, noteColumnModel, &NoteColumnModel::updateIndexHighlights);
}

void NoteColumnModelHandler::disconnectColumnModel(NoteColumnModelP noteColumnModel)
{
    disconnect(m_editorService.get(), &EditorService::linesPerBeatChanged, noteColumnModel, &NoteColumnModel::updateIndexHighlights);
}

void NoteColumnModelHandler::updateAll()
{
    const auto currentPos = m_editorService->position();
    for (auto && [address, model] : m_noteColumnModels) {
        model->setColumnData(m_editorService->columnData(address));
        if (address == ColumnAddress { currentPos.pattern, currentPos.track, currentPos.column }) {
            model->setLineFocused(currentPos.line, currentPos.lineColumn);
        }
    }
}

void NoteColumnModelHandler::updateColumns(quint64 track)
{
    const auto currentPos = m_editorService->position();
    for (auto && [address, model] : m_noteColumnModels) {
        if (std::get<1>(address) == track) {
            model->setColumnData(m_editorService->columnData(address));
            if (address == ColumnAddress { currentPos.pattern, currentPos.track, currentPos.column }) {
                model->setLineFocused(currentPos.line, currentPos.lineColumn);
            }
        }
    }
}

void NoteColumnModelHandler::updatePattern(quint64 pattern)
{
    const auto currentPos = m_editorService->position();
    for (auto && [address, model] : m_noteColumnModels) {
        if (std::get<0>(address) == pattern) {
            model->setColumnData(m_editorService->columnData(address));
            if (address == ColumnAddress { currentPos.pattern, currentPos.track, currentPos.column }) {
                model->setLineFocused(currentPos.line, currentPos.lineColumn);
            }
        }
    }
}

void NoteColumnModelHandler::deletePatterns(const std::set<size_t> & patternsToDelete)
{
    juzzlin::L(TAG).info() << "Deleting models for patterns: " << patternsToDelete.size();

    std::erase_if(m_noteColumnModels, [&](auto && item) {
        auto && [address, model] = item;
        if (patternsToDelete.contains(std::get<0>(address))) {
            delete model;
            return true;
        }
        return false;
    });
}

void NoteColumnModelHandler::clear()
{
    for (auto && [address, model] : m_noteColumnModels) {
        model->clear();
        delete model;
    }
    m_noteColumnModels.clear();
}

NoteColumnModelHandler::~NoteColumnModelHandler()
{
    clear();
}

} // namespace noteahead
