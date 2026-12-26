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

#include "audio_file_recorder.hpp"

#include "backend/sndfile_reader.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <vector>

using namespace std::chrono_literals;

namespace noteahead {

AudioFileRecorder::AudioFileRecorder(std::unique_ptr<AudioFileReader> writer)
  : m_writer { std::move(writer) }
{
    if (!m_writer) {
        m_writer = std::make_unique<SndFileReader>();
    }
}

AudioFileRecorder::~AudioFileRecorder()
{
    stop();
}

void AudioFileRecorder::start(const std::string & fileName, uint32_t sampleRate, uint32_t channelCount, size_t bufferSize, BitDepth bitDepth, AudioFormat format, bool rawPcmInt)
{
    stop();

    m_rawPcmInt = rawPcmInt;

    AudioFileReader::Info info {};
    info.samplerate = static_cast<int>(sampleRate);
    info.channels = static_cast<int>(channelCount);

    int formatFlag = (format == AudioFormat::Flac) ? SF_FORMAT_FLAC : SF_FORMAT_WAV;

    if (format == AudioFormat::Flac && (bitDepth == BitDepth::PCM_32 || bitDepth == BitDepth::Float_32)) {
        bitDepth = BitDepth::PCM_24;
    }

    switch (bitDepth) {
    case BitDepth::PCM_16:
        formatFlag |= SF_FORMAT_PCM_16;
        break;
    case BitDepth::PCM_24:
        formatFlag |= SF_FORMAT_PCM_24;
        break;
    case BitDepth::PCM_32:
        formatFlag |= SF_FORMAT_PCM_32;
        break;
    case BitDepth::Float_32:
        formatFlag |= SF_FORMAT_FLOAT;
        break;
    }
    info.format = formatFlag;

    if (!m_writer->open(fileName, AudioFileReader::Mode::Write, info)) {
        throw std::runtime_error { "Error opening file for writing: " + fileName };
    }

    if (m_rawPcmInt) {
        if (bufferSize > 0) {
            m_pcmRingBuffer.resize(bufferSize);
        }
        m_pcmRingBuffer.clear();
    } else {
        if (bufferSize > 0) {
            m_ringBuffer.resize(bufferSize);
        }
        m_ringBuffer.clear();
    }

    m_stopThread = false;
    m_abort = false;
    m_diskWriteThread = std::thread { &AudioFileRecorder::diskWriteLoop, this, static_cast<size_t>(channelCount) };
}

void AudioFileRecorder::stop()
{
    m_stopThread = true;
    if (m_diskWriteThread.joinable()) {
        m_diskWriteThread.join();
    }

    if (m_writer && m_writer->isOpen()) {
        m_writer->close();
    }
}

void AudioFileRecorder::abort()
{
    m_abort = true;
    stop();
}

void AudioFileRecorder::setTag(AudioFileReader::TagType type, const std::string & value)
{
    if (m_writer) {
        m_writer->setTag(type, value);
    }
}

bool AudioFileRecorder::push(const float * data, size_t count)
{
    return m_ringBuffer.push(data, count);
}

bool AudioFileRecorder::push(const int32_t * data, size_t count)
{
    if (m_conversionBuffer.size() < count) {
        m_conversionBuffer.resize(count);
    }
    for (size_t i = 0; i < count; i++) {
        m_conversionBuffer[i] = static_cast<float>(data[i]) / 2147483647.0f;
    }
    return m_ringBuffer.push(m_conversionBuffer.data(), count);
}

bool AudioFileRecorder::pushPcm(const int32_t * data, size_t count)
{
    return m_pcmRingBuffer.push(data, count);
}

void AudioFileRecorder::setPeakHandler(PeakHandler handler)
{
    const std::lock_guard<std::mutex> lock { m_peakHandlerMutex };
    m_peakHandler = std::move(handler);
}

void AudioFileRecorder::announcePeaks(WaveformPeakList peaks)
{
    const std::lock_guard<std::mutex> lock { m_peakHandlerMutex };
    if (m_peakHandler && !peaks.empty()) {
        m_peakHandler(std::move(peaks));
    }
}

void AudioFileRecorder::diskWriteLoop(size_t channelCount)
{
    if (m_rawPcmInt) {
        std::vector<int32_t> tempPcmBuffer(16384);

        while (!m_abort && (!m_stopThread || m_pcmRingBuffer.readAvailable() > 0)) {
            const size_t available { m_pcmRingBuffer.readAvailable() };
            if (available > 0) {
                const size_t toRead { std::min(available, tempPcmBuffer.size()) };
                const size_t read { m_pcmRingBuffer.pop(tempPcmBuffer.data(), toRead) };
                if (read > 0 && m_writer->isOpen()) {
                    m_writer->writeInt({ tempPcmBuffer.data(), read });
                }
            } else {
                std::this_thread::sleep_for(10ms);
            }
        }
        return;
    }

    std::vector<float> tempBuffer(16384);
    WaveformPeakCollector peakCollector { channelCount };
    constexpr auto peakInterval = 50ms;
    auto nextPeaks = std::chrono::steady_clock::now() + peakInterval;

    while (!m_abort && (!m_stopThread || m_ringBuffer.readAvailable() > 0)) {
        const size_t available { m_ringBuffer.readAvailable() };
        if (available > 0) {
            const size_t toRead { std::min(available, tempBuffer.size()) };
            const size_t read { m_ringBuffer.pop(tempBuffer.data(), toRead) };
            if (read > 0 && m_writer->isOpen()) {
                m_writer->writeFloat({ tempBuffer.data(), read });
            }
            peakCollector.add({ tempBuffer.data(), read });
        } else {
            std::this_thread::sleep_for(10ms);
        }
        if (const auto now = std::chrono::steady_clock::now(); now >= nextPeaks) {
            announcePeaks(peakCollector.take());
            nextPeaks = now + peakInterval;
        }
    }
    announcePeaks(peakCollector.take());
}

} // namespace noteahead
