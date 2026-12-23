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

#include "recording_latency_service.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/dsp/recording_latency.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "settings_service.hpp"

#include <QFile>
#include <QTemporaryDir>

#include <cmath>
#include <utility>

namespace noteahead {

static const auto TAG = "RecordingLatencyService";

using namespace std::chrono_literals;

namespace {
constexpr size_t ClickCount { 5 };
//! How many have to agree. A click or two may be lost to a dropout, or put off by one.
constexpr size_t MinClickCount { 3 };
//! Longer than the range latencies are searched in, so that a click is never taken for another
constexpr auto ClickInterval { 800ms };
//! Lets the input settle after it was opened
constexpr auto SettleTime { 500ms };
//! How far ahead a click is asked for. More than any usable buffering.
constexpr auto ClickLookahead { 300ms };

std::vector<double> bestDelays(const QString & filePath, const std::vector<double> & expectedSeconds)
{
    SndFileReader reader;
    AudioFileReader::Info info;
    if (!reader.open(filePath.toStdString(), AudioFileReader::Mode::Read, info) || info.frames <= 0 || info.samplerate <= 0 || info.channels <= 0) {
        return {};
    }
    const auto channels = static_cast<size_t>(info.channels);
    std::vector<float> samples(static_cast<size_t>(info.frames) * channels);
    reader.readFloat(samples);
    reader.close();

    // The cable may be in either input
    std::vector<double> best;
    std::vector<float> channelSamples(static_cast<size_t>(info.frames));
    for (size_t channel = 0; channel < channels; channel++) {
        for (size_t frame = 0; frame < channelSamples.size(); frame++) {
            channelSamples[frame] = samples[frame * channels + channel];
        }
        if (const auto delays = findClickDelays(channelSamples, static_cast<uint32_t>(info.samplerate), expectedSeconds); delays.size() > best.size()) {
            best = delays;
        }
    }
    return best;
}
} // namespace

RecordingLatencyService::RecordingLatencyService(SettingsServiceS settingsService, QObject * parent)
  : QObject { parent }
  , m_settingsService { std::move(settingsService) }
{
    m_clickTimer.setSingleShot(true);
    m_clickTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_clickTimer, &QTimer::timeout, this, &RecordingLatencyService::playNextClick);
}

RecordingLatencyService::~RecordingLatencyService() = default;

bool RecordingLatencyService::isMeasuring() const
{
    return !m_filePath.isEmpty();
}

bool RecordingLatencyService::hasResult() const
{
    return m_compensation.has_value();
}

std::optional<int> RecordingLatencyService::compensation() const
{
    return m_compensation;
}

QString RecordingLatencyService::text() const
{
    return m_text;
}

void RecordingLatencyService::reset()
{
    cancel();
    m_compensation.reset();
    setIdle({});
}

void RecordingLatencyService::start()
{
    if (isMeasuring()) {
        return;
    }
    if (!m_directory) {
        m_directory = std::make_unique<QTemporaryDir>();
    }
    m_filePath = m_directory->filePath(QString::number(m_fileNumber++) + ".wav");
    m_clicks.clear();
    m_compensation.reset();
    m_text = tr("Measuring...");
    emit changed();
    emit startRecordingRequested(m_filePath);
}

void RecordingLatencyService::cancel()
{
    if (isMeasuring()) {
        setIdle({});
        emit stopRecordingRequested();
    }
}

void RecordingLatencyService::fail(const QString & text)
{
    if (isMeasuring()) {
        cancel();
        setIdle(text);
    }
}

void RecordingLatencyService::refuse(const QString & text)
{
    if (isMeasuring()) {
        setIdle(text);
    }
}

void RecordingLatencyService::setIdle(const QString & text)
{
    m_clickTimer.stop();
    m_filePath.clear();
    m_text = text;
    emit changed();
}

void RecordingLatencyService::apply()
{
    if (m_compensation) {
        m_settingsService->setRecordingLatencyCompensation(*m_compensation);
    }
}

void RecordingLatencyService::beginClicks()
{
    if (isMeasuring() && m_clicks.empty()) {
        m_clickTimer.start(SettleTime);
    }
}

void RecordingLatencyService::playNextClick()
{
    if (m_clicks.size() == ClickCount) {
        emit stopRecordingRequested();
        return;
    }
    m_clicks.push_back(std::chrono::steady_clock::now() + ClickLookahead);
    emit clickRequested(m_clicks.back());
    // The last one needs the time to come in
    m_clickTimer.start(m_clicks.size() == ClickCount ? ClickInterval + ClickLookahead : ClickInterval);
}

void RecordingLatencyService::finish(const QString & filePath, std::optional<TimePoint> captureStart, double reportedLatencySeconds)
{
    if (filePath != m_filePath || !isMeasuring()) {
        // One that was canceled
        if (m_directory && filePath.startsWith(m_directory->path() + "/")) {
            QFile::remove(filePath);
        }
        return;
    }

    std::vector<double> delays;
    if (captureStart) {
        std::vector<double> expectedSeconds;
        for (const auto click : m_clicks) {
            expectedSeconds.push_back(std::chrono::duration<double>(click - *captureStart).count() + reportedLatencySeconds);
        }
        delays = bestDelays(filePath, expectedSeconds);
    }
    QFile::remove(filePath);

    const auto latency = recordingLatency(delays);
    if (!latency || delays.size() < MinClickCount) {
        juzzlin::L(TAG).info() << "Heard " << delays.size() << " of " << m_clicks.size() << " clicks";
        setIdle(tr("The clicks were not heard. Check the cable, the input level and the input device."));
        return;
    }
    juzzlin::L(TAG).info() << "Recordings are " << latency->seconds * 1000.0 << " ms later than the reported " << reportedLatencySeconds * 1000.0 << " ms, varying by " << latency->spreadSeconds * 1000.0 << " ms";
    if (latency->agreeingCount < MinClickCount) {
        setIdle(tr("The clicks came in unevenly, by %1 ms. Try again, or with a larger buffer.").arg(latency->spreadSeconds * 1000.0, 0, 'f', 1));
        return;
    }
    m_compensation = static_cast<int>(std::lround(latency->seconds * 1000.0));
    setIdle(tr("Measured latency: %1 ms, of which the audio driver reports %2 ms.\nCompensation needed: %3 ms.")
              .arg((reportedLatencySeconds + latency->seconds) * 1000.0, 0, 'f', 1)
              .arg(reportedLatencySeconds * 1000.0, 0, 'f', 1)
              .arg(*m_compensation));
}

} // namespace noteahead
