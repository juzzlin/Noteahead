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

#ifndef AUDIO_CLIP_SERVICE_HPP
#define AUDIO_CLIP_SERVICE_HPP

#include "../../domain/tracker/audio_clip.hpp"

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace noteahead {

class EditorService;

//! Puts audio clips on the columns and takes them away, and has the waveforms they are drawn from.
class AudioClipService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasClipToPaste READ hasClipToPaste NOTIFY hasClipToPasteChanged)

public:
    using EditorServiceS = std::shared_ptr<EditorService>;
    explicit AudioClipService(EditorServiceS editorService, QObject * parent = nullptr);
    ~AudioClipService() override;

    //! The extremes of a whole audio file, all channels in one, in steps of FramesPerPeak.
    struct Waveform
    {
        static constexpr uint64_t FramesPerPeak { 128 };

        struct Peak
        {
            float min { 0.0f };
            float max { 0.0f };
        };

        std::vector<Peak> peaks;

        //! The extremes over the frames from @p firstFrame up to @p lastFrame, nothing past the end.
        std::optional<Peak> peak(double firstFrame, double lastFrame) const;
    };

    using WaveformS = std::shared_ptr<const Waveform>;

    //! The waveform of a file, or nothing if it is not read yet, in which case waveformsChanged()
    //! tells when to ask again. A file that cannot be read has a waveform without peaks.
    WaveformS waveform(const std::string & filePath);

    using ColumnAddress = std::tuple<quint64, quint64, quint64>; // Pattern, track, column
    //! Puts the whole file on the column, from @p line on. False if the file cannot be read.
    bool addAudioClip(ColumnAddress columnAddress, size_t line, const QString & filePath);

    //! Puts the file on the column the cursor is on, from the cursor on.
    Q_INVOKABLE void importAudioClip(const QUrl & fileUrl);
    //! Deletes a clip of the current pattern.
    Q_INVOKABLE void deleteAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);

    //! Takes a clip of the current pattern to be pasted.
    Q_INVOKABLE void copyAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    Q_INVOKABLE void cutAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    //! Puts the copied clip on the column the cursor is on. It starts on the line of the cursor, as
    //! much after the line as the copied one does. Replaces what it overlaps.
    Q_INVOKABLE void pasteAudioClip();
    bool hasClipToPaste() const;

signals:
    void hasClipToPasteChanged();
    void waveformsChanged();
    void errorTextRequested(QString text);

private:
    AudioClipTiming timing() const;
    static WaveformS readWaveform(const std::string & filePath, const std::atomic_bool & cancelled);

    void setClipToPaste(std::optional<AudioClip> clip);

    EditorServiceS m_editorService;

    std::optional<AudioClip> m_clipToPaste;

    //! Empty for a file that is being read
    std::map<std::string, WaveformS> m_waveforms;
    std::atomic_bool m_cancelled { false };
    QThreadPool m_threadPool;
};

} // namespace noteahead

#endif // AUDIO_CLIP_SERVICE_HPP
