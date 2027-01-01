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

#include "command_line_render_service.hpp"

#include "../../common/audio_backend.hpp"
#include "../../domain/tracker/song.hpp"
#include "analysis_report_formatter.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"
#include "render_service.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <cmath>
#include <exception>

namespace noteahead {

//! Progress is reported in steps of this many percent, not on every update of the render.
static constexpr int ProgressStepPercent = 10;

CommandLineRenderService::CommandLineRenderService(EditorServiceS editorService, DeviceServiceS deviceService, RenderServiceS renderService, QObject * parent)
  : QObject { parent }
  , m_editorService { std::move(editorService) }
  , m_deviceService { std::move(deviceService) }
  , m_renderService { std::move(renderService) }
{
    connect(m_renderService.get(), &RenderService::progressChanged, this, &CommandLineRenderService::reportProgress);
    connect(m_renderService.get(), &RenderService::renderingFinished, this, &CommandLineRenderService::onRenderingFinished);
    connect(m_renderService.get(), &RenderService::renderingCanceled, this, [this] {
        if (m_active) {
            fail("Render canceled");
        }
    });
}

void CommandLineRenderService::start(const Request & request)
{
    if (m_renderService->isRendering()) {
        fail("A render is already running");
        return;
    }
    m_active = true;
    m_lastProgressStep = -1;

    const QFileInfo projectInfo { request.projectPath };
    if (!projectInfo.isFile()) {
        fail("Project not found: " + request.projectPath);
        return;
    }
    // A project that cannot be read is reported, not thrown: the editor tells the user and starts a
    // new project in its place, which would otherwise be rendered as if it were the one asked for.
    std::optional<QString> loadError;
    const auto errorConnection = connect(m_editorService.get(), &EditorService::errorTextRequested, this, [&loadError](const QString & text) {
        loadError = text;
    });
    try {
        m_editorService->load(projectInfo.absoluteFilePath());
    } catch (const std::exception & e) {
        loadError = QString::fromStdString(e.what());
    }
    disconnect(errorConnection);
    if (loadError) {
        fail("Cannot load the project: " + *loadError);
        return;
    }
    emit messageRequested("Loaded " + projectInfo.absoluteFilePath());

    // Only the internal devices make sound in a render; a song that plays nothing but external MIDI
    // would come out as a file of silence, which is better refused than written.
    if (!hasInternalTrack()) {
        fail("Nothing to render: no track plays an internal device");
        return;
    }

    if (request.stemsDirectory) {
        const auto directory = QFileInfo { *request.stemsDirectory }.absoluteFilePath();
        if (!QDir {}.mkpath(directory)) {
            fail("Cannot create the directory: " + directory);
            return;
        }
        m_destination = directory;
        emit messageRequested("Rendering the stems to " + directory);
        m_renderService->renderIndividualTracks(directory);
    } else {
        const auto fileName = request.outputFile ? QFileInfo { *request.outputFile }.absoluteFilePath() : QDir { m_renderService->defaultRenderDirectory() }.filePath(m_renderService->defaultRenderFileName());
        if (const auto mismatch = outputFormatMismatch(fileName); mismatch) {
            fail(*mismatch);
            return;
        }
        if (!QFileInfo { fileName }.absoluteDir().exists()) {
            fail("The directory does not exist: " + QFileInfo { fileName }.absolutePath());
            return;
        }
        m_destination = fileName;
        emit messageRequested("Rendering the master to " + fileName);
        m_renderService->renderMaster(fileName);
    }

    if (!m_renderService->isRendering()) {
        fail("Nothing to render");
    }
}

bool CommandLineRenderService::cancel()
{
    if (!m_active || !m_renderService->isRendering()) {
        return false;
    }
    m_renderService->cancelRender();
    return true;
}

void CommandLineRenderService::fail(const QString & message)
{
    m_active = false;
    emit finished(false, message);
}

bool CommandLineRenderService::hasInternalTrack() const
{
    for (auto && trackIndex : m_editorService->trackIndices()) {
        if (m_deviceService->isInternalDevice(m_editorService->instrumentPortName(trackIndex)) || m_deviceService->isInternalDevice(m_editorService->audioPortName(trackIndex))) {
            return true;
        }
    }
    return false;
}

std::optional<QString> CommandLineRenderService::outputFormatMismatch(const QString & fileName) const
{
    // The render settings pick the format, not the name: a FLAC written to song.wav is a file that
    // no player opens for what it says it is.
    const auto format = static_cast<AudioFormat>(m_editorService->song()->metadata().renderSettings().format());
    const auto expectedSuffix = format == AudioFormat::Flac ? QString { "flac" } : QString { "wav" };
    if (QFileInfo { fileName }.suffix().compare(expectedSuffix, Qt::CaseInsensitive)) {
        return QString { "The project renders %1: give the output file the suffix .%2" }.arg(expectedSuffix.toUpper(), expectedSuffix);
    }
    return {};
}

void CommandLineRenderService::reportProgress()
{
    if (!m_active) {
        return;
    }
    const auto step = static_cast<int>(std::floor(m_renderService->progress() * 100.0 / ProgressStepPercent));
    // Each stem starts again from zero
    if (step < m_lastProgressStep) {
        m_lastProgressStep = -1;
    }
    if (step > m_lastProgressStep) {
        m_lastProgressStep = step;
        emit messageRequested(QString { "Rendering: %1 %" }.arg(step * ProgressStepPercent));
    }
}

void CommandLineRenderService::onRenderingFinished(bool success, const QString & message)
{
    if (!m_active) {
        return;
    }
    m_active = false;
    if (!success) {
        emit finished(false, "Render failed: " + message);
        return;
    }
    // The dialog shows the loudness analysis as rich text; the same analysis is saved as plain text
    // next to the render, and that is the version a terminal can show. Each stem has its own.
    QString report;
    if (QFile reportFile { AnalysisReportFormatter::analysisFilePath(m_destination) }; reportFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        report = QString::fromUtf8(reportFile.readAll()).trimmed() + "\n\n";
    }
    emit finished(true, report + "Rendered to " + m_destination);
}

} // namespace noteahead
