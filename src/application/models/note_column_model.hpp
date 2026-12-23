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

#ifndef NOTE_COLUMN_MODEL_HPP
#define NOTE_COLUMN_MODEL_HPP

#include <optional>
#include <tuple>
#include <unordered_set>

#include "../../domain/tracker/musical_key.hpp"
#include "../service/audio_clip_service.hpp"
#include "../service/automation_service.hpp"

#include <QAbstractListModel>
#include <QColor>
#include <QObject>
#include <QString>

namespace noteahead {

class SettingsService;
class EditorService;
class Line;
class NoteColumnLineContainerHelper;

class NoteColumnModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum class DataRole
    {
        Note = Qt::UserRole + 1,
        Border,
        Color,
        Delay,
        IsFocused,
        IsGhostRow,
        IsVirtualRow,
        Line,
        LineColumn,
        Pan,
        Velocity,
    };
    Q_ENUM(DataRole)

    using ColumnAddress = std::tuple<quint64, quint64, quint64>;
    using ColumnAddressCR = const ColumnAddress &;
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using EditorServiceS = std::shared_ptr<EditorService>;
    using NoteColumnLineContainerHelperS = std::shared_ptr<NoteColumnLineContainerHelper>;
    explicit NoteColumnModel(ColumnAddressCR columnAddress, EditorServiceS editorService, NoteColumnLineContainerHelperS helper, SettingsServiceS settingsService, QObject * parent = nullptr);

    int rowCount(const QModelIndex & parent = QModelIndex()) const override;
    QVariant data(const QModelIndex & index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    struct RowPaintData
    {
        bool isVirtualRow { false };
        bool isGhostRow { false };
        bool isFocused { false };
        bool hasNote { false };
        int lineColumn { 0 };
        QColor bgColor;
        QString lineText;
    };

    RowPaintData rowPaintData(int row) const;

    using LineS = std::shared_ptr<Line>;
    using LineList = std::vector<LineS>;
    using LineListCR = const LineList &;
    void setColumnData(LineListCR lines);
    //! The ghost rows drawn in the offset areas, and the patterns they come from.
    //!
    //! The pattern indices are what lets the offset areas carry their neighbor's automation as well
    //! as its notes; nothing else about a ghost row needs them.
    using PatternIndex = std::optional<quint64>;
    void setGhostData(LineListCR previousLines, LineListCR nextLines, PatternIndex previousPattern = std::nullopt, PatternIndex nextPattern = std::nullopt);
    void setColumnAddress(const ColumnAddress & columnAddress);

    //! The key black keys are written by, as sharps or flats, e.g. "Db3" in Ab major. None writes
    //! sharps. The ghost rows go by it too.
    void setSpellingKey(std::optional<MusicalKey> key);

    //! Automation traces for a range of *rows*, for the renderer to draw over this column.
    //!
    //! Takes rows rather than lines because the two are not the same: rows are shifted by the
    //! position bar and the offset areas hold ghost or empty rows that belong to no line at all.
    //! The returned values are aligned to the row range, with the rows carrying no line left unset.
    //! The offset areas contribute the neighboring patterns' own curves, marked as ghosts.
    AutomationService::AutomationCurveList automationCurves(int startRow, int endRow) const;

    //! An audio clip as it falls on the rows.
    struct AudioClipRows
    {
        uint64_t id { 0 };
        //! Where the clip starts and ends, in rows and parts of them. Ends with its pattern at the latest.
        double startRow { 0.0 };
        double endRow { 0.0 };
        //! The frame of the file at startRow, and how many of them a row lasts
        double startFrame { 0.0 };
        double framesPerRow { 0.0 };
        uint32_t sampleRate { 0 };
        bool isGhost { false };
        //! Nothing while the file is being read
        AudioClipService::WaveformS waveform;
        double gain { 1.0 };
        //! In the file's frames, from startRow and endRow inwards
        double fadeInFrames { 0.0 };
        double fadeOutFrames { 0.0 };
    };

    using AudioClipRowsList = std::vector<AudioClipRows>;
    using AudioClipServiceS = std::shared_ptr<AudioClipService>;
    void setAudioClipService(AudioClipServiceS audioClipService);
    //! The clips reaching the given rows, the neighboring patterns' own as ghosts.
    AudioClipRowsList audioClips(int startRow, int endRow) const;
    void updateAudioClips();
    void clear();

    void setLineFocused(quint64 line, quint64 column);
    void setLineUnfocused(quint64 line);

    void updateIndexHighlights();
    void updateIndexHighlightAtPosition(quint64 line);
    void updateIndexHighlightRange(quint64 startLine, quint64 endLine);
    void updateNoteDataAtPosition(quint64 line);

private:
    QString displayNote(const Line & line) const;
    QString displayVelocity(const Line & line) const;
    QString displayDelay(const Line & line) const;
    QString displayPan(const Line & line) const;
    QString displayLine(const Line & line) const;
    QString noDataString() const;
    QString padVelocityToThreeDigits(const QString & velocity) const;
    QString padDelayToTwoDigits(const QString & delay) const;
    QVariant lineColor(quint64 lineIndex) const;
    QVariant borderWidth(quint64 lineIndex) const;

    void notifyDataChanged(int startLine, int endLine, const QList<int> & roles = QList<int> {});
    QVariant virtualLineData(int role) const;
    QVariant ghostLineData(int role, const Line & line) const;

    void updateRowCount();

    ColumnAddress m_columnAddress;
    EditorServiceS m_editorService;
    NoteColumnLineContainerHelperS m_helper;
    SettingsServiceS m_settingsService;
    AudioClipServiceS m_audioClipService;

    LineList m_lines;
    LineList m_previousLines; //!< Tail of the previous play order neighbor, drawn as a ghost in the top offset area
    LineList m_nextLines; //!< Head of the next play order neighbor, drawn as a ghost in the bottom offset area
    PatternIndex m_previousPattern; //!< Pattern m_previousLines came from, for its automation
    PatternIndex m_nextPattern; //!< Pattern m_nextLines came from, for its automation
    std::unordered_map<quint64, quint64> m_focusedLines;
    std::optional<MusicalKey> m_spellingKey;
};

} // namespace noteahead

#endif // NOTE_COLUMN_MODEL_HPP
