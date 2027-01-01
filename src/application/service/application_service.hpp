// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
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

#ifndef APPLICATION_SERVICE_HPP
#define APPLICATION_SERVICE_HPP

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "../../domain/midi/midi_import_mode.hpp"
#include "../../domain/tracker/arpeggiator.hpp"
#include "../../infra/midi/export/midi_exporter.hpp"

namespace noteahead {

class ColumnSettings;
class EditorService;
class Instrument;
class MidiNoteData;
class PlayerService;
class RecentFilesManager;
class StateMachine;

class ApplicationService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool editMode READ editMode WRITE setEditMode NOTIFY editModeChanged)
    Q_PROPERTY(QString samplerDeviceName READ samplerDeviceName CONSTANT)
    Q_PROPERTY(QString synthDeviceName READ synthDeviceName CONSTANT)
    Q_PROPERTY(QString wavetableSynthDeviceName READ wavetableSynthDeviceName CONSTANT)
    Q_PROPERTY(QString fmSynthDeviceName READ fmSynthDeviceName CONSTANT)
    Q_PROPERTY(QString juSynthDeviceName READ juSynthDeviceName CONSTANT)
    Q_PROPERTY(QString bassSynthDeviceName READ bassSynthDeviceName CONSTANT)
    Q_PROPERTY(QString drumSynthDeviceName READ drumSynthDeviceName CONSTANT)
    Q_PROPERTY(QString drumSynthV2DeviceName READ drumSynthV2DeviceName CONSTANT)
    Q_PROPERTY(QString fmDrumsDeviceName READ fmDrumsDeviceName CONSTANT)
    Q_PROPERTY(QString lfoDeviceName READ lfoDeviceName CONSTANT)
    Q_PROPERTY(QString xyPadDeviceName READ xyPadDeviceName CONSTANT)
    //! Where --screenshots writes the screenshot tour, or empty for a normal run.
    Q_PROPERTY(QString screenshotDirectory READ screenshotDirectory CONSTANT)
    Q_PROPERTY(QString pianoSynthDeviceName READ pianoSynthDeviceName CONSTANT)
    Q_PROPERTY(QString pianoSynthV2DeviceName READ pianoSynthV2DeviceName CONSTANT)
    Q_PROPERTY(QString pianoSynthV3DeviceName READ pianoSynthV3DeviceName CONSTANT)
    Q_PROPERTY(QString kick808DeviceName READ kick808DeviceName CONSTANT)
    Q_PROPERTY(QString stringVoiceDeviceName READ stringVoiceDeviceName CONSTANT)
    Q_PROPERTY(QString stringVoiceV2DeviceName READ stringVoiceV2DeviceName CONSTANT)
    Q_PROPERTY(QString stringVoiceV3DeviceName READ stringVoiceV3DeviceName CONSTANT)
    Q_PROPERTY(QString speechDeviceName READ speechDeviceName CONSTANT)
    Q_PROPERTY(QString noiseFxDeviceName READ noiseFxDeviceName CONSTANT)
    Q_PROPERTY(QString stringEnsembleDeviceName READ stringEnsembleDeviceName CONSTANT)

public:
    ApplicationService();

    ~ApplicationService() override;

    Q_INVOKABLE QString applicationName() const;
    Q_INVOKABLE QString applicationVersion() const;
    //! With the build's Git commit, e.g. "13.0.0-e39e56a2"
    Q_INVOKABLE QString applicationVersionWithCommit() const;
    Q_INVOKABLE QString copyright() const;
    Q_INVOKABLE QString deviceSettingsExtension() const;
    Q_INVOKABLE QString effectSettingsExtension() const;
    Q_INVOKABLE QString effectRackSettingsExtension() const;
    Q_INVOKABLE QString fileFormatExtension() const;
    Q_INVOKABLE QString midiFileExtension() const;
    Q_INVOKABLE bool isMidiFile(const QString & filePath) const;
    Q_INVOKABLE QString license() const;

    //! The bundled CHANGELOG from the first released version onwards.
    //!
    //! The unreleased section on top is what the maintainer is still working on, so it is stripped:
    //! What's New is about what shipped. Empty when nothing has been released yet.
    Q_INVOKABLE QString changeLog() const;
    //! Exposed for testing the stripping rule without going through the bundled resource.
    static QString stripUnreleasedSection(const QString & changeLog);
    Q_INVOKABLE QString webSiteUrl() const;
    Q_INVOKABLE QString samplerDeviceName() const;
    Q_INVOKABLE QString synthDeviceName() const;
    Q_INVOKABLE QString wavetableSynthDeviceName() const;
    Q_INVOKABLE QString fmSynthDeviceName() const;
    Q_INVOKABLE QString juSynthDeviceName() const;
    Q_INVOKABLE QString bassSynthDeviceName() const;
    Q_INVOKABLE QString drumSynthDeviceName() const;
    Q_INVOKABLE QString drumSynthV2DeviceName() const;
    Q_INVOKABLE QString fmDrumsDeviceName() const;
    Q_INVOKABLE QString lfoDeviceName() const;
    Q_INVOKABLE QString xyPadDeviceName() const;

    QString screenshotDirectory() const;
    void setScreenshotDirectory(QString directory);
    //! Writes what the main window shows, open dialogs included, to @p name .png in the screenshot
    //! directory. For the screenshot tour that reviews UI changes.
    Q_INVOKABLE bool saveScreenshot(const QString & name) const;
    //! Closes every dialog the main window has open. For the screenshot tour, which opens them one
    //! after another: popups are not among a window's QML data, so QML cannot find them to close.
    Q_INVOKABLE int closeAllPopups() const;
    Q_INVOKABLE QString pianoSynthDeviceName() const;
    Q_INVOKABLE QString pianoSynthV2DeviceName() const;
    Q_INVOKABLE QString pianoSynthV3DeviceName() const;
    Q_INVOKABLE QString kick808DeviceName() const;
    Q_INVOKABLE QString stringVoiceDeviceName() const;
    Q_INVOKABLE QString stringVoiceV2DeviceName() const;
    Q_INVOKABLE QString stringVoiceV3DeviceName() const;
    Q_INVOKABLE QString speechDeviceName() const;
    Q_INVOKABLE QString noiseFxDeviceName() const;
    Q_INVOKABLE QString stringEnsembleDeviceName() const;

    Q_INVOKABLE QStringList recentFiles() const;
    Q_INVOKABLE void addRecentFile(QString filePath);
    Q_INVOKABLE QString selectedFile() const;
    Q_INVOKABLE QString lastImportDirectory() const;
    Q_INVOKABLE void setLastImportDirectory(QString directory);

    Q_INVOKABLE QString lastEffectImportDirectory() const;
    Q_INVOKABLE void setLastEffectImportDirectory(QUrl url);

    Q_INVOKABLE QString lastEffectExportDirectory() const;
    Q_INVOKABLE void setLastEffectExportDirectory(QUrl url);

    Q_INVOKABLE QString defaultDeviceFileName(const QString & deviceName) const;
    Q_INVOKABLE QString defaultEffectFileName(const QString & effectType) const;
    Q_INVOKABLE QString defaultEffectRackFileName(const QString & rackName) const;

    Q_INVOKABLE QUrl fromLocalFile(const QString & localPath) const;

    Q_INVOKABLE void acceptUnsavedChangesDialog();

    Q_INVOKABLE void applyAllTrackSettings();

    Q_INVOKABLE void cancelOpenProject();
    Q_INVOKABLE void cancelRecentFileDialog();
    Q_INVOKABLE void cancelSaveProjectAs();

    Q_INVOKABLE void discardUnsavedChangesDialog();

    Q_INVOKABLE void openProject(QUrl url);
    Q_INVOKABLE void openRecentProject(QString filePath);

    Q_INVOKABLE void rejectUnsavedChangesDialog();

    //! An instrument being edited, and the track it is for
    struct EditedInstrument
    {
        quint64 trackIndex { 0 };
        std::shared_ptr<Instrument> instrument;
    };

    using EditedInstrumentProvider = std::function<std::optional<EditedInstrument>()>;
    //! Gives the instrument of the Track Settings dialog while it is open, so that it can be played
    //! before it is saved.
    void setEditedInstrumentProvider(EditedInstrumentProvider provider);
    //! What a MIDI controller plays: the instrument being edited, or the one of the cursor's track
    std::shared_ptr<Instrument> liveInstrument() const;

    Q_INVOKABLE void requestAllNotesOff();
    Q_INVOKABLE void stopAllLiveNotes();
    Q_INVOKABLE virtual void requestLiveMidiNoteOff(quint8 note);
    Q_INVOKABLE virtual void requestLiveMidiNoteOn(quint8 note, quint8 velocity);
    Q_INVOKABLE virtual void requestLiveNoteOff(quint8 key, quint8 octave);
    Q_INVOKABLE virtual void requestLiveNoteOffAtCurrentPosition();
    Q_INVOKABLE virtual void requestLiveNoteOn(quint8 key, quint8 octave, quint8 velocity);
    Q_INVOKABLE virtual void requestLiveNoteOnAtCurrentPosition();

    Q_INVOKABLE void requestInstrumentReset();

    Q_INVOKABLE void requestNewProject();
    Q_INVOKABLE void requestOpenProject();
    Q_INVOKABLE void requestOpenExample();
    //! Opens the embedded template @p name, e.g. "Template-EDM", as a new unnamed song.
    Q_INVOKABLE void requestOpenTemplate(QString name);
    //! The resource path of the template last asked for.
    QString requestedTemplatePath() const;
    Q_INVOKABLE void requestQuit();

    Q_INVOKABLE void requestRecentFilesDialog();
    Q_INVOKABLE void requestDeviceRackDialog();
    Q_INVOKABLE void requestMasterEffectsDialog();
    Q_INVOKABLE void requestSaveProject();
    Q_INVOKABLE void requestSaveProjectAs();
    Q_INVOKABLE void requestSaveProjectAsTemplate();
    Q_INVOKABLE void saveProjectAs(QUrl url);
    Q_INVOKABLE void saveProjectAsTemplate(QUrl url);

    Q_INVOKABLE void requestMidiExportDialog();
    Q_INVOKABLE void exportMidiFile(QUrl url, quint64 startPosition, quint64 endPosition, bool exportBank, bool exportProgramChange, bool exportMidiCc, bool exportPitchBend, bool forceDrumChannel10, bool autoAssignChannels);

    Q_INVOKABLE void requestAudioRenderDialog();

    Q_INVOKABLE void requestMidiImportDialog();
    Q_INVOKABLE void importMidiFile(QUrl url, int importMode, int patternLength, bool quantizeNoteOn, bool quantizeNoteOff, bool connectMidiPorts);

    Q_INVOKABLE virtual bool editMode() const;
    Q_INVOKABLE virtual void setEditMode(bool editMode);
    Q_INVOKABLE virtual void toggleEditMode();

    Q_INVOKABLE QString initialFilePath() const;
    void setInitialFilePath(QString initialFilePath);

    void requestUnsavedChangesDialog();
    Q_INVOKABLE void requestOpenDialog();
    Q_INVOKABLE void requestSaveAsDialog();
    void requestSaveAsTemplateDialog();

    Q_INVOKABLE void requestAlertDialog(QString text);
    Q_INVOKABLE void requestLoudnessReportDialog(QString text);
    Q_INVOKABLE void requestStatusText(QString text);

    using RecentFilesManagerS = std::shared_ptr<RecentFilesManager>;
    void setRecentFilesManager(RecentFilesManagerS recentFilesManager);

    using StateMachineS = std::shared_ptr<StateMachine>;
    void setStateMachine(StateMachineS stateMachine);

    using EditorServiceS = std::shared_ptr<EditorService>;
    void setEditorService(EditorServiceS editorService);

    using PlayerServiceS = std::shared_ptr<PlayerService>;
    void setPlayerService(PlayerServiceS playerService);

    using InstrumentS = std::shared_ptr<Instrument>;

    using MidiNoteDataCR = const MidiNoteData &;

signals:
    void editModeChanged(bool editMode);

    void applyAllTrackSettingsRequested();

    void allNotesOffRequested();
    void liveNoteOnAtCurrentPositionRequested(InstrumentS instrument);
    void liveNoteOffAtCurrentPositionRequested(InstrumentS instrument);
    void liveNoteOnRequested(InstrumentS instrument, MidiNoteDataCR data);
    void liveNoteOffRequested(InstrumentS instrument, MidiNoteDataCR data);

    void unsavedChangesDialogRequested();
    void openDialogRequested();

    void quitRequested();

    void recentFilesDialogRequested();
    void deviceRackDialogRequested();
    void masterEffectsDialogRequested();

    void saveAsDialogRequested();
    void saveAsTemplateDialogRequested();
    void audioRenderDialogRequested();
    void midiExportDialogRequested();
    void midiExportRequested(QString fileName, quint64 startPosition, quint64 endPosition, MidiExportOptions options);

    void midiImportDialogRequested();
    void midiImportRequested(QString fileName, MidiImportMode importMode, int patternLength, bool quantizeNoteOn, bool quantizeNoteOff, bool connectMidiPorts);

    void alertDialogRequested(QString message);
    void loudnessReportDialogRequested(QString message);
    void statusTextRequested(QString message);

private:
    RecentFilesManagerS m_recentFilesManager;

    StateMachineS m_stateMachine;

    EditorServiceS m_editorService;

    PlayerServiceS m_playerService;

    QString m_initialFilePath;
    QString m_screenshotDirectory;

    bool m_editMode = false;
    QString m_requestedTemplatePath;

    EditedInstrumentProvider m_editedInstrumentProvider;
    std::optional<EditedInstrument> editedInstrument() const;
    //! Settings of the cursor's column, or none if it is another track's instrument that is played
    std::shared_ptr<ColumnSettings> liveColumnSettings() const;

    struct ActiveLiveNote
    {
        InstrumentS instrument;
        std::vector<uint8_t> soundingNotes;
        std::vector<QTimer *> delayedTimers;
        QTimer * arpeggiatorTimer { nullptr };
        std::vector<Arpeggiator::NoteInfo> arpeggioSequence;
        size_t currentArpIndex { 0 };
    };

    std::unordered_map<uint8_t, ActiveLiveNote> m_activeLiveNotes;
    //! The note started at the cursor, stopped by note rather than by what is under the cursor on
    //! release: typing a velocity scrolls on before the key comes up.
    std::optional<uint8_t> m_livePositionNote;
};

} // namespace noteahead

#endif // APPLICATION_SERVICE_HPP
