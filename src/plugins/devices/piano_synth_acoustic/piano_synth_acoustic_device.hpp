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

#ifndef PIANO_SYNTH_ACOUSTIC_DEVICE_HPP
#define PIANO_SYNTH_ACOUSTIC_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/modal_grand_string.hpp"
#include "../../../domain/dsp/piano_soundboard.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"

#include <array>
#include <bitset>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! Physically modelled acoustic grand, fitted to the Yamaha CP4's CFX sample: see ModalGrandString
//! for the strings and PianoSoundboard for the rest of the instrument.
//!
//! The pianist's side of it is here: the sustain pedal (CC 64) lifts every damper, so the keys ring
//! on after they are let go and the other strings ring in sympathy; the soft pedal (CC 67) moves the
//! hammers onto softer felt. The top keys have no dampers, as on the instrument.
class PianoSynthAcousticDevice : public Device
{
public:
    explicit PianoSynthAcousticDevice(std::string name);
    ~PianoSynthAcousticDevice() override;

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
    void processMidiProgramChange(uint8_t program, uint8_t channel) override;
    void processMidiAllNotesOff() override;

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    void loadPreset(int index);
    void applyPreset(int index, bool authored);

    //! A knob, by its key, 0..1 as stored
    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);

    bool sustainPedal() const;
    //! How many keys are sounding, for tests
    int activeVoiceCount() const;

    static constexpr int MaxVoices { 64 };

protected:
    void syncParameters() override;

private:
    struct Voice
    {
        ModalGrandString string;
        bool active { false };
        //! The key is up (released by finger)
        bool pendingRelease { false };
        //! The key has been struck again: this string rings out but no longer answers to it
        bool retired { false };
        //! Struck on the current block before audio renders; prevents stealing a simultaneous chord note
        bool justStruck { false };
        //! Struck string is still loud enough to suppress sympathetic doubling on the same key
        bool mutedSympathy { false };
    };

    float value(const QString & key) const;
    uint32_t nextStrikeSeed();
    void syncSoundboardTuning();
    void damp(Voice & voice);
    void updateSustainPedal(double level);
    //! Lets the pedal up, releasing the notes it was holding: for a pedal-up and for Reset All
    //! Controllers alike, so that a reset never leaves held notes ringing.
    void liftSustainPedal();
    int findVoice(uint8_t note) const;
    int allocateVoice();
    void updateOpenStrings();

    std::string m_name;
    std::vector<Voice> m_voices;
    PianoSoundboard m_soundboard;

    CascadedSvf m_lpfL {};
    CascadedSvf m_lpfR {};
    CascadedSvf m_hpfL {};
    CascadedSvf m_hpfR {};
    TrueStereoPanner m_panner {};
    DcBlocker m_dcBlockerL {};
    DcBlocker m_dcBlockerR {};

    ModalGrandString::Settings m_stringSettings {};
    float m_knock { 0.5f };
    float m_resonance { 0.5f };
    float m_lpfCutoff { 1.0f };
    float m_hpfCutoff { 0.0f };
    double m_sustainLevel { 0.0 };
    bool m_softPedal { false };
    bool m_sostenutoPedal { false };
    std::bitset<128> m_heldKeys {};
    std::bitset<128> m_sostenutoKeys {};
    uint32_t m_strikeRng { 0x12345678u };
    bool m_openStringsDirty { true };
};

} // namespace noteahead

#endif // PIANO_SYNTH_ACOUSTIC_DEVICE_HPP
