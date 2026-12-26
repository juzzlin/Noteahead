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

#include "audio_recorder_jack.hpp"
#include "../../../../application/service/jack_service.hpp"
#include "../../../../common/constants/audio_keys.hpp"

#include <QString>

namespace noteahead {

AudioRecorderJack::AudioRecorderJack(JackServiceS jackService)
  : m_jackService { std::move(jackService) }
{
}

AudioRecorderJack::~AudioRecorderJack()
{
    // The service records on without this
    AudioRecorderJack::setPeakHandler({});
}

StereoLevelMeter & AudioRecorderJack::inputMeter()
{
    return m_jackService ? m_jackService->inputMeter() : AudioRecorder::inputMeter();
}

void AudioRecorderJack::start(const std::string & fileName, uint32_t /*bufferSize*/, AudioInputChannels channels)
{
    if (m_jackService) {
        m_jackService->startRecording(QString::fromStdString(fileName), channels);
    }
}

void AudioRecorderJack::stop()
{
    if (m_jackService) {
        m_jackService->stopRecording();
        if (m_monitoredChannels) {
            m_jackService->setInputChannels(*m_monitoredChannels);
        }
    }
}

void AudioRecorderJack::setPeakHandler(AudioFileRecorder::PeakHandler handler)
{
    if (m_jackService) {
        m_jackService->setRecordingPeakHandler(std::move(handler));
    }
}

void AudioRecorderJack::startMonitoring(uint32_t /*bufferSize*/, AudioInputChannels channels)
{
    // The ports are always open, so there is only the choice of what to meter
    m_monitoredChannels = channels;
    if (m_jackService && !m_jackService->isRecording()) {
        m_jackService->setInputChannels(channels);
    }
}

void AudioRecorderJack::stopMonitoring()
{
    m_monitoredChannels.reset();
}

std::vector<AudioDevice> AudioRecorderJack::getInputDevices()
{
    // JACK ports are managed differently, but we could return something here if needed.
    // For now, return a placeholder or empty.
    return { { 0, "JACK System" } };
}

void AudioRecorderJack::setInputDevice(uint32_t /*deviceId*/)
{
    // Implementation for setting input device if applicable for JACK
}

std::optional<AudioCaptureClock::TimePoint> AudioRecorderJack::captureStart() const
{
    return m_jackService ? m_jackService->captureStart() : std::nullopt;
}

double AudioRecorderJack::latencySeconds()
{
    return m_jackService ? m_jackService->inputLatencySeconds() : 0.0;
}

uint32_t AudioRecorderJack::sampleRate()
{
    return m_jackService ? m_jackService->sampleRate() : static_cast<uint32_t>(Constants::defaultSampleRate());
}

} // namespace noteahead
