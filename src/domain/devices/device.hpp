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

#ifndef DEVICE_HPP
#define DEVICE_HPP

#include <QObject>

#include "../../common/constants/audio_keys.hpp"
#include "../dsp/audio_clip_player.hpp"
#include "../dsp/audio_context.hpp"
#include "../dsp/pan_aware_width.hpp"
#include "../effects/effect_rack.hpp"
#include "../midi/midi_mapping.hpp"
#include "../tracker/parameter_automation_target.hpp"
#include "../tracker/parameter_container.hpp"
#include "../utility/audio_scope.hpp"
#include "../utility/clip_detector.hpp"
#include "../utility/level_meter.hpp"
#include "../utility/load_meter.hpp"
#include "../utility/loudness_meter.hpp"
#include "../utility/spectrum_taps.hpp"
#include "../utility/stereo_level_meter.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace noteahead {

class ProjectReader;
class ProjectWriter;

namespace Constants {
double defaultSampleRate();
}

struct MidiCcController
{
    uint8_t number;
    std::string name;
    int minValue { 0 };
    int maxValue { 127 };
    //! MIDI note this controller belongs to, when it drives one key or pad rather than the whole
    //! device. Naming the note is left to the presentation layer, which is where note names live.
    std::optional<uint8_t> note {};
};

//! One parameter a parameter automation can drive, and what it belongs to inside its device.
struct AutomatableParameter
{
    std::string key;
    Parameter parameter;
    //! The pad it belongs to, for a device whose pads each have parameters of their own: the note the
    //! pad plays on, and what is loaded on it. Neither for one of the device's own; a name alone for a
    //! part that is named rather than played by note, a drum say.
    std::optional<uint8_t> groupNote;
    std::string groupName;
};

class Device : public QObject, public ParameterContainer, public ParameterAutomationTarget
{
    Q_OBJECT

public:
    //! Where the fader sits relative to the insert effect rack.
    //!
    //! PreInserts is how the device behaved before the channel strip existed and stays the default
    //! of a loaded device, so projects saved back then load unchanged. PostInserts is the gain-staging
    //! arrangement, and what a device added from the gallery starts with by default: Gain
    //! trims the source into the inserts and the fader only balances what comes out of them, so
    //! riding it can no longer change how hard a compressor is driven.
    enum class FaderPosition
    {
        PreInserts = 0,
        PostInserts = 1
    };

    //! Where the effect sends tap the signal. PreFader taps the insert rack's output, which puts the
    //! fader after the inserts whatever faderPosition() says. See effectiveFaderPosition().
    enum class SendTap
    {
        PostFader = 0,
        PreFader = 1
    };

    //! Which reading Gain Stage sets Gain against. Persisted as its ordinal: append only.
    enum class GainStagingMode
    {
        Peak = 0,
        Rms = 1
    };

    //! Range of the gain staging trim, in dB either way of the target.
    static constexpr double GainStagingTrimRangeDb { 6.0 };

    Device();
    virtual ~Device() override = default;

    virtual std::string name() const = 0;
    virtual std::string category() const = 0;
    virtual std::string typeName() const = 0;
    virtual std::string typeId() const = 0;

    //! Everything the automation editor can drive on this device: what the device itself offers,
    //! plus the Expression control every device has. Not virtual -- a device that overrode this
    //! could drop Expression by forgetting it; deviceMidiCcControllers() is what devices fill in.
    std::vector<MidiCcController> availableMidiCcControllers() const;

    //! The parameters the modulation wheel (CC 1) opens up, from where their knobs are set towards
    //! the top of their travel: at rest the patch plays as set. A modulation rather than an
    //! automation, so the knobs stay put and nothing of it is saved. Usually one; a drum kit names
    //! the same control on every pad. Empty for a device that takes CC 1 itself in
    //! processDeviceMidiCc(), or has no use for it.
    virtual std::vector<std::string> modulationWheelTargets() const;

    //! The user's controller mappings: each moves one parameter from a controller, ahead of whatever
    //! the device itself does with that controller. Kept with the project and in exported settings.
    using MidiMappingList = std::vector<MidiMapping>;
    MidiMappingList midiMappings() const;
    void setMidiMappings(MidiMappingList mappings);
    //! Highest CC a mapping can take: 120 and up are channel mode messages.
    static constexpr uint8_t MaxMappableCc { 119 };

    size_t id() const;
    void setId(size_t id);

    //! Identity of this one device within the project, which is what a parameter automation names
    //! to reach it. Not id(), which is the slot: a device copied to another slot keeps the slot it
    //! lands in, and the instrument swapped into a slot takes over its number.
    //!
    //! A fresh device gets a fresh one, a project being loaded puts back the saved one, and a copy
    //! or an import renews it. Unlike an effect's, it does not survive an instrument swap: the new
    //! instrument has parameters of its own, and an automation written for the old one's would only
    //! drive whatever the new one happens to call by the same name.
    const std::string & uuid() const;
    void setUuid(std::string uuid);
    void renewUuid();

    //! The parameters a parameter automation can drive: the continuous ones the device has described,
    //! since it has far more and listing all of them would bury the few worth riding. A device whose
    //! pads have parameters of their own lists those too, keyed so that the key names the pad.
    using AutomatableParameterList = std::vector<AutomatableParameter>;
    virtual AutomatableParameterList automatableParameters() const;
    //! Returns true when @p key resolves to an automatable continuous parameter (including renamed legacy keys or dynamic pad keys).
    virtual bool hasAutomatableParameter(const std::string & key) const;
    //! Resolves @p key to a valid automatable parameter key on this device (exact/renamed key first,
    //! then semantic alias fallback such as lpfCutoff <-> cutoff), or empty when none matches.
    virtual std::optional<std::string> resolveAutomatableParameter(const std::string & key) const;

    //! Under the device's lock, and followed by a resync, the way a MIDI controller is taken.
    bool applyParameterAutomation(const std::string & key, ParameterAutomation::Mode mode, double value) override;
    void clearParameterAutomation() override;
    bool applyParameterModulation(const std::string & key, ModulationSourceId sourceId, ParameterModulation::Mode mode, double source, double depth) override;
    void clearParameterModulation(const std::string & key, ModulationSourceId sourceId) override;

    //! Shifts the note by the device's octave and hands it to the device. Not virtual, so that no
    //! device can miss the octave by not implementing it, and every way a note arrives -- playback,
    //! a render, MIDI in, a dialog's keyboard -- is shifted the same.
    void processMidiNoteOn(uint8_t note, uint8_t velocity);

    struct LastNoteEvent
    {
        int midiNote { -1 };
        uint64_t serial { 0 };
    };

    LastNoteEvent lastPlayedNote() const;

    //! The octave the device plays in, -2 to +2, applied to every note on its way in. A playing
    //! setting rather than part of the sound: kept with the project but never in a preset, and a
    //! preset never resets it.
    static constexpr int MinOctave { -2 };
    static constexpr int MaxOctave { 2 };
    int octave() const;
    void setOctave(int octave);

    //! Silences everything the device hands over: to the master, to the send buses, to a Sub Mixer
    //! and to a side chain keyed from it. The device keeps playing underneath, so unmuting picks
    //! the song up where it is. Like the octave, kept with the project but never in a preset.
    bool muted() const;
    void setMuted(bool muted);
    //! Additive solo state from the Mixer row: kept with the project (never in a preset). While any
    //! audio device is soloed, non-soloed audio devices outside its SubMixer path are silenced.
    bool soloed() const;
    void setSoloed(bool soloed);
    //! Runtime-only state driven by AudioEngine: true when another device is soloed and this one is
    //! not allowed to sound. Never serialized and announces nothing.
    bool soloSilenced() const;
    void setSoloSilenced(bool silenced);
    //! True when this device should ramp to silence: muted or solo-silenced, unless bypassed.
    bool effectivelyMuted() const;
    //! Lets the device be heard whatever muted() or soloed() says, for a render that has to: a stem export
    //! plays every track's device. Not part of the project and announces nothing.
    void setMuteBypassed(bool bypassed);

    //! Evaluates which devices are silenced by active device solo across SubMixer boundaries.
    //! Returns true when at least one audio-producing device is soloed. Allocation-free when scratch
    //! vectors already have capacity >= @p count.
    static bool computeSoloSilenced(size_t count,
                                    std::span<const uint8_t> producesAudio,
                                    std::span<const uint8_t> soloed,
                                    std::span<const std::pair<size_t, size_t>> claimedEdges,
                                    std::vector<uint8_t> & upward,
                                    std::vector<uint8_t> & downward,
                                    std::vector<uint8_t> & outSilenced);

    //! The mute's gain over one block: a short linear ramp from where the last block left it
    //! towards 0 or 1, so that switching never clicks.
    struct MuteRamp
    {
        double startGain { 1.0 };
        double targetGain { 1.0 };
        double step { 0.0 };

        bool isUnity() const;
        //! Scales an interleaved stereo buffer of @p frameCount frames by the ramp.
        void apply(std::span<double> buffer, uint32_t frameCount) const;
    };

    //! Long enough not to click, short enough to read as instant.
    static constexpr double MuteRampSeconds { 0.005 };
    //! Advances the mute by one block and returns its ramp over that block. Audio thread only.
    MuteRamp advanceMute(uint32_t frameCount, uint32_t sampleRate);
    //! What a knob shows for the parameter @p key, given @p live, the value the device runs on: the
    //! authored value while a relative automation is scaling it, what an LFO is modulating around
    //! while one is, and @p live otherwise. For the getters the dialogs read, so that neither leaves
    //! the knob anywhere but where it was set.
    float shownParameterValue(const QString & key, float live) const;

    //! False for a device whose notes choose what plays rather than at what pitch -- a pad, a drum
    //! -- where an octave up would play something else entirely.
    virtual bool supportsOctave() const;

    //! What a note plays where notes choose a sound rather than a pitch: a drum's name, or the file
    //! loaded on a pad. Nothing for a note that is a pitch, or for a pad with nothing on it.
    virtual std::optional<std::string> noteSoundName(uint8_t note) const;

    //! False for a device that makes no sound of its own -- a modulator -- whose fader, pan, sends
    //! and insert rack would only be controls that do nothing.
    virtual bool producesAudio() const;

    //! Whether this device counts the notes it is given, and so has a position the song does not
    //! carry. Nothing does unless it says so, and the player skips the work of finding out when
    //! nothing does.
    virtual bool wantsNoteIndexSeek() const;

    //! Places such a device as though it had already been given @p noteIndex notes.
    //!
    //! What makes a counting device survive being started from the middle of a song: the player
    //! renders what comes before the start position, counts the notes this device would have had,
    //! and says so here.
    virtual void seekToNoteIndex(size_t noteIndex);

    //! How long the note about to be started lasts, in beats.
    //!
    //! Said separately rather than as an argument to processMidiNoteOn() because almost nothing
    //! wants it: a device that holds a note until its note-off has no use for knowing the length in
    //! advance, and only one that has to fit something inside the note does. Set before the note-on
    //! and read from noteBeats() while handling it.
    void setNextNoteBeats(std::optional<double> beats);
    //! Releases the note at the octave it was started in, whatever the octave is now.
    void processMidiNoteOff(uint8_t note);
    //! Takes Expression itself and hands everything else to the device. Not virtual for the same
    //! reason as the list above: no device can miss the control by not implementing it.
    void processMidiCc(uint8_t controller, uint8_t value, uint8_t channel);

    virtual void processMidiPitchBend(uint16_t /*value*/, uint8_t /*channel*/)
    {
    }

    virtual void processMidiProgramChange(uint8_t, uint8_t)
    {
    }

    virtual void processMidiAllNotesOff() = 0;

    //! A MIDI event held back until the frame it was written for.
    //!
    //! The processMidi* entry points above take effect wherever the next block happens to start,
    //! which is only as accurate as the audio callback's wakeups: under a server that hands over
    //! several buffers at a time, every event in between lands on the same frame. An event queued
    //! here carries its own position instead, and the engine breaks the block at it.
    struct ScheduledEvent
    {
        enum class Type
        {
            NoteOn,
            NoteOff,
            Cc,
            PitchBend,
            ProgramChange,
            AllNotesOff,
            AudioClipStart
        };

        Type type {};
        //! Position on the engine's stream timeline, in frames.
        uint64_t frame {};
        //! Pitch bend amount. Unused by every other type.
        uint16_t value {};
        uint8_t note {};
        uint8_t velocity {};
        uint8_t controller {};
        uint8_t programme {};
        uint8_t channel {};
        //! How long the note lasts, in beats. Unused by every type but NoteOn, and unset whenever
        //! the caller has no timeline to measure it against.
        std::optional<double> noteBeats;
        AudioClipPlayer::Start audioClip;
    };

    //! Queues an event to take effect at its own frame. Called off the audio thread.
    void scheduleMidiEvent(const ScheduledEvent & event);

    //! Applies everything queued at or before the given frame, in the order it was queued.
    //!
    //! At or before, rather than at: an event whose frame has already been rendered past is played
    //! late rather than dropped, which is what the immediate entry points do anyway and is always
    //! better than losing a note.
    void applyScheduledEvents(uint64_t frame);

    //! Frame of the first event queued within [from, to), so the engine knows where to break the
    //! block. Nothing is returned when the rest of the block is clear.
    std::optional<uint64_t> nextScheduledEventFrame(uint64_t from, uint64_t to) const;

    //! Drops everything queued, for a stop or a device reset.
    void clearScheduledEvents();

    size_t scheduledEventCount() const;

    //! Whether anything is queued. What tells the engine that a device which is silent now is not
    //! finished: skipping it would drop the note it is holding rather than merely save the work.
    bool hasScheduledEvents() const;

    //! Plays an audio clip of the track the device is on, together with what the device itself plays
    //! and through the same inserts and sends. Called off the audio thread.
    void playAudioClip(const AudioClipPlayer::Start & start);
    //! Applies to what the column is playing and to what is queued for it.
    void setAudioClipMuted(const AudioClipPlayer::Column & column, bool muted);
    void stopAudioClips();
    bool hasActiveAudioClips() const;

    //! A modulation step for this block, held back until its frame as a scheduled event is.
    struct ScheduledModulation
    {
        uint64_t frame {};
        //! The parameter's key. Not owned: the engine keeps it alive until the block is rendered,
        //! which is all the time an entry spends here, so queueing one never allocates.
        const std::string * key {};
        ModulationSourceId sourceId;
        //! Nothing means take the source's modulation off.
        std::optional<ParameterModulation::Mode> mode;
        double source {};
        double depth {};

        //! A MIDI message to take instead, for a modulator aimed at one of the device's
        //! controllers or its pitch bend: then everything above but the frame is unused.
        struct Midi
        {
            //! The CC's controller, or nothing for a pitch bend.
            std::optional<uint8_t> controller;
            //! Normalized as the target's range is: the CC 0 to 1, the pitch bend -1 to 1.
            double value {};
            uint8_t channel {};
        };

        std::optional<Midi> midi;
    };

    //! Queues a modulation step for the block about to be rendered, to be applied at its own frame.
    //! For the engine, on the audio thread, before the block renders. Anything left over once the
    //! block is rendered is applied then, so nothing is ever carried into a block it was not meant for.
    void scheduleModulation(const ScheduledModulation & modulation);

    virtual void processAudio(AudioContext & context) = 0;

    //! Renders one block, breaking it wherever an event was scheduled.
    //!
    //! A device applies an event to its voices the moment it is handed one, so whatever it is asked
    //! to render next is the first audio that can carry it. Rendering the block in one piece
    //! therefore rounds every event down to the block boundary; rendering the piece that ends where
    //! the event falls puts the event on its own frame. A block with nothing scheduled in it is one
    //! piece, exactly as before.
    void renderBlock(AudioContext & context);
    void processInsertEffects(AudioContext & context);
    //! Applies the fader in place over the whole buffer.
    //!
    //! Devices deliberately do not do this themselves: the engine calls it either side of the
    //! insert rack depending on effectiveFaderPosition(), which is the whole point of the setting.
    //!
    //! Master pan is *not* part of this and stays inside each device. Synth, Wavetable Synth and
    //! Sampler fold it into per-voice panning — clamped together with voice spread and pan
    //! modulation, or as the seed a per-pad pan overrides — so lifting it out would double-apply
    //! it there and silently change existing patches.
    void applyFader(AudioContext & context) const;

    //! The gain applyFader() applies, for a device that taps a part of itself into a send bus and
    //! has to follow the fader the engine will apply to the rest of it afterwards.
    double faderGain() const;

    //! The fader position as chosen and saved. What the engine applies is effectiveFaderPosition().
    FaderPosition faderPosition() const;
    void setFaderPosition(FaderPosition position);

    //! Where the fader actually sits: after the inserts whenever the sends tap pre-fader, since a
    //! pre-fader send takes the inserts' output, as on a console, and only a fader after them leaves
    //! a point between the two. The chosen position comes back when the sends go post-fader again.
    static FaderPosition effectiveFaderPosition(FaderPosition position, SendTap tap);
    FaderPosition effectiveFaderPosition() const;

    SendTap sendTap() const;
    void setSendTap(SendTap tap);

    //! How far from the gain staging target Gain Stage puts this device, in dB.
    double gainStagingTrimDb() const;
    void setGainStagingTrimDb(double trimDb);
    GainStagingMode gainStagingMode() const;
    void setGainStagingMode(GainStagingMode mode);
    //! Device slots whose direct contribution to the master this device takes over.
    //!
    //! A device that mixes other devices' outputs lists them here so the engine can suppress
    //! their direct path; they are then heard only through this device. Keeps the engine free of
    //! any knowledge of which concrete device types do the mixing.
    virtual std::vector<size_t> claimedOutputSlots() const;

    virtual std::vector<size_t> sidechainDependencies() const;
    //! Allocation-free variant used on the audio thread; fills out (cleared first).
    virtual void sidechainDependencies(std::vector<size_t> & out) const;
    EffectRack & insertEffectRack();
    const EffectRack & insertEffectRack() const;

    //! Whether the insert rack has nothing left to release. A device that has gone silent is only
    //! safe to stop processing once this holds: see Effect::isSettled().
    virtual bool insertEffectsSettled() const;

    //! Every effect rack this device owns: the insert rack, then any it keeps per voice or per pad.
    //! What lets the project reach each effect in it without knowing which devices keep extra racks.
    using EffectRackList = std::vector<std::reference_wrapper<EffectRack>>;
    virtual EffectRackList effectRacks();

    //! The insert rack of one part of the device -- a Sampler pad, a drum machine's drum -- or
    //! nothing for a device that has no parts, or no such part. Asked of the device rather than
    //! decided by its type, so that a device with parts cannot be left out of the list.
    using EffectRackOpt = std::optional<std::reference_wrapper<EffectRack>>;
    virtual EffectRackOpt partEffectRack(size_t partIndex);

    //! Renews the id of every effect in every rack the device owns. For a device read from
    //! anywhere but its own project: see EffectRack::renewEffectIds().
    void renewEffectIds();

    //! Takes over another device's channel strip: insert effects, sends, fader, gain, pan, fader
    //! position, send tap and mute. Everything on a slot that is not the instrument itself.
    //!
    //! What makes swapping the instrument in a slot keep the mix around it. Lives here rather than
    //! in the service because none of it belongs to a concrete device type, so any device can
    //! adopt the strip of any other.
    void adoptChannelStripFrom(const Device & other);

    //! Oscilloscope tap for this device's output. Capture is gated by AudioScope::setActive().
    AudioScope & scope();

    //! Level tap taken post-gain and pre-insert, which is the level Gain is set against. Unlike the
    //! other taps its meaning does not move when faderPosition() changes. Gated by setActive().
    LevelMeter & meter();
    const LevelMeter & meter() const;

    //! Level of what this device finally hands over, taken at the same point as the loudness tap
    //! below: after the inserts, the fader, the pan and the expression.
    //!
    //! The unweighted counterpart of that tap, and the answer to the two questions LUFS cannot
    //! answer -- how much headroom the device is taking (peak) and how much energy it is putting
    //! into the mix (RMS, over a 300 ms window, which is VU integration time). K-weighting throws
    //! away most of what a bass is doing, so a bass balanced against a hi-hat by loudness alone ends
    //! up far too loud. Gated by setActive() like the other meters.
    LevelMeter & outputMeter();
    const LevelMeter & outputMeter() const;

    //! The same tap with its two channels kept apart, for a stereo pair of meters.
    //!
    //! outputMeter() folds the pair into one reading, which is what a mixer strip shows and what the
    //! mixer is built on. Fed from the same buffer at the same moment, so the two always agree about
    //! the signal; gated by setActive() like the rest, so it costs an atomic load while unused.
    StereoLevelMeter & outputStereoMeter();
    const StereoLevelMeter & outputStereoMeter() const;

    //! Loudness of what this device finally hands over, taken after the inserts, the fader, the pan
    //! and the expression -- its actual contribution, rather than the level Gain is set against.
    //!
    //! In LUFS rather than dBFS because the question it answers is how loud two *different* devices
    //! are against each other, and peak and RMS both fail at that: an intermittent kick reads far
    //! below a sustained pad it matches by ear. Gated by setActive() like the other meters.
    //!
    //! Two things it cannot account for, both of which leave by another path: a device claimed by a
    //! SubMixer is measured before that SubMixer's own strip, and what a device contributes through
    //! its sends returns on the send bus rather than here.
    LoudnessMeter & outputLoudnessMeter();
    const LoudnessMeter & outputLoudnessMeter() const;

    //! Spectrum of this device's own output, at the same point as meter(): post-gain and
    //! pre-insert, which is what a drum's preview draws as well. Only the Post tap is fed. Costs an
    //! atomic load per block until something switches it on.
    SpectrumTaps & outputSpectrum();

    //! The analysis outputSpectrum() runs: 1/24 octave above about 200 Hz, at the RTA's Fast speed
    //! and FFT rate, on windows of 8192 down. A drum is a fast transient: a longer window resolves
    //! the bass finer, but a kick's fundamental then takes 0.4 s to show and 2 s to fall, and reads
    //! 9 dB low because the window averages the hit with the silence after it. The bins are 5.4 Hz
    //! apart at 44.1 kHz: about 1/10 octave at 60 Hz and 1/5 at 30 Hz.
    static RtaCore::Settings outputSpectrumSettings();

    //! Share of the audio buffer's real-time budget this device's processing takes. Gated by
    //! setActive() like the other taps.
    LoadMeter & loadMeter();
    const LoadMeter & loadMeter() const;

    //! Full-scale latch on this device's final output, taken after both the fader and the insert
    //! rack. Ungated, unlike the meters, so it still catches clipping with no dialog open.
    ClipDetector & clipDetector();
    const ClipDetector & clipDetector() const;

    //! Whether the device has voices sounding. A tail its own chorus, delay or ensemble is still
    //! letting out need not be counted here: the engine also keeps running a device for as long as
    //! its output, after the inserts, had any signal in the block before (see AudioEngine).
    virtual bool hasActiveAudio() const
    {
        return true;
    }

    //! Called by the engine instead of rendering, for a block it skips because the device is idle.
    //! For what has to keep time while nothing sounds, like a free-running LFO. Does nothing by
    //! default.
    virtual void advanceIdle(const AudioContext & context);

    //! Whether LFO @p index is in its shape, -1..1
    //! (and active MIDI note bitmasks for lock-free UI keyboard visualization)
    using ActiveNoteMask = std::array<uint64_t, 2>;
    //! Currently held incoming MIDI notes across both 64-bit words. Safe to call from any thread.
    ActiveNoteMask heldNoteMask() const;
    //! Returns currently held notes OR notes triggered since the last poll, clearing triggered bits.
    ActiveNoteMask pollActiveNoteMask();
    void clearActiveNotes();
    void clearTriggeredNoteMask();
    void clearHeldNote(uint8_t note);

    //! How many LFOs the device shows a phase LED for.
    static constexpr size_t MaxLfoLeds { 4 };
    //! Where LFO @p index is in its shape, -1..1, as the audio thread last published it. Safe to call
    //! from any thread.
    float lfoLed(size_t index) const;
    //! An LED with no LFO behind it to show, as the bottom of the shape.
    static constexpr double LfoLedDark { -1.0 };

    //! Tells the device the tempo. An override need not pass it on to Device::setBpm() for the
    //! insert rack's sake: every effect also takes the tempo from each block's AudioContext.
    virtual void setBpm(float bpm);

    virtual void reset() override;
    //! Silences the device: its insert rack, then whatever it holds itself. Not virtual for the
    //! same reason as processMidiCc(): no device can leave its insert rack out, and a render that
    //! started from the state earlier playback left in one would not be the same every time.
    void resetAudio();
    //! Runs a silent offline block at the render stream format so sample-rate-dependent engines and
    //! effects initialize before resetAudio() snaps ramps and clears audio history for tick 0.
    virtual void primeAudio(AudioContext & context);

    //! Remembers the current settings so restoreState() can put them back. Taken when a device
    //! dialog opens; its Cancel button is what calls restoreState(). Authored values only, so that
    //! opening a dialog over a playing song cannot bake its automation into the project.
    virtual void saveState();
    virtual void restoreState();

    //! Puts every automated parameter back to the value the user authored, and re-syncs the DSP.
    //!
    //! MIDI CC writes only the live layer, so this is how the transport hands the device back after
    //! playback: the sound and the knobs return to the patch, and nothing that was played is left
    //! behind to be saved.
    void clearAutomation();

    uint32_t sampleRate() const;
    void setSampleRate(uint32_t sampleRate);

    virtual void serializeToXml(ProjectWriter & writer) const;
    virtual void deserializeFromXml(ProjectReader & reader);

    //! Applies a user preset's parameters, with @p reader sitting on the preset's <Parameters>
    //! element.
    //!
    //! A preset is the whole panel: everything it does not name goes back to its default first,
    //! which is what a factory preset does too. Nothing outside the parameters is touched, so a
    //! preset can never carry a port, a channel or a name from whoever saved it.
    void applyPresetParametersFromXml(ProjectReader & reader);

    //! The fader parameter shared by every device and by the Sampler's pads. Public so the pads,
    //! which are not Devices, get the same taper and the same legacy conversion.
    static Parameter faderParameter();

    //! Position on the fader throw, 0..1, not a gain: run it through ParameterMapper::mapFader().
    float volume() const;
    virtual void setVolume(float volume);

    //! Fader position a MIDI Channel Volume (CC 7) value maps to. 127 lands on unity rather than on
    //! the top of the throw, so CC 7 keeps meaning what it always did, and the values above it
    //! reach into the boost range.
    static float faderPositionFromMidiCc(uint8_t value);
    //! Share of the Fader's gain a side-chain CC 7 value leaves, as Expression scales it: 127 leaves
    //! all of it, and a lower value what the Fader at unity would lose going down to that value.
    static double faderGainScaleFromMidiCc(uint8_t value);

    //! CC 7 as an internal device exposes it, carrying the extended value range.
    static MidiCcController faderMidiCcController();

    //! Scales whatever the device finally hands over, 0..1, unity by default.
    //!
    //! The automatable volume. The fader is the trim the user sets and leaves alone; this is what a
    //! curve rides, so the two compose -- moving the fader afterwards scales the whole automated
    //! shape with it instead of being overwritten by the next automation event.
    float expression() const;
    virtual void setExpression(float expression);

    //! Applies the expression in place over the whole buffer.
    //!
    //! The engine calls this after both the fader and the insert rack, whichever order those two
    //! run in, so an automated fade can never change how hard the inserts are driven.
    void applyExpression(AudioContext & context) const;

    //! Narrows the device's output towards its pan position, in place over the whole buffer.
    //!
    //! In the engine rather than in each device for the reason pan is in each device: pan is folded
    //! into voices in some of them, so width has to work on the panned result. The engine calls it
    //! straight after rendering, next to where the devices apply pan, so both send taps and the
    //! inserts see the same image. At 100 % it does nothing.
    void applyWidth(AudioContext & context);

    //! CC 11 as an internal device exposes it. MIDI's own name for a percentage of CC 7.
    static MidiCcController expressionMidiCcController();

    float gain() const;
    virtual void setGain(float gain);
    //! The linear gain Gain applies, as the audio thread reads it: what the engine tells the level
    //! tap, so gain staging can refer the level to before Gain.
    float linearGain() const;

    float pan() const;
    virtual void setPan(float pan);

    //! Stereo width, 0..1: full by default, mono at the pan position at 0.
    float width() const;
    void setWidth(float value);

    float reverbSend(size_t index) const;
    virtual void setReverbSend(size_t index, float send);
    size_t reverbSendCount() const;
    uint64_t reverbSendsVersion() const;
    void copyReverbSends(double * destination, size_t count) const;

    //! How many parts of this device can be sent to a bus on their own: a Sampler's pads, a Drum
    //! Synth's voices. Zero for a device that is only ever sent as a whole, which is most of them.
    //!
    //! A part's send is an extra tap rather than a share of the device's own: a pad can be in the
    //! reverb with the device send at zero, which is the case a per-device send cannot express.
    virtual size_t sendSourceCount() const;
    //! Display name of @p sourceIndex (pad or voice), empty when unnamed.
    virtual std::string sendSourceName(size_t sourceIndex) const;
    //! Level of @p sourceIndex into send bus @p busIndex, 0 when the part sends nothing there.
    virtual float sendSourceLevel(size_t sourceIndex, size_t busIndex) const;
    virtual void setSendSourceLevel(size_t sourceIndex, size_t busIndex, float level);
    //! Whether any part sends anywhere, so the audio path can skip the whole business when not.
    bool hasSendSources() const;

signals:
    //! The device itself changed in a way the rest of the application has to react to: it was
    //! added, removed, renamed, re-patched. Deliberately *not* emitted for incoming MIDI CC.
    void dataChanged();
    //! A parameter value moved. Emitted for MIDI CC traffic, which during playback of an automation
    //! arrives many times per beat, so only the device's own dialog listens to it. Routing that
    //! through dataChanged() reset the Device Rack model and rebuilt the port lists per event.
    void parametersChanged();
    void sampleRateChanged();
    //! An automation will move a parameter of this device @p delayMs from now, or has just let go of
    //! them all. Announced by the playback that schedules it, never by the audio thread that applies
    //! it, so only the device's own dialog listens. See AutomationRefreshThrottle.
    void parameterAutomationScheduled(qint64 delayMs);

protected:
    //! The source the modulation wheel modulates under, for a device that applies it itself to
    //! parameters of its own that Device cannot reach, such as the Sampler's pads.
    ModulationSourceId modulationWheelSource() const;
    //! Where the modulation wheel at @p value puts a parameter whose knob is set at @p base.
    static float modulationWheelValue(float base, uint8_t value);
    //! For the audio thread: publishes where LFO @p index is in its shape, -1..1.
    void publishLfoLed(size_t index, double shapeValue);

    //! The device's own note handling, given the note already shifted by the octave.
    virtual void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) = 0;
    virtual void processDeviceMidiNoteOff(uint8_t note) = 0;
    //! The device's own part of resetAudio(): voices, filters, delay lines, random generators.
    virtual void resetDeviceAudio();
    //! How long the note now being started lasts, in beats, or nothing when nobody said.
    std::optional<double> noteBeats() const;

    //! The CCs this device offers, without the ones every device has. Empty unless overridden.
    virtual std::vector<MidiCcController> deviceMidiCcControllers() const;
    //! Everything processMidiCc() did not handle itself.
    virtual void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) = 0;

    void serializeAttributesToXml(ProjectWriter & writer) const;
    void deserializeAttributesFromXml(ProjectReader & reader);
    //! Writes <MidiMappings>, or nothing when there are none, so a project without them is written
    //! exactly as before.
    void serializeMidiMappingsToXml(ProjectWriter & writer) const;
    //! Reads the <MidiMappings> the reader sits on, and leaves it at its end.
    void deserializeMidiMappingsFromXml(ProjectReader & reader);

    virtual void syncParameters();
    //! Brings whatever depends on parameter @p key up to date after an automation step moved it.
    //!
    //! A full syncParameters() unless a device knows better. A step can come a thousand times a
    //! second, and a full sync of the largest device costs over a hundred microseconds, so a device
    //! whose sync is expensive narrows it down to the part @p key belongs to.
    virtual void syncAutomatedParameter(const std::string & key);

    //! Clears automation without emitting, for callers that already hold the device mutex -- the
    //! MIDI CC handlers, which report the change themselves once the lock is gone. Returns whether
    //! anything actually moved. Devices with transient state of their own extend this.
    virtual bool clearAutomationInternal();

    void setContinuousParameterValue(const std::string & key, float value);
    void setDiscreteParameterValue(const std::string & key, int value);

    //! \param authored Whether the value is the user's (writes the document) or automation's
    //! (live only). Everything the transport generates passes false.
    bool updateVolumeParameter(float volume, bool authored);
    bool updateExpressionParameter(float expression, bool authored);
    bool updateGainParameter(float gain, bool authored);
    bool updatePanParameter(float pan, bool authored);
    //! Reverb sends are not parameters and nothing automates them, so they have no live layer.
    bool updateReverbSendParameter(size_t index, float send);

    std::recursive_mutex & mutex() const;

    float volumeInternal() const;
    float gainInternal() const;
    float panInternal() const;
    float reverbSendInternal(size_t index) const;
    float linearGainInternal() const;

private:
    //! Moves the modulation wheel's targets to where the wheel at @p value puts them.
    void applyModulationWheel(const std::vector<std::string> & keys, uint8_t value);
    //! Puts the modulation wheel back at rest.
    void clearModulationWheel();
    //! Moves every parameter mapped to CC @p controller. False when nothing is mapped to it.
    bool applyMidiMappings(uint8_t controller, uint8_t value);
    //! The name a mapped CC is listed under: the label of the parameter it moves.
    std::string midiMappingName(const MidiMapping & mapping) const;
    //! The note @p note becomes when shifted by @p semitones, or nothing when that falls outside
    //! MIDI.
    static std::optional<uint8_t> shiftedNote(uint8_t note, int semitones);

    std::atomic<int> m_octave { 0 };
    std::atomic<bool> m_muted { false };
    std::atomic<bool> m_soloed { false };
    std::atomic<bool> m_soloSilenced { false };
    std::atomic<bool> m_muteBypassed { false };
    //! Audio thread only: where the mute ramp has got to.
    double m_muteGain { 1.0 };
    //! The shift each incoming note was started with, so its note-off releases what it started even
    //! if the octave has moved while the key was held. Nothing for a note not being held.
    std::array<std::optional<int8_t>, 128> m_noteShifts {};

    size_t m_id { 0 };
    std::string m_uuid;
    uint32_t m_sampleRate { static_cast<uint32_t>(Constants::defaultSampleRate()) };

    //! Fader position, seeded to unity in the constructor.
    float m_volume { 1.0f };
    //! Linear amplitude, not a position: mapFader() is position/unity below unity, so the fader's
    //! own taper under unity already is linear amplitude and there is nothing to map here.
    float m_expression { 1.0f };
    float m_gain { 0.5f };
    float m_pan { 0.5f };
    float m_width { 1.0f };
    //! Audio thread only: the ramp state of applyWidth().
    PanAwareWidth m_widthStage;
    std::vector<float> m_reverbSends;
    std::atomic<uint64_t> m_reverbSendsVersion { 1 };
    float m_linearGain { 1.0f };

    //! Settings as they were when a device dialog opened; restoreState() puts these back.
    ParameterSnapshot m_savedParameters;

    // Manual settings for CC reset
    FaderPosition m_faderPosition { FaderPosition::PreInserts };
    SendTap m_sendTap { SendTap::PostFader };
    double m_gainStagingTrimDb { 0.0 };
    GainStagingMode m_gainStagingMode { GainStagingMode::Peak };
    EffectRack m_insertEffectRack;
    AudioScope m_scope;
    LevelMeter m_meter;
    LevelMeter m_outputMeter;
    StereoLevelMeter m_outputStereoMeter;
    LoudnessMeter m_outputLoudnessMeter;
    SpectrumTaps m_outputSpectrum { 0, outputSpectrumSettings() };
    LoadMeter m_loadMeter;
    ClipDetector m_clipDetector;

    std::vector<ScheduledEvent> m_scheduledEvents;

    void renderAudioClips(AudioContext & context);
    AudioClipPlayer m_audioClipPlayer;
    //! Not in time order across sources, so it is searched rather than walked from the front.
    std::vector<ScheduledModulation> m_scheduledModulations;
    void applyScheduledModulations(uint64_t frame);
    //! A modulator's MIDI message as the device takes it, unless it is what the device last took
    //! from one: a modulator moves in finer steps than MIDI 1.0 has.
    void applyModulatorMidi(const ScheduledModulation::Midi & midi);

    //! What the device last took from a modulator, per channel and controller (none for the bend)
    struct ModulatorMidiValue
    {
        uint8_t channel {};
        std::optional<uint8_t> controller;
        uint16_t value {};
    };

    std::vector<ModulatorMidiValue> m_modulatorMidiValues;
    std::optional<uint64_t> nextScheduledModulationFrame(uint64_t from, uint64_t to) const;
    std::optional<double> m_nextNoteBeats;

    std::array<std::atomic<float>, MaxLfoLeds> m_lfoLeds {};
    std::array<std::atomic<uint64_t>, 2> m_heldNoteMask {};
    std::array<std::atomic<uint64_t>, 2> m_triggeredNoteMask {};
    std::atomic<uint64_t> m_lastNoteEvent { 0 };

    MidiMappingList m_midiMappings;
    std::vector<std::span<const double>> m_pieceDeviceOutputBuffers;

    mutable std::recursive_mutex m_mutex;
};

} // namespace noteahead

#endif // DEVICE_HPP
