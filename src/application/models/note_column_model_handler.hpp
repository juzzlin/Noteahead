#ifndef NOTE_COLUMN_MODEL_HANDLER_HPP
#define NOTE_COLUMN_MODEL_HANDLER_HPP

#include <QObject>

#include "../../domain/tracker/musical_key.hpp"

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <tuple>

class QAbstractListModel;

namespace noteahead {

class AudioClipService;
class AutomationService;
class EditorService;
class KeyService;
class NoteColumnLineContainerHelper;
class NoteColumnModel;
class SelectionService;
class SettingsService;

struct Position;

//! Manages all the note column models.
class NoteColumnModelHandler : public QObject
{
    Q_OBJECT

public:
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using EditorServiceS = std::shared_ptr<EditorService>;
    using SelectionServiceS = std::shared_ptr<SelectionService>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;
    using KeyServiceS = std::shared_ptr<KeyService>;
    using AudioClipServiceS = std::shared_ptr<AudioClipService>;
    using NoteColumnLineContainerHelperS = std::shared_ptr<NoteColumnLineContainerHelper>;
    explicit NoteColumnModelHandler(EditorServiceS editorService, SelectionServiceS selectionService, AutomationServiceS automationService, SettingsServiceS settingsService, KeyServiceS keyService = nullptr, AudioClipServiceS audioClipService = nullptr, QObject * parent = nullptr);
    virtual ~NoteColumnModelHandler() override;

    Q_INVOKABLE QAbstractListModel * columnModel(quint64 pattern, quint64 track, quint64 column);
    Q_INVOKABLE void updateAll();
    Q_INVOKABLE void updateColumns(quint64 track);
    Q_INVOKABLE void updatePattern(quint64 pattern);
    void deletePatterns(const std::set<size_t> & patternsToDelete);
    Q_INVOKABLE void clear();

signals:
    void updateAllRequested();

private:
    using NoteColumnModelP = NoteColumnModel *;
    void connectColumnModel(NoteColumnModelP noteColumnModel);
    void disconnectColumnModel(NoteColumnModelP noteColumnModel);

    using ColumnAddress = std::tuple<quint64, quint64, quint64>; // Pattern, Track, Column
    ColumnAddress positionToColumnAddress(const Position & position) const;

    std::optional<quint64> neighborSongPosition(quint64 songPosition, int direction, quint64 songLength) const;
    void applyGhostData(NoteColumnModelP model, const ColumnAddress & address) const;
    void updateGhostData();

    void updateCurrentLineCount();
    void updateIndexHighlightAtPosition(const Position & position);
    void updateIndexHighlightRange(const Position & startPosition, const Position & endPosition);
    void updateNoteDataAtPosition(const Position & position);
    void updatePosition(const Position & newPosition, const Position & oldPosition);

    //! The key the notes of @p pattern are written by: none, meaning sharps, unless the setting is on.
    std::optional<MusicalKey> spellingKey(quint64 pattern) const;
    void updateSpellingKeys();
    void updateAudioClips();
    void updateColumnAudioClips(quint64 trackIndex, quint64 columnIndex);

    EditorServiceS m_editorService;
    SelectionServiceS m_selectionService;
    AutomationServiceS m_automationService;
    NoteColumnLineContainerHelperS m_helper;
    SettingsServiceS m_settingsService;
    KeyServiceS m_keyService;
    AudioClipServiceS m_audioClipService;

    using NoteColumnModelMap = std::map<ColumnAddress, NoteColumnModelP>;
    NoteColumnModelMap m_noteColumnModels;
};

} // namespace noteahead

#endif // NOTE_COLUMN_MODEL_HANDLER_HPP
