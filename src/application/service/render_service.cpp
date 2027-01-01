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

#include "render_service.hpp"

#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/effects/master_calibration.hpp"
#include "../../domain/effects/song_context_consumer.hpp"
#include "../../domain/tracker/song.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"
#include "mixer_service.hpp"
#include "render_worker.hpp"
#include "song_context_analyzer.hpp"

#include <QDateTime>

#include <QDir>
#include <QFileInfo>
#include <algorithm>

namespace noteahead {

static const auto TAG = "RenderService";

RenderService::RenderService(AudioEngineS audioEngine,
                             DeviceServiceS deviceService,
                             MixerServiceS mixerService,
                             EditorServiceS editorService,
                             AutomationServiceS automationService,
                             SideChainServiceS sideChainService,
                             QObject * parent)
  : QObject { parent }
  , m_audioEngine { std::move(audioEngine) }
  , m_deviceService { std::move(deviceService) }
  , m_mixerService { std::move(mixerService) }
  , m_editorService { std::move(editorService) }
  , m_automationService { std::move(automationService) }
  , m_sideChainService { std::move(sideChainService) }
{
    m_worker = std::make_unique<RenderWorker>(m_audioEngine, m_deviceService, m_mixerService);
    m_worker->moveToThread(&m_workerThread);

    connect(m_worker.get(), &RenderWorker::progressChanged, this, &RenderService::onWorkerProgressChanged);
    connect(m_worker.get(), &RenderWorker::finished, this, &RenderService::onWorkerFinished);
    connect(m_worker.get(), &RenderWorker::canceled, this, &RenderService::onWorkerCanceled);
    connect(m_worker.get(), &RenderWorker::calibrationFinished, this, &RenderService::onWorkerCalibrationFinished);
    connect(m_worker.get(), &RenderWorker::mixOverviewScanFinished, this, &RenderService::onWorkerMixOverviewScanFinished);

    m_elapsedUpdateTimer.setInterval(250);
    connect(&m_elapsedUpdateTimer, &QTimer::timeout, this, &RenderService::updateElapsedSeconds);

    m_workerThread.start();
}

RenderService::~RenderService()
{
    m_elapsedUpdateTimer.stop();
    m_worker->cancel();
    m_workerThread.quit();
    m_workerThread.wait();
}

void RenderService::renderMaster(const QString & fileName)
{
    if (m_isRendering)
        return;

    juzzlin::L(TAG).info() << "Rendering master to " << fileName.toStdString();

    m_mixerService->pushState();

    m_queue.clear();
    m_queue.push_back({ fileName, {} });

    beginRender();
}

void RenderService::renderIndividualTracks(const QString & directory)
{
    if (m_isRendering)
        return;

    juzzlin::L(TAG).info() << "Rendering individual tracks to " << directory.toStdString();

    m_mixerService->pushState();

    m_queue.clear();
    for (auto trackIndex : m_editorService->trackIndices()) {
        const auto portName = m_editorService->instrumentPortName(trackIndex);
        if (!m_deviceService->isInternalDevice(portName) && !m_deviceService->isInternalDevice(m_editorService->audioPortName(trackIndex))) {
            juzzlin::L(TAG).info() << "Skipping track " << trackIndex << " (" << portName.toStdString() << ") because it is not an internal instrument";
            continue;
        }

        const auto trackName = m_editorService->trackName(trackIndex);
        const auto fileName = QDir(directory).filePath(renderFileName(trackName));
        m_queue.push_back({ fileName, { trackIndex } });
    }

    if (m_queue.empty()) {
        juzzlin::L(TAG).info() << "Nothing to render";
        m_mixerService->popState();
        return;
    }

    beginRender();
}

void RenderService::cancelRender()
{
    if (!m_isRendering || m_isCanceling) {
        return;
    }

    juzzlin::L(TAG).info() << "Canceling render";
    m_isCanceling = true;
    emit isCancelingChanged();
    m_worker->cancel();
}

void RenderService::beginRender()
{
    m_currentJobIndex = 0;
    m_aggregatedReport.clear();

    m_worker->resetCancel();
    if (m_isCanceling) {
        m_isCanceling = false;
        emit isCancelingChanged();
    }

    // Before isRenderingChanged, which is what makes the progress bar visible: left at the value the
    // previous export finished on, it would flash full until the first progress callback arrives.
    m_progress = 0.0;
    emit progressChanged();

    if (m_elapsedSeconds != 0) {
        m_elapsedSeconds = 0;
        emit elapsedSecondsChanged();
    }
    m_elapsedTimer.start();
    m_elapsedUpdateTimer.start();

    m_isRendering = true;
    emit isRenderingChanged();

    startNextRender();
}

bool RenderService::isRendering() const
{
    return m_isRendering;
}

bool RenderService::isCanceling() const
{
    return m_isCanceling;
}

double RenderService::progress() const
{
    return m_progress;
}

int RenderService::elapsedSeconds() const
{
    return m_elapsedSeconds;
}

void RenderService::updateElapsedSeconds()
{
    if (!m_isRendering || !m_elapsedTimer.isValid()) {
        return;
    }

    const int seconds { static_cast<int>(m_elapsedTimer.elapsed() / 1000) };
    if (seconds != m_elapsedSeconds) {
        m_elapsedSeconds = seconds;
        emit elapsedSecondsChanged();
    }
}

QString RenderService::renderFileName(const QString & baseName) const
{
    const auto date = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    const auto renderSettings = m_editorService->song() ? m_editorService->song()->metadata().renderSettings() : RenderSettings {};
    const auto sampleRateSuffix = QString::number(renderSettings.sampleRate() / 1000) + "k";
    const auto bitDepthSuffix = [&renderSettings]() {
        switch (static_cast<BitDepth>(renderSettings.bitDepth())) {
        case BitDepth::PCM_24:
            return "24bit";
        case BitDepth::PCM_32:
            return "32bit";
        case BitDepth::Float_32:
            return "32bitFloat";
        case BitDepth::PCM_16:
        default:
            return "16bit";
        }
    }();
    // The oversampling belongs in the name as much as the rate and the word length do: it is a
    // setting that audibly changes the master, so two renders of the same song that differ only in
    // it must not differ only in their timestamp either.
    const auto oversampleSuffix = QString::number(std::max(1, renderSettings.oversampleFactor())) + "x";
    const auto ext = static_cast<AudioFormat>(renderSettings.format()) == AudioFormat::Flac ? ".flac" : ".wav";
    // Last, after the date: the build that rendered the file, so that it can be reproduced with the
    // same code. The project only knows the build that last saved it.
    return QString { "%1_%2_%3_%4_%5_%6%7" }.arg(baseName, sampleRateSuffix, bitDepthSuffix, oversampleSuffix, date, Constants::applicationVersionWithCommit(), ext);
}

QString RenderService::defaultRenderFileName() const
{
    const auto projectFileName = m_editorService->currentFileName();
    if (projectFileName.isEmpty()) {
        return {};
    }
    return renderFileName(projectFileName);
}

QString RenderService::defaultRenderDirectory() const
{
    const auto projectFileName = m_editorService->currentFileName();
    if (projectFileName.isEmpty()) {
        return {};
    }
    return QFileInfo(projectFileName).absolutePath();
}

void RenderService::finalizeCanceledRender()
{
    m_elapsedUpdateTimer.stop();
    m_mixerService->popState();
    m_deviceService->setDeviceMutesBypassed(false);
    m_queue.clear();
    m_aggregatedReport.clear();
    const bool wasCanceling { m_isCanceling };
    m_isCanceling = false;
    m_isRendering = false;
    if (wasCanceling) {
        emit isCancelingChanged();
    }
    emit isRenderingChanged();
    emit renderingCanceled();
}

void RenderService::onWorkerCanceled()
{
    juzzlin::L(TAG).info() << "Render canceled";
    finalizeCanceledRender();
}

void RenderService::onWorkerFinished(bool success, QString message)
{
    if (m_isCanceling) {
        juzzlin::L(TAG).info() << "Render job finished while canceling; aborting remaining jobs";
        finalizeCanceledRender();
        return;
    }

    auto finalize = [this](bool success, QString message) {
        m_elapsedUpdateTimer.stop();
        m_mixerService->popState();
        m_deviceService->setDeviceMutesBypassed(false);

        m_isRendering = false;
        m_queue.clear();
        emit isRenderingChanged();
        emit renderingFinished(success, message);
    };

    if (!success) {
        juzzlin::L(TAG).error() << "Worker reported failure: " << message.toStdString();
        finalize(false, message);
        return;
    }

    if (!message.isEmpty()) {
        if (m_queue.size() > 1) {
            const auto baseName = QFileInfo { m_queue[m_currentJobIndex].fileName }.fileName();
            if (!m_aggregatedReport.isEmpty()) {
                m_aggregatedReport += "<br/><br/>";
            }
            m_aggregatedReport += "<b>" + baseName + "</b>:<br/>" + message;
        } else {
            m_aggregatedReport = message;
        }
    }

    m_currentJobIndex++;
    if (m_currentJobIndex < m_queue.size()) {
        startNextRender();
    } else {
        juzzlin::L(TAG).info() << "All render jobs completed successfully";
        finalize(true, m_aggregatedReport);
    }
}

void RenderService::onWorkerCalibrationFinished(bool success, QString message, bool applied)
{
    const bool wasCanceling { m_isCanceling };
    m_isCalibrating = false;
    m_isCanceling = false;
    m_isRendering = false;
    m_progress = 0.0;
    emit progressChanged();
    if (wasCanceling) {
        emit isCancelingChanged();
    }
    emit isRenderingChanged();
    if (success && applied && m_editorService) {
        m_editorService->setIsModified(true);
    }
    emit calibrationFinished(success, message);
}

void RenderService::calibrateMasterEffects()
{
    if (m_isRendering) {
        return;
    }

    const auto song { m_editorService->song() };
    if (!song) {
        emit calibrationFinished(false, tr("No song loaded."));
        return;
    }

    bool hasEnabledConsumer { false };
    for (const auto & effect : m_deviceService->insertEffectRack().effects()) {
        if (effect && effect->enabled() && std::dynamic_pointer_cast<MasterCalibrationConsumer>(effect)) {
            hasEnabledConsumer = true;
            break;
        }
    }
    if (!hasEnabledConsumer) {
        emit calibrationFinished(false, tr("Enable Magic Master on Master Effects to calibrate."));
        return;
    }

    syncMasterSongContext();

    RenderWorker::Timing timing;
    timing.beatsPerMinute = m_editorService->beatsPerMinute();
    timing.linesPerBeat = m_editorService->linesPerBeat();
    timing.ticksPerLine = m_editorService->ticksPerLine();

    const auto events { song->renderToEvents(m_automationService, m_sideChainService, 0) };
    const auto maxTick { song->totalTicks() };
    const auto & renderSettings { song->metadata().renderSettings() };
    const auto sampleRate { renderSettings.sampleRate() };
    // Broadband LUFS, spectrum, and multiband RMS are gain-invariant across oversampling factors,
    // so standalone calibration runs at 1x rather than the export oversampling factor.
    constexpr quint8 oversampleFactor { 1 };

    m_worker->resetCancel();
    m_isCalibrating = true;
    m_progress = 0.0;
    emit progressChanged();
    m_isRendering = true;
    emit isRenderingChanged();

    const auto renderWorker { m_worker.get() };
    const bool invoked { QMetaObject::invokeMethod(renderWorker, [renderWorker, events, timing, maxTick, sampleRate, oversampleFactor]() { renderWorker->calibrateMasterOnly(events, timing, maxTick, sampleRate, oversampleFactor); }, Qt::QueuedConnection) };
    if (!invoked) {
        onWorkerCalibrationFinished(false, tr("Internal error: Failed to start calibration worker."), false);
    }
}

void RenderService::onWorkerMixOverviewScanFinished(bool success, QString message, noteahead::MixAudioScanResult result)
{
    const bool wasCanceling { m_isCanceling };
    m_isScanningMix = false;
    m_isCanceling = false;
    m_isRendering = false;
    m_progress = 0.0;
    emit progressChanged();
    if (wasCanceling) {
        emit isCancelingChanged();
    }
    emit isRenderingChanged();
    emit mixOverviewScanFinished(success, message, std::move(result));
}

void RenderService::scanMixOverview()
{
    if (m_isRendering) {
        return;
    }

    const auto song { m_editorService ? m_editorService->song() : nullptr };
    if (!song) {
        emit mixOverviewScanFinished(false, tr("No song loaded."), {});
        return;
    }

    syncMasterSongContext();

    RenderWorker::Timing timing;
    timing.beatsPerMinute = m_editorService->beatsPerMinute();
    timing.linesPerBeat = m_editorService->linesPerBeat();
    timing.ticksPerLine = m_editorService->ticksPerLine();

    const auto events { song->renderToEvents(m_automationService, m_sideChainService, 0) };
    const auto maxTick { song->totalTicks() };
    const auto & renderSettings { song->metadata().renderSettings() };
    const auto sampleRate { static_cast<quint32>(renderSettings.sampleRate()) };

    m_worker->resetCancel();
    m_isScanningMix = true;
    m_progress = 0.0;
    emit progressChanged();
    m_isRendering = true;
    emit isRenderingChanged();

    const auto renderWorker { m_worker.get() };
    const bool invoked { QMetaObject::invokeMethod(renderWorker, [renderWorker, events, timing, maxTick, sampleRate]() { renderWorker->scanMixOverview(events, timing, maxTick, sampleRate); }, Qt::QueuedConnection) };
    if (!invoked) {
        onWorkerMixOverviewScanFinished(false, tr("Internal error: Failed to start audio scan worker."), {});
    }
}

void RenderService::syncMasterSongContext() const
{
    const auto song { m_editorService->song() };
    if (!song) {
        return;
    }
    const auto ctx { SongContextAnalyzer::analyze(*song, *m_deviceService, m_sideChainService.get()) };
    for (const auto & loc : m_deviceService->effectLocations()) {
        if (const auto consumer { std::dynamic_pointer_cast<SongContextConsumer>(loc.effect) }; consumer) {
            consumer->setSongContext(ctx);
        }
    }
}

void RenderService::onWorkerProgressChanged(double progress)
{
    if (!m_isRendering || m_isCanceling) {
        return;
    }

    if (m_isCalibrating || m_isScanningMix) {
        m_progress = progress;
        emit progressChanged();
        return;
    }

    // The worker's signal is queued, so one can still land after the queue has been cleared on
    // finish. Dividing by the job count then would leave the bar on a non-finite value.
    if (m_queue.empty()) {
        return;
    }

    m_progress = (static_cast<double>(m_currentJobIndex) + progress) / static_cast<double>(m_queue.size());
    emit progressChanged();
}

void RenderService::startNextRender()
{
    syncMasterSongContext();
    const auto & job = m_queue[m_currentJobIndex];

    juzzlin::L(TAG).info() << "Starting job " << m_currentJobIndex + 1 << "/" << m_queue.size() << ": " << job.fileName.toStdString();

    m_mixerService->blockSignals(true);
    // Setup mixer for solo if needed
    if (!job.soloTracks.empty()) {
        juzzlin::L(TAG).info() << "Setting up solo tracks for individual render";
        for (auto trackIndex : m_editorService->trackIndices()) {
            bool shouldSolo = std::find(job.soloTracks.begin(), job.soloTracks.end(), trackIndex) != job.soloTracks.end();
            m_mixerService->soloTrack(trackIndex, shouldSolo);
            if (shouldSolo) {
                m_mixerService->muteTrack(trackIndex, false);
            }
        }
    }
    m_mixerService->blockSignals(false);
    // A stem plays its track whatever the mixer says, the device's mute included
    m_deviceService->setDeviceMutesBypassed(!job.soloTracks.empty());

    const auto song = m_editorService->song();
    RenderWorker::Timing timing;
    timing.beatsPerMinute = m_editorService->beatsPerMinute();
    timing.linesPerBeat = m_editorService->linesPerBeat();
    timing.ticksPerLine = m_editorService->ticksPerLine();

    const auto events = song->renderToEvents(m_automationService, m_sideChainService, 0);
    const auto maxTick = song->totalTicks();
    // Render settings belong to the song, so exporting one song cannot inherit another's trim.
    const auto & renderSettings = song->metadata().renderSettings();
    const auto sampleRate = renderSettings.sampleRate();
    const auto options = [&renderSettings]() {
        RenderOptions options;
        options.bitDepth = static_cast<BitDepth>(renderSettings.bitDepth());
        options.ditherMode = static_cast<DitherMode>(std::clamp(renderSettings.ditherMode(),
                                                                static_cast<int>(DitherMode::Off),
                                                                static_cast<int>(DitherMode::NoiseShaped)));
        options.format = static_cast<AudioFormat>(renderSettings.format());
        options.normalize = renderSettings.normalizeEnabled();
        options.normalizeTargetDb = static_cast<double>(renderSettings.normalizeLevelTenthsDb()) / 10.0;
        options.trim = renderSettings.trimEnabled();
        options.trimMinutes = renderSettings.trimMinutes();
        options.trimSeconds = renderSettings.trimSeconds();
        options.leadIn = renderSettings.leadInEnabled();
        options.leadInSeconds = renderSettings.leadInSeconds();
        options.leadInTenths = renderSettings.leadInTenths();
        options.fadeIn = renderSettings.fadeInEnabled();
        options.fadeInSeconds = renderSettings.fadeInSeconds();
        options.fadeInTenths = renderSettings.fadeInTenths();
        options.fadeOut = renderSettings.fadeOutEnabled();
        options.fadeOutSeconds = renderSettings.fadeOutSeconds();
        options.fadeOutTenths = renderSettings.fadeOutTenths();
        options.silence = renderSettings.silenceEnabled();
        options.silenceSeconds = renderSettings.silenceSeconds();
        options.silenceTenths = renderSettings.silenceTenths();
        options.analyze = renderSettings.analyzeEnabled();
        options.fastRender = renderSettings.fastRender();
        options.oversampleFactor = static_cast<quint8>(renderSettings.oversampleFactor());
        return options;
    }();

    const std::map<AudioFileReader::TagType, std::string> tags = [&song]() {
        std::map<AudioFileReader::TagType, std::string> t;
        for (const auto & [key, value] : song->metadata().effectiveExportTags()) {
            if (key == Constants::NahdXml::xmlKeyTitle().toStdString())
                t[AudioFileReader::TagType::Title] = value;
            else if (key == Constants::NahdXml::xmlKeyArtist().toStdString())
                t[AudioFileReader::TagType::Artist] = value;
            else if (key == Constants::NahdXml::xmlKeyAlbum().toStdString())
                t[AudioFileReader::TagType::Album] = value;
            else if (key == Constants::NahdXml::xmlKeyDate().toStdString())
                t[AudioFileReader::TagType::Date] = value;
            else if (key == Constants::NahdXml::xmlKeyComment().toStdString())
                t[AudioFileReader::TagType::Comment] = value;
            else if (key == Constants::NahdXml::xmlKeyGenre().toStdString())
                t[AudioFileReader::TagType::Genre] = value;
            else if (key == Constants::NahdXml::xmlKeyTrackNumber().toStdString())
                t[AudioFileReader::TagType::TrackNumber] = value;
        }
        t[AudioFileReader::TagType::Software] = (Constants::applicationName() + " " + Constants::applicationVersionWithCommit()).toStdString();
        return t;
    }();

    juzzlin::L(TAG).info() << "Invoking RenderWorker::render... events=" << events.size() << " maxTick=" << maxTick << " sampleRate=" << sampleRate << " bitDepth=" << static_cast<int>(options.bitDepth);

    const auto renderWorker = m_worker.get();
    bool success = QMetaObject::invokeMethod(renderWorker, [renderWorker, fileName = job.fileName, events, timing, maxTick, sampleRate, options, tags]() { renderWorker->render(fileName, events, timing, maxTick, sampleRate, options, tags); }, Qt::QueuedConnection);
    if (!success) {
        juzzlin::L(TAG).error() << "Failed to invoke RenderWorker::render!";
        onWorkerFinished(false, "Internal error: Failed to start render worker.");
    }
}

} // namespace noteahead
