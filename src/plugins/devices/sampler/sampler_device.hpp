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

#ifndef SAMPLER_DEVICE_HPP
#define SAMPLER_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/high_pass_filter.hpp"
#include "../../../domain/dsp/low_pass_filter.hpp"
#include "../../../domain/dsp/panning.hpp"
#include "../../../domain/dsp/volume.hpp"
#include "../../../domain/effects/effect.hpp"
#include "../../../domain/tracker/parameter_container.hpp"
#include "../../../infra/audio/backend/audio_file_reader.hpp"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace noteahead {

class ProjectReader;
class ProjectWriter;

class SamplerDevice : public Device
{
public:
    using SamplerDeviceS = std::shared_ptr<SamplerDevice>;
    static constexpr size_t maxSamples = 128;
    static constexpr int padCount = 16;
    static constexpr uint8_t padStartNote = 36;
    using AudioFileReaderU = std::unique_ptr<AudioFileReader>;

    //! First MIDI CC of each per-pad parameter block: the CC for a pad is the block start plus the pad
    //! index, so the blocks span 16..31, 32..47, 48..63 and 102..117.
    //!
    //! 32..47 are the LSB counterparts of controllers 0..15, which this device never reads, and none of
    //! the blocks touch the device-wide CCs (7 Fader, 10 Pan, 74 LPF, 81 HPF, 121 Reset).
    static constexpr uint8_t padPanCcStart = 16;
    static constexpr uint8_t padVolumeCcStart = 32;
    static constexpr uint8_t padCutoffCcStart = 48;
    static constexpr uint8_t padHpfCutoffCcStart = 102;

    explicit SamplerDevice(std::string name, AudioFileReaderU audioFileReader = nullptr);
    ~SamplerDevice() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;

    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    static std::string typeIdString();

    //! Its notes choose what plays, not at what pitch, so it has no octave
    bool supportsOctave() const override;
    //! The name of the file loaded on the note's pad, without its extension
    std::optional<std::string> noteSoundName(uint8_t note) const override;
    void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) override;
    void processDeviceMidiNoteOff(uint8_t note) override;
    void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;
    bool insertEffectsSettled() const override;
    using Device::sidechainDependencies;
    void sidechainDependencies(std::vector<size_t> & out) const override;

    void reset() override;
    void resetDeviceAudio() override;
    void primeAudio(AudioContext & context) override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    struct Sample : public ParameterContainer
    {
        Sample();

        std::string filePath;
        //! Whether the audio behind this pad exists only for as long as the application runs.
        //!
        //! True for a pad loaded out of an embedded project, whose nahd:// path resolves through the
        //! temporary directory the data was extracted into, and for one recorded before the project
        //! had anywhere to live. Either way the file is gone next session unless the project is
        //! saved, so materializeEphemeralSamples() writes it out. Runtime only -- there is nothing
        //! to serialize, since a saved project has by definition stopped being ephemeral.
        bool ephemeral = false;
        std::shared_ptr<const std::vector<float>> data;
        int channels = 0;
        int sampleRate = 0;

        float pan = 0.5f;
        //! Fader position, not a gain: seeded to unity in the constructor, mapped by mapFader().
        float volume = 1.0f;
        float cutoff = 1.0f;
        float hpfCutoff = 0.0f;
        double startOffset = 0.0;
        //! Seconds trimmed off the end, counted back from it, so zero is no trim at all and is what
        //! every pad did before the setting existed. The start offset is its mirror image, counted in
        //! from the beginning.
        double endOffset = 0.0;
        //! Coarse and fine tuning, both centred at 0.5: 0.5 is unity, so an untouched pad plays at the
        //! rate it was recorded at. Mapped by tuneSemitones() and detuneCents().
        float tune = 0.5f;
        float detune = 0.5f;
        //! Amp envelope, 0..1 each. The defaults reproduce the fixed de-click fade the pads had before
        //! the envelope existed: instant attack, full sustain, a release of a few milliseconds.
        float attack = 0.0f;
        //! Time at the top between the attack and the decay. Zero, so a pad saved before the stage
        //! existed falls straight through into its decay exactly as it always did.
        float hold = 0.0f;
        float decay = 0.0f;
        float sustain = 1.0f;
        float release = 0.0f;
        //! Bend of every envelope segment, 0..1, with the same meaning as the Synth's: zero leaves
        //! them straight, which is what the pads have always been, so an existing pad is unchanged.
        float curve = 0.0f;
        //! Plays the range from its end backwards. The range itself does not move.
        bool reverse = false;
        //! Plays the pad at full scale whatever it was recorded at. Off by default, so a pad saved
        //! before the setting existed sounds exactly as it did.
        //!
        //! Deliberately not a change to the file: a pad usually points at something in the user's own
        //! sample library, and normalising by rewriting that would be editing their library from
        //! inside a tracker. It is a gain, and it multiplies with the fader rather than replacing it.
        bool normalize = false;
        //! The gain that brings the loudest frame of the *trimmed* range to full scale, 1.0 when the
        //! pad is not normalised. The trimmed range rather than the whole file, because that is what
        //! is actually heard: trimming a loud click off the front should make the rest louder, not
        //! leave the pad quiet with the box still ticked.
        float normalizeGain = 1.0f;
        //! The offsets normalizeGain was measured over, so the scan happens when the range moves and
        //! not on every turn of an unrelated knob.
        double normalizeGainStart = -1.0;
        double normalizeGainEnd = -1.0;
        //! Wraps playback inside the range instead of stopping at its far end. A looping voice is ended
        //! by its amp envelope alone, so a pad that loops on a full sustain holds until its note-off.
        bool loop = false;
        //! Where the loop comes back round to, in seconds counted in from the beginning of the range in
        //! the direction the pad plays. Zero loops the whole range, which is what looping pads did
        //! before the loop point existed; anything more plays the range once and then repeats only its
        //! tail, the way a sustain loop skips a sampled attack.
        double loopStart = 0.0;
        //! Level into each global send bus, one entry per bus and zero by default, so a pad that has
        //! never been routed anywhere is a pad that sounds exactly as it always has. Not parameters:
        //! nothing automates a send, and a pad's parameters are written out in full, which sixteen
        //! more of per pad would bloat every project that has a kit in it.
        std::vector<float> sends;
        //! Choke group, or zero for none. Triggering a pad silences the sounding voices of the *other*
        //! pads sharing its group, which is how a closed hi-hat cuts off an open one.
        int chokeGroup = 0;
        //! Sums a stereo pad to one channel before it is panned, so it lands wherever the pan puts it
        //! instead of keeping the width it was recorded with.
        //!
        //! Off by default, so a pad saved before this existed plays exactly as it did. A mono file is
        //! unaffected either way: it already is one channel.
        bool mono = false;

        // Per-pad insert effect rack. Shared so Sample stays copyable (saveState/restoreState deep-copy)
        // and so every voice/note playing this sample runs through the same stateful effect chain.
        std::shared_ptr<EffectRack> effectRack;

        static constexpr size_t PeakBlockSize { 256 };
        std::vector<float> peakBlocks;
    };

    void loadSample(uint8_t note, const std::string & filePath);
    //! Duplicates the sample of sourceNote onto targetNote: the sample data, the pad settings and an
    //! independent clone of the per-pad insert rack. Does nothing if the source pad is empty.
    void copySample(uint8_t sourceNote, uint8_t targetNote);
    void clearSample(uint8_t note);
    const Sample * sample(uint8_t note) const;
    std::string absoluteFilePath(uint8_t note) const;

    float samplePan(uint8_t note) const;
    void setSamplePan(uint8_t note, float pan);

    float sampleVolume(uint8_t note) const;
    void setSampleVolume(uint8_t note, float volume);

    float sampleCutoff(uint8_t note) const;
    void setSampleCutoff(uint8_t note, float cutoff);

    float sampleHpfCutoff(uint8_t note) const;
    void setSampleHpfCutoff(uint8_t note, float cutoff);

    double sampleStartOffset(uint8_t note) const;
    void setSampleStartOffset(uint8_t note, double offset);

    //! Seconds trimmed off the end. Zero plays the pad to the end of its sample.
    double sampleEndOffset(uint8_t note) const;
    void setSampleEndOffset(uint8_t note, double offset);

    //! Seconds into the range the loop returns to. Zero loops the whole range.
    double sampleLoopStart(uint8_t note) const;
    void setSampleLoopStart(uint8_t note, double offset);

    float sampleTune(uint8_t note) const;
    void setSampleTune(uint8_t note, float tune);

    float sampleDetune(uint8_t note) const;
    void setSampleDetune(uint8_t note, float detune);

    float sampleAttack(uint8_t note) const;
    void setSampleAttack(uint8_t note, float attack);
    float sampleHold(uint8_t note) const;
    void setSampleHold(uint8_t note, float hold);

    float sampleDecay(uint8_t note) const;
    void setSampleDecay(uint8_t note, float decay);

    float sampleSustain(uint8_t note) const;
    void setSampleSustain(uint8_t note, float sustain);

    float sampleRelease(uint8_t note) const;
    void setSampleRelease(uint8_t note, float release);

    float sampleCurve(uint8_t note) const;
    void setSampleCurve(uint8_t note, float curve);

    bool sampleReverse(uint8_t note) const;
    void setSampleReverse(uint8_t note, bool reverse);
    bool sampleNormalize(uint8_t note) const;
    //! The gain a normalised pad plays at, 1.0 when it is not normalised. For the waveform view,
    //! which otherwise draws a normalised pad quieter than it sounds.
    float sampleNormalizeGain(uint8_t note) const;
    void setSampleNormalize(uint8_t note, bool normalize);

    //! The pad's sample reduced to @p pointCount peaks, file order, as the pad's filters leave it:
    //! each point is the loudest frame of its share of the file after the LPF and HPF, run in the
    //! direction the pad plays. Neither gain nor the envelope is applied. Empty for an empty pad.
    std::vector<double> sampleFilteredPeaks(uint8_t note, size_t pointCount) const;

    //! Moves the pad's trims in past the silence at either end of it.
    //!
    //! Sets the offsets the markers already use rather than touching the audio, so it can be undone
    //! by dragging them back out. What counts as silence is measured against the pad's own peak: a
    //! quiet recording is mostly silent by any absolute measure, and would be trimmed to nothing.
    //!
    //! \return Whether anything was trimmed.
    bool autoTrimSample(uint8_t note);

    //! Writes the pad's trimmed range out as a new file and re-points the pad at it.
    //!
    //! Destructive, which is why it is asked for explicitly: what the trims were hiding is gone
    //! afterwards. Always a new file -- a pad usually points into the user's own sample library,
    //! and cropping is not a reason to rewrite what is in it.
    //!
    //! \param targetDirectory Where the new file goes. Empty writes beside the existing one.
    //! \return Whether the pad was cropped.
    bool cropSampleToTrim(uint8_t note, const QString & targetDirectory);

    bool sampleLoop(uint8_t note) const;

    //! Whether the pad is summed to one channel before it is panned. See Sample::mono.
    bool sampleMono(uint8_t note) const;
    void setSampleMono(uint8_t note, bool mono);
    void setSampleLoop(uint8_t note, bool loop);

    //! Zero when the pad is in no choke group. Groups run 1..maxChokeGroup.
    int sampleChokeGroup(uint8_t note) const;
    void setSampleChokeGroup(uint8_t note, int group);

    static constexpr int maxChokeGroup = 8;

    //! Seconds each amp-envelope segment takes at the given knob position. The dialog draws the
    //! envelope over the waveform from these, so it reads the same times the voices run on.
    static double attackSeconds(float attack);
    static double holdSeconds(float hold);

    //! The key a parameter automation names pad @p note's parameter @p key by, "pad36/cutoff".
    static std::string padAutomationKey(uint8_t note, const std::string & key);
    //! The pad and the parameter a key from padAutomationKey() names, or nothing for any other key.
    static std::optional<std::pair<uint8_t, std::string>> parsePadAutomationKey(const std::string & key);

    //! The device's own described parameters, then those of every loaded pad.
    AutomatableParameterList automatableParameters() const override;
    //! Routes a pad's key to that pad, and anything else to the device's own parameters.
    bool applyParameterAutomation(const std::string & key, ParameterAutomation::Mode mode, double value) override;
    //! Routes a pad's key to that pad, and anything else to the device's own parameters.
    bool applyParameterModulation(const std::string & key, ModulationSourceId sourceId, ParameterModulation::Mode mode, double source, double depth) override;
    void clearParameterModulation(const std::string & key, ModulationSourceId sourceId) override;
    //! A pad's attack or hold position saved under the old names, on the curve those used, moved to
    //! the position on today's curve that gives the same time.
    static float envelopePositionFromLegacy(float legacyPosition);
    static double decaySeconds(float decay);
    static double releaseSeconds(float release);

    //! Whole semitones the pad's coarse tuning transposes by, -24..24.
    static int tuneSemitones(float tune);
    //! Cents the pad's fine tuning detunes by, -100..100.
    static double detuneCents(float detune);
    //! Playback rate multiplier of the pad's two tuning controls together.
    static double tuneRatio(const Sample & sample);

    double sampleDuration(uint8_t note) const;
    //! How long the pad is actually heard for at its root note, in seconds.
    //!
    //! Not the file's length: what is played is the stretch the trims leave, read at whatever rate
    //! the tuning asks for, and cut short again if the amp envelope closes before the end of it. A
    //! pad tuned up plays its material faster and so lasts less time, which is the whole reason
    //! this is not simply the duration.
    double sampleAudibleLength(uint8_t note) const;

    // Per-pad insert effect rack for the given note, created lazily on first access.
    EffectRack & sampleEffectRack(uint8_t note);

    //! The insert rack, then the rack of every pad that has one.
    EffectRackList effectRacks() override;
    EffectRackOpt partEffectRack(size_t partIndex) override;

    //! Every pad is a send source of its own: @p sourceIndex is the note the pad sits on.
    size_t sendSourceCount() const override;
    std::string sendSourceName(size_t sourceIndex) const override;
    float sendSourceLevel(size_t sourceIndex, size_t busIndex) const override;
    void setSendSourceLevel(size_t sourceIndex, size_t busIndex, float level) override;

private:
    //! Whether this pad is routed to any send bus, which is what earns it a sub-mix of its own.
    static bool hasAnySend(const Sample & sample);

    //! Adds one pad's sub-mix into the send buses its own levels name. See sendSourceCount().
    void addSendContribution(AudioContext & context, const Sample & sample, const std::vector<double> & padBuffer, uint32_t bufferSize) const;

public:
    bool channelMode() const;
    void setChannelMode(bool enabled);

    bool chromaticMode() const;
    void setChromaticMode(bool enabled);

    //! 0 for 12 dB/oct, which is what the sampler's filters have always been, and 1 for 24.
    int lpfSlope() const;
    void setLpfSlope(int slope);
    int hpfSlope() const;
    void setHpfSlope(int slope);

    //! Maps a pad index to a MIDI note. The two modes address the same shared per-note sample array with
    //! different layouts, so samples for both modes coexist and are all serialized; the modes are not meant
    //! to be used simultaneously.
    //!
    //!   Mode        Pad -> MIDI note
    //!   ---------   ---------------------------------------------------------
    //!   Drum        36 + pad, fixed
    //!   Chromatic   wherever the pad has been put, 12 * pad until it is moved
    //!
    //! The chromatic layout runs past the end of the sample array on the topmost pads, so the note is
    //! returned unclamped: callers that index the array have to check it against maxSamples.
    int noteForPad(int padIndex) const;

    //! Moves a chromatic pad to \p note, taking whatever it holds with it.
    //!
    //! A pad's note is the note its audio sounds, and the bottom of the range it covers: it plays at
    //! unity there and is pitched up from there until the next pad above takes over. Placing the pads
    //! is therefore how an instrument sampled at several pitches is laid out -- the open strings of a
    //! bass are a fourth apart, which the octave-per-pad default cannot express.
    //!
    //! Does nothing in drum mode, where a pad is its note by definition, and nothing when the target
    //! note is out of range or already taken by another pad, so a move never silently drops audio.
    //!
    //! \return Whether the pad moved.
    bool setPadNote(int padIndex, int note);

    // Resolves the sample that covers the given note in chromatic mode and, via rootNote, the octave root it
    // is pitched from. Returns nullptr if no sample is set. The lowest set root extends down and the highest
    // set root extends up, so a single set sample covers the whole range.
    const Sample * coveringSample(uint8_t note, uint8_t & rootNote) const;

    // Playback speed ratio for the given note in chromatic mode: 2^((note - coveringRoot) / 12).
    double chromaticPitchRatio(uint8_t note) const;

    bool embedWaveData() const;
    void setEmbedWaveData(bool enabled);

    std::map<QString, QString> getFilesToEmbed() const;

    //! The nahd:// path the audio of \p filePath is embedded under, named after it but carrying the
    //! suffix of the format it is embedded in rather than the one it came in.
    static QString embeddedDataPath(const QString & filePath);

    //! Writes out every pad whose audio is ephemeral, and re-points it at the file it wrote.
    //!
    //! Saving without embedding would otherwise write a path with nothing behind it, and the
    //! project would open next time referring to a directory that stopped existing when the
    //! application did. See Sample::ephemeral.
    //!
    //! \param targetDirectory Where the files are written. Created if it is not there.
    //! \return How many pads were written out.
    int materializeEphemeralSamples(const QString & targetDirectory);

    //! Marks a pad's audio as living only for this session. What a recording made into a temporary
    //! directory calls, so that saving the project writes it out rather than losing it.
    void markSampleEphemeral(uint8_t note);

    void setPan(float pan) override;
    void setVolume(float volume) override;

    float gain() const;
    void setGain(float gain) override;

    //! Where the pad addressed by @p note is in its sample, 0..1, and whether anything of it is still
    //! sounding.
    //!
    //! Both are asked by pad, so they look for a voice reading that pad's sample rather than one
    //! carrying that note. In chromatic mode the two are not the same: a pad is addressed by the root
    //! of its octave, while its voices carry whichever note of that octave was played, and matching on
    //! the note would find nothing unless the root itself happened to be the note played.
    double playbackPosition(uint8_t note) const;
    bool isFinished(uint8_t note) const;

    void setProjectPath(const std::string & projectPath);
    //! Where the project lives, or empty when it has nowhere yet.
    std::string projectPath() const;

    //! Samples the last deserialization could not read, by the path it looked in.
    //!
    //! A pad whose file has gone missing costs that pad, not the song: loading a project collects
    //! the failures here and carries on, so one moved sample can no longer take the whole thing
    //! down with it. The pad keeps its settings and its path, so putting the file back -- or
    //! pointing the pad at it again -- is all it takes to have the sound back.
    const std::vector<std::string> & missingSamplePaths() const;

    using PathResolver = std::function<QString(const QString &)>;
    void setPathResolver(PathResolver resolver);

    //! Snapshots the pads' samples on top of the parameters the base class remembers.
    void saveState() override;
    void restoreState() override;

private:
    //! Opens every loaded pad's filter with the modulation wheel at @p value, 0 putting them back.
    void applyModulationWheelToPads(uint8_t value);
    struct Voice;
    void updateVoiceEffects(Voice & voice);
    //! The LPF and HPF cutoffs a pad plays through, its own knobs offset by the device-wide ones.
    static std::pair<float, float> filterCutoffs(const Sample & sample, float globalCutoff, float globalHpfCutoff);

    //! The pad a per-pad MIDI CC addresses, plus the parameter it drives and the already-mapped value.
    struct PadCcTarget
    {
        int padIndex = 0;
        std::string parameterName;
        float value = 0.0f;
    };

    //! Resolves a controller number against the per-pad CC blocks. Nothing when it falls outside them.
    std::optional<PadCcTarget> padCcTarget(uint8_t controller, uint8_t value) const;

    //! Copies a pad's parameters into the plain fields the voices read.
    static void syncSampleFields(Sample & sample);
    //! See Device::shownParameterValue(): the pad's own parameter decides.
    static float shownSampleValue(const Sample & sample, const QString & key, float live);

    //! One pad per octave, which is the layout chromatic mode has always had.
    static std::array<int, static_cast<size_t>(padCount)> defaultChromaticPadNotes();
    static void ensurePeakBlocks(Sample & sample);
    static void updateNormalizeGain(Sample & sample);

    //! Writes one of the two trims, clamped to the sample it trims.
    void setOffsetParameter(uint8_t note, const std::string & parameterName, double offset);

    //! Seconds of audio a sample holds, or zero when it holds none.
    static double sampleDurationOf(const Sample & sample);

    //! Reads and writes one of a pad's parameters by name, for the settings the voices pick up from the
    //! pad on their own rather than through a baked effect object.
    float padValue(uint8_t note, const std::string & parameterName, float fallback) const;
    void setPadValue(uint8_t note, const std::string & parameterName, float value);

    //! Writes an automated value into one pad's parameter and refreshes the voices playing that
    //! pad. The authored value is left alone, which is what clearAutomationInternal() restores.

    bool updatePadParameter(int note, const std::string & parameterName, float value);

    //! Copy of the given sample that shares nothing mutable with it: the pad settings and the insert
    //! rack are duplicated, only the immutable sample data is shared.
    std::unique_ptr<Sample> cloneSample(const Sample & source) const;

    //! Silences every voice playing through a sample that is about to be replaced or destroyed,
    //! or through any sample at all when given nothing.
    //!
    //! A voice holds a raw pointer to its sample, so a sample outliving nothing is not enough: it
    //! has to outlive every voice reading it. Call this under the lock, before the sample goes.
    void stopVoicesUsing(const Sample * sample);
    void syncParameters() override;
    bool clearAutomationInternal() override;

    struct Voice
    {
        Voice();

        uint8_t note = 0;
        Sample * sample = nullptr;
        double position = 0.0;
        double pitchRatio = 1.0;
        float velocity = 1.0f;
        float pan = 0.5f;
        float cutoff = 1.0f;
        float hpfCutoff = 0.0f;

        std::shared_ptr<LowPassFilter> lpf;
        std::shared_ptr<HighPassFilter> hpf;
        //! Second stage of each filter, in the chain always and neutral unless the slope asks for it.
        //!
        //! Kept in the chain rather than added to it when the slope changes, because the chain is
        //! built once when the voice is made and the slope can move while it is sounding. A filter
        //! parked at the end of its range hands the signal straight through, so an unused stage costs
        //! a comparison.
        std::shared_ptr<LowPassFilter> lpfStage2;
        std::shared_ptr<HighPassFilter> hpfStage2;
        std::shared_ptr<Volume> volumeEffect;
        std::shared_ptr<Panning> panningEffect;
        std::vector<std::shared_ptr<Effect>> effects;

        AdsrEnvelope ampEg;

        //! Fade applied on top of the envelope when another pad in the same choke group takes over. A
        //! choke has to be quick whatever the pad's release is dialled to, so it rides its own ramp
        //! rather than the envelope's.
        bool choking = false;
        float chokeGain = 1.0f;

        bool active = false;
    };

    //! The frames a voice plays between, both inside the sample. Reading them from the pad on every
    //! callback rather than latching them at note-on is what lets the dialog audition a trim while the
    //! sound it is trimming is still playing.
    struct PlayRange
    {
        double first = 0.0;
        double last = 0.0;
        //! The stretch a looping voice wraps inside, which is the range itself until a loop point moves
        //! its near end in. Both ends are file frames, like the range's own, so the direction the pad
        //! plays in decides which of them the loop point moved.
        double loopFirst = 0.0;
        double loopLast = 0.0;
    };

    //! Nothing when the sample is too short to interpolate across, which is also the case that used to
    //! fall out of the old bounds check on the first frame.
    static std::optional<PlayRange> playRange(const Sample & sample);

    //! The sample loaded on the pad addressed by @p note, or nothing when the pad is empty or the note
    //! is past the end of the keyboard, which the topmost chromatic pads are.
    const Sample * padSample(uint8_t note) const;

    //! Pushes the pad's envelope settings into a voice. Called at note-on and whenever a knob moves, so
    //! a held note follows the envelope being dialled in.
    static void updateVoiceEnvelope(Voice & voice);

    //! Starts the choke fade on every sounding voice of the other pads sharing the triggered pad's
    //! group. A pad never chokes itself: one sample covers many notes in chromatic mode, and cutting
    //! them would quietly make a grouped pad monophonic.
    void chokeVoicesOf(const Sample & trigger);

    //! Wraps a looping voice's position back inside the range it just ran out of.
    static void wrapPosition(Voice & voice, const PlayRange & range);

    std::array<std::unique_ptr<Sample>, maxSamples> m_samples;
    std::array<std::unique_ptr<Sample>, maxSamples> m_savedSamples;
    std::vector<Voice> m_voices;

    // Reusable audio-thread scratch buffers, kept as members so processAudio() does not allocate on
    // every callback. m_padBuffers is a pool of per-pad sub-mix buffers reused across callbacks.
    std::vector<double> m_mixBuffer;
    std::vector<std::pair<Sample *, std::vector<double>>> m_padBuffers;

    std::string m_name;
    //! 0 for 12 dB/oct, 1 for 24. See the second filter stage on Voice.
    float m_lpfSlope = 0.0f;
    float m_hpfSlope = 0.0f;
    float m_globalCutoff = 1.0f;
    float m_globalHpfCutoff = 0.0f;
    float m_authoredGlobalCutoff = 1.0f;
    float m_authoredGlobalHpfCutoff = 0.0f;
    bool m_channelMode = false;
    bool m_chromaticMode = false;
    //! Where each pad sits in chromatic mode. An octave apart until moved, which is what every pad of
    //! a project saved before pads could be placed still is.
    std::array<int, static_cast<size_t>(padCount)> m_chromaticPadNotes = defaultChromaticPadNotes();
    bool m_embedWaveData = true;
    std::string m_projectPath;
    std::vector<std::string> m_missingSamplePaths;
    PathResolver m_pathResolver;
    AudioFileReaderU m_audioFileReader;
    const size_t m_maxVoices = 32;
};

} // namespace noteahead

#endif // SAMPLER_DEVICE_HPP
