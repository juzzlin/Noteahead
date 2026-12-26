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

#ifndef AUDIO_FILE_RECORDER_HPP
#define AUDIO_FILE_RECORDER_HPP

#include "../../common/audio_backend.hpp"
#include "../../domain/dsp/waveform_peaks.hpp"
#include "backend/audio_file_reader.hpp"
#include "ring_buffer.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace noteahead {

class AudioFileRecorder
{
public:
    explicit AudioFileRecorder(std::unique_ptr<AudioFileReader> writer = nullptr);
    ~AudioFileRecorder();

    void start(const std::string & fileName, uint32_t sampleRate, uint32_t channelCount, size_t bufferSize, BitDepth bitDepth = BitDepth::PCM_16, AudioFormat format = AudioFormat::Wav, bool rawPcmInt = false);
    void stop();
    void abort();

    using PeakHandler = std::function<void(WaveformPeakList peaks)>;
    //! Hands over the peaks of what has been written since the last time, several times a second and
    //! on the writer's thread. Not for raw PCM. Once this returns, the former handler is not called.
    void setPeakHandler(PeakHandler handler);

    void setTag(AudioFileReader::TagType type, const std::string & value);

    bool push(const float * data, size_t count);
    bool push(const int32_t * data, size_t count);
    bool pushPcm(const int32_t * data, size_t count);

private:
    void diskWriteLoop(size_t channelCount);
    void announcePeaks(WaveformPeakList peaks);

    RingBuffer<float> m_ringBuffer;
    RingBuffer<int32_t> m_pcmRingBuffer;
    bool m_rawPcmInt { false };
    //! Conversion scratch for the int32 overload. That overload is called from the audio callback,
    //! which must not allocate, and only from there, so a plain member buffer is enough.
    std::vector<float> m_conversionBuffer;
    std::thread m_diskWriteThread;
    std::atomic_bool m_stopThread { false };
    std::atomic_bool m_abort { false };

    std::mutex m_peakHandlerMutex;
    PeakHandler m_peakHandler;

    std::unique_ptr<AudioFileReader> m_writer;
};

} // namespace noteahead

#endif // AUDIO_FILE_RECORDER_HPP
