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

#ifndef AUDIO_CLIP_PLAYER_HPP
#define AUDIO_CLIP_PLAYER_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace noteahead {

//! A whole audio file in memory, interleaved.
struct AudioClipSource
{
    std::vector<float> samples;
    size_t channels { 0 };
    uint32_t sampleRate { 0 };

    size_t frameCount() const;
};

//! Plays stretches of audio files, one at a time for each column. Not thread-safe.
class AudioClipPlayer
{
public:
    using SourceS = std::shared_ptr<const AudioClipSource>;

    struct Column
    {
        size_t track { 0 };
        size_t column { 0 };

        bool operator==(const Column &) const = default;
    };

    struct Start
    {
        Column column;
        SourceS source;
        //! Negative for silence before the file
        int64_t startFrame { 0 };
        uint64_t frameCount { 0 };
        double gain { 1.0 };
        uint64_t fadeInFrames { 0 };
        uint64_t fadeOutFrames { 0 };
        bool muted { false };
    };

    //! Where the fades of a clip have its level at @p position, 0..1. All in the file's frames.
    static double fadeLevel(double position, double startFrame, double endFrame, double fadeInFrames, double fadeOutFrames);

    //! What the column was playing fades out under the new clip.
    void start(const Start & start);
    void stop(const Column & column);
    //! A muted clip plays on in silence, so that it is where it should be once it is heard again.
    void setMuted(const Column & column, bool muted);
    void stopAll();
    //! Silences everything at once, without the fade.
    void reset();

    bool isActive() const;

    //! Adds the clips to the interleaved stereo buffer.
    void process(std::span<double> buffer, uint32_t frameCount, uint32_t sampleRate, double leftGain, double rightGain);

    //! Long enough to hide the edge of a cut, short enough not to be heard as a fade.
    static constexpr double FadeSeconds { 0.003 };

private:
    struct Voice
    {
        Column column;
        SourceS source;
        //! In the file's frames
        double position { 0.0 };
        double startFrame { 0.0 };
        double endFrame { 0.0 };
        double fadeInFrames { 0.0 };
        double fadeOutFrames { 0.0 };
        double gain { 1.0 };
        //! The fade that hides an edge, 0..1, on its way to one or, when stopping, to zero
        double fade { 1.0 };
        bool muted { false };
        //! On its way to zero when muted, or else to one
        double muteLevel { 1.0 };
        bool stopping { false };
        bool active { false };
    };

    Voice & freeVoice();
    static double sampleAt(const AudioClipSource & source, double position, size_t channel);

    std::array<Voice, 16> m_voices;
};

} // namespace noteahead

#endif // AUDIO_CLIP_PLAYER_HPP
