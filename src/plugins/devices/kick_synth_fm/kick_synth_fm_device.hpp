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

#ifndef KICK_SYNTH_FM_DEVICE_HPP
#define KICK_SYNTH_FM_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/drum/fm_drum_engine.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"
#include "../../../domain/dsp/upsampler.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

//! A standalone four-operator FM kick synthesizer built on FmDrumEngine, with a kick-focused
//! tuning range (20-300 Hz), per-operator and noise bypass toggles, oversampled output drive,
//! master low/high pass filters, and optional Chromatic playback around C-3.
class KickSynthFmDevice : public Device
{
public:
    static constexpr size_t OperatorCount { FmDrumEngine::OperatorCount };

    // Ranges of the controls, what a knob's travel maps onto. The dialog reads the same ones.
    static constexpr double MinFrequency { 20.0 };
    static constexpr double MaxFrequency { 300.0 };
    static constexpr double MinRatio { 0.25 };
    static constexpr double MaxRatio { 16.0 };
    static constexpr double MaxPitchSemitones { 48.0 };
    static constexpr double MinPitchDecaySeconds { 0.001 };
    static constexpr double MaxPitchDecaySeconds { 1.0 };
    static constexpr double MaxAttackSeconds { 1.0 };
    static constexpr double MinDecaySeconds { 0.005 };
    static constexpr double MaxDecaySeconds { 8.0 };
    static constexpr double MinNoiseCutoffHz { 20.0 };
    static constexpr double MaxNoiseCutoffHz { 20000.0 };

    //! C-3: the note that plays the kick as it is set in Chromatic mode
    static constexpr int RootNote { 36 };
    static constexpr double MaxChromaticSemitones { 24.0 };

    //! The output drive's curve. Saved by ordinal: append only.
    enum class DriveMode
    {
        //! tanh: rounds the peaks off
        Soft,
        //! Clipped straight at full scale: the loudest and the hardest
        Hard,
        //! Folded back from full scale: overtones that move with the level
        Fold,
        //! Lop-sided: even harmonics, the warmth of a valve
        Tube,
        Count
    };

    explicit KickSynthFmDevice(std::string name);
    ~KickSynthFmDevice() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    static std::string typeIdString();

    std::vector<std::string> modulationPriority() const override;
    std::vector<std::string> modulationWheelTargets() const override;
    std::vector<MidiCcController> deviceMidiCcControllers() const override;

    //! A note plays the kick at its own pitch only in Chromatic mode, so there is no octave to shift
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

    //! A parameter by its full key, 0..1 as stored: a knob, or a switch at 0 or 1
    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);
    //! A discrete parameter's value, e.g. the algorithm or drive mode
    int discrete(const QString & key) const;
    void setDiscrete(const QString & key, int value);

    //! Operator 1's envelope as set, in seconds / 0..1, for the waveform overlay
    double carrierAttackSeconds() const;
    double carrierDecaySeconds() const;
    double carrierCurve() const;

    //! How far into the hit the kick is sounding now, in seconds, or nothing when it is silent
    std::optional<double> elapsedSeconds() const;

protected:
    void syncParameters() override;

private:
    float value(const std::string & key) const;
    double unitsOf(const std::string & key) const;
    void updateDriveCache();
    double outputDrive(double input) const;

    std::string m_name;
    FmDrumEngine m_engine {};

    Decimator m_decimator {};
    uint8_t m_oversampleFactor { 2 };

    CascadedSvf m_lpf {};
    CascadedSvf m_hpf {};
    float m_lpfCutoff { 1.0f };
    float m_hpfCutoff { 0.0f };
    double m_drive { 0.0 };
    DriveMode m_driveMode { DriveMode::Soft };
    double m_driveGain { 0.0 };
    double m_driveNorm { 1.0 };
    double m_tubePosGain { 0.0 };

    TrueStereoPanner m_panner {};
    DcBlocker m_dcBlockerL {};
    DcBlocker m_dcBlockerR {};

    double m_baseFrequencyHz { 48.0 };
    double m_transposeSemitones { 0.0 };
    bool m_chromatic { false };

    double m_carrierAttackSeconds { 0.0 };
    double m_carrierDecaySeconds { 0.6 };
    double m_carrierCurve { 0.6 };

    size_t m_elapsedFrames { 0 };
    bool m_struck { false };
};

} // namespace noteahead

#endif // KICK_SYNTH_FM_DEVICE_HPP
