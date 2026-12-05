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

#ifndef KICK_909_DEVICE_HPP
#define KICK_909_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/drum/drum_amp_envelope.hpp"
#include "../../../domain/dsp/drum/drum_strike.hpp"
#include "../../../domain/dsp/drum/kick_909_engine.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"

#include <optional>
#include <string>

namespace noteahead {

//! The TR-909 bass drum with the RD-9's Pitch and Pitch Depth, plus Drive: see Kick909Engine.
//!
//! Every note plays the drum as it is set, unless Chromatic is on: then the note moves the sweep as
//! Pitch does, C-3 playing it as set. The decays stay where they are, so it plays as a tuned 909
//! rather than as a sample played faster.
class Kick909Device : public Device
{
public:
    //! C-3: the note that plays the drum as it is set in Chromatic mode
    static constexpr int RootNote { 36 };

    explicit Kick909Device(std::string name);
    ~Kick909Device() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;
    std::vector<std::string> modulationWheelTargets() const override;

    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    static std::string typeIdString();

    //! A note picks the pitch in Chromatic mode and nothing otherwise, so there is no octave to
    //! shift it by
    bool supportsOctave() const override;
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

    void loadPreset(int index);
    void applyPreset(int index, bool authored);

    //! A knob, by its key, 0..1 as stored
    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);

    //! The envelope's times as the knobs set them, for the waveform overlay
    double ampAttackSeconds() const;
    double ampHoldSeconds() const;
    double ampDecaySeconds() const;
    double ampReleaseSeconds() const;
    //! False at the defaults: Sustain at full with no attack or release leaves the drum as it is.
    bool ampEnvelopeEnabled() const;

    bool chromatic() const;
    void setChromatic(bool chromatic);

    bool enhancedDecay() const;
    void setEnhancedDecay(bool enhanced);

    //! How far into the hit sounding now, in seconds, or nothing when the drum is silent. What the
    //! waveform view's playhead runs on.
    std::optional<double> elapsedSeconds() const;

protected:
    void syncParameters() override;

private:
    double noteRatio(uint8_t note) const;
    void syncEngine();
    void syncAmpEnvelope();
    float value(const QString & key) const;

    std::string m_name;
    Kick909Engine m_engine {};

    CascadedSvf m_lpf {};
    CascadedSvf m_hpf {};

    TrueStereoPanner m_panner {};

    DrumAmpEnvelope m_ampEnvelope {};

    DrumStrike m_strike;
    bool m_ampEnvelopeEnabled { false };

    DcBlocker m_dcBlockerL {};
    DcBlocker m_dcBlockerR {};

    bool m_chromatic { false };
    bool m_enhancedDecay { true };
    //! The note that last struck the drum, for Pitch to follow it while it rings
    uint8_t m_note { RootNote };
    //! Output frames since the drum was last struck, for the playhead
    size_t m_elapsedFrames { 0 };
    float m_velocitySensitivity { 0.7f };
    float m_lpfCutoff { 1.0f };
    float m_hpfCutoff { 0.0f };
};

} // namespace noteahead

#endif // KICK_909_DEVICE_HPP
