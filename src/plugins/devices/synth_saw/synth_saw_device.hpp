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

#ifndef SYNTH_SAW_DEVICE_HPP
#define SYNTH_SAW_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"
#include "synth_saw_oscillator.hpp"
#include "synth_saw_voice.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! 16-voice polyphonic sawtooth synthesizer inspired by SAW: four morphable saw models
//! (Fourier/Gibbs, Lanczos Smooth, PolyBLEP, Curved Ramp), 1-8 stereo unison layers,
//! three per-voice non-linear filters (Ladder, MS Sallen-Key, SVF), and 2 mod slots.
class SynthSawDevice : public Device
{
public:
    static constexpr size_t MaxVoices { 16 };

    enum class VoiceMode
    {
        Poly = 0,
        Mono = 1,
        Legato = 2
    };

    explicit SynthSawDevice(std::string name);
    ~SynthSawDevice() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;
    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    static std::string typeIdString();

    void processDeviceMidiNoteOn(uint8_t note, uint8_t velocity) override;
    void processDeviceMidiNoteOff(uint8_t note) override;
    void processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel) override;
    void processMidiPitchBend(uint16_t value, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    void advanceIdle(const AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void loadPreset(int index);
    void applyPreset(int index, bool authored);

    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);
    int choice(const QString & key) const;
    void setChoice(const QString & key, int value);
    bool envLink() const;
    void setEnvLink(bool linked);

    std::vector<float> previewWaveform(size_t points) const;

protected:
    void syncParameters() override;

private:
    float value(const QString & key) const;
    size_t allocateVoice(uint8_t note);
    double voiceSpreadPan(size_t slot) const;
    void syncVoiceSettings();
    std::optional<uint8_t> topHeldKey() const;

    std::string m_name;
    SynthSawTableBank m_tableBank;
    std::array<SynthSawVoice, MaxVoices> m_voices {};
    SynthSawVoice::Settings m_voiceSettings {};
    uint64_t m_ageCounter { 0 };

    VoiceMode m_voiceMode { VoiceMode::Poly };
    std::vector<uint8_t> m_heldKeys;
    std::optional<uint8_t> m_monoSoundingNote;
    std::optional<double> m_lastPlayedNote {};
    double m_monoVelocity { 1.0 };
    size_t m_polyNextVoice { 0 };
    std::optional<size_t> m_monoPanSlot {};

    CascadedSvf m_lpfL {};
    CascadedSvf m_lpfR {};
    CascadedSvf m_hpfL {};
    CascadedSvf m_hpfR {};
    TrueStereoPanner m_panner {};
    DcBlocker m_dcBlockerL {};
    DcBlocker m_dcBlockerR {};

    int m_pitchBendRange { 2 };
    float m_lpfCutoff { 1.0f };
    float m_hpfCutoff { 0.0f };
    float m_panSpread { 0.0f };
};

} // namespace noteahead

#endif // SYNTH_SAW_DEVICE_HPP
