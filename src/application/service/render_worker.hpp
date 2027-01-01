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

#ifndef RENDER_WORKER_HPP
#define RENDER_WORKER_HPP

#include "../../common/audio_backend.hpp"
#include "../../domain/tracker/song.hpp"
#include "audio_analysis.hpp"
#include "mixing_overview_service.hpp"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "../../infra/audio/backend/audio_file_reader.hpp"

#include <QObject>

namespace noteahead {

class AudioEngine;
class DeviceService;
class MixerService;
class AudioFileReader;

//! Everything the song's RenderSettings say about one export. A struct rather than yet more
//! positional arguments, because render() already took fifteen of them. Lives here at namespace
//! scope rather than nested in RenderWorker, because a nested aggregate's default member
//! initializers cannot be used in a default argument of its own enclosing class.
struct RenderOptions
{
    BitDepth bitDepth = BitDepth::PCM_16;
    DitherMode ditherMode = DitherMode::Off;
    AudioFormat format = AudioFormat::Wav;
    bool normalize = false;
    double normalizeTargetDb = -0.3;
    bool trim = false;
    int trimMinutes = 0;
    int trimSeconds = 0;
    //! Silence starting the file, before the first frame of the song. Carved out of the trimmed
    //! length when trimming, like the tail silence, and prepended otherwise.
    bool leadIn = false;
    int leadInSeconds = 0;
    int leadInTenths = 0;
    //! Fades the audio in from where the lead-in ends.
    bool fadeIn = false;
    int fadeInSeconds = 0;
    int fadeInTenths = 0;
    //! Fades the audio out so that it reaches silence where the tail silence begins.
    bool fadeOut = false;
    int fadeOutSeconds = 0;
    int fadeOutTenths = 0;
    //! Silence ending the file. Carved out of the trimmed length when trimming, so that the trim
    //! stays the exact length of the file, and appended after the song end otherwise.
    bool silence = false;
    int silenceSeconds = 0;
    int silenceTenths = 0;
    //! Analyzes the rendered file for loudness, which is both reported back and written next to it
    //! as "<rendered file name>.loudness.txt".
    bool analyze = false;
    //! Lets the engine spread the devices over the worker threads, at the cost of a render that is
    //! no longer bit-identical from one run to the next. See RenderSettings::fastRender().
    bool fastRender = false;
    quint8 oversampleFactor = 2;
};

class RenderWorker : public QObject
{
    Q_OBJECT
public:
    using AudioEngineS = std::shared_ptr<AudioEngine>;
    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using MixerServiceS = std::shared_ptr<MixerService>;
    using EventS = std::shared_ptr<Event>;
    using EventList = Song::EventList;
    using AudioFileReaderFactory = std::function<std::unique_ptr<AudioFileReader>()>;

    struct Timing
    {
        quint64 beatsPerMinute = 0;
        quint64 linesPerBeat = 0;
        quint64 ticksPerLine = 0;
    };

    RenderWorker(AudioEngineS audioEngine,
                 DeviceServiceS deviceService,
                 MixerServiceS mixerService,
                 QObject * parent = nullptr);
    ~RenderWorker() override;

    void setAudioFileReaderFactory(AudioFileReaderFactory factory);

    void cancel();
    void resetCancel();
    bool isCanceled() const;

public slots:
    void render(const QString & fileName,
                const noteahead::RenderWorker::EventList & events,
                const noteahead::RenderWorker::Timing & timing,
                quint64 maxTick,
                quint32 sampleRate,
                noteahead::RenderOptions options = {},
                std::map<noteahead::AudioFileReader::TagType, std::string> tags = {});
    void calibrateMasterOnly(const noteahead::RenderWorker::EventList & events,
                             const noteahead::RenderWorker::Timing & timing,
                             quint64 maxTick,
                             quint32 sampleRate,
                             quint8 oversampleFactor);
    void scanMixOverview(const noteahead::RenderWorker::EventList & events,
                         const noteahead::RenderWorker::Timing & timing,
                         quint64 maxTick,
                         quint32 sampleRate);

signals:
    void progressChanged(double progress);
    void finished(bool success, QString message);
    void canceled();
    void calibrationFinished(bool success, QString message, bool applied);
    void mixOverviewScanFinished(bool success, QString message, noteahead::MixAudioScanResult result);

private:
    void cleanupAfterRender();
    std::map<quint64, std::vector<EventS>> prepareOfflinePass(const EventList & events,
                                                              const Timing & timing,
                                                              quint32 sampleRate,
                                                              quint8 oversampleFactor);
    void processOfflineBlock(std::vector<double> & audioBuffer,
                             quint32 frames,
                             quint32 sampleRate,
                             quint8 oversampleFactor);
    bool runMasterCalibrationPass(const EventList & events,
                                  const Timing & timing,
                                  quint64 maxTick,
                                  quint32 sampleRate,
                                  quint8 oversampleFactor,
                                  QString & statusMessage,
                                  bool * calibrationApplied = nullptr);
    void handleEvent(const Event & event);

    //! How long a note lasts, in beats, or nothing when the render does not say.
    //!
    //! The same answer PlayerWorker gives, because a device that fits something inside a note --
    //! Speech, whose Line mode spans the note that speaks it -- has to hear the same length whether
    //! the song is being played or written to a file.
    std::optional<double> noteBeatsOf(const Event & event) const;
    double runNormalizationScan(const QString & tempPath);
    void writeFinalFile(const QString & tempPath, const QString & finalPath, double gain, quint32 sampleRate, quint32 recordingBufferSize, noteahead::BitDepth bitDepth, noteahead::AudioFormat format, noteahead::DitherMode ditherMode, const std::map<noteahead::AudioFileReader::TagType, std::string> & tags);

    //! Loudness and balance, both measured in one pass over the finished file. Formatted by
    //! AnalysisReportFormatter, which the analysis tool uses on any file the same way.
    AudioAnalysis runLoudnessAnalysis(const QString & finalPath, quint32 sampleRate);

    AudioEngineS m_audioEngine;
    DeviceServiceS m_deviceService;
    MixerServiceS m_mixerService;

    AudioFileReaderFactory m_audioFileReaderFactory;

    //! Kept from the render's own parameters, so handleEvent() can turn a note-off tick into beats.
    Timing m_timing {};

    bool m_isRendering = false;
    std::atomic_bool m_cancelRequested { false };
};

} // namespace noteahead

Q_DECLARE_METATYPE(noteahead::RenderWorker::Timing)
Q_DECLARE_METATYPE(noteahead::RenderOptions)
Q_DECLARE_METATYPE(noteahead::RenderWorker::EventList)
Q_DECLARE_METATYPE(noteahead::BitDepth)

#endif // RENDER_WORKER_HPP
