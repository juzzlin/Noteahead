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

#ifndef DEVICE_SERVICE_HPP
#define DEVICE_SERVICE_HPP

#include "../../domain/devices/device.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/tracker/parameter_automation.hpp"
#include "../../infra/audio/backend/audio_file_reader.hpp"
#include "../../plugins/devices/synth/synth_presets.hpp"

#include <QObject>
#include <QStringList>
#include <QVariantList>

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace noteahead {

class AudioClipLibrary;
class AudioEngine;
class AudioFileReader;
class DataService;
class Instrument;
class MidiCcData;
class ParameterData;
class ProjectReader;
class ProjectWriter;
class SynthDevice;

struct AudioClipEventData;

class DeviceService : public QObject
{
    Q_OBJECT

public:
    using AudioEngineS = std::shared_ptr<AudioEngine>;
    using DataServiceS = std::shared_ptr<DataService>;
    explicit DeviceService(AudioEngineS audioEngine, DataServiceS dataService, QObject * parent = nullptr);
    ~DeviceService() override;

    using DeviceS = std::shared_ptr<Device>;
    void setDevice(size_t slotIndex, DeviceS device);

    //! The channel strip a device added to an empty slot starts with. Set from the settings; these
    //! are the settings' own defaults: the console order, inserts before the fader and the sends
    //! after it.
    struct NewDeviceDefaults
    {
        Device::FaderPosition faderPosition = Device::FaderPosition::PostInserts;
        Device::SendTap sendTap = Device::SendTap::PostFader;
    };

    void setNewDeviceDefaults(NewDeviceDefaults defaults);
    NewDeviceDefaults newDeviceDefaults() const;

    //! Puts a device the user has just added into a slot, set up with newDeviceDefaults().
    //!
    //! Only the user adding a device goes through here. A loaded project or imported device keeps
    //! the channel strip it was saved with, so the defaults never change an existing song.
    void addDevice(size_t slotIndex, DeviceS device);
    //! Swaps the instrument in a slot while keeping everything the slot carries around it: the
    //! insert effects, the sends and the mixer settings, all adopted from the outgoing device.
    //!
    //! The slot never falls empty, so SubMixer membership -- which is by slot index -- survives on
    //! both sides. Falls back to addDevice() when the slot was empty to begin with.
    void replaceDevice(size_t slotIndex, DeviceS device);
    void clearDevice(size_t slotIndex);

    //! The slot the rack draws at @p position.
    //!
    //! The devices never move: the rack only draws its slots in an order of its own. Everything
    //! that names a slot -- a track's port, a side-chain source, a SubMixer member, the device's
    //! own name -- keeps naming the same device however the rack is reordered.
    size_t slotAt(size_t position) const;
    //! Where the rack draws @p slotIndex. The inverse of slotAt().
    size_t positionOf(size_t slotIndex) const;
    //! Draws @p slotIndex at @p position, shifting the slots in between by one.
    void moveSlot(size_t slotIndex, size_t position);

    virtual DeviceS device(size_t slotIndex) const;
    virtual DeviceS device(const std::string & name) const;
    //! How many modulation slots in the rack -- LFOs, pad axes -- are aimed at @p target. Over one,
    //! their offsets add up, which the dialogs warn about.
    size_t modulationSourceCount(const ParameterAutomation::Target & target) const;

    struct ModulationMigrationSummary
    {
        size_t matched { 0 };
        size_t unmatched { 0 };
    };

    //! Counts how many modulation slots across rack ModulationSources targeting @p oldDeviceUuid
    //! can be mapped onto @p newDevice versus how many cannot.
    ModulationMigrationSummary inspectDeviceModulationMigration(const std::string & oldDeviceUuid, const Device & newDevice) const;
    //! Retargets all matching modulation slots aimed at @p oldDeviceUuid onto @p newDevice.
    size_t retargetDeviceModulations(const std::string & oldDeviceUuid, const Device & newDevice);

    //! Up to @p count of @p candidates, the parameters of @p owner a source can be aimed at, for a
    //! source to take next: the owner's modulationPriority() first and the rest in the order given,
    //! leaving out what a modulation source already moves. Short of free ones, what is left is filled
    //! from the top of that order. @p ignored are targets about to be let go of, which do not count
    //! as taken: the slot being re-aimed itself, say.
    std::vector<std::string> suggestedModulationParameters(ParameterAutomation::Target::Owner owner, const std::string & ownerId, const std::vector<std::string> & candidates, size_t count, const std::vector<ParameterAutomation::Target> & ignored = {}) const;
    //! The ordering and the choice of suggestedModulationParameters(), given what is taken.
    static std::vector<std::string> rankModulationParameters(const std::vector<std::string> & priority, const std::vector<std::string> & candidates, size_t count, const std::function<bool(const std::string &)> & isTaken);

    Q_INVOKABLE virtual bool isInternalDevice(const QString & portName) const;
    //! Device::uuid() of the internal device behind a port, or empty for any other port. What lets
    //! the automation dialog open on the device the track plays.
    Q_INVOKABLE QString deviceUuidForPort(const QString & portName) const;
    //! What a note plays on the device at the port, when its notes choose a sound rather than a
    //! pitch. Nothing for a pitch, an empty pad or a port no internal device is at.
    virtual std::optional<std::string> noteSoundName(const QString & portName, uint8_t note) const;
    void processMidiNoteOn(const QString & portName, uint8_t note, uint8_t velocity, std::optional<double> noteBeats = std::nullopt);
    void processMidiNoteOff(const QString & portName, uint8_t note);

    //! Frame the given moment falls on, or nothing while the engine is not rendering.
    //!
    //! Nothing can be placed in a stream that is not moving, and the caller has to be able to tell
    //! so that it can send the event the immediate way instead of holding it for a frame that will
    //! never be reached.
    std::optional<uint64_t> frameForTime(std::chrono::steady_clock::time_point time) const;
    //! The files of the samples loaded into Samplers
    std::set<QString> sampleFilePaths() const;

    //! Clicks a count-in of @p beats, the first of them at @p firstBeat. Called from the player's thread.
    void startCountInClick(std::chrono::steady_clock::time_point firstBeat, int beats);
    void stopCountInClick();

    //! How far ahead of a note's own moment it has to be handed over to land on its frame.
    //!
    //! Nothing here is guessed: it comes from what the backend is actually doing. Nothing is
    //! returned while the engine is not rendering, since there is then no timeline to be early on.
    std::optional<std::chrono::steady_clock::duration> scheduleLookahead() const;

    void scheduleMidiNoteOn(const QString & portName, uint8_t note, uint8_t velocity, uint64_t frame, std::optional<double> noteBeats = std::nullopt);
    void scheduleMidiNoteOff(const QString & portName, uint8_t note, uint64_t frame);
    void scheduleMidiCc(const QString & portName, uint8_t controller, uint8_t value, uint8_t channel, uint64_t frame);
    void scheduleMidiPitchBend(const QString & portName, uint16_t value, uint8_t channel, uint64_t frame);
    //! Drops what every device is still holding, so a stop leaves nothing queued to sound later.
    void clearScheduledEvents();

    //! Reads the files of the clips a song is about to play into memory, and lets go of all others.
    void prepareAudioClips(const std::vector<std::string> & filePaths);
    //! Starts a clip on the device behind the port, at @p frame or right away.
    void playAudioClip(const QString & portName, const AudioClipEventData & data, double gain, std::optional<uint64_t> frame, bool muted = false);
    void setAudioClipMuted(const QString & portName, size_t track, size_t column, bool muted);
    void stopAudioClips();
    void processMidiCc(const QString & portName, uint8_t controller, uint8_t value, uint8_t channel);
    void processMidiPitchBend(const QString & portName, uint16_t value, uint8_t channel);
    void processMidiProgramChange(const QString & portName, uint8_t program, uint8_t channel);
    void processMidiAllNotesOff(const QString & portName);
    void processMidiAllNotesOff();
    //! Lets every device be heard whatever its Mixer mute or solo says, for a stem export: see
    //! Device::setMuteBypassed().
    void setDeviceMutesBypassed(bool bypassed);

    //! True if any populated audio-producing device currently has Mixer solo enabled.
    bool hasSoloedDevices() const;
    //! Evaluates whether @p slotIndex is currently silenced by active Mixer solo rules.
    bool isDeviceSoloSilenced(size_t slotIndex) const;
    //! Clears Mixer solo on all devices. Returns true if any device changed state.
    bool clearAllDeviceSolos();
    //! Right-click toggle on M / S matching MixerService::invertMutedTracks / invertSoloedTracks.
    bool invertDeviceMute(size_t slotIndex);
    bool invertDeviceSolo(size_t slotIndex);

    //! Whether any internal device counts the notes it is given, and so needs placing when playback
    //! starts from somewhere other than the beginning. Asked first so that a song with nothing of
    //! the kind in it does not pay for the render that answering would otherwise need.
    bool anyWantsNoteIndexSeek() const;
    //! Places the device on @p portName as though it had already been given @p noteIndex notes.
    void seekToNoteIndex(const QString & portName, size_t noteIndex);

    //! Applies an instrument's patch to the internal device it plays through, as a program change.
    //! Bank select is left out on purpose: an internal device has no banks to select from.
    void applyInstrumentPatch(const Instrument & instrument);

    //! Applies an instrument's MIDI CC settings, preceded by a reset so a controller dropped from
    //! the settings stops affecting the device rather than lingering at its last value.
    //!
    //! Kept apart from the patch because the reset is not free: it drops whatever automation is in
    //! effect, which is right when the settings are being applied and wrong for a bare patch change.
    void applyInstrumentMidiCcSettings(const Instrument & instrument);

    //! Both of the above, in the order the wire would carry them. What a render applies before its
    //! first tick, so that an export starts from the same place playback does.
    void applyInstrumentSettings(const Instrument & instrument);

    //! Hands every device back its authored values after playback.
    //!
    //! MIDI CC -- from automations, from a controller, from a track's instrument settings -- writes
    //! only the live layer of a parameter, so this is what makes the panels and the sound return to
    //! the patch once the transport stops. Devices also do it themselves on CC 121; this is the
    //! sweep for everything the message never reached. Effects driven by a parameter automation
    //! go back to their authored values here too.
    void clearAutomation();

    using InternalDeviceNames = std::vector<std::string>;
    virtual InternalDeviceNames internalDeviceNames() const;

    //! Add a device slot to a SubMixer's member list.
    //!
    //! Fails if either slot is empty, if the target is not a SubMixer, or if the addition would
    //! create a cycle. A device can only belong to one SubMixer, so it is removed from any other
    //! first -- otherwise it would be summed twice and heard twice.
    //! Whether addSubMixerMember() would succeed. The UI asks rather than reimplementing the
    //! rules, so a greyed-out entry always matches what the service would actually do.
    Q_INVOKABLE bool canAddSubMixerMember(int subMixerSlot, int memberSlot) const;
    Q_INVOKABLE bool addSubMixerMember(int subMixerSlot, int memberSlot);
    Q_INVOKABLE bool removeSubMixerMember(int subMixerSlot, int memberSlot);
    Q_INVOKABLE QVariantList subMixerMembers(int subMixerSlot) const;
    //! Slot of the SubMixer that claims this device, or -1 when it goes straight to the master.
    Q_INVOKABLE int subMixerOwningSlot(int memberSlot) const;

    Q_INVOKABLE virtual QStringList internalDeviceNamesQt() const;

    Q_INVOKABLE virtual QStringList categories() const;
    Q_INVOKABLE virtual QStringList devicesByCategory(const QString & category) const;

    void setProjectPath(const std::string & projectPath);

    void serializeToXml(ProjectWriter & writer);
    void deserializeFromXml(ProjectReader & reader);

    //! The engine, for callers that need its whole-callback load meter.
    AudioEngineS audioEngine() const;

    using SamplerAudioFileReaderFactory = std::function<std::unique_ptr<AudioFileReader>()>;
    void setSamplerAudioFileReaderFactory(SamplerAudioFileReaderFactory factory);

    Q_INVOKABLE bool exportDeviceSettings(int slotIndex, const QString & filePath) const;
    bool exportDeviceSettings(int slotIndex, ProjectWriter & writer) const;

    Q_INVOKABLE bool importDeviceSettings(int slotIndex, const QString & filePath);
    bool importDeviceSettings(int slotIndex, ProjectReader & reader);

    //! Duplicate the device in sourceSlot into targetSlot (in-memory clone). Returns false if the
    //! source slot is empty or source and target are the same slot.
    bool copyDevice(int sourceSlot, int targetSlot);

    struct DeviceTypeInfo
    {
        QString typeId;
        QString typeName;
    };

    DeviceTypeInfo peekDeviceTypeInfo(const QString & filePath) const;
    DeviceTypeInfo peekDeviceTypeInfo(ProjectReader & reader) const;

    std::map<QString, QString> getFilesToEmbed() const;

    //! Writes out every sampler pad whose audio is ephemeral, for the samplers that are not
    //! embedding. Called before a save, while the audio is still there to copy.
    void materializeEphemeralSamples();

    void reset();

    //! Clear every LUFS meter in the master racks and in the devices' insert racks, so that an
    //! integrated reading covers the take about to play rather than everything heard since startup.
    void resetLoudnessMeters();

    EffectRack & sendEffectRack();
    EffectRack & insertEffectRack();
    //! How late the master inserts make the whole mix at @p sampleRate, which a render takes back
    //! out. Latency anywhere else -- a track's own rack, a send -- only puts that part late against
    //! the rest, and nothing can take that out of a mix after the fact.
    size_t masterLatencyFrames(double sampleRate);

    //! The effects a send bus runs after its own effect. See AudioEngine::sendChainRack().
    EffectRack & sendChainRack(size_t busIndex);
    size_t sendChainRackCount() const;

    //! Where an effect sits, for anything that has to name it to a person.
    struct EffectLocation
    {
        enum class Rack
        {
            //! A device's insert rack.
            DeviceInsert,
            //! One of the racks a device keeps per voice or per pad. rackIndex counts them from 0.
            DeviceVoice,
            MasterInsert,
            //! A send bus's own effect. rackIndex is the bus.
            Send,
            //! The chain after a send bus's effect. rackIndex is the bus.
            SendChain
        };

        std::shared_ptr<Effect> effect;
        Rack rack = Rack::DeviceInsert;
        //! The device slot, for the two device racks.
        size_t deviceSlot = 0;
        std::string deviceTypeName;
        size_t rackIndex = 0;
        //! The effect's slot within its rack.
        size_t effectSlot = 0;
    };

    //! Every effect in the project and where it sits: device racks in slot order, then the master
    //! inserts, then each send bus with its chain.
    using EffectLocationList = std::vector<EffectLocation>;
    EffectLocationList effectLocations() const;

    //! The effect with the given id, wherever it sits: a device's own racks, the master inserts, a
    //! send bus or a send chain. Nothing when no effect in the project has that id. See Effect::id().
    std::shared_ptr<Effect> findEffect(const std::string & id) const;

    //! The device with the given uuid, whichever slot it is in. See Device::uuid().
    DeviceS findDevice(const std::string & uuid) const;

    //! Hands a parameter automation step to the audio thread, to take effect at @p frame or, with
    //! no frame, at the start of the next block. See AudioEngine::scheduleParameterChange().
    void scheduleParameterChange(const ParameterData & data, std::optional<uint64_t> frame);
    //! Takes a side-chain's CC 7 to an internal device as a relative automation of its Fader, so
    //! that the duck scales the Fader instead of overwriting it, and the knob stays where it was
    //! set. False when @p data is anything else, which is then sent as the CC it is.
    bool scheduleSideChainCc(const QString & portName, const MidiCcData & data, std::optional<uint64_t> frame);
    //! Tells whatever shows the target that an automation will move it @p delay from now. Only for
    //! live playback: the audio thread that applies the change must not signal anything, and a
    //! render moves values far faster than anything could be shown.
    void notifyParameterAutomation(const ParameterData & data, std::chrono::milliseconds delay);

signals:
    void dataChanged();

    //! A hand went on pad @p pad of the XY pad device with uuid @p deviceUuid, in any view of it.
    void xyPadPressed(QString deviceUuid, int pad);

    //! An automation will move a parameter of @p target @p delayMs from now. The target is only an
    //! identity to compare against, never to be followed: it may be gone by the time this arrives.
    //! Zero means every target, as when playback stops and automation lets go of them all.
    void parameterAutomationScheduled(quintptr target, qint64 delayMs);

    //! Samples a project referenced but could not be read, by the path that was looked in. The
    //! project itself loaded: this is what the pads are missing, not a failure to open the song.
    void samplesMissing(QStringList paths);

    //! Devices this version does not know about, one description per slot. Their settings are held
    //! and written back on save, so the project can be opened here without losing them.
    void unknownDevicesFound(QStringList descriptions);

private:
    bool importDeviceSettingsFromXml(int slotIndex, const QString & xml);

    //! Whether routing memberSlot into subMixerSlot would close a loop, walking the membership
    //! chain upwards. The audio engine tolerates cycles by dumping them into a trailing layer, but
    //! the result is meaningless, so they are rejected here instead.
    bool wouldCreateCycle(size_t subMixerSlot, size_t memberSlot) const;
    //! Drops member slots that no longer hold a device, so a deleted device cannot leave a
    //! SubMixer silently claiming an empty slot.
    void pruneSubMixerMembers();

    DeviceService::DeviceS getDevice(std::string name, std::string typeId);

    //! The XML of devices no registered type could be made from, by slot.
    //!
    //! A project saved by a newer version, or by one with a device this build was not compiled
    //! with, used to lose that device the moment it was saved again: it could not be created, so
    //! nothing held the slot and nothing wrote it back. Keeping the element verbatim makes opening
    //! and saving a project here harmless to whatever it carries that this version cannot show.
    std::map<size_t, QString> m_unknownDevices;

    NewDeviceDefaults m_newDeviceDefaults;

    //! Slots in the order the rack draws them. See slotAt().
    using SlotOrder = std::vector<size_t>;
    SlotOrder m_slotOrder;
    void readSlotOrder(ProjectReader & reader);

    //! Slot a MIDI port name addresses, or nothing when the name is not "<prefix> <n>".
    std::optional<size_t> slotFromPortName(const QString & portName) const;

    //! The device a MIDI port addresses, resolved from the cache below.
    DeviceS deviceForPort(const QString & portName) const;

    void cacheDevice(size_t slotIndex, DeviceS device);
    void clearDeviceCache();

    std::shared_ptr<SynthDevice> findFirstSynthDevice() const;

    void serializeDevices(ProjectWriter & writer) const;
    void serializeMasterEffects(ProjectWriter & writer) const;
    void serializeSendEffects(ProjectWriter & writer) const;
    void serializeSendChains(ProjectWriter & writer) const;
    void serializeReverbSends(ProjectWriter & writer) const;

    void deserializeDevice(ProjectReader & reader);
    void deserializeMasterEffects(ProjectReader & reader);
    void deserializeSendEffects(ProjectReader & reader);
    void deserializeSendChains(ProjectReader & reader);
    void deserializeEffectSend(ProjectReader & reader);
    float legacyPresetParameterValue(ProjectReader & reader, const std::string & paramName, const QString & xmlValue) const;

    AudioEngineS m_audioEngine;
    std::unique_ptr<AudioClipLibrary> m_audioClipLibrary;
    DataServiceS m_dataService;

    //! The devices by slot, kept in step with the engine's own map.
    //!
    //! The playback thread resolves a device for every note it sends, and AudioEngine::device()
    //! takes the very mutex that AudioEngine::process() holds for the whole audio callback. That
    //! made every note wait for however much of the current buffer was left to compute -- up to a
    //! whole burst of them on a backend that delivers callbacks back to back -- which is heard as
    //! timing jitter even with the CPU nowhere near saturated. The cache is written only when a
    //! slot changes, and its lock is never held across audio work.
    //!
    //! DeviceService is the only writer of the engine's device map, so the two cannot drift.
    mutable std::mutex m_deviceCacheMutex;
    std::vector<DeviceS> m_deviceCache;

    //! Held rather than fetched per note: Constants::internalDevicePortPrefix() returns by value,
    //! and building that QString is exactly the kind of work this path exists to avoid.
    const QString m_internalDevicePortPrefix;
    std::string m_projectPath;
    SamplerAudioFileReaderFactory m_samplerAudioFileReaderFactory;
};

} // namespace noteahead

#endif // DEVICE_SERVICE_HPP
