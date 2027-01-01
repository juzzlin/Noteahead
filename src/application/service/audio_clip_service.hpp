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

#include "../../domain/dsp/waveform_peaks.hpp"
#include "../../domain/tracker/audio_clip.hpp"
#include "../../domain/tracker/audio_clip_editing.hpp"
#include "editor_service.hpp"

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <QVariantMap>

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

namespace noteahead {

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
        static constexpr uint64_t FramesPerPeak { WaveformPeakCollector::FramesPerPeak };
        using Peak = WaveformPeak;

        WaveformPeakList peaks;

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

    //! Puts the file on the column the cursor is on, from the cursor on. Asks by
    //! importLengthQuestionRequested() first if the file is longer than the rest of the pattern.
    Q_INVOKABLE void importAudioClip(const QUrl & fileUrl);
    //! The same without asking: the pattern cuts the clip.
    Q_INVOKABLE void importAudioClipToPattern(const QUrl & fileUrl);
    //! The same without asking: the audio plays on over the next patterns of the song. New patterns are
    //! added after the song, and a pattern that is played elsewhere too gives way to a copy.
    Q_INVOKABLE void importAudioClipOverPatterns(const QUrl & fileUrl);
    //! Called with the track an audio file is about to be put on. Tells whether the track can play it.
    using TrackPreparer = std::function<bool(quint64 trackIndex)>;
    void setTrackPreparer(TrackPreparer trackPreparer);

    //! Whether a clip of the current pattern has more to play after the pattern, and the song a next
    //! pattern to play it in.
    Q_INVOKABLE bool canContinueAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId) const;
    //! Lets the clip play on over the next patterns, as importAudioClipOverPatterns() does.
    Q_INVOKABLE void continueAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);

    //! Deletes a clip of the current pattern.
    Q_INVOKABLE void deleteAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);

    //! Takes a clip of the current pattern to be pasted.
    Q_INVOKABLE void copyAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    Q_INVOKABLE void cutAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    //! Puts the copied clip on the column the cursor is on. It starts on the line of the cursor, as
    //! much after the line as the copied one does. Replaces what it overlaps.
    Q_INVOKABLE void pasteAudioClip();
    bool hasClipToPaste() const;

    //! Moves a clip of the current pattern to the line of the cursor, as much after the line as it was.
    Q_INVOKABLE void moveAudioClipToCursor(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    //! Starts to nudge the audio of a clip of the current pattern, in every clip of the same file.
    Q_INVOKABLE void beginAudioClipNudge(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    //! Shows the audio as much later, or earlier when negative, than where it is in the song. Nothing
    //! changes in the song before the end.
    Q_INVOKABLE void showAudioClipNudge(int milliseconds);
    //! Leaves the audio where it is shown, as one step to undo.
    Q_INVOKABLE void endAudioClipNudge();
    Q_INVOKABLE void cancelAudioClipNudge();
    //! Trims the silence off both ends of a clip, its audio staying where it is.
    Q_INVOKABLE void autoTrimAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);

    //! Brings a recording to a common level: every clip of the same file gets the same gain, from the
    //! loudest of what they play, so that the parts of a take stay even.
    Q_INVOKABLE void normalizeAudioClip(quint64 trackIndex, quint64 columnIndex, quint64 clipId);
    //! What the level dialog shows: gainTenths, fadeInMs, fadeOutMs, durationMs and whether the
    //! recording has other clips as hasOtherClips, and all of them the same gain as hasOneGain. Empty
    //! if there is no such clip.
    Q_INVOKABLE QVariantMap audioClipLevels(quint64 trackIndex, quint64 columnIndex, quint64 clipId) const;
    //! @p allClips gives the gain to every clip of the same file. The fades are for the one clip only.
    Q_INVOKABLE void setAudioClipLevels(quint64 trackIndex, quint64 columnIndex, quint64 clipId, int gainTenths, bool allClips, int fadeInMs, int fadeOutMs);
    Q_INVOKABLE int minGainTenths() const;
    Q_INVOKABLE int maxGainTenths() const;

    //! Takes hold of a clip of the current pattern. @p part is the ordinal of an AudioClipPart.
    Q_INVOKABLE void beginAudioClipDrag(quint64 trackIndex, quint64 columnIndex, quint64 clipId, int part);
    //! Shows the clip @p lines from where the drag began. Nothing changes in the song before the end.
    Q_INVOKABLE void dragAudioClip(double lines, bool free);
    //! Leaves the clip where it is shown, as one step to undo.
    Q_INVOKABLE void endAudioClipDrag();
    Q_INVOKABLE void cancelAudioClipDrag();

    using ColumnAudioClips = std::vector<std::pair<ColumnAddress, AudioClipList>>;
    //! Shows @p columns, all of one track and column, in the place of what the song has on them while
    //! the file is recorded. @p newPeaks is what its waveform has grown by.
    void showRecording(const std::string & filePath, const WaveformPeakList & newPeaks, ColumnAudioClips columns);
    //! Shows what the song has again. Ignores files that are not being shown.
    void endRecording(const std::string & filePath);
    void endRecording();

    //! The clips of a column as they are to be drawn, a drag, a nudge or a recording included.
    AudioClipList shownAudioClips(ColumnAddress columnAddress) const;

    //! How high a meter is to show the audio the song plays on a line, from 0 to 1 over the range of
    //! the mixer's meters. @p mixerGain is the gain of the column and its track. 0 without audio, or
    //! while its waveform is not read yet.
    Q_INVOKABLE double audioMeterLevel(quint64 patternIndex, quint64 trackIndex, quint64 columnIndex, quint64 line, double mixerGain);

signals:
    void shownAudioClipsChanged();
    //! Only for the clips of one column, in any of the patterns
    void recordingShown(quint64 trackIndex, quint64 columnIndex);
    void hasClipToPasteChanged();
    void waveformsChanged();
    void importLengthQuestionRequested(QUrl fileUrl, QString text);
    void errorTextRequested(QString text);

private:
    //! Tells of the clips whose audio is gone, each file once per song. @p message says what it means.
    void reportMissingFiles(const QString & message);

    AudioClipTiming timing() const;
    //! The whole file as a clip at the cursor, or nothing, with an error, if it cannot be read
    std::optional<AudioClip> clipAtCursor(const QUrl & fileUrl);
    static std::optional<AudioClip> readAudioClip(const QString & filePath);
    void forgetWaveform(const std::string & filePath);
    bool prepareTrack(quint64 trackIndex) const;
    ColumnAddress cursorColumnAddress() const;

    //! Where a clip of the current pattern goes when it plays on over the next ones
    struct Continuation
    {
        PatternPositionList positions;
        std::vector<EditorService::NewPattern> newPatterns;
        //! How many of the new ones make the song longer
        int addedCount { 0 };
    };

    //! Nothing if the song does not play the pattern, or cannot be made long enough
    std::optional<Continuation> continuation(const AudioClip & clip) const;
    //! The first position from the current one on, or else any, that plays the current pattern
    std::optional<quint64> currentPatternPosition() const;
    //! False, with an error, if the song cannot be made long enough
    bool placeOverPatterns(ColumnAddress columnAddress, const AudioClip & clip);
    static WaveformS readWaveform(const std::string & filePath, const std::atomic_bool & cancelled);

    void setClipToPaste(std::optional<AudioClip> clip);

    ColumnAddress currentColumnAddress(quint64 trackIndex, quint64 columnIndex) const;
    std::optional<AudioClip> findAudioClip(ColumnAddress columnAddress, quint64 clipId) const;
    size_t patternTicks(quint64 patternIndex) const;
    //! The clips of the column with @p clip in the place of the one with its id.
    AudioClipList withAudioClip(ColumnAddress columnAddress, const AudioClip & clip) const;

    //! The clips of every column that has a clip of the file
    ColumnAudioClips columnsWithFile(const std::string & filePath) const;
    //! The same with the audio of the file played later
    ColumnAudioClips nudgedColumns(const std::string & filePath, int milliseconds) const;

    using AudioBlockHandler = std::function<void(std::span<const float> samples, size_t channelCount, int64_t position)>;
    //! Hands a file over a block at a time. False if it cannot be read.
    static bool readAudioFile(const std::string & filePath, const AudioBlockHandler & handler);
    //! The part of a block that @p clip plays
    static std::span<const float> partInClip(const AudioClip & clip, std::span<const float> samples, size_t channelCount, int64_t position);

    //! What is heard of a clip, in frames from its start, or nothing if it is silent or cannot be read
    static std::optional<SoundRange> findSoundInClip(const AudioClip & clip);

    struct Drag
    {
        ColumnAddress columnAddress;
        AudioClip clip;
        AudioClipPart part { AudioClipPart::Body };
        std::optional<uint64_t> fileFrameCount;
        AudioClipList shownClips;
    };

    std::optional<Drag> m_drag;

    struct Nudge
    {
        std::string filePath;
        int milliseconds { 0 };
        ColumnAudioClips shownColumns;
    };

    std::optional<Nudge> m_nudge;

    struct Recording
    {
        std::string filePath;
        ColumnAudioClips columns;
        std::shared_ptr<Waveform> waveform;
    };

    std::optional<Recording> m_recording;

    EditorServiceS m_editorService;
    TrackPreparer m_trackPreparer;

    std::optional<AudioClip> m_clipToPaste;

    std::set<QString> m_reportedMissingFiles;

    //! Empty for a file that is being read
    std::map<std::string, WaveformS> m_waveforms;
    //! Drawn until the finished file has been read
    std::map<std::string, WaveformS> m_recordedWaveforms;
    std::atomic_bool m_cancelled { false };
    QThreadPool m_threadPool;
};

} // namespace noteahead

#endif // AUDIO_CLIP_SERVICE_HPP
