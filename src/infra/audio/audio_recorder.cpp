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

#include "audio_recorder.hpp"
#include "../../common/constants/audio_keys.hpp"

namespace noteahead {

AudioRecorder::AudioRecorder(AudioEngineS audioEngine)
  : m_audioEngine { std::move(audioEngine) }
{
}

AudioRecorder::~AudioRecorder() = default;

StereoLevelMeter & AudioRecorder::inputMeter()
{
    return m_inputMeter;
}

void AudioRecorder::start(const std::string &, uint32_t, AudioInputChannels)
{
}

void AudioRecorder::setPeakHandler(AudioFileRecorder::PeakHandler)
{
}

void AudioRecorder::startMonitoring(uint32_t, AudioInputChannels)
{
}

void AudioRecorder::stopMonitoring()
{
}

void AudioRecorder::stop()
{
}

std::vector<AudioDevice> AudioRecorder::getInputDevices()
{
    return {};
}

void AudioRecorder::setInputDevice(uint32_t)
{
}

std::optional<AudioCaptureClock::TimePoint> AudioRecorder::captureStart() const
{
    return m_captureClock.start();
}

double AudioRecorder::latencySeconds()
{
    return 0.0;
}

uint32_t AudioRecorder::sampleRate()
{
    return static_cast<uint32_t>(Constants::defaultSampleRate());
}

} // namespace noteahead
