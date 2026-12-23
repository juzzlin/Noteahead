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

#include "recording_files_model.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../service/audio_service.hpp"
#include "../service/device_service.hpp"
#include "../service/editor_service.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>

#include <algorithm>
#include <set>
#include <utility>

namespace noteahead {

static const auto TAG = "RecordingFilesModel";

RecordingFilesModel::RecordingFilesModel(EditorServiceS editorService, DeviceServiceS deviceService, AudioServiceS audioService, QObject * parent)
  : QAbstractListModel { parent }
  , m_editorService { std::move(editorService) }
  , m_deviceService { std::move(deviceService) }
  , m_audioService { std::move(audioService) }
  , m_trash { [](const QString & filePath) { return QFile::moveToTrash(filePath); } }
{
}

void RecordingFilesModel::setTrash(Trash trash)
{
    m_trash = std::move(trash);
}

std::vector<RecordingFilesModel::Recording> RecordingFilesModel::findRecordings() const
{
    const auto projectFile = m_editorService->currentFileName();
    if (projectFile.isEmpty()) {
        return {};
    }

    std::set<QString> usedFiles;
    std::set<QString> namesInProject;
    const auto addUsedFile = [&usedFiles](const QString & filePath) {
        if (const auto canonicalPath = QFileInfo { filePath }.canonicalFilePath(); !canonicalPath.isEmpty()) {
            usedFiles.insert(canonicalPath);
        }
    };
    for (auto && [filePath, clipName] : m_editorService->audioClipFiles()) {
        addUsedFile(filePath);
        if (QFileInfo { filePath }.isFile()) {
            namesInProject.insert(clipName);
        }
    }
    std::ranges::for_each(m_deviceService->sampleFilePaths(), addUsedFile);
    if (m_audioService) {
        addUsedFile(m_audioService->latestRecordingFileName());
    }

    // The names Application::buildAudioFileName() gives, and gave before they had the version
    const QFileInfo projectInfo { projectFile };
    const QRegularExpression recordingName { "^" + QRegularExpression::escape(projectInfo.fileName()) + "_.*_\\d{8}_\\d{6}(_.*)?\\.wav$" };
    std::vector<Recording> recordings;
    for (auto && fileInfo : projectInfo.absoluteDir().entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Time)) {
        if (recordingName.match(fileInfo.fileName()).hasMatch() && !usedFiles.contains(fileInfo.canonicalFilePath())) {
            recordings.push_back({ fileInfo.absoluteFilePath(), fileInfo.fileName(), fileInfo.size(), fileInfo.lastModified(), namesInProject.contains(fileInfo.completeBaseName()), false });
        }
    }
    return recordings;
}

void RecordingFilesModel::refresh()
{
    beginResetModel();
    m_recordings = findRecordings();
    endResetModel();
    emit contentsChanged();
}

void RecordingFilesModel::setSelected(int row, bool selected)
{
    if (row >= 0 && row < count() && m_recordings.at(static_cast<size_t>(row)).isSelected != selected) {
        m_recordings.at(static_cast<size_t>(row)).isSelected = selected;
        emit dataChanged(index(row), index(row), { static_cast<int>(Role::Selected) });
        emit contentsChanged();
    }
}

void RecordingFilesModel::setAllSelected(bool selected)
{
    for (int row = 0; row < count(); row++) {
        setSelected(row, selected);
    }
}

void RecordingFilesModel::moveSelectedToTrash()
{
    // Something may have been taken into use while the list was open
    const auto stillUnused = findRecordings();
    QStringList failed;
    for (auto && recording : m_recordings) {
        if (recording.isSelected && std::ranges::find(stillUnused, recording.filePath, &Recording::filePath) != stillUnused.end()) {
            if (m_trash(recording.filePath)) {
                juzzlin::L(TAG).info() << "Moved to the trash: " << recording.filePath.toStdString();
            } else {
                failed << recording.fileName;
            }
        }
    }
    refresh();
    if (!failed.isEmpty()) {
        emit errorTextRequested(tr("These files could not be moved to the trash:") + "\n\n" + failed.join("\n"));
    }
}

int RecordingFilesModel::count() const
{
    return static_cast<int>(m_recordings.size());
}

int RecordingFilesModel::selectedCount() const
{
    return static_cast<int>(std::ranges::count(m_recordings, true, &Recording::isSelected));
}

QString RecordingFilesModel::selectionText() const
{
    qint64 size = 0;
    for (auto && recording : m_recordings) {
        size += recording.isSelected ? recording.size : 0;
    }
    return tr("Selected: %1 of %2 (%3)").arg(selectedCount()).arg(count()).arg(QLocale {}.formattedDataSize(size));
}

int RecordingFilesModel::rowCount(const QModelIndex & parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant RecordingFilesModel::data(const QModelIndex & index, int role) const
{
    if (!index.isValid() || index.row() >= count()) {
        return {};
    }
    const auto & recording = m_recordings.at(static_cast<size_t>(index.row()));
    switch (static_cast<Role>(role)) {
    case Role::FileName:
        return recording.fileName;
    case Role::Details: {
        const QLocale locale;
        return QStringList { locale.toString(recording.modified, QLocale::ShortFormat), locale.formattedDataSize(recording.size), recording.isInProject ? tr("The audio is saved in the project") : tr("Not used in the project") }.join(" | ");
    }
    case Role::Selected:
        return recording.isSelected;
    }
    return {};
}

QHash<int, QByteArray> RecordingFilesModel::roleNames() const
{
    return {
        { static_cast<int>(Role::FileName), "fileName" },
        { static_cast<int>(Role::Details), "details" },
        { static_cast<int>(Role::Selected), "isSelected" }
    };
}

} // namespace noteahead
