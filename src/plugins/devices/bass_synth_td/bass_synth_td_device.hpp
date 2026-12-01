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

#ifndef BASS_SYNTH_TD_DEVICE_HPP
#define BASS_SYNTH_TD_DEVICE_HPP

#include "../../../domain/devices/device.hpp"
#include "../../../domain/dsp/adsr_envelope.hpp"
#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/dc_blocker.hpp"
#include "../../../domain/dsp/one_pole_filter.hpp"
#include "../../../domain/dsp/poly_blep_oscillator.hpp"
#include "../../../domain/dsp/upsampler.hpp"
#include "td_diode_ladder_filter.hpp"

#include <mutex>
#include <vector>

namespace noteahead {

class BassSynthTdDevice : public Device
{
public:
    explicit BassSynthTdDevice(std::string name);
    ~BassSynthTdDevice() override;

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

    //! Loads a factory patch as the user's own choice: it becomes the patch, and it is what gets
    //! saved. A program change in a song takes the same patch on the automation layer instead, so
    //! that playback cannot bake itself into the project.
    void loadPreset(int index);

    void processAudio(AudioContext & context) override;
    bool hasActiveAudio() const override;

    void reset() override;
    void resetDeviceAudio() override;

    void serializeToXml(ProjectWriter & writer) const override;
    void deserializeFromXml(ProjectReader & reader) override;

    // Parameter accessors
    PolyBlepOscillator::Waveform waveform() const;
    void setWaveform(PolyBlepOscillator::Waveform wave);
    float tuning() const;
    void setTuning(float tuning);

    float subLevel() const;
    void setSubLevel(float level);
    int subOctave() const;
    void setSubOctave(int octave);

    float lpfCutoff() const;
    void setLpfCutoff(float cutoff);
    float lpfResonance() const;
    void setLpfResonance(float resonance);
    float hpfCutoff() const;
    void setHpfCutoff(float cutoff);
    float envMod() const;
    void setEnvMod(float mod);
    float decay() const;
    void setDecay(float decay);

    float accent() const;
    void setAccent(float accent);
    float slide() const;
    void setSlide(float slide);
    int pitchBendRange() const;
    void setPitchBendRange(int range);
    float currentPitchBendOffset() const;

    float distDrive() const;
    void setDistDrive(float drive);
    float distTone() const;
    void setDistTone(float tone);
    float distLevel() const;
    void setDistLevel(float level);

protected:
    void syncParameters() override;

private:
    //! \param authored Whether the preset is the user's choice or a program change from a song.
    void applyPreset(int index, bool authored);

    struct Voice
    {
        PolyBlepOscillator vco;
        PolyBlepOscillator sub;
        OnePoleFilter squareCoupling;
        OnePoleFilter squareEdge;
        double lastSquareRate { 0.0 };
        TdDiodeLadderFilter lpf;
        CascadedSvf hpf;
        AdsrEnvelope filterEg;
        AdsrEnvelope ampEg;

        uint8_t note { 0 };
        double frequency { 0.0 };
        double glideFrequency { 0.0 };
        bool active { false };
        bool gateHeld { false };
        bool accent { false };
        float velocity { 1.0f };
        double accentSweep { 0.0 };

        void reset();
        void release();
        double nextAcidSquare(double freqHz, double sampleRate);
    };

    Voice m_voice;

    // Internal parameter storage
    PolyBlepOscillator::Waveform m_waveform { PolyBlepOscillator::Waveform::Saw };
    float m_tuning { 0.5f };
    float m_subLevel { 0.0f };
    int m_subOctave { 1 };

    float m_lpfCutoff { 0.5f };
    float m_lpfResonance { 0.0f };
    float m_hpfCutoff { 0.0f };
    float m_envMod { 0.5f };
    float m_decay { 0.5f };

    float m_accent { 0.5f };
    float m_slide { 0.0f };

    float m_distDrive { 0.0f };
    float m_distTone { 0.5f };
    float m_distLevel { 1.0f };

    OnePoleFilter m_distToneFilter;
    float m_lastDistTone { -1.0f };
    uint32_t m_lastDistToneRate { 0 };

    double m_vcoBasePitchRatio { 1.0 };
    double m_subBasePitchRatio { 0.5 };
    double m_slideCoeff { 1.0 };
    uint32_t m_lastOversampledRate { 0 };

    Decimator m_downsamplerL;
    Decimator m_downsamplerR;

    DcBlocker m_dcBlockerL;
    DcBlocker m_dcBlockerR;

    uint16_t m_pitchBend { 8192 };
    int m_pitchBendRange { 2 };

    void updateEnvelopeTimes();
    void handleNoteOn(uint8_t note, uint8_t velocity);
    void handleNoteOff(uint8_t note);
    double midiNoteToFreq(uint8_t note) const;

    std::string m_name;
};

} // namespace noteahead

#endif // BASS_SYNTH_TD_DEVICE_HPP
