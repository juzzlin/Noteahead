// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#ifndef AUDIO_RECORDER_RT_AUDIO_HPP
#define AUDIO_RECORDER_RT_AUDIO_HPP

#include "../../audio_file_recorder.hpp"
#include "../../audio_recorder.hpp"

#include <RtAudio.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace noteahead {

class AudioRecorderRtAudio : public AudioRecorder
{
public:
    explicit AudioRecorderRtAudio(AudioEngineS audioEngine = nullptr, RtAudio::Api api = RtAudio::UNSPECIFIED);
    ~AudioRecorderRtAudio() override;

    void start(const std::string & fileName, uint32_t bufferSize, AudioInputChannels channels) override;
    void stop() override;
    void setPeakHandler(AudioFileRecorder::PeakHandler handler) override;

    void startMonitoring(uint32_t bufferSize, AudioInputChannels channels) override;
    void stopMonitoring() override;

    std::vector<AudioDevice> getInputDevices() override;
    void setInputDevice(uint32_t deviceId) override;

    uint32_t sampleRate() override;
    double latencySeconds() override;

private:
    static int recordCallback(void * outputBuffer, void * inputBuffer,
                              uint32_t frameCount, double streamTime,
                              RtAudioStreamStatus status, void * userData);

    uint32_t initializeSoundStream(uint32_t deviceId, uint32_t channelCount, uint32_t sampleRate, uint32_t bufferSize);

    void openInput(uint32_t bufferSize);
    void closeInput();

    RtAudio m_rtAudio;

    //! Whether the input is open, and whether what comes in goes to the file as well
    std::atomic_bool m_running = false;
    std::atomic_bool m_recording = false;
    std::atomic<AudioInputChannels> m_inputChannels { AudioInputChannels::Stereo };
    //! What is monitored between recordings, if anything
    std::optional<AudioInputChannels> m_monitoredChannels;
    uint32_t m_monitoringBufferSize = 0;
    std::vector<int32_t> m_selectedBuffer;
    //! Counted rather than logged where it happens: the callback is the audio thread, and logging
    //! there takes the logger's lock and formats a stream, which is what turns one late block into
    //! several. Reported when the stream stops.
    std::atomic<uint64_t> m_xrunCount { 0 };
    std::atomic<uint64_t> m_overflowCount { 0 };
    std::atomic<uint32_t> m_inputDeviceId = 0;

    AudioFileRecorder m_recorder;

    uint32_t m_channels = 0;
    //! Kept rather than asked of RtAudio, because the input meter needs it inside the callback.
    uint32_t m_sampleRate = 0;
    //! Scratch for converting the int32 input to unity-scaled doubles for the meter. Grown once, on
    //! the first metered callback, and never on the audio thread again.
    std::vector<double> m_meterBuffer;
};

} // namespace noteahead

#endif // AUDIO_RECORDER_RT_AUDIO_HPP
