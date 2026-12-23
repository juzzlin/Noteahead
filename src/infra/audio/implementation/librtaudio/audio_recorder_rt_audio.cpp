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

#include "audio_recorder_rt_audio.hpp"

#include "../../../../common/constants/audio_keys.hpp"
#include "../../../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../audio_engine.hpp"
#include "rtaudio_compat.hpp"

#include <algorithm>
#include <chrono>

#include <iostream>

namespace noteahead {

static const auto TAG = "AudioRecorderRtAudio";

int AudioRecorderRtAudio::recordCallback(void *, void * inputBuffer,
                                         uint32_t frameCount,
                                         double, RtAudioStreamStatus status,
                                         void * userData)
{
    const auto self = static_cast<AudioRecorderRtAudio *>(userData);

    if (status) {
        self->m_xrunCount.fetch_add(1, std::memory_order_relaxed);
    }

    if (!inputBuffer || !self->m_running) {
        return 0;
    }

    self->m_captureClock.addBlock(std::chrono::steady_clock::now(), frameCount, self->m_sampleRate);

    const auto in = static_cast<int32_t *>(inputBuffer);
    const size_t totalSamples = frameCount * self->m_channels;

    // Metered here rather than off the ring buffer: this is what arrived, whether or not the writer
    // keeps up with it. A no-op unless a meter is on screen, and the scratch buffer is sized once.
    if (self->m_inputMeter.active()) {
        constexpr double toUnity = 1.0 / 2147483648.0; // int32 full scale
        if (self->m_meterBuffer.size() < totalSamples) {
            self->m_meterBuffer.resize(totalSamples);
        }
        for (size_t i = 0; i < totalSamples; i++) {
            self->m_meterBuffer[i] = static_cast<double>(in[i]) * toUnity;
        }
        self->m_inputMeter.write(self->m_meterBuffer.data(), frameCount, self->m_sampleRate, self->m_channels);
    }

    if (!self->m_recorder.push(in, totalSamples)) {
        self->m_overflowCount.fetch_add(1, std::memory_order_relaxed);
    }

    return 0;
}

AudioRecorderRtAudio::AudioRecorderRtAudio(AudioEngineS audioEngine, RtAudio::Api api)
  : AudioRecorder { std::move(audioEngine) }
  , m_rtAudio { api }
{
    if (m_rtAudio.getDeviceCount() > 0) {
        m_inputDeviceId = m_rtAudio.getDefaultInputDevice();
    }
}

void AudioRecorderRtAudio::setInputDevice(uint32_t deviceId)
{
    m_inputDeviceId = deviceId;
}

std::vector<AudioDevice> AudioRecorderRtAudio::getInputDevices()
{
    return RtAudioCompat::devices(m_rtAudio, [](const RtAudio::DeviceInfo & info) {
        return info.inputChannels > 0;
    });
}

double AudioRecorderRtAudio::latencySeconds()
{
    return RtAudioCompat::latencySeconds(m_rtAudio);
}

uint32_t AudioRecorderRtAudio::sampleRate()
{
    if (m_rtAudio.isStreamOpen()) {
        return m_rtAudio.getStreamSampleRate();
    }
    return static_cast<uint32_t>(Constants::defaultSampleRate());
}

AudioRecorderRtAudio::~AudioRecorderRtAudio()
{
    AudioRecorderRtAudio::stop();
}

uint32_t AudioRecorderRtAudio::initializeSoundStream(uint32_t deviceId, uint32_t channelCount, uint32_t sampleRate, uint32_t bufferSize)
{
    RtAudio::StreamParameters streamParameters;
    streamParameters.deviceId = deviceId;
    streamParameters.nChannels = channelCount;
    streamParameters.firstChannel = 0;

    RtAudio::StreamOptions streamOptions;
    // Minimize latency for the input stream and request realtime scheduling
    streamOptions.flags = RTAUDIO_MINIMIZE_LATENCY | RTAUDIO_SCHEDULE_REALTIME;
    // Set to 2 buffers to minimize the time between hardware capture and your callback
    streamOptions.numberOfBuffers = 2;
    streamOptions.streamName = "NoteaheadRecorder";

    uint32_t bufferFrames = bufferSize;
    RtAudioCompat::checkedCall(
      m_rtAudio, [&] {
          return m_rtAudio.openStream(nullptr, &streamParameters, RTAUDIO_SINT32,
                                      sampleRate, &bufferFrames,
                                      &AudioRecorderRtAudio::recordCallback, this, &streamOptions);
      },
      "Cannot open the input stream");
    try {
        RtAudioCompat::checkedCall(
          m_rtAudio, [&] { return m_rtAudio.startStream(); }, "Cannot start the input stream");
    } catch (...) {
        m_rtAudio.closeStream();
        throw;
    }

    return m_rtAudio.getStreamSampleRate();
}

void AudioRecorderRtAudio::start(const std::string & fileName, uint32_t bufferSize)
{
    if (m_running) {
        stop();
    }

    try {
        uint32_t sampleRate = static_cast<uint32_t>(Constants::defaultSampleRate());
        uint32_t channelCount = 2;
        uint32_t deviceId = 0;
        std::string deviceName = "JACK System";
        uint32_t actualBufferSize = bufferSize;

        if (m_rtAudio.getCurrentApi() == RtAudio::UNIX_JACK) {
            juzzlin::L(TAG).info() << "JACK backend detected, skipping device probe.";
            deviceId = m_rtAudio.getDefaultInputDevice();
            const auto deviceInfo = m_rtAudio.getDeviceInfo(deviceId);
            sampleRate = deviceInfo.preferredSampleRate;
            deviceName = deviceInfo.name;
            actualBufferSize = 0; // Let JACK decide
        } else {
            if (m_rtAudio.getDeviceCount() < 1) {
                throw std::runtime_error("No audio devices found!");
            }

            deviceId = m_inputDeviceId.load();
            const auto deviceInfo = m_rtAudio.getDeviceInfo(deviceId);
            sampleRate = deviceInfo.preferredSampleRate ? deviceInfo.preferredSampleRate : static_cast<uint32_t>(Constants::defaultSampleRate());
            channelCount = std::min(deviceInfo.inputChannels, 2u);
            deviceName = deviceInfo.name;
            if (!channelCount) {
                throw std::runtime_error { "Device " + std::to_string(deviceId) + " has no inputs to record from" };
            }
        }

        m_channels = channelCount;
        const uint32_t actualSampleRate = initializeSoundStream(deviceId, channelCount, sampleRate, actualBufferSize);
        // What the stream actually opened at, not what was asked for: the meter's peak fallback and
        // RMS window are in seconds, so a wrong rate makes both of them wrong.
        m_sampleRate = actualSampleRate;
        m_meterBuffer.assign(static_cast<size_t>(actualBufferSize ? actualBufferSize : 4096) * channelCount, 0.0);

        juzzlin::L(TAG).info() << "Recording from device: " << deviceName << ", " << actualSampleRate << " Hz, " << channelCount << " channels (24-bit WAV)";
        juzzlin::L(TAG).info() << "Buffer size: " << (actualBufferSize == 0 ? "Default" : std::to_string(actualBufferSize));

        // 2 seconds buffer
        m_recorder.start(fileName, actualSampleRate, channelCount, actualSampleRate * channelCount * 2, BitDepth::PCM_24);

        m_captureClock.reset();
        m_running = true;
    } catch (...) {
        stop();
        throw;
    }
}

void AudioRecorderRtAudio::stop()
{
    const bool wasRunning = m_running;
    m_running = false;

    try {
        if (m_rtAudio.isStreamOpen()) {
            m_rtAudio.closeStream();
        }
    } catch (const std::exception & e) {
        juzzlin::L(TAG).error() << e.what();
    }

    m_recorder.stop();

    if (wasRunning) {
        if (const auto xruns = m_xrunCount.exchange(0); xruns) {
            juzzlin::L(TAG).warning() << "Stream under/overflows detected during recording: " << xruns;
        }
        if (const auto overflows = m_overflowCount.exchange(0); overflows) {
            juzzlin::L(TAG).error() << "Ring buffer overflows, data lost: " << overflows;
        }
        juzzlin::L(TAG).info() << "Recording stopped";
    }
}

} // namespace noteahead
