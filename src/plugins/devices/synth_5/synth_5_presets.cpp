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

#include "synth_5_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../domain/dsp/synth_5_voice.hpp"
#include "synth_5_keys.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

float cutoffKnob(double hz)
{
    return static_cast<float>(std::log(std::clamp(hz, Synth5Voice::LowestCutoffHz, Synth5Voice::HighestCutoffHz) / Synth5Voice::LowestCutoffHz) / std::log(Synth5Voice::HighestCutoffHz / Synth5Voice::LowestCutoffHz));
}

float attackKnob(double seconds)
{
    return static_cast<float>(std::log(std::clamp(seconds, 0.001, 8.0) / 0.001) / std::log(8000.0));
}

float decayKnob(double seconds)
{
    return static_cast<float>(std::log(std::clamp(seconds, 0.005, 12.0) / 0.005) / std::log(2400.0));
}

float lfoRateKnob(double hz)
{
    return static_cast<float>(std::log(std::clamp(hz, 0.05, 30.0) / 0.05) / std::log(30.0 / 0.05));
}

float bipolarKnob(double pct)
{
    return static_cast<float>((std::clamp(pct, -100.0, 100.0) + 100.0) / 200.0);
}

float fineKnob(double cents)
{
    return static_cast<float>((std::clamp(cents, -50.0, 50.0) + 50.0) / 100.0);
}

float onOff(bool enabled)
{
    return enabled ? 1.0f : 0.0f;
}

struct Patch
{
    // Osc A
    int oscACoarse { 0 };
    bool oscASaw { true };
    bool oscAPulse { false };
    double oscAPw { 0.5 };
    bool oscASync { false };

    // Osc B
    int oscBCoarse { 0 };
    double oscBFineCents { 0.0 };
    bool oscBSaw { false };
    bool oscBTri { false };
    bool oscBPulse { false };
    double oscBPw { 0.5 };
    bool oscBLowFreq { false };
    bool oscBKeyboard { true };

    // Mixer
    double oscALevel { 1.0 };
    double oscBLevel { 0.0 };
    double noiseLevel { 0.0 };

    // Poly-Mod
    double polyModFilterEnvPct { 0.0 };
    double polyModOscBPct { 0.0 };
    bool polyModFreqA { false };
    bool polyModPwA { false };
    bool polyModFilter { false };

    // Filter
    int filterRev { 0 }; // 0 = Rev 3 (CEM3320), 1 = Rev 2 (SSM2040)
    double cutoffHz { 1790.0 };
    double resonance { 0.0 };
    double envAmount { 0.3 };
    double keyTrack { 0.5 };

    // Filter Env
    double fAtk { 0.001 };
    double fDec { 0.076 };
    double fSus { 0.5 };
    double fRel { 0.016 };

    // Amp Env
    double aAtk { 0.001 };
    double aDec { 0.052 };
    double aSus { 1.0 };
    double aRel { 0.016 };

    // LFO & Wheel-Mod
    bool lfoSaw { false };
    bool lfoTri { true };
    bool lfoSquare { false };
    double lfoRateHz { 1.22 };
    double modMix { 0.0 };
    double modDepth { 0.0 };
    bool wheelFreqA { false };
    bool wheelFreqB { false };
    bool wheelPwA { false };
    bool wheelPwB { false };
    bool wheelFilter { false };

    // Voice & Vintage
    bool unison { false };
    double unisonDetune { 0.25 };
    double glide { 0.0 };
    double vintage { 0.25 };
    double panSpread { 0.0 };
    double velocitySens { 0.0 };
};

SynthPreset buildPreset(const std::string & name, const Patch & p)
{
    std::map<std::string, float> m {
        { Xml::xmlKeyVco1Pitch().toStdString(), static_cast<float>(p.oscACoarse) },
        { Xml::xmlKeySawEnabled().toStdString(), onOff(p.oscASaw) },
        { Xml::xmlKeyPulseEnabled().toStdString(), onOff(p.oscAPulse) },
        { Xml::xmlKeyPulseWidth().toStdString(), static_cast<float>(p.oscAPw) },
        { Xml::xmlKeyVco1Sync().toStdString(), onOff(p.oscASync) },

        { Xml::xmlKeyVco2CoarseTune().toStdString(), static_cast<float>(p.oscBCoarse) },
        { Xml::xmlKeyVco2FineTune().toStdString(), fineKnob(p.oscBFineCents) },
        { Xml::xmlKeyVco2SawEnabled().toStdString(), onOff(p.oscBSaw) },
        { Xml::xmlKeyVco2TriangleEnabled().toStdString(), onOff(p.oscBTri) },
        { Xml::xmlKeyVco2PulseEnabled().toStdString(), onOff(p.oscBPulse) },
        { Xml::xmlKeyVco2PulseWidth().toStdString(), static_cast<float>(p.oscBPw) },
        { Xml::xmlKeyLowFreq().toStdString(), onOff(p.oscBLowFreq) },
        { Xml::xmlKeyVco2KeyboardControl().toStdString(), onOff(p.oscBKeyboard) },

        { Xml::xmlKeyVco1Level().toStdString(), static_cast<float>(p.oscALevel) },
        { Xml::xmlKeyVco2Level().toStdString(), static_cast<float>(p.oscBLevel) },
        { Xml::xmlKeyNoiseLevel().toStdString(), static_cast<float>(p.noiseLevel) },

        { Xml::xmlKeyPolyModFilterEnv().toStdString(), bipolarKnob(p.polyModFilterEnvPct) },
        { Xml::xmlKeyPolyModOscB().toStdString(), bipolarKnob(p.polyModOscBPct) },
        { Xml::xmlKeyPolyModFreqA().toStdString(), onOff(p.polyModFreqA) },
        { Xml::xmlKeyPolyModPwA().toStdString(), onOff(p.polyModPwA) },
        { Xml::xmlKeyPolyModFilter().toStdString(), onOff(p.polyModFilter) },

        { Xml::xmlKeyFilterType().toStdString(), static_cast<float>(p.filterRev) },
        { Xml::xmlKeyCutoff().toStdString(), cutoffKnob(p.cutoffHz) },
        { Xml::xmlKeyResonance().toStdString(), static_cast<float>(p.resonance) },
        { Xml::xmlKeyEnvMod().toStdString(), static_cast<float>(p.envAmount) },
        { Xml::xmlKeyKeyTrack().toStdString(), static_cast<float>(p.keyTrack) },

        { Xml::xmlKeyEnv1Attack().toStdString(), attackKnob(p.fAtk) },
        { Xml::xmlKeyEnv1Decay().toStdString(), decayKnob(p.fDec) },
        { Xml::xmlKeyEnv1Sustain().toStdString(), static_cast<float>(p.fSus) },
        { Xml::xmlKeyEnv1Release().toStdString(), decayKnob(p.fRel) },

        { Xml::xmlKeyEnv2Attack().toStdString(), attackKnob(p.aAtk) },
        { Xml::xmlKeyEnv2Decay().toStdString(), decayKnob(p.aDec) },
        { Xml::xmlKeyEnv2Sustain().toStdString(), static_cast<float>(p.aSus) },
        { Xml::xmlKeyEnv2Release().toStdString(), decayKnob(p.aRel) },

        { Xml::xmlKeyLfoSawEnabled().toStdString(), onOff(p.lfoSaw) },
        { Xml::xmlKeyLfoTriangleEnabled().toStdString(), onOff(p.lfoTri) },
        { Xml::xmlKeyLfoSquareEnabled().toStdString(), onOff(p.lfoSquare) },
        { Xml::xmlKeyLfoRate().toStdString(), lfoRateKnob(p.lfoRateHz) },
        { Xml::xmlKeyModMix().toStdString(), static_cast<float>(p.modMix) },
        { Xml::xmlKeyModDepth().toStdString(), static_cast<float>(p.modDepth) },
        { Xml::xmlKeyWheelModFreqA().toStdString(), onOff(p.wheelFreqA) },
        { Xml::xmlKeyWheelModFreqB().toStdString(), onOff(p.wheelFreqB) },
        { Xml::xmlKeyWheelModPwA().toStdString(), onOff(p.wheelPwA) },
        { Xml::xmlKeyWheelModPwB().toStdString(), onOff(p.wheelPwB) },
        { Xml::xmlKeyFilterModulation().toStdString(), onOff(p.wheelFilter) },

        { Xml::xmlKeyUnison().toStdString(), onOff(p.unison) },
        { Xml::xmlKeyUnisonDetune().toStdString(), static_cast<float>(p.unisonDetune) },
        { Xml::xmlKeyGlide().toStdString(), static_cast<float>(p.glide) },
        { Xml::xmlKeyVintage().toStdString(), static_cast<float>(p.vintage) },
        { Xml::xmlKeyPanSpread().toStdString(), static_cast<float>(p.panSpread) },
        { Xml::xmlKeyVelocitySensitivity().toStdString(), static_cast<float>(p.velocitySens) },
    };
    return { name, std::move(m) };
}

} // namespace

const std::vector<SynthPreset> & Synth5Presets::presets()
{
    static const std::vector<SynthPreset> list {
        { .name = "Init", .parameters = {} },
        // Fitted to Prophet-5 Rev 3 factory "11 Brass": bright 88% filter flare settling to ~273 Hz
        // base cutoff across warmly detuned dual saws (+8 cents).
        buildPreset("Brass", Patch {
                               .oscASaw = true,
                               .oscBFineCents = 8.0,
                               .oscBSaw = true,
                               .oscALevel = 0.85,
                               .oscBLevel = 0.85,
                               .cutoffHz = 273.0,
                               .resonance = 0.04,
                               .envAmount = 0.88,
                               .keyTrack = 0.37,
                               .fAtk = 0.010,
                               .fDec = 0.74,
                               .fSus = 0.25,
                               .fRel = 0.16,
                               .aAtk = 0.015,
                               .aDec = 1.5,
                               .aSus = 0.69,
                               .aRel = 0.16,
                               .vintage = 0.35,
                               .panSpread = 0.25,
                               .velocitySens = 0.35,
                             }),
        // Fitted to Prophet-5 Rev 2 factory "11 Brass": SSM2040 filter flaring over 81 ms and
        // settling into warm Rev 2 body (~9.5 dB peak-to-sustain drop).
        buildPreset("Warm Rev 2 Brass", Patch {
                                          .oscASaw = true,
                                          .oscBFineCents = -2.0,
                                          .oscBSaw = true,
                                          .oscBPulse = true,
                                          .oscBPw = 0.35,
                                          .oscALevel = 0.85,
                                          .oscBLevel = 0.8,
                                          .filterRev = 1,
                                          .cutoffHz = 1009.0,
                                          .resonance = 0.0,
                                          .envAmount = 1.0,
                                          .keyTrack = 0.47,
                                          .fAtk = 0.081,
                                          .fDec = 0.31,
                                          .fSus = 0.0,
                                          .fRel = 0.13,
                                          .aAtk = 0.018,
                                          .aDec = 1.2,
                                          .aSus = 0.43,
                                          .aRel = 0.15,
                                          .vintage = 0.5,
                                          .panSpread = 0.3,
                                          .velocitySens = 0.3,
                                        }),
        // Fitted to Prophet-5 Rev 3 factory "14 Percussive Electric Piano": hollow square/octave
        // triangle blend shaped through a warm 339 Hz full-key-tracked CEM3320 filter.
        buildPreset("Soft Poly Keys", Patch {
                                        .oscASaw = false,
                                        .oscAPulse = true,
                                        .oscAPw = 0.55,
                                        .oscBCoarse = 12,
                                        .oscBFineCents = 15.0,
                                        .oscBTri = true,
                                        .oscALevel = 0.85,
                                        .oscBLevel = 0.85,
                                        .cutoffHz = 339.0,
                                        .resonance = 0.17,
                                        .envAmount = 0.05,
                                        .keyTrack = 1.0,
                                        .fAtk = 0.002,
                                        .fDec = 1.2,
                                        .fSus = 0.65,
                                        .fRel = 0.22,
                                        .aAtk = 0.002,
                                        .aDec = 0.27,
                                        .aSus = 0.88,
                                        .aRel = 0.2,
                                        .vintage = 0.25,
                                        .panSpread = 0.2,
                                        .velocitySens = 0.4,
                                      }),
        buildPreset("Vintage Polysynth", Patch {
                                           .oscASaw = true,
                                           .oscAPulse = true,
                                           .oscAPw = 0.4,
                                           .oscBFineCents = 7.0,
                                           .oscBSaw = true,
                                           .oscALevel = 0.8,
                                           .oscBLevel = 0.7,
                                           .cutoffHz = 950.0,
                                           .resonance = 0.28,
                                           .envAmount = 0.45,
                                           .keyTrack = 0.6,
                                           .fAtk = 0.003,
                                           .fDec = 0.48,
                                           .fSus = 0.35,
                                           .fRel = 0.22,
                                           .aAtk = 0.003,
                                           .aDec = 0.4,
                                           .aSus = 0.8,
                                           .aRel = 0.2,
                                           .vintage = 0.45,
                                           .panSpread = 0.35,
                                         }),
        // Fitted to Prophet-5 Rev 2 factory "13 Muted Clav": narrow 12% pulse paired with 48%
        // square through a resonant SSM2040 filter decaying over ~1.4 s.
        buildPreset("Clavinet Pluck", Patch {
                                        .oscASaw = false,
                                        .oscAPulse = true,
                                        .oscAPw = 0.48,
                                        .oscBFineCents = 15.0,
                                        .oscBPulse = true,
                                        .oscBPw = 0.12,
                                        .oscALevel = 0.85,
                                        .oscBLevel = 0.88,
                                        .filterRev = 1,
                                        .cutoffHz = 2200.0,
                                        .resonance = 0.75,
                                        .envAmount = 0.38,
                                        .keyTrack = 0.69,
                                        .fAtk = 0.001,
                                        .fDec = 0.91,
                                        .fSus = 0.0,
                                        .fRel = 0.2,
                                        .aAtk = 0.001,
                                        .aDec = 1.4,
                                        .aSus = 0.12,
                                        .aRel = 0.35,
                                        .vintage = 0.2,
                                        .velocitySens = 0.6,
                                      }),
        // Fitted to Prophet-5 Rev 3 factory "12 Low Strings": detuned dual saws (-9.8 cents)
        // swelling in over 365 ms with ~1780 Hz CEM3320 cutoff and gentle string vibrato.
        buildPreset("Analog Strings", Patch {
                                        .oscASaw = true,
                                        .oscBFineCents = -9.8,
                                        .oscBSaw = true,
                                        .oscALevel = 0.8,
                                        .oscBLevel = 0.8,
                                        .cutoffHz = 1782.0,
                                        .resonance = 0.05,
                                        .envAmount = 0.22,
                                        .keyTrack = 0.57,
                                        .fAtk = 0.06,
                                        .fDec = 0.2,
                                        .fSus = 0.75,
                                        .fRel = 0.65,
                                        .aAtk = 0.365,
                                        .aDec = 0.58,
                                        .aSus = 0.84,
                                        .aRel = 0.55,
                                        .lfoRateHz = 5.2,
                                        .modDepth = 0.06,
                                        .wheelFreqA = true,
                                        .wheelFreqB = true,
                                        .vintage = 0.4,
                                        .panSpread = 0.45,
                                      }),
        buildPreset("Lush 5-Voice Pad", Patch {
                                          .oscASaw = true,
                                          .oscAPulse = true,
                                          .oscAPw = 0.45,
                                          .oscBCoarse = 12,
                                          .oscBFineCents = 8.0,
                                          .oscBSaw = true,
                                          .oscBTri = true,
                                          .oscALevel = 0.85,
                                          .oscBLevel = 0.55,
                                          .filterRev = 1,
                                          .cutoffHz = 540.0,
                                          .resonance = 0.25,
                                          .envAmount = 0.38,
                                          .keyTrack = 0.5,
                                          .fAtk = 0.9,
                                          .fDec = 1.6,
                                          .fSus = 0.6,
                                          .fRel = 1.2,
                                          .aAtk = 0.65,
                                          .aDec = 1.2,
                                          .aSus = 0.9,
                                          .aRel = 1.1,
                                          .lfoRateHz = 0.7,
                                          .modDepth = 0.18,
                                          .wheelPwA = true,
                                          .wheelFilter = true,
                                          .vintage = 0.55,
                                          .panSpread = 0.65,
                                        }),
        buildPreset("Dark Cinema Pad", Patch {
                                         .oscASaw = true,
                                         .oscBCoarse = -12,
                                         .oscBFineCents = -6.0,
                                         .oscBSaw = true,
                                         .oscALevel = 0.8,
                                         .oscBLevel = 0.7,
                                         .noiseLevel = 0.08,
                                         .polyModOscBPct = 14.0,
                                         .polyModFilter = true,
                                         .filterRev = 1,
                                         .cutoffHz = 280.0,
                                         .resonance = 0.32,
                                         .envAmount = 0.32,
                                         .keyTrack = 0.35,
                                         .fAtk = 1.1,
                                         .fDec = 2.0,
                                         .fSus = 0.45,
                                         .fRel = 1.6,
                                         .aAtk = 0.85,
                                         .aDec = 1.5,
                                         .aSus = 0.88,
                                         .aRel = 1.5,
                                         .vintage = 0.65,
                                         .panSpread = 0.5,
                                       }),
        // Fitted to Prophet-5 Rev 3 & Rev 2 factory "41 Pulse-Width Mod": resonant ~386 Hz low-pass
        // hollow pulse pad with deep LFO pulse-width modulation on both oscillators.
        buildPreset("PWM Hollow Pad", Patch {
                                        .oscASaw = false,
                                        .oscAPulse = true,
                                        .oscAPw = 0.52,
                                        .oscBFineCents = 1.0,
                                        .oscBPulse = true,
                                        .oscBPw = 0.48,
                                        .oscALevel = 0.8,
                                        .oscBLevel = 0.8,
                                        .cutoffHz = 386.0,
                                        .resonance = 0.55,
                                        .envAmount = 0.19,
                                        .keyTrack = 0.35,
                                        .fAtk = 0.36,
                                        .fDec = 1.2,
                                        .fSus = 0.55,
                                        .fRel = 0.8,
                                        .aAtk = 0.04,
                                        .aDec = 0.9,
                                        .aSus = 0.99,
                                        .aRel = 0.75,
                                        .lfoRateHz = 2.5,
                                        .modDepth = 0.78,
                                        .wheelPwA = true,
                                        .wheelPwB = true,
                                        .vintage = 0.35,
                                        .panSpread = 0.5,
                                      }),
        buildPreset("Sync Shimmer Pad", Patch {
                                          .oscACoarse = 7,
                                          .oscASaw = true,
                                          .oscASync = true,
                                          .oscBFineCents = 4.0,
                                          .oscBSaw = true,
                                          .oscALevel = 0.85,
                                          .oscBLevel = 0.4,
                                          .polyModFilterEnvPct = 28.0,
                                          .polyModFreqA = true,
                                          .cutoffHz = 1100.0,
                                          .resonance = 0.25,
                                          .envAmount = 0.34,
                                          .keyTrack = 0.5,
                                          .fAtk = 0.75,
                                          .fDec = 1.4,
                                          .fSus = 0.5,
                                          .fRel = 0.95,
                                          .aAtk = 0.55,
                                          .aDec = 1.1,
                                          .aSus = 0.88,
                                          .aRel = 0.95,
                                          .vintage = 0.3,
                                          .panSpread = 0.55,
                                        }),
        // Fitted to Prophet-5 Rev 3 factory "32 Sync II": Osc A +12 st synced to Osc B with +43.6%
        // Poly-Mod Filter Env -> Freq A sweeping formants cleanly down from 4x to 2x over 1.3 s.
        buildPreset("Sync Sweep Lead", Patch {
                                         .oscACoarse = 12,
                                         .oscASaw = true,
                                         .oscASync = true,
                                         .oscBSaw = true,
                                         .oscALevel = 1.0,
                                         .oscBLevel = 0.0,
                                         .polyModFilterEnvPct = 43.6,
                                         .polyModFreqA = true,
                                         .cutoffHz = 3748.0,
                                         .resonance = 0.0,
                                         .envAmount = 0.39,
                                         .keyTrack = 0.99,
                                         .fAtk = 0.002,
                                         .fDec = 1.3,
                                         .fSus = 0.12,
                                         .fRel = 0.15,
                                         .aAtk = 0.002,
                                         .aDec = 1.5,
                                         .aSus = 0.85,
                                         .aRel = 0.05,
                                         .glide = 0.12,
                                         .vintage = 0.2,
                                       }),
        // Fitted to Prophet-5 Rev 3 factory "48 Clangorous Bells": +24 st square carrier FM-modulated
        // by +9.75 st triangle (+11.2% Poly-Mod Osc B -> Freq A) for exact fc +/- fm sidebands.
        buildPreset("Metallic FM Bell", Patch {
                                          .oscACoarse = 24,
                                          .oscASaw = false,
                                          .oscAPulse = true,
                                          .oscAPw = 0.5,
                                          .oscBCoarse = 10,
                                          .oscBFineCents = -25.0,
                                          .oscBTri = true,
                                          .oscALevel = 0.54,
                                          .oscBLevel = 0.38,
                                          .polyModOscBPct = 11.2,
                                          .polyModFreqA = true,
                                          .cutoffHz = 1381.0,
                                          .resonance = 0.24,
                                          .envAmount = 0.15,
                                          .keyTrack = 0.62,
                                          .fAtk = 0.006,
                                          .fDec = 0.92,
                                          .fSus = 0.23,
                                          .fRel = 0.65,
                                          .aAtk = 0.03,
                                          .aDec = 2.6,
                                          .aSus = 0.12,
                                          .aRel = 1.2,
                                          .vintage = 0.15,
                                          .panSpread = 0.3,
                                          .velocitySens = 0.45,
                                        }),
        buildPreset("Woody Percussive", Patch {
                                          .oscASaw = false,
                                          .oscAPulse = true,
                                          .oscAPw = 0.35,
                                          .oscBCoarse = 19,
                                          .oscBTri = true,
                                          .oscALevel = 0.8,
                                          .oscBLevel = 0.4,
                                          .polyModOscBPct = 24.0,
                                          .polyModFilter = true,
                                          .filterRev = 1,
                                          .cutoffHz = 420.0,
                                          .resonance = 0.45,
                                          .envAmount = 0.5,
                                          .keyTrack = 0.65,
                                          .fAtk = 0.001,
                                          .fDec = 0.16,
                                          .fSus = 0.06,
                                          .fRel = 0.12,
                                          .aAtk = 0.001,
                                          .aDec = 0.28,
                                          .aSus = 0.0,
                                          .aRel = 0.14,
                                          .vintage = 0.25,
                                          .velocitySens = 0.55,
                                        }),
        buildPreset("Cross-Mod Growl", Patch {
                                         .oscASaw = true,
                                         .oscBCoarse = -12,
                                         .oscBFineCents = -8.0,
                                         .oscBSaw = true,
                                         .oscALevel = 0.85,
                                         .oscBLevel = 0.7,
                                         .polyModOscBPct = 38.0,
                                         .polyModFreqA = true,
                                         .polyModFilter = true,
                                         .cutoffHz = 720.0,
                                         .resonance = 0.42,
                                         .envAmount = 0.45,
                                         .keyTrack = 0.5,
                                         .fAtk = 0.002,
                                         .fDec = 0.38,
                                         .fSus = 0.35,
                                         .fRel = 0.14,
                                         .aAtk = 0.002,
                                         .aDec = 0.35,
                                         .aSus = 0.9,
                                         .aRel = 0.14,
                                         .unison = true,
                                         .unisonDetune = 0.2,
                                         .vintage = 0.3,
                                       }),
        buildPreset("Talking Filter Lead", Patch {
                                             .oscASaw = true,
                                             .oscAPulse = true,
                                             .oscAPw = 0.28,
                                             .oscBCoarse = -5,
                                             .oscBSaw = true,
                                             .oscBLowFreq = false,
                                             .oscALevel = 0.8,
                                             .oscBLevel = 0.5,
                                             .polyModOscBPct = 46.0,
                                             .polyModFilter = true,
                                             .cutoffHz = 680.0,
                                             .resonance = 0.62,
                                             .envAmount = 0.4,
                                             .keyTrack = 0.75,
                                             .fAtk = 0.015,
                                             .fDec = 0.35,
                                             .fSus = 0.4,
                                             .fRel = 0.15,
                                             .aAtk = 0.003,
                                             .aDec = 0.3,
                                             .aSus = 0.9,
                                             .aRel = 0.15,
                                             .glide = 0.14,
                                             .vintage = 0.25,
                                           }),
        buildPreset("Unison Saw Lead", Patch {
                                         .oscASaw = true,
                                         .oscBFineCents = 10.0,
                                         .oscBSaw = true,
                                         .oscALevel = 0.9,
                                         .oscBLevel = 0.85,
                                         .cutoffHz = 1600.0,
                                         .resonance = 0.24,
                                         .envAmount = 0.4,
                                         .keyTrack = 0.75,
                                         .fAtk = 0.002,
                                         .fDec = 0.35,
                                         .fSus = 0.5,
                                         .fRel = 0.15,
                                         .aAtk = 0.002,
                                         .aDec = 0.3,
                                         .aSus = 0.95,
                                         .aRel = 0.14,
                                         .unison = true,
                                         .unisonDetune = 0.38,
                                         .glide = 0.22,
                                         .vintage = 0.3,
                                         .panSpread = 0.4,
                                       }),
        buildPreset("Singing Resonance", Patch {
                                           .oscASaw = true,
                                           .oscBCoarse = 12,
                                           .oscBTri = true,
                                           .oscALevel = 0.75,
                                           .oscBLevel = 0.45,
                                           .cutoffHz = 520.0,
                                           .resonance = 0.82,
                                           .envAmount = 0.45,
                                           .keyTrack = 0.9,
                                           .fAtk = 0.02,
                                           .fDec = 0.55,
                                           .fSus = 0.45,
                                           .fRel = 0.25,
                                           .aAtk = 0.005,
                                           .aDec = 0.4,
                                           .aSus = 0.9,
                                           .aRel = 0.22,
                                           .glide = 0.18,
                                           .vintage = 0.2,
                                         }),
        buildPreset("Tight Bass", Patch {
                                    .oscACoarse = -12,
                                    .oscASaw = true,
                                    .oscAPulse = true,
                                    .oscAPw = 0.35,
                                    .oscBCoarse = -12,
                                    .oscBFineCents = 6.0,
                                    .oscBSaw = true,
                                    .oscALevel = 0.9,
                                    .oscBLevel = 0.75,
                                    .cutoffHz = 260.0,
                                    .resonance = 0.28,
                                    .envAmount = 0.62,
                                    .keyTrack = 0.4,
                                    .fAtk = 0.001,
                                    .fDec = 0.22,
                                    .fSus = 0.18,
                                    .fRel = 0.09,
                                    .aAtk = 0.001,
                                    .aDec = 0.25,
                                    .aSus = 0.72,
                                    .aRel = 0.08,
                                    .unison = true,
                                    .unisonDetune = 0.14,
                                    .vintage = 0.18,
                                  }),
        buildPreset("Punchy Octave Bass", Patch {
                                            .oscACoarse = -12,
                                            .oscASaw = true,
                                            .oscBCoarse = 0,
                                            .oscBPulse = true,
                                            .oscBPw = 0.3,
                                            .oscALevel = 0.9,
                                            .oscBLevel = 0.7,
                                            .cutoffHz = 220.0,
                                            .resonance = 0.32,
                                            .envAmount = 0.65,
                                            .keyTrack = 0.35,
                                            .fAtk = 0.001,
                                            .fDec = 0.18,
                                            .fSus = 0.12,
                                            .fRel = 0.07,
                                            .aAtk = 0.001,
                                            .aDec = 0.22,
                                            .aSus = 0.6,
                                            .aRel = 0.07,
                                            .unison = true,
                                            .unisonDetune = 0.1,
                                            .vintage = 0.15,
                                            .velocitySens = 0.4,
                                          }),
        buildPreset("Rev 2 Funk Bass", Patch {
                                         .oscACoarse = -12,
                                         .oscASaw = true,
                                         .oscBCoarse = -12,
                                         .oscBFineCents = 8.0,
                                         .oscBPulse = true,
                                         .oscBPw = 0.22,
                                         .oscALevel = 0.85,
                                         .oscBLevel = 0.8,
                                         .filterRev = 1,
                                         .cutoffHz = 240.0,
                                         .resonance = 0.48,
                                         .envAmount = 0.64,
                                         .keyTrack = 0.45,
                                         .fAtk = 0.001,
                                         .fDec = 0.2,
                                         .fSus = 0.15,
                                         .fRel = 0.08,
                                         .aAtk = 0.001,
                                         .aDec = 0.28,
                                         .aSus = 0.7,
                                         .aRel = 0.08,
                                         .unison = true,
                                         .unisonDetune = 0.16,
                                         .glide = 0.08,
                                         .vintage = 0.35,
                                         .velocitySens = 0.45,
                                       }),
        buildPreset("Noise Mod Sweep", Patch {
                                         .oscASaw = true,
                                         .oscBCoarse = -12,
                                         .oscBFineCents = 12.0,
                                         .oscBSaw = true,
                                         .oscALevel = 0.7,
                                         .oscBLevel = 0.65,
                                         .noiseLevel = 0.35,
                                         .cutoffHz = 480.0,
                                         .resonance = 0.65,
                                         .envAmount = 0.48,
                                         .keyTrack = 0.5,
                                         .fAtk = 0.8,
                                         .fDec = 2.5,
                                         .fSus = 0.25,
                                         .fRel = 1.2,
                                         .aAtk = 0.25,
                                         .aDec = 2.0,
                                         .aSus = 0.7,
                                         .aRel = 1.2,
                                         .lfoTri = false,
                                         .lfoSquare = true,
                                         .lfoRateHz = 4.5,
                                         .modMix = 0.65,
                                         .modDepth = 0.38,
                                         .wheelFilter = true,
                                         .vintage = 0.4,
                                         .panSpread = 0.5,
                                       }),
    };
    return list;
}

} // namespace noteahead
