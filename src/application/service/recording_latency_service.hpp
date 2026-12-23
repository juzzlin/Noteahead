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

#ifndef RECORDING_LATENCY_SERVICE_HPP
#define RECORDING_LATENCY_SERVICE_HPP

#include <QObject>
#include <QString>
#include <QTimer>

#include <chrono>
#include <memory>
#include <optional>
#include <vector>

class QTemporaryDir;

namespace noteahead {

class SettingsService;

//! Measures how late recordings are with a cable from an output to an input: plays clicks, records
//! them, and compares when they come in to when a take would expect them.
//!
//! Does not play or record itself: it asks for both by signals and is given the finished file.
class RecordingLatencyService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool isMeasuring READ isMeasuring NOTIFY changed)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY changed)
    //! What is going on, or how it went
    Q_PROPERTY(QString text READ text NOTIFY changed)

public:
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using TimePoint = std::chrono::steady_clock::time_point;

    explicit RecordingLatencyService(SettingsServiceS settingsService, QObject * parent = nullptr);
    ~RecordingLatencyService() override;

    bool isMeasuring() const;
    bool hasResult() const;
    //! What the compensation should be, in milliseconds
    std::optional<int> compensation() const;
    QString text() const;

    //! Forgets the last measurement.
    Q_INVOKABLE void reset();
    Q_INVOKABLE void start();
    Q_INVOKABLE void cancel();
    //! Takes the measured compensation into use.
    Q_INVOKABLE void apply();

    //! The recorder is running, so the clicks can start.
    void beginClicks();
    //! Works out the latency from the finished file. Ignores files that are not measurements.
    void finish(const QString & filePath, std::optional<TimePoint> captureStart, double reportedLatencySeconds);
    //! Stops the recording and tells what went wrong.
    void fail(const QString & text);
    //! Tells why no recording was started, and so leaves any other alone.
    void refuse(const QString & text);

signals:
    void changed();
    void startRecordingRequested(QString filePath);
    void stopRecordingRequested();
    //! Asks for a single click to be played at the time.
    void clickRequested(std::chrono::steady_clock::time_point time);

private:
    void playNextClick();
    void setIdle(const QString & text);

    SettingsServiceS m_settingsService;
    std::unique_ptr<QTemporaryDir> m_directory;
    int m_fileNumber { 0 };
    //! The recording of the measurement going on
    QString m_filePath;
    std::vector<TimePoint> m_clicks;
    QTimer m_clickTimer;
    std::optional<int> m_compensation;
    QString m_text;
};

} // namespace noteahead

#endif // RECORDING_LATENCY_SERVICE_HPP
