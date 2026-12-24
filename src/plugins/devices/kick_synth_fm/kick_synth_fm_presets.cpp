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

#include "kick_synth_fm_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../domain/tracker/parameter_display.hpp"
#include "kick_synth_fm_device.hpp"
#include "kick_synth_fm_keys.hpp"

#include <algorithm>
#include <array>
#include <functional>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Fm = KickSynthFmDevice;
using Display = ParameterDisplay;
using Waveform = FmOperator::Waveform;
using NoiseFilterMode = FmDrumEngine::NoiseFilterMode;
using DriveMode = Fm::DriveMode;

// Algorithm ordinals, matching FmSynthDevice::algorithms()
constexpr size_t Serial { 0 };
constexpr size_t StackedMods { 1 };
constexpr size_t Branch { 2 };
constexpr size_t TripleMod { 3 };
constexpr size_t TwinStacks { 4 };
constexpr size_t ChainPlusCarrier { 5 };
constexpr size_t SharedMod { 6 };

struct Operator
{
    bool enabled { true };
    Waveform waveform { Waveform::Sine };
    double ratio { 1.0 };
    double level { 0.0 };
    double attack { 0.0 };
    double decay { 0.3 };
    double curve { 0.5 };
};

struct Kick
{
    size_t algorithm { Serial };
    double tuneHz { 48.0 };
    double feedback { 0.0 };
    double pitchSemitones { 30.0 };
    double pitchDecay { 0.025 };
    double velocitySensitivity { 0.7 };
    double modVelocitySensitivity { 0.5 };

    std::array<Operator, Fm::OperatorCount> ops { {
      { .ratio = 1.0, .level = 1.0, .decay = 0.6, .curve = 0.6 },
      { .ratio = 1.0, .level = 0.45, .decay = 0.04, .curve = 0.7 },
      {},
      {},
    } };

    bool noiseEnabled { true };
    double noiseLevel { 0.0 };
    double noiseModulation { 0.0 };
    size_t noiseTarget { 0 };
    double noiseAttack { 0.0 };
    double noiseDecay { 0.05 };
    double noiseCurve { 0.6 };
    NoiseFilterMode noiseFilterMode { NoiseFilterMode::BandPass };
    double noiseCutoffHz { 4000.0 };
    double noiseResonance { 0.2 };

    double drive { 0.0 };
    DriveMode driveMode { DriveMode::Soft };
    double lpfHz { 20000.0 };
    double hpfHz { 20.0 };
    bool chromatic { false };
    double gainDb { 0.0 };
};

float position(Display::Mapping mapping, double min, double max, double units)
{
    return static_cast<float>(Display { .mapping = mapping, .unit = {}, .min = min, .max = max, .rest = Display::Rest::Minimum, .label = {} }.toPosition(units));
}

float cutoff(double hz)
{
    return position(Display::Mapping::LogFrequency, 20.0, 20000.0, hz);
}

std::map<std::string, float> toParameters(const Kick & k)
{
    std::map<std::string, float> params {};
    params[Xml::xmlKeyAlgorithm().toStdString()] = static_cast<float>(k.algorithm);
    params[Xml::xmlKeyFrequency().toStdString()] = static_cast<float>(ParameterMapper::unmapExponential(k.tuneHz, Fm::MinFrequency, Fm::MaxFrequency));
    params[Xml::xmlKeyFeedback().toStdString()] = static_cast<float>(std::clamp(k.feedback, 0.0, 1.0));
    params[Xml::xmlKeyPitchDepth().toStdString()] = static_cast<float>((ParameterMapper::unmapCubicCentered(k.pitchSemitones, -Fm::MaxPitchSemitones, Fm::MaxPitchSemitones) + 1.0) / 2.0);
    params[Xml::xmlKeyPitchDecay().toStdString()] = static_cast<float>(ParameterMapper::unmapExponential(k.pitchDecay, Fm::MinPitchDecaySeconds, Fm::MaxPitchDecaySeconds));
    params[Xml::xmlKeyVelocitySensitivity().toStdString()] = static_cast<float>(std::clamp(k.velocitySensitivity, 0.0, 1.0));
    params[Xml::xmlKeyModVelocitySensitivity().toStdString()] = static_cast<float>(std::clamp(k.modVelocitySensitivity, 0.0, 1.0));

    for (size_t op { 0 }; op < Fm::OperatorCount; op++) {
        const auto & o { k.ops.at(op) };
        params[Xml::xmlKeyOperatorEnabled(op).toStdString()] = o.enabled ? 1.0f : 0.0f;
        params[Xml::xmlKeyOperatorWaveform(op).toStdString()] = static_cast<float>(o.waveform);
        params[Xml::xmlKeyOperatorRatio(op).toStdString()] = static_cast<float>(ParameterMapper::unmapExponential(o.ratio, Fm::MinRatio, Fm::MaxRatio));
        params[Xml::xmlKeyOperatorLevel(op).toStdString()] = static_cast<float>(std::clamp(o.level, 0.0, 1.0));
        params[Xml::xmlKeyOperatorAttack(op).toStdString()] = static_cast<float>(ParameterMapper::unmapCubic(o.attack, 0.0, Fm::MaxAttackSeconds));
        params[Xml::xmlKeyOperatorDecay(op).toStdString()] = static_cast<float>(ParameterMapper::unmapExponential(o.decay, Fm::MinDecaySeconds, Fm::MaxDecaySeconds));
        params[Xml::xmlKeyOperatorCurve(op).toStdString()] = static_cast<float>(std::clamp(o.curve, 0.0, 1.0));
    }

    params[Xml::xmlKeyNoiseEnabled().toStdString()] = k.noiseEnabled ? 1.0f : 0.0f;
    params[Xml::xmlKeyNoiseLevel().toStdString()] = static_cast<float>(std::clamp(k.noiseLevel, 0.0, 1.0));
    params[Xml::xmlKeyNoiseModulation().toStdString()] = static_cast<float>(std::clamp(k.noiseModulation, 0.0, 1.0));
    params[Xml::xmlKeyNoiseTarget().toStdString()] = static_cast<float>(std::min(k.noiseTarget, Fm::OperatorCount - 1));
    params[Xml::xmlKeyNoiseAttack().toStdString()] = static_cast<float>(ParameterMapper::unmapCubic(k.noiseAttack, 0.0, Fm::MaxAttackSeconds));
    params[Xml::xmlKeyNoiseDecay().toStdString()] = static_cast<float>(ParameterMapper::unmapExponential(k.noiseDecay, Fm::MinDecaySeconds, Fm::MaxDecaySeconds));
    params[Xml::xmlKeyNoiseCurve().toStdString()] = static_cast<float>(std::clamp(k.noiseCurve, 0.0, 1.0));
    params[Xml::xmlKeyNoiseFilterMode().toStdString()] = static_cast<float>(k.noiseFilterMode);
    params[Xml::xmlKeyNoiseCutoff().toStdString()] = cutoff(k.noiseCutoffHz);
    params[Xml::xmlKeyNoiseResonance().toStdString()] = static_cast<float>(std::clamp(k.noiseResonance, 0.0, 1.0));

    params[Xml::xmlKeyDrive().toStdString()] = static_cast<float>(std::clamp(k.drive, 0.0, 1.0));
    params[Xml::xmlKeyDriveMode().toStdString()] = static_cast<float>(k.driveMode);
    params[Xml::xmlKeyLpfCutoff().toStdString()] = cutoff(k.lpfHz);
    params[Xml::xmlKeyHpfCutoff().toStdString()] = cutoff(k.hpfHz);
    params[Xml::xmlKeyChromaticMode().toStdString()] = k.chromatic ? 1.0f : 0.0f;
    params[Xml::xmlKeyGain().toStdString()] = static_cast<float>(std::clamp((k.gainDb + 30.0) / 60.0, 0.0, 1.0));
    return params;
}

KickSynthFmPreset preset(const std::string & name, const std::function<void(Kick &)> & set)
{
    Kick kick {};
    set(kick);
    return { .name = name, .parameters = toParameters(kick) };
}

} // namespace

const std::vector<KickSynthFmPreset> & KickSynthFmPresets::presets()
{
    static const std::vector<KickSynthFmPreset> presets {
        { .name = "Init", .parameters = {} },

        // 1. Fitted analog-style FM kick adapted from Drum Synth FM with tighter sub tail
        preset("Analog Punch", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 48.0;
            k.feedback = 0.72;
            k.pitchSemitones = 30.0;
            k.pitchDecay = 0.025;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 1.4, .curve = 0.25 };
            k.ops[1] = { .waveform = Waveform::AlternatingAbsSine, .ratio = 0.62, .level = 0.15, .decay = 0.022, .curve = 0.4 };
            k.ops[2] = { .waveform = Waveform::Square, .ratio = 3.38, .level = 0.34, .decay = 0.14, .curve = 0.52 };
            k.ops[3] = { .waveform = Waveform::QuarterSine, .ratio = 2.56, .level = 0.24, .attack = 0.12, .decay = 1.8, .curve = 0.85 };
        }),

        // 2. Crisp 2-op DX-style punchy kick
        preset("Classic FM", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 52.0;
            k.feedback = 0.22;
            k.pitchSemitones = 28.0;
            k.pitchDecay = 0.022;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.48, .curve = 0.65 };
            k.ops[1] = { .ratio = 1.0, .level = 0.62, .decay = 0.032, .curve = 0.75 };
            k.ops[2] = { .ratio = 3.0, .level = 0.30, .decay = 0.012, .curve = 0.8 };
        }),

        // 3. Long 808-style sub tail with subtle tube saturation
        preset("808 Sub", [](Kick & k) {
            k.algorithm = TripleMod;
            k.tuneHz = 45.0;
            k.pitchSemitones = 22.0;
            k.pitchDecay = 0.018;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 1.8, .curve = 0.45 };
            k.ops[1] = { .ratio = 1.0, .level = 0.38, .decay = 0.025, .curve = 0.8 };
            k.ops[2] = { .waveform = Waveform::HalfSine, .ratio = 2.0, .level = 0.18, .decay = 0.014, .curve = 0.85 };
            k.drive = 0.18;
            k.driveMode = DriveMode::Tube;
            k.lpfHz = 9000.0;
            k.gainDb = -0.5;
        }),

        // 4. Mid-punchy 909 club kick with short bandpass noise click
        preset("909 Punch", [](Kick & k) {
            k.algorithm = TripleMod;
            k.tuneHz = 56.0;
            k.pitchSemitones = 32.0;
            k.pitchDecay = 0.028;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.42, .curve = 0.62 };
            k.ops[1] = { .ratio = 1.0, .level = 0.55, .decay = 0.03, .curve = 0.75 };
            k.ops[2] = { .ratio = 4.2, .level = 0.35, .decay = 0.008, .curve = 0.85 };
            k.noiseLevel = 0.18;
            k.noiseModulation = 0.15;
            k.noiseTarget = 1;
            k.noiseDecay = 0.018;
            k.noiseFilterMode = NoiseFilterMode::BandPass;
            k.noiseCutoffHz = 2800.0;
            k.noiseResonance = 0.35;
            k.drive = 0.14;
            k.driveMode = DriveMode::Soft;
            k.gainDb = -0.5;
        }),

        // 5. Warm round Deep House kick with rolled-off top end
        preset("Deep House", [](Kick & k) {
            k.algorithm = StackedMods;
            k.tuneHz = 50.0;
            k.pitchSemitones = 20.0;
            k.pitchDecay = 0.032;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.48, .curve = 0.55 };
            k.ops[1] = { .ratio = 1.0, .level = 0.40, .decay = 0.035, .curve = 0.7 };
            k.ops[2] = { .ratio = 2.0, .level = 0.25, .decay = 0.025, .curve = 0.7 };
            k.drive = 0.15;
            k.driveMode = DriveMode::Tube;
            k.lpfHz = 3600.0;
            k.hpfHz = 28.0;
        }),

        // 6. Tight, snappy Tech House kick sitting cleanly above rolling bass
        preset("Tech House", [](Kick & k) {
            k.algorithm = Branch;
            k.tuneHz = 58.0;
            k.pitchSemitones = 26.0;
            k.pitchDecay = 0.020;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.28, .curve = 0.68 };
            k.ops[1] = { .ratio = 2.0, .level = 0.52, .decay = 0.022, .curve = 0.8 };
            k.ops[2] = { .ratio = 5.0, .level = 0.28, .decay = 0.008, .curve = 0.85 };
            k.noiseLevel = 0.12;
            k.noiseDecay = 0.012;
            k.noiseFilterMode = NoiseFilterMode::HighPass;
            k.noiseCutoffHz = 3500.0;
            k.drive = 0.2;
            k.driveMode = DriveMode::Soft;
            k.hpfHz = 32.0;
            k.gainDb = -0.5;
        }),

        // 7. Driven Warehouse Techno kick with feedback body weight
        preset("Warehouse Techno", [](Kick & k) {
            k.algorithm = TwinStacks;
            k.tuneHz = 47.0;
            k.feedback = 0.55;
            k.pitchSemitones = 32.0;
            k.pitchDecay = 0.030;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.55, .curve = 0.55 };
            k.ops[1] = { .ratio = 1.0, .level = 0.55, .decay = 0.04, .curve = 0.7 };
            k.ops[2] = { .ratio = 2.0, .level = 0.35, .decay = 0.16, .curve = 0.65 };
            k.ops[3] = { .waveform = Waveform::HalfSine, .ratio = 1.5, .level = 0.45, .decay = 0.08, .curve = 0.7 };
            k.noiseModulation = 0.22;
            k.noiseTarget = 2;
            k.noiseDecay = 0.06;
            k.noiseFilterMode = NoiseFilterMode::LowPass;
            k.noiseCutoffHz = 1400.0;
            k.drive = 0.36;
            k.driveMode = DriveMode::Soft;
            k.lpfHz = 5500.0;
            k.gainDb = -0.5;
        }),

        // 8. Dark, moody Acid Rumble kick with gritty noise-modulated sub texture
        preset("Acid Rumble", [](Kick & k) {
            k.algorithm = ChainPlusCarrier;
            k.tuneHz = 46.0;
            k.feedback = 0.65;
            k.pitchSemitones = 28.0;
            k.pitchDecay = 0.035;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.68, .curve = 0.5 };
            k.ops[1] = { .ratio = 1.5, .level = 0.48, .decay = 0.12, .curve = 0.65 };
            k.ops[2] = { .waveform = Waveform::Saw, .ratio = 1.0, .level = 0.22, .attack = 0.02, .decay = 0.45, .curve = 0.6 };
            k.ops[3] = { .ratio = 2.0, .level = 0.38, .decay = 0.18, .curve = 0.6 };
            k.noiseModulation = 0.35;
            k.noiseTarget = 2;
            k.noiseDecay = 0.25;
            k.noiseFilterMode = NoiseFilterMode::BandPass;
            k.noiseCutoffHz = 650.0;
            k.noiseResonance = 0.45;
            k.drive = 0.42;
            k.driveMode = DriveMode::Tube;
            k.lpfHz = 3800.0;
            k.gainDb = -0.5;
        }),

        // 9. Fast surgical Psytrance kick with steep FM chirp sweep
        preset("Psytrance Zap", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 54.0;
            k.pitchSemitones = 44.0;
            k.pitchDecay = 0.014;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.21, .curve = 0.72 };
            k.ops[1] = { .ratio = 2.0, .level = 0.50, .decay = 0.014, .curve = 0.85 };
            k.ops[2] = { .ratio = 4.0, .level = 0.28, .decay = 0.007, .curve = 0.9 };
            k.drive = 0.12;
            k.driveMode = DriveMode::Soft;
            k.hpfHz = 32.0;
            k.gainDb = -0.5;
        }),

        // 10. 80s Electro kick with bright high-ratio harmonic zap
        preset("Electro Zap", [](Kick & k) {
            k.algorithm = TripleMod;
            k.tuneHz = 55.0;
            k.feedback = 0.35;
            k.pitchSemitones = 42.0;
            k.pitchDecay = 0.032;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.42, .curve = 0.62 };
            k.ops[1] = { .waveform = Waveform::HalfSine, .ratio = 3.5, .level = 0.58, .decay = 0.035, .curve = 0.8 };
            k.ops[2] = { .ratio = 7.0, .level = 0.35, .decay = 0.015, .curve = 0.88 };
            k.ops[3] = { .ratio = 1.0, .level = 0.42, .decay = 0.045, .curve = 0.75 };
            k.gainDb = -0.5;
        }),

        // 11. Wave-folded Industrial kick with metallic overtones and noise grind
        preset("Industrial Crunch", [](Kick & k) {
            k.algorithm = StackedMods;
            k.tuneHz = 49.0;
            k.feedback = 0.78;
            k.pitchSemitones = 34.0;
            k.pitchDecay = 0.028;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.65, .curve = 0.5 };
            k.ops[1] = { .waveform = Waveform::Square, .ratio = 1.41, .level = 0.60, .decay = 0.12, .curve = 0.65 };
            k.ops[2] = { .ratio = 2.75, .level = 0.45, .decay = 0.06, .curve = 0.75 };
            k.ops[3] = { .waveform = Waveform::Saw, .ratio = 4.5, .level = 0.40, .decay = 0.04, .curve = 0.7 };
            k.noiseLevel = 0.22;
            k.noiseModulation = 0.40;
            k.noiseTarget = 1;
            k.noiseDecay = 0.08;
            k.noiseFilterMode = NoiseFilterMode::BandPass;
            k.noiseCutoffHz = 2200.0;
            k.drive = 0.45;
            k.driveMode = DriveMode::Fold;
            k.lpfHz = 7000.0;
            k.gainDb = -3.0;
        }),

        // 12. Pitched "tok" knock layered above a hard-clipped bass tail
        preset("Hardstyle Tok", [](Kick & k) {
            k.algorithm = TwinStacks;
            k.tuneHz = 46.0;
            k.feedback = 0.3;
            k.pitchSemitones = 36.0;
            k.pitchDecay = 0.022;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.58, .curve = 0.52 };
            k.ops[1] = { .ratio = 1.0, .level = 0.45, .decay = 0.03, .curve = 0.75 };
            k.ops[2] = { .ratio = 4.0, .level = 0.62, .decay = 0.032, .curve = 0.78 };
            k.ops[3] = { .waveform = Waveform::Square, .ratio = 6.0, .level = 0.45, .decay = 0.014, .curve = 0.85 };
            k.drive = 0.52;
            k.driveMode = DriveMode::Hard;
            k.lpfHz = 6200.0;
            k.gainDb = -4.0;
        }),

        // 13. Aggressive hard-clipped Gabber kick with biting attack
        preset("Gabber Distort", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 52.0;
            k.feedback = 0.65;
            k.pitchSemitones = 40.0;
            k.pitchDecay = 0.026;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.45, .curve = 0.48 };
            k.ops[1] = { .waveform = Waveform::Square, .ratio = 1.0, .level = 0.58, .decay = 0.14, .curve = 0.6 };
            k.ops[2] = { .ratio = 2.0, .level = 0.50, .decay = 0.03, .curve = 0.75 };
            k.ops[3] = { .ratio = 5.0, .level = 0.35, .decay = 0.012, .curve = 0.85 };
            k.drive = 0.68;
            k.driveMode = DriveMode::Hard;
            k.lpfHz = 7800.0;
            k.hpfHz = 34.0;
            k.gainDb = -4.5;
        }),

        // 14. Short, high-pitched DnB / breakbeat punch kick
        preset("DnB Punch", [](Kick & k) {
            k.algorithm = TripleMod;
            k.tuneHz = 66.0;
            k.pitchSemitones = 28.0;
            k.pitchDecay = 0.016;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.19, .curve = 0.72 };
            k.ops[1] = { .ratio = 1.0, .level = 0.55, .decay = 0.020, .curve = 0.8 };
            k.ops[2] = { .ratio = 3.2, .level = 0.32, .decay = 0.008, .curve = 0.88 };
            k.noiseLevel = 0.15;
            k.noiseDecay = 0.010;
            k.noiseFilterMode = NoiseFilterMode::HighPass;
            k.noiseCutoffHz = 3800.0;
            k.drive = 0.22;
            k.driveMode = DriveMode::Soft;
            k.hpfHz = 40.0;
            k.gainDb = -1.0;
        }),

        // 15. Long chromatic-ready FM Trap 808 sub
        preset("Trap Sub", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 65.41; // C-2 in tune-by-note, tracked at C-3 = 65.4 Hz in Chromatic mode
            k.chromatic = true;
            k.feedback = 0.18;
            k.pitchSemitones = 24.0;
            k.pitchDecay = 0.018;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 1.6, .curve = 0.42 };
            k.ops[1] = { .waveform = Waveform::HalfSine, .ratio = 1.0, .level = 0.42, .decay = 0.028, .curve = 0.78 };
            k.ops[2] = { .ratio = 2.0, .level = 0.25, .decay = 0.25, .curve = 0.6 };
            k.drive = 0.26;
            k.driveMode = DriveMode::Tube;
            k.lpfHz = 4800.0;
            k.gainDb = -1.5;
        }),

        // 16. Inharmonic FM metal knock collapsing into a pure sub body
        preset("Metallic Thump", [](Kick & k) {
            k.algorithm = TwinStacks;
            k.tuneHz = 50.0;
            k.feedback = 0.40;
            k.pitchSemitones = 24.0;
            k.pitchDecay = 0.024;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.46, .curve = 0.62 };
            k.ops[1] = { .ratio = 1.0, .level = 0.35, .decay = 0.03, .curve = 0.75 };
            k.ops[2] = { .ratio = 2.73, .level = 0.55, .decay = 0.048, .curve = 0.75 };
            k.ops[3] = { .ratio = 4.17, .level = 0.50, .decay = 0.025, .curve = 0.82 };
            k.lpfHz = 8500.0;
        }),

        // 17. Organic woody mallet beater with low-passed noise FM rattle
        preset("Woody Beater", [](Kick & k) {
            k.algorithm = Branch;
            k.tuneHz = 56.0;
            k.pitchSemitones = 18.0;
            k.pitchDecay = 0.022;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.36, .curve = 0.64 };
            k.ops[1] = { .ratio = 1.48, .level = 0.52, .decay = 0.028, .curve = 0.78 };
            k.ops[2] = { .ratio = 3.12, .level = 0.32, .decay = 0.016, .curve = 0.82 };
            k.noiseLevel = 0.14;
            k.noiseModulation = 0.28;
            k.noiseTarget = 1;
            k.noiseDecay = 0.022;
            k.noiseFilterMode = NoiseFilterMode::LowPass;
            k.noiseCutoffHz = 1800.0;
            k.noiseResonance = 0.25;
            k.lpfHz = 6500.0;
        }),

        // 18. Soft-attack deep 40 Hz Dub Sub pulse
        preset("Dub Sub", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 41.2;
            k.pitchSemitones = 12.0;
            k.pitchDecay = 0.038;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .attack = 0.004, .decay = 0.95, .curve = 0.45 };
            k.ops[1] = { .ratio = 1.0, .level = 0.28, .decay = 0.05, .curve = 0.65 };
            k.drive = 0.14;
            k.driveMode = DriveMode::Tube;
            k.lpfHz = 1600.0;
        }),

        // 19. Warm dusty lo-fi kick with soft tape grit and audible noise puff
        preset("Lo-Fi Dusty", [](Kick & k) {
            k.algorithm = SharedMod;
            k.tuneHz = 52.0;
            k.feedback = 0.28;
            k.pitchSemitones = 20.0;
            k.pitchDecay = 0.026;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.38, .curve = 0.6 };
            k.ops[1] = { .waveform = Waveform::HalfSine, .ratio = 2.0, .level = 0.45, .decay = 0.045, .curve = 0.7 };
            k.ops[3] = { .ratio = 1.0, .level = 0.36, .decay = 0.032, .curve = 0.72 };
            k.noiseLevel = 0.24;
            k.noiseDecay = 0.045;
            k.noiseFilterMode = NoiseFilterMode::LowPass;
            k.noiseCutoffHz = 2400.0;
            k.noiseResonance = 0.15;
            k.drive = 0.22;
            k.driveMode = DriveMode::Tube;
            k.lpfHz = 3200.0;
            k.hpfHz = 35.0;
        }),

        // 20. Chromatic FM bass-kick ready for melodic basslines
        preset("Chromatic FM Bass", [](Kick & k) {
            k.algorithm = Serial;
            k.tuneHz = 65.41;
            k.chromatic = true;
            k.feedback = 0.38;
            k.pitchSemitones = 18.0;
            k.pitchDecay = 0.015;
            k.ops[0] = { .ratio = 1.0, .level = 1.0, .decay = 0.62, .curve = 0.58 };
            k.ops[1] = { .ratio = 2.0, .level = 0.58, .decay = 0.18, .curve = 0.68 };
            k.ops[2] = { .waveform = Waveform::HalfSine, .ratio = 1.0, .level = 0.36, .decay = 0.05, .curve = 0.75 };
            k.drive = 0.18;
            k.driveMode = DriveMode::Soft;
            k.lpfHz = 5200.0;
            k.gainDb = -0.5;
        }),
    };
    return presets;
}

} // namespace noteahead
