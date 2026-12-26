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

#ifndef AUDIO_RECORDER_HPP
#define AUDIO_RECORDER_HPP

#include "../../common/audio_backend.hpp"
#include "../../domain/utility/stereo_level_meter.hpp"
#include "audio_capture_clock.hpp"
#include "audio_file_recorder.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

class AudioEngine;

struct AudioDevice
{
    uint32_t id;
    std::string name;
};

class AudioRecorder
{
public:
    using AudioEngineS = std::shared_ptr<AudioEngine>;
    explicit AudioRecorder(AudioEngineS audioEngine = nullptr);
    virtual ~AudioRecorder();

    //! Level of what is arriving at the input, for a meter to read while recording.
    //!
    //! On the base rather than on a backend, so that asking for the input level does not mean knowing
    //! which backend is open. A backend that has no per-buffer hook to fill it leaves it silent.
    virtual StereoLevelMeter & inputMeter();

    virtual void start(const std::string & fileName, uint32_t bufferSize, AudioInputChannels channels);
    virtual void stop();

    //! See AudioFileRecorder::setPeakHandler().
    virtual void setPeakHandler(AudioFileRecorder::PeakHandler handler);

    //! Keeps the input open between recordings, so that its level can be read before one.
    virtual void startMonitoring(uint32_t bufferSize, AudioInputChannels channels);
    virtual void stopMonitoring();

    virtual std::vector<AudioDevice> getInputDevices();
    virtual void setInputDevice(uint32_t deviceId);

    virtual uint32_t sampleRate();

    //! When the first frame of the current or last recording was captured, if any was.
    virtual std::optional<AudioCaptureClock::TimePoint> captureStart() const;
    //! How long audio takes from the input to this recorder, as far as the backend knows.
    virtual double latencySeconds();

protected:
    AudioEngineS m_audioEngine;
    StereoLevelMeter m_inputMeter;
    AudioCaptureClock m_captureClock;
};

} // namespace noteahead

#endif // AUDIO_RECORDER_HPP
