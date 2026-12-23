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

#ifndef DATA_SERVICE_HPP
#define DATA_SERVICE_HPP

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QTemporaryDir>
#include <map>
#include <memory>

namespace noteahead {

class ProjectReader;
class ProjectWriter;

class DataService
{
public:
    DataService();
    ~DataService();

    DataService(const DataService &) = delete;
    DataService & operator=(const DataService &) = delete;

    void extractDataFromXml(const QString & xml);
    void extractData(ProjectReader & reader);
    QString resolvePath(const QString & nahdPath) const;
    void serializeDataToXml(ProjectWriter & writer, const std::map<QString, QString> & embedFiles);
    void clear();

private:
    //! The file at @p filePath as FLAC, encoded only once for as long as the file stays the same
    QByteArray encoded(const QString & filePath);

    struct EncodedFile
    {
        QDateTime lastModified;
        qint64 size { 0 };
        QString encodedPath;
    };

    std::unique_ptr<QTemporaryDir> m_encodedDir;
    std::map<QString, EncodedFile> m_encodedFiles;

    std::unique_ptr<QTemporaryDir> m_tempDir;
    std::map<QString, QString> m_extractedFiles;
};

} // namespace noteahead

#endif // DATA_SERVICE_HPP
