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

#ifndef KICK_SYNTH_EDM_DEVICE_HPP
#define KICK_SYNTH_EDM_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "../../../domain/dsp/true_stereo_panner.hpp"
#include "../../../domain/dsp/upsampler.hpp"
#include "../../../domain/tracker/parameter_display.hpp"
#include "kick_edm_layer.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace noteahead {

//! A synthesized electronic kick of two layers, each a body, a beater knock and an attack click
//! side by side (see KickEdmLayer), summed into a drive and a pair of filters, with one LFO that can
//! move either layer or both.
//!
//! The layers have the same parameters under their own key prefix, Constants::NahdXml::
//! xmlKeyLayerPrefix(): "layerA_tune" and "layerB_tune".
class KickSynthEdmDevice : public Device
{
public:
    static constexpr size_t LayerCount { 2 };

    //! Which column of a layer's tab a knob stands in
    enum class Section
    {
        Body,
        Amp,
        Beater,
        Click,
        Output
    };

    //! A layer's continuous parameter: its key without the layer prefix, and how it reads out
    struct LayerParameter
    {
        QString key;
        Section section;
        ParameterDisplay display;
        //! In the display's units
        double defaultUnits;
        //! The knob's name under its column's heading, which says the rest: "Tune" under Beater
        //! for what automation lists as "Beater Tune". Untranslated, in the "KickSynthEdm" context.
        const char * shortLabel = nullptr;
        //! What the knob does, where its name does not say, untranslated in the "KickSynthEdm" context
        const char * toolTip = nullptr;
    };

    //! In the order the dialog shows them
    static const std::vector<LayerParameter> & layerParameters();

    //! What the LFO can move. Saved by ordinal: append only.
    enum class LfoTarget
    {
        Tune,
        TuneA,
        TuneB,
        PitchDepthA,
        PitchDepthB,
        ShapeA,
        ShapeB,
        DecayA,
        DecayB,
        BeaterTuneA,
        BeaterTuneB,
        LevelA,
        LevelB,
        Drive,
        LpfCutoff,
        Count
    };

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

    explicit KickSynthEdmDevice(std::string name);
    ~KickSynthEdmDevice() override;

    std::string name() const override;
    std::string category() const override;
    std::string typeName() const override;
    std::string typeId() const override;
    static std::string typeIdString();

    std::vector<std::string> modulationPriority() const override;
    std::vector<std::string> modulationWheelTargets() const override;
    AutomatableParameterList automatableParameters() const override;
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
    void copyLayer(size_t sourceLayer, size_t targetLayer);

    //! The key of a layer's parameter, prefix and all
    static std::string layerKey(size_t layer, const QString & key);

    //! A parameter by its full key, 0..1 as stored: a knob, or a switch at 0 or 1
    float knob(const QString & key) const;
    void setKnob(const QString & key, float value);
    //! A discrete parameter's value, the LFO's waveform say
    int discrete(const QString & key) const;
    void setDiscrete(const QString & key, int value);

    //! A layer's amp envelope as set, in seconds, for the waveform overlay
    double ampAttackSeconds(size_t layer) const;
    double ampHoldSeconds(size_t layer) const;
    double ampDecaySeconds(size_t layer) const;
    double ampCurve(size_t layer) const;

    //! C-3: the note that plays the kick as it is set in Chromatic mode
    static constexpr int RootNote { 36 };
    static constexpr double MaxChromaticSemitones { 24.0 };

    //! How far into the hit the kick is sounding now, in seconds, or nothing when it is silent
    std::optional<double> elapsedSeconds() const;

protected:
    void syncParameters() override;

private:
    //! A layer's settings from its knobs, with @p modulation moving one of them first
    KickEdmLayer::Settings layerSettings(size_t layer, const std::optional<std::pair<QString, float>> & modulation) const;
    void applyLfo(double lfoValue);
    void configureLfo(double bpm);
    void updateDriveCache();
    double unitsOf(const std::string & key, std::optional<float> position = {}) const;
    float value(const std::string & key) const;
    double outputDrive(double input) const;
    void publishLfoLeds();

    std::string m_name;
    std::array<KickEdmLayer, LayerCount> m_layers {};
    std::array<KickEdmLayer::Settings, LayerCount> m_layerSettings {};

    Lfo m_lfo {};
    LfoTarget m_lfoTarget { LfoTarget::Tune };
    Lfo::Waveform m_lfoWaveform { Lfo::Waveform::Sine };
    Lfo::Mode m_lfoMode { Lfo::Mode::Normal };
    float m_lfoRate { 0.5f };
    int m_lfoRateDivider { 1 };
    double m_lfoIntensity { 0.0 };
    bool m_lfoFreeRun { false };
    //! Samples left before the LFO is read again: it moves the knobs at control rate
    uint32_t m_lfoCountdown { 0 };

    // Cached normalized knob positions so audio-thread LFO modulation allocates nothing
    float m_baseDrivePos { 0.0f };
    float m_baseLpfCutoffPos { 1.0f };
    std::array<float, LayerCount> m_baseTunePos {};
    std::array<float, LayerCount> m_basePitchDepthPos {};
    std::array<float, LayerCount> m_baseShapePos {};
    std::array<float, LayerCount> m_baseDecayPos {};
    std::array<float, LayerCount> m_baseBeaterTunePos {};
    std::array<float, LayerCount> m_baseLevelPos {};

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

    bool m_chromatic { false };
    double m_transposeSemitones { 0.0 };
    float m_velocitySensitivity { 0.7f };
    size_t m_elapsedFrames { 0 };
    bool m_struck { false };
};

} // namespace noteahead

#endif // KICK_SYNTH_EDM_DEVICE_HPP
