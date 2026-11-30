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

#ifndef SYNTH_5_DEVICE_HPP
#define SYNTH_5_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/noise_source.hpp"
#include "../../../domain/dsp/synth_5_voice.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"

#include <QString>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace noteahead {

//! A five-voice polyphonic analog synthesizer modelled after the Sequential Circuits Prophet-5.
//!
//! Features two multi-waveform oscillators per voice with Osc A -> Osc B hard sync, white noise,
//! per-voice audio-rate Poly-Mod, switchable Rev 3 (CEM3320) / Rev 2 (SSM2040) 4-pole low-pass
//! filters, dual exponential ADSRs, Unison with note priority and glide, global LFO + Wheel-Mod,
//! and a Vintage macro control.
class Synth5Device : public Device
{
public:
    static constexpr size_t MaxVoices { 5 };
    static constexpr size_t LfoLed { 0 };

    enum class NotePriority
    {
        Low,
        High,
        Last
    };

    explicit Synth5Device(std::string name);
    ~Synth5Device() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;
    std::vector<std::string> modulationWheelTargets() const override;

    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    static std::string typeIdString();

    void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) override;
    void processDeviceMidiNoteOff(uint8_t note) override;
    void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) override;
    void processMidiPitchBend(uint16_t value, uint8_t channel) override;
    void processMidiProgramChange(uint8_t program, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    void advanceIdle(const AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    void loadPreset(int index);
    void applyPreset(int index, bool authored);

    //! Continuous knob, 0..1 as stored
    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);

    //! Discrete switch, selector, or integer parameter (e.g. coarse semitones)
    int choice(const QString & key) const;
    void setChoice(const QString & key, int value);

    //! Samples two cycles of Oscillator A (0) or B (1) for UI waveform previews
    std::vector<float> oscillatorPreview(size_t oscillator, size_t points) const;

    //! For unit tests inspecting voice allocation
    size_t activeVoiceCount() const;
    std::vector<uint8_t> soundingNotes() const;

protected:
    void syncParameters() override;

private:
    float value(const QString & key) const;
    int intValue(const QString & key) const;
    size_t allocateVoice(uint8_t note);
    void handleNoteOn(uint8_t note, uint8_t velocity);
    void handleNoteOff(uint8_t note);
    std::optional<std::pair<uint8_t, double>> priorityHeldNote() const;
    void advanceSharedLfo(uint32_t frames);
    double lfoHz(double knob) const;

    std::string m_name;
    std::array<Synth5Voice, MaxVoices> m_voices {
        Synth5Voice { 0 }, Synth5Voice { 1 }, Synth5Voice { 2 }, Synth5Voice { 3 }, Synth5Voice { 4 }
    };
    Synth5Voice::Settings m_voiceSettings {};

    // Voice & modulation state
    std::vector<std::pair<uint8_t, double>> m_heldKeys;
    std::optional<double> m_lastPlayedNote;
    uint64_t m_noteOrder { 0 };
    size_t m_nextVoice { 0 };
    bool m_unison { false };
    double m_unisonDetune { 0.25 };
    NotePriority m_notePriority { NotePriority::Low };
    double m_panSpread { 0.0 };
    double m_velocitySensitivity { 0.0 };
    int m_pitchBendRange { 2 };

    // Shared LFO + Wheel-Mod noise
    bool m_lfoSaw { false };
    bool m_lfoTriangle { true };
    bool m_lfoSquare { false };
    double m_lfoRateKnob { 0.5 };
    double m_lfoPhase { 0.0 };
    double m_lfoValue { 0.0 };
    NoiseSource m_wheelNoise { 0x5E5D9999u };

    // Dry output stage (panning + output filters + DC blockers)
    double m_lpfCutoff { 1.0 };
    double m_hpfCutoff { 0.0 };
    TrueStereoPanner m_panner;
    CascadedSvf m_lpfL;
    CascadedSvf m_lpfR;
    CascadedSvf m_hpfL;
    CascadedSvf m_hpfR;
    DcBlocker m_dcBlockerL;
    DcBlocker m_dcBlockerR;
};

} // namespace noteahead

#endif // SYNTH_5_DEVICE_HPP
