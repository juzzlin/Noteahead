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

#ifndef COMMAND_LINE_RENDER_SERVICE_HPP
#define COMMAND_LINE_RENDER_SERVICE_HPP

#include <memory>
#include <optional>

#include <QObject>
#include <QString>

namespace noteahead {

class DeviceService;
class EditorService;
class RenderService;

//! Renders a project from the command line: loads it, renders the master or the stems with the
//! render settings saved in the project, and reports the outcome as text.
//!
//! It drives the same RenderService the Render dialog does, so a render made here is the render
//! the dialog would have made of the saved project.
class CommandLineRenderService : public QObject
{
    Q_OBJECT

public:
    struct Request
    {
        QString projectPath;
        //! The master's file; the dialog's default name next to the project when not given.
        std::optional<QString> outputFile;
        //! Renders one file per track into this directory instead of the master.
        std::optional<QString> stemsDirectory;
    };

    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using EditorServiceS = std::shared_ptr<EditorService>;
    using RenderServiceS = std::shared_ptr<RenderService>;

    CommandLineRenderService(EditorServiceS editorService, DeviceServiceS deviceService, RenderServiceS renderService, QObject * parent = nullptr);

    //! Loads the project and starts the render. Ends in finished(), also when it cannot start.
    void start(const Request & request);

    //! Cancels a render that is running; finished() follows once the render has stopped. Returns
    //! false when no render was running.
    bool cancel();

signals:
    //! A line of progress or information for the user.
    void messageRequested(QString message);

    void finished(bool success, QString message);

private:
    void fail(const QString & message);
    bool hasInternalTrack() const;
    std::optional<QString> outputFormatMismatch(const QString & fileName) const;
    void reportProgress();
    void onRenderingFinished(bool success, const QString & message);

    EditorServiceS m_editorService;
    DeviceServiceS m_deviceService;
    RenderServiceS m_renderService;

    bool m_active = false;
    int m_lastProgressStep = -1;
    QString m_destination;
};

} // namespace noteahead

#endif // COMMAND_LINE_RENDER_SERVICE_HPP
