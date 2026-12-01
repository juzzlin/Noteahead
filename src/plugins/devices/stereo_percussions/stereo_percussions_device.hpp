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

#ifndef STEREO_PERCUSSIONS_DEVICE_HPP
#define STEREO_PERCUSSIONS_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"
#include "../../../domain/tracker/parameter_display.hpp"
#include "stereo_percussion_hit.hpp"

#include <array>
#include <atomic>
#include <random>
#include <string>

namespace noteahead {

//! The small percussion that fills out the sides of a mix: ticks, shakers, rims, claps, wood, metal,
//! skins and rustle. One engine per patch, played chromatically. Every hit gets a pan, pitch, decay,
//! color, level and timing of its own within the Random amounts, so no two are alike, and Width
//! scales how far the hits scatter across the stereo field and how much their sides differ.
//!
//! In Manual mode every note is one hit. In Pattern mode a note plays a Euclidean rhythm from its
//! note-on until its note-off, in time with the song, and in ManualPattern mode it plays the steps
//! edited by hand instead.
class StereoPercussionsDevice : public Device
{
public:
    using Engine = StereoPercussionHit::Engine;

    //! Saved by ordinal: append only.
    enum class Mode
    {
        //! Every note is one hit
        Manual,
        //! A note plays the Euclidean pattern for as long as it is held
        Pattern,
        //! A note plays the manually edited step pattern for as long as it is held
        ManualPattern,
        Count
    };

    //! The length of a pattern step. Saved by ordinal: append only.
    enum class Rate
    {
        Quarter,
        Eighth,
        EighthTriplet,
        Sixteenth,
        SixteenthTriplet,
        ThirtySecond,
        Count
    };

    //! Which column of the dialog a knob stands in
    enum class Section
    {
        Sound,
        Random,
        Pattern,
        Output
    };

    //! A continuous parameter: its key, and how it reads out
    struct KnobParameter
    {
        QString key;
        Section section;
        ParameterDisplay display;
        //! In the display's units
        double defaultUnits;
        //! The knob's name under its column's heading, untranslated, in the "StereoPercussions" context
        const char * shortLabel = nullptr;
        //! What the knob does, where its name does not say, untranslated in the "StereoPercussions" context
        const char * toolTip = nullptr;
    };

    //! In the order the dialog shows them
    static const std::vector<KnobParameter> & knobParameters();

    //! The most hits that sound at once; the quietest gives way to a new one
    static constexpr size_t MaxHits { 32 };
    //! C-4: the note that plays at Tune
    static constexpr int RootNote { 60 };
    //! How far apart a hit's two sides get at full Width
    static constexpr double MaxDecorrelation { 0.6 };
    //! The longest pattern
    static constexpr int MaxSteps { 32 };
    //! Matches the default 16-step / 7-pulse Euclidean pattern
    static constexpr uint32_t DefaultStepMask { 0x54A9u };
    //! How much quieter than the note an off-beat hit is at full Accent
    static constexpr double MaxAccentDb { 12.0 };
    //! The second hit of a ratcheted step, relative to the first
    static constexpr double RatchetLevel { 0.7 };

    //! Whether @p mode drives the internal step sequencer
    static bool isPatternMode(Mode mode);
    //! Whether step @p step of a Euclidean rhythm of @p pulses in @p steps, delayed by @p rotate
    //! steps, is a hit. The pulses are spread as evenly as the steps allow, the first on step 0.
    static bool isPulse(int step, int steps, int pulses, int rotate);
    //! How long a step is, in beats
    static double stepBeats(Rate rate);

    explicit StereoPercussionsDevice(std::string name);
    ~StereoPercussionsDevice() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    static std::string typeIdString();

    std::vector<std::string> modulationPriority() const override;
    std::vector<std::string> modulationWheelTargets() const override;
    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) override;
    void processDeviceMidiNoteOff(uint8_t note) override;
    void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    //! A parameter by its key, 0..1 as stored
    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);
    //! A discrete parameter's value: the engine
    int discrete(const QString & key) const;
    void setDiscrete(const QString & key, int value);

    Engine engine() const;
    void setEngine(Engine engine);
    Mode mode() const;
    void setMode(Mode mode);
    Rate rate() const;
    void setRate(Rate rate);

    //! Active playhead step (0..steps-1) when playing a pattern, or -1 when idle
    int currentStep() const;
    uint32_t stepMask() const;
    bool isStepActive(int step) const;
    //! Enables or disables @p step in the manual mask, switching Euclidean mode to ManualPattern
    void setStepEnabled(int step, bool enabled);
    void clearManualSteps();

    //! Puts every parameter back to its default, then sets what factory preset @p index names
    void loadPreset(int index);

protected:
    void syncParameters() override;

private:
    struct Settings
    {
        Engine engine = Engine::Tick;
        Mode mode = Mode::Manual;
        int steps = 16;
        int pulses = 7;
        int rotate = 0;
        uint32_t stepMask { DefaultStepMask };
        Rate rate = Rate::Sixteenth;
        double probability = 1.0;
        double ratchet = 0.0;
        double accent = 0.0;
        double tuneHz = 2000.0;
        double color = 0.5;
        double attackSeconds = 0.0;
        double decaySeconds = 0.08;
        double panRandom = 0.0;
        double pitchRandomSemitones = 0.0;
        double decayRandom = 0.0;
        double colorRandom = 0.0;
        double levelRandomDb = 0.0;
        double timingRandomSeconds = 0.0;
        double width = 1.0;
        double level = 1.0;
        double velocitySensitivity = 0.7;
        float lpfCutoff = 1.0f;
        float hpfCutoff = 0.0f;
    };

    //! The pattern a held note is playing
    struct PatternState
    {
        bool active = false;
        uint8_t note = 0;
        uint8_t velocity = 0;
        //! Steps since the note-on, not wrapped: what tells a step on the beat
        int64_t step = 0;
        //! How far into the step, 0..1
        double phase = 0.0;
        //! The note-on's step, struck with the first frame of the next block
        bool firstStepPending = false;
        //! A note-off that came before the first step was struck
        bool stopAfterFirstStep = false;
        bool ratchetPending = false;
        double ratchetLevel = 1.0;
    };

    //! A hit for @p note, with this hit's share of randomness drawn. @p levelScale is the accent's.
    StereoPercussionHit::Settings hitSettings(uint8_t note, uint8_t velocity, double levelScale = 1.0);
    StereoPercussionHit & allocateHit();
    //! Moves the pattern on by one frame, striking whatever falls on it
    void advancePattern(double bpm, double sampleRate);
    void strikeStep(double sampleRate);
    bool isStepActiveUnlocked(int step) const;
    void writeStepMaskParameters(uint32_t mask);
    double unitsOf(const QString & key) const;
    float value(const std::string & key) const;
    //! -1..1
    double bipolarRandom();
    //! 0..1
    double unitRandom();

    std::string m_name;
    Settings m_settings {};
    std::array<StereoPercussionHit, MaxHits> m_hits {};
    //! Hits struck since the last block. They start with the block, at its sample rate: before the
    //! first block the device does not know the rate yet, and a hit started then would be out of tune.
    std::array<StereoPercussionHit::Settings, MaxHits> m_pendingHits {};
    size_t m_pendingHitCount { 0 };
    PatternState m_pattern {};
    std::atomic<int> m_playheadStep { -1 };

    static constexpr uint32_t RngSeed { 0x5e7e0f00 };
    std::mt19937 m_rng { RngSeed };
    std::uniform_real_distribution<double> m_unit { 0.0, 1.0 };

    CascadedSvf m_lpfLeft;
    CascadedSvf m_lpfRight;
    CascadedSvf m_hpfLeft;
    CascadedSvf m_hpfRight;
    TrueStereoPanner m_panner;
};

} // namespace noteahead

#endif // STEREO_PERCUSSIONS_DEVICE_HPP
