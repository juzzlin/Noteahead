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

#ifndef RECORDING_FILES_MODEL_HPP
#define RECORDING_FILES_MODEL_HPP

#include <QAbstractListModel>
#include <QDateTime>
#include <QString>

#include <functional>
#include <memory>
#include <vector>

namespace noteahead {

class AudioService;
class DeviceService;
class EditorService;

//! The recordings next to the project file that the project does not need, for moving to the trash.
//!
//! Lists what a recording of this project is named like. Leaves out the files that something in the
//! project plays from where they are.
class RecordingFilesModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY contentsChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY contentsChanged)
    //! How many are selected and how much they take
    Q_PROPERTY(QString selectionText READ selectionText NOTIFY contentsChanged)

public:
    using AudioServiceS = std::shared_ptr<AudioService>;
    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using EditorServiceS = std::shared_ptr<EditorService>;
    //! Moves a file to the trash. False if it could not, in which case the file is still there.
    using Trash = std::function<bool(const QString & filePath)>;

    enum class Role
    {
        FileName = Qt::UserRole + 1,
        Details,
        Selected
    };

    RecordingFilesModel(EditorServiceS editorService, DeviceServiceS deviceService, AudioServiceS audioService, QObject * parent = nullptr);
    void setTrash(Trash trash);

    //! Looks for the files again and selects none of them.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setSelected(int row, bool selected);
    Q_INVOKABLE void setAllSelected(bool selected);
    Q_INVOKABLE void moveSelectedToTrash();

    int count() const;
    int selectedCount() const;
    QString selectionText() const;

    int rowCount(const QModelIndex & parent = QModelIndex()) const override;
    QVariant data(const QModelIndex & index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void contentsChanged();
    void errorTextRequested(QString text);

private:
    struct Recording
    {
        QString filePath;
        QString fileName;
        qint64 size { 0 };
        QDateTime modified;
        //! Whether clips play the same audio from the project file
        bool isInProject { false };
        bool isSelected { false };
    };

    std::vector<Recording> findRecordings() const;

    EditorServiceS m_editorService;
    DeviceServiceS m_deviceService;
    AudioServiceS m_audioService;
    Trash m_trash;
    std::vector<Recording> m_recordings;
};

} // namespace noteahead

#endif // RECORDING_FILES_MODEL_HPP
