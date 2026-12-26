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

#ifndef JACK_SERVICE_HPP
#define JACK_SERVICE_HPP

#include <atomic>
#include <memory>
#include <optional>
#include <vector>

#ifdef HAVE_JACK
#include <jack/jack.h>
#endif

#include "../../common/audio_backend.hpp"
#include "../../domain/utility/stereo_level_meter.hpp"
#include "../../infra/audio/audio_capture_clock.hpp"
#include "../../infra/audio/audio_file_recorder.hpp"
#include "../../infra/audio/audio_file_streamer.hpp"

#include <QObject>

namespace noteahead {

class AudioEngine;
class SettingsService;

class JackService : public QObject
{
    Q_OBJECT

public:
    using SettingsServiceS = std::shared_ptr<SettingsService>;
    using AudioEngineS = std::shared_ptr<AudioEngine>;

    explicit JackService(SettingsServiceS settingsService, AudioEngineS audioEngine, QObject * parent = nullptr);
    ~JackService() override;

    void initialize();
    void deinitialize();

    double bpm() const;
    uint32_t sampleRate() const;

    void startRecording(const QString & filePath, AudioInputChannels channels);
    void stopRecording();
    bool isRecording() const;
    //! See AudioFileRecorder::setPeakHandler().
    void setRecordingPeakHandler(AudioFileRecorder::PeakHandler handler);
    //! What is metered, and recorded unless a recording says otherwise. Not during a recording.
    void setInputChannels(AudioInputChannels channels);
    StereoLevelMeter & inputMeter();
    //! When the first frame of the current or last recording was captured, if any was.
    std::optional<AudioCaptureClock::TimePoint> captureStart() const;
    //! How long audio takes between the ports and the hardware they are connected to.
    double inputLatencySeconds() const;
    double outputLatencySeconds() const;

    void startPlayback(const QString & filePath);
    void stopPlayback();
    bool isPlayingPlayback() const;
    bool isPlayingPlaybackFinished() const;
    void setPlaybackPosition(double position);
    double playbackPosition() const;

    void onAudioBackendChanged();

#ifdef HAVE_JACK
    jack_nframes_t currentFrame() const;
#endif

signals:
    void playRequested();
    void stopRequested();
    void rewindRequested();
    void bpmChanged(double bpm);
    void errorOccurred(const QString & message);

private:
#ifdef HAVE_JACK
    static int processCallback(jack_nframes_t frameCount, void * arg);

    jack_client_t * m_client = nullptr;
    jack_port_t * m_inputPortL = nullptr;
    jack_port_t * m_inputPortR = nullptr;
    jack_port_t * m_outputPortL = nullptr;
    jack_port_t * m_outputPortR = nullptr;

    jack_nframes_t m_lastFrame = 0;
    jack_transport_state_t m_lastState = JackTransportStopped;
    double m_lastBpm = 120.0;
#endif

    std::atomic<bool> m_isRecording { false };
    AudioFileRecorder m_recorder;
    AudioCaptureClock m_captureClock;
    std::atomic<AudioInputChannels> m_inputChannels { AudioInputChannels::Stereo };
    StereoLevelMeter m_inputMeter;
    std::vector<int32_t> m_selectedInputBuffer;
    std::vector<double> m_inputMeterBuffer;

    std::atomic<bool> m_isPlayingPlayback { false };
    AudioFileStreamer m_streamer;

    std::vector<int32_t> m_recordingInterleavedBuffer;
    std::vector<int32_t> m_playbackInterleavedBuffer;
    std::vector<float> m_engineInterleavedBuffer;
    std::vector<double> m_doubleAccumulationBuffer;

    std::atomic<bool> m_isDeinitializing { false };

    SettingsServiceS m_settingsService;
    AudioEngineS m_audioEngine;
};

} // namespace noteahead

#endif // JACK_SERVICE_HPP
