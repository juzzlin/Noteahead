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

#include "kick_synth_edm_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../domain/dsp/lfo.hpp"
#include "kick_synth_edm_device.hpp"
#include "kick_synth_edm_keys.hpp"

#include <algorithm>
#include <functional>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Edm = KickSynthEdmDevice;
using Display = ParameterDisplay;
using Mode = Edm::DriveMode;
using Target = Edm::LfoTarget;

//! A layer in the units its knobs read out in. Every field starts at the device's own default, so a
//! preset names only what it changes.
struct Layer
{
    bool enabled { true };
    double tuneHz { 50.0 };
    double shape { 0.0 };
    double phaseDegrees { 0.0 };
    double pitchDepthSemitones { 24.0 };
    double pitchTimeMs { 80.0 };
    double pitchCurve { 60.0 };
    double bodyLevel { 100.0 };

    double attackMs { 0.0 };
    double holdMs { 20.0 };
    double decayMs { 450.0 };
    double curve { 50.0 };

    double beaterLevel { 0.0 };
    double beaterTuneHz { 300.0 };
    double beaterDecayMs { 40.0 };
    double beaterSpread { 30.0 };
    double beaterDropSemitones { 0.0 };

    double clickLevel { 0.0 };
    double clickNoise { 30.0 };
    double clickToneHz { 4000.0 };
    double clickLengthMs { 6.0 };

    double drive { 0.0 };
    double lpfHz { 20000.0 };
    double hpfHz { 20.0 };
    double level { 100.0 };
    double offsetMs { 0.0 };
    bool inverted { false };
};

struct Kick
{
    Layer a {};
    Layer b { .enabled = false };

    double drive { 0.0 };
    Edm::DriveMode driveMode { Edm::DriveMode::Soft };
    double lpfHz { 20000.0 };
    double hpfHz { 20.0 };
    bool chromatic { false };

    Lfo::Waveform lfoWaveform { Lfo::Waveform::Sine };
    Lfo::Mode lfoMode { Lfo::Mode::Normal };
    double lfoRateHz { 4.0 };
    double lfoSyncDivision { 0.25 };
    int lfoRateDivider { 1 };
    //! -100..100 %
    double lfoIntensity { 0.0 };
    Edm::LfoTarget lfoTarget { Edm::LfoTarget::Tune };
    bool lfoFreeRun { false };

    //! Trims the preset to about Init's peak, which the layers and the drive otherwise move
    double gainDb { 0.0 };
};

//! Where @p units is on a knob that follows @p mapping from @p min to @p max
float position(Display::Mapping mapping, double min, double max, double units)
{
    return static_cast<float>(Display { .mapping = mapping, .unit = {}, .min = min, .max = max, .rest = Display::Rest::Minimum, .label = {} }.toPosition(units));
}

//! Where the filters' log sweep from 20 Hz to 20 kHz puts @p hz
float cutoff(double hz)
{
    return position(Display::Mapping::LogFrequency, 20.0, 20000.0, hz);
}

float knob(const QString & key, double units)
{
    const auto & parameters = Edm::layerParameters();
    const auto it = std::ranges::find(parameters, key, &Edm::LayerParameter::key);
    return it != parameters.end() ? static_cast<float>(it->display.toPosition(units)) : 0.0f;
}

void addLayer(std::map<std::string, float> & parameters, size_t index, const Layer & layer)
{
    const auto add = [&](const QString & key, float position) {
        parameters[Edm::layerKey(index, key)] = position;
    };
    add(Xml::xmlKeyEnabled(), layer.enabled ? 1.0f : 0.0f);
    add(Xml::xmlKeyTune(), knob(Xml::xmlKeyTune(), layer.tuneHz));
    add(Xml::xmlKeyShape(), knob(Xml::xmlKeyShape(), layer.shape));
    add(Xml::xmlKeyPhase(), knob(Xml::xmlKeyPhase(), layer.phaseDegrees));
    add(Xml::xmlKeyPitchDepth(), knob(Xml::xmlKeyPitchDepth(), layer.pitchDepthSemitones));
    add(Xml::xmlKeyPitchDecay(), knob(Xml::xmlKeyPitchDecay(), layer.pitchTimeMs));
    add(Xml::xmlKeyPitchCurve(), knob(Xml::xmlKeyPitchCurve(), layer.pitchCurve));
    add(Xml::xmlKeyBodyLevel(), knob(Xml::xmlKeyBodyLevel(), layer.bodyLevel));
    add(Xml::xmlKeyAttack(), knob(Xml::xmlKeyAttack(), layer.attackMs));
    add(Xml::xmlKeyHold(), knob(Xml::xmlKeyHold(), layer.holdMs));
    add(Xml::xmlKeyDecay(), knob(Xml::xmlKeyDecay(), layer.decayMs));
    add(Xml::xmlKeyCurve(), knob(Xml::xmlKeyCurve(), layer.curve));
    add(Xml::xmlKeyBeaterLevel(), knob(Xml::xmlKeyBeaterLevel(), layer.beaterLevel));
    add(Xml::xmlKeyBeaterTune(), knob(Xml::xmlKeyBeaterTune(), layer.beaterTuneHz));
    add(Xml::xmlKeyBeaterDecay(), knob(Xml::xmlKeyBeaterDecay(), layer.beaterDecayMs));
    add(Xml::xmlKeyBeaterSpread(), knob(Xml::xmlKeyBeaterSpread(), layer.beaterSpread));
    add(Xml::xmlKeyBeaterDrop(), knob(Xml::xmlKeyBeaterDrop(), layer.beaterDropSemitones));
    add(Xml::xmlKeyClickLevel(), knob(Xml::xmlKeyClickLevel(), layer.clickLevel));
    add(Xml::xmlKeyClickNoise(), knob(Xml::xmlKeyClickNoise(), layer.clickNoise));
    add(Xml::xmlKeyClickTone(), knob(Xml::xmlKeyClickTone(), layer.clickToneHz));
    add(Xml::xmlKeyClickLength(), knob(Xml::xmlKeyClickLength(), layer.clickLengthMs));
    add(Xml::xmlKeyDrive(), knob(Xml::xmlKeyDrive(), layer.drive));
    add(Xml::xmlKeyLpfCutoff(), cutoff(layer.lpfHz));
    add(Xml::xmlKeyHpfCutoff(), cutoff(layer.hpfHz));
    add(Xml::xmlKeyLevel(), knob(Xml::xmlKeyLevel(), layer.level));
    add(Xml::xmlKeyOffset(), knob(Xml::xmlKeyOffset(), layer.offsetMs));
    add(Xml::xmlKeyPolarity(), layer.inverted ? 1.0f : 0.0f);
}

//! The knob positions KickSynthEdmDevice::syncParameters() maps back to @p kick
std::map<std::string, float> parameters(const Kick & kick)
{
    std::map<std::string, float> parameters {};
    addLayer(parameters, 0, kick.a);
    addLayer(parameters, 1, kick.b);
    parameters[Xml::xmlKeyDrive().toStdString()] = static_cast<float>(std::clamp(kick.drive / 100.0, 0.0, 1.0));
    parameters[Xml::xmlKeyDriveMode().toStdString()] = static_cast<float>(kick.driveMode);
    parameters[Xml::xmlKeyLpfCutoff().toStdString()] = cutoff(kick.lpfHz);
    parameters[Xml::xmlKeyHpfCutoff().toStdString()] = cutoff(kick.hpfHz);
    parameters[Xml::xmlKeyChromaticMode().toStdString()] = kick.chromatic ? 1.0f : 0.0f;
    parameters[Xml::xmlKeyLfoWaveform().toStdString()] = static_cast<float>(kick.lfoWaveform);
    parameters[Xml::xmlKeyLfoMode().toStdString()] = static_cast<float>(kick.lfoMode);
    parameters[Xml::xmlKeyLfoRate().toStdString()] = kick.lfoMode == Lfo::Mode::BPM
      ? static_cast<float>(std::clamp(kick.lfoSyncDivision, 0.0, 1.0))
      : position(Display::Mapping::LfoFrequency, 0.05, 20.0, kick.lfoRateHz);
    parameters[Xml::xmlKeyLfoRateDivider().toStdString()] = static_cast<float>(std::clamp(kick.lfoRateDivider, 1, Lfo::MaxRateDivider));
    parameters[Xml::xmlKeyLfoIntensity().toStdString()] = position(Display::Mapping::CubicCentered, -100.0, 100.0, kick.lfoIntensity);
    parameters[Xml::xmlKeyLfoTarget().toStdString()] = static_cast<float>(kick.lfoTarget);
    parameters[Xml::xmlKeyLfoFreeRun().toStdString()] = kick.lfoFreeRun ? 1.0f : 0.0f;
    parameters[Xml::xmlKeyGain().toStdString()] = static_cast<float>(std::clamp((kick.gainDb + 30.0) / 60.0, 0.0, 1.0));
    return parameters;
}

SynthPreset preset(const std::string & name, const std::function<void(Kick &)> & set)
{
    Kick kick;
    set(kick);
    return { .name = name, .parameters = parameters(kick) };
}

} // namespace

const std::vector<SynthPreset> & KickSynthEdmPresets::presets()
{
    // From the simplest, one layer and a few knobs, to the most complex, both layers, the drive and
    // the LFO. The 909 and 808 ones are set from the measurements Kick 909 and Kick 808 were fitted
    // to, not fitted themselves: they are how this engine plays those drums.
    static const std::vector<SynthPreset> presets {
        { .name = "Init", .parameters = {} },
        // A pure sine with a small, slow drop and a long tail: the sub under everything
        preset("Sine Sub", [](Kick & k) {
            k.gainDb = -0.2;
            k.a = { .tuneHz = 45.0, .pitchDepthSemitones = 12.0, .pitchTimeMs = 120.0, .pitchCurve = 40.0, .holdMs = 40.0, .decayMs = 1200.0, .curve = 60.0 };
        }),
        // The plain electronic kick with a tick on top
        preset("Classic Thump", [](Kick & k) {
            k.a = { .tuneHz = 52.0, .pitchDepthSemitones = 26.0, .pitchTimeMs = 70.0, .pitchCurve = 70.0, .attackMs = 1.0, .decayMs = 400.0, .clickLevel = 40.0, .clickNoise = 10.0, .clickToneHz = 4500.0, .clickLengthMs = 3.0 };
        }),
        // Soft attack and a low-pass: the round kick under chords
        preset("Deep House", [](Kick & k) {
            k.a = { .tuneHz = 48.0, .pitchDepthSemitones = 18.0, .pitchTimeMs = 60.0, .attackMs = 2.0, .holdMs = 30.0, .decayMs = 380.0, .curve = 40.0, .lpfHz = 3000.0 };
        }),
        // The RD-8 and the 808 records: a sine with a few semitones of drop, a long exponential tail,
        // and a short 2.6 kHz tick over a band of low mids for the click
        preset("808 Classic", [](Kick & k) {
            k.a = { .tuneHz = 52.0, .pitchDepthSemitones = 7.0, .pitchTimeMs = 60.0, .pitchCurve = 50.0, .holdMs = 5.0, .decayMs = 1100.0, .curve = 75.0, .beaterLevel = 15.0, .beaterTuneHz = 550.0, .beaterDecayMs = 6.0, .beaterSpread = 0.0, .clickLevel = 30.0, .clickNoise = 0.0, .clickToneHz = 2600.0, .clickLengthMs = 1.0 };
        }),
        // The 808 with Decay at the top, warmed by a little drive: the boom that fills a bar
        preset("808 Boom", [](Kick & k) {
            k.gainDb = 0.9;
            k.a = { .tuneHz = 45.0, .pitchDepthSemitones = 5.0, .pitchTimeMs = 80.0, .pitchCurve = 50.0, .holdMs = 5.0, .decayMs = 2600.0, .curve = 70.0, .beaterLevel = 10.0, .beaterTuneHz = 550.0, .beaterDecayMs = 6.0, .beaterSpread = 0.0, .clickLevel = 20.0, .clickNoise = 0.0, .clickToneHz = 2600.0, .clickLengthMs = 1.0 };
            k.drive = 25.0;
            k.driveMode = Mode::Tube;
        }),
        // The 909 records: a sweep down to 49.5 Hz with a crisp 2.8 kHz click firing cleanly ahead of
        // the gated body, and a subtle 991 Hz noise texture on layer B
        preset("909 Short", [](Kick & k) {
            k.gainDb = -0.1;
            k.a = { .tuneHz = 49.5, .shape = 24.0, .pitchDepthSemitones = 25.5, .pitchTimeMs = 75.0, .pitchCurve = 50.0, .attackMs = 2.0, .holdMs = 15.0, .decayMs = 240.0, .curve = 45.0, .clickLevel = 75.0, .clickNoise = 0.0, .clickToneHz = 2800.0, .clickLengthMs = 3.0 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 14.0, .clickNoise = 100.0, .clickToneHz = 991.0, .clickLengthMs = 69.0 };
        }),
        // The 909 with a longer tail, deeper punch and stronger click over the subtle 991 Hz burst
        preset("909 Long", [](Kick & k) {
            k.gainDb = -0.2;
            k.a = { .tuneHz = 49.5, .shape = 24.0, .pitchDepthSemitones = 25.5, .pitchTimeMs = 85.0, .pitchCurve = 50.0, .attackMs = 2.0, .holdMs = 25.0, .decayMs = 600.0, .curve = 55.0, .clickLevel = 90.0, .clickNoise = 0.0, .clickToneHz = 2800.0, .clickLengthMs = 3.0 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 14.0, .clickNoise = 100.0, .clickToneHz = 991.0, .clickLengthMs = 69.0 };
        }),
        // The 909 into a desk: drive and a pre-drive high-pass, with the body delayed slightly so the
        // click keeps its snap through the saturation
        preset("909 Driven", [](Kick & k) {
            k.gainDb = -1.0;
            k.a = { .tuneHz = 51.0, .shape = 28.0, .pitchDepthSemitones = 27.0, .pitchTimeMs = 80.0, .pitchCurve = 50.0, .attackMs = 2.0, .holdMs = 20.0, .decayMs = 460.0, .curve = 50.0, .clickLevel = 85.0, .clickNoise = 0.0, .clickToneHz = 3000.0, .clickLengthMs = 3.0, .hpfHz = 35.0 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 12.0, .clickNoise = 100.0, .clickToneHz = 991.0, .clickLengthMs = 60.0 };
            k.drive = 50.0;
        }),
        // A beater on a tight head: the knock in the low mids lands just after the click and dies
        // long before the body
        preset("Knock", [](Kick & k) {
            k.gainDb = -0.4;
            k.a = { .tuneHz = 55.0, .pitchDepthSemitones = 30.0, .pitchTimeMs = 50.0, .pitchCurve = 75.0, .decayMs = 420.0, .beaterLevel = 70.0, .beaterTuneHz = 250.0, .beaterDecayMs = 60.0, .beaterSpread = 20.0, .beaterDropSemitones = 5.0, .clickLevel = 20.0, .clickNoise = 20.0, .clickToneHz = 3500.0, .clickLengthMs = 3.0 };
            k.drive = 35.0;
        }),
        // Short and dry with a hard click: the busy-pattern kick
        preset("Tech House", [](Kick & k) {
            k.gainDb = -0.7;
            k.a = { .tuneHz = 58.0, .pitchDepthSemitones = 28.0, .pitchTimeMs = 45.0, .pitchCurve = 75.0, .attackMs = 1.2, .holdMs = 15.0, .decayMs = 230.0, .curve = 65.0, .beaterLevel = 35.0, .beaterTuneHz = 380.0, .beaterDecayMs = 25.0, .clickLevel = 50.0, .clickNoise = 25.0, .clickToneHz = 3600.0, .clickLengthMs = 3.0 };
        }),
        // A sharp tick on one layer and an air burst on the other, over a punchy body
        preset("House Punch", [](Kick & k) {
            k.gainDb = -0.6;
            k.a = { .tuneHz = 55.0, .shape = 10.0, .pitchDepthSemitones = 30.0, .pitchTimeMs = 45.0, .pitchCurve = 80.0, .attackMs = 1.2, .holdMs = 25.0, .decayMs = 330.0, .clickLevel = 55.0, .clickNoise = 0.0, .clickToneHz = 5000.0, .clickLengthMs = 2.5 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 35.0, .clickNoise = 100.0, .clickToneHz = 8000.0, .clickLengthMs = 12.0 };
        }),
        // Tight and bright, a fast laser snap with a tail cut short for the rolling bass
        preset("Psytrance", [](Kick & k) {
            k.gainDb = -0.2;
            k.a = { .tuneHz = 52.0, .shape = 15.0, .pitchDepthSemitones = 44.0, .pitchTimeMs = 28.0, .pitchCurve = 82.0, .attackMs = 1.0, .holdMs = 40.0, .decayMs = 200.0, .curve = 78.0, .beaterLevel = 25.0, .beaterTuneHz = 600.0, .beaterDecayMs = 15.0, .clickLevel = 60.0, .clickNoise = 10.0, .clickToneHz = 6000.0, .clickLengthMs = 2.0 };
            k.hpfHz = 30.0;
        }),
        // A long sweep under a high-passed short punch an octave up, both into the drive
        preset("Big Room", [](Kick & k) {
            k.gainDb = -0.5;
            k.a = { .tuneHz = 50.0, .pitchDepthSemitones = 40.0, .pitchTimeMs = 120.0, .pitchCurve = 70.0, .holdMs = 60.0, .decayMs = 700.0, .curve = 45.0, .clickLevel = 30.0, .clickNoise = 20.0, .clickToneHz = 5000.0, .clickLengthMs = 3.0 };
            k.b = { .tuneHz = 120.0, .shape = 40.0, .pitchDepthSemitones = 24.0, .pitchTimeMs = 40.0, .holdMs = 5.0, .decayMs = 90.0, .curve = 70.0, .hpfHz = 110.0, .level = 50.0 };
            k.drive = 40.0;
        }),
        // Deep and soft with a long, knocking beater, into a valve: the techno kick that knocks
        preset("Techno Knock", [](Kick & k) {
            k.gainDb = 0.3;
            k.a = { .tuneHz = 50.0, .pitchDepthSemitones = 24.0, .pitchTimeMs = 60.0, .pitchCurve = 70.0, .holdMs = 30.0, .decayMs = 600.0, .beaterLevel = 60.0, .beaterTuneHz = 180.0, .beaterDecayMs = 90.0, .beaterSpread = 25.0, .beaterDropSemitones = 3.0, .clickLevel = 15.0, .clickToneHz = 3000.0, .clickLengthMs = 4.0, .lpfHz = 6000.0 };
            k.drive = 40.0;
            k.driveMode = Mode::Tube;
        }),
        // The square body glides down slowly (pre-drive high-passed) and is clipped flat; the knock on layer B is what
        // makes it hard
        preset("Hardstyle", [](Kick & k) {
            k.gainDb = -1.4;
            k.a = { .tuneHz = 55.0, .shape = 70.0, .pitchDepthSemitones = 36.0, .pitchTimeMs = 150.0, .pitchCurve = 30.0, .holdMs = 120.0, .decayMs = 450.0, .curve = 40.0, .lpfHz = 9000.0, .hpfHz = 30.0 };
            k.b = { .bodyLevel = 0.0, .beaterLevel = 80.0, .beaterTuneHz = 220.0, .beaterDecayMs = 120.0, .beaterSpread = 40.0, .beaterDropSemitones = 7.0, .clickLevel = 30.0, .clickNoise = 40.0, .clickToneHz = 4000.0, .clickLengthMs = 4.0, .drive = 50.0, .hpfHz = 80.0 };
            k.drive = 70.0;
            k.driveMode = Mode::Hard;
        }),
        // Pre-drive high-passed, clipped flat out and short
        preset("Gabber", [](Kick & k) {
            k.gainDb = -1.2;
            k.a = { .tuneHz = 60.0, .shape = 50.0, .pitchDepthSemitones = 40.0, .pitchTimeMs = 70.0, .pitchCurve = 60.0, .holdMs = 80.0, .decayMs = 350.0, .curve = 40.0, .beaterLevel = 40.0, .beaterTuneHz = 300.0, .beaterDecayMs = 50.0, .clickLevel = 30.0, .clickToneHz = 3500.0, .clickLengthMs = 4.0, .hpfHz = 45.0 };
            k.drive = 100.0;
            k.driveMode = Mode::Hard;
        }),
        // A long 808 that glides down slowly and plays concert C (C2 at C-3 root): the chromatic trap bass
        preset("Trap 808", [](Kick & k) {
            k.gainDb = 0.5;
            k.a = { .tuneHz = 65.41, .pitchDepthSemitones = 12.0, .pitchTimeMs = 220.0, .pitchCurve = 20.0, .holdMs = 200.0, .decayMs = 2200.0, .curve = 60.0, .clickLevel = 25.0, .clickNoise = 0.0, .clickToneHz = 2600.0, .clickLengthMs = 1.0 };
            k.drive = 35.0;
            k.driveMode = Mode::Tube;
            k.chromatic = true;
        }),
        // A sub that wobbles subtly in 1/8 time as the BPM-synced LFO moves its pitch
        preset("Wobble Sub", [](Kick & k) {
            k.a = { .tuneHz = 46.0, .pitchDepthSemitones = 20.0, .pitchTimeMs = 60.0, .holdMs = 100.0, .decayMs = 1400.0, .curve = 50.0, .clickLevel = 20.0, .clickToneHz = 4000.0, .clickLengthMs = 3.0 };
            k.lfoWaveform = Lfo::Waveform::Sine;
            k.lfoMode = Lfo::Mode::BPM;
            k.lfoSyncDivision = 0.125;
            k.lfoIntensity = 5.0;
            k.lfoTarget = Target::Tune;
        }),
        // The kick on layer A, and on layer B a phase-aligned driven tail that a BPM-synced 1/16 LFO chops into a rumble
        preset("Industrial Rumble", [](Kick & k) {
            k.gainDb = -0.4;
            k.a = { .tuneHz = 50.0, .shape = 20.0, .pitchDepthSemitones = 30.0, .pitchTimeMs = 60.0, .pitchCurve = 75.0, .decayMs = 350.0, .beaterLevel = 40.0, .beaterTuneHz = 200.0, .beaterDecayMs = 50.0, .clickLevel = 30.0, .clickToneHz = 3500.0, .clickLengthMs = 3.0, .hpfHz = 30.0 };
            k.b = { .tuneHz = 50.0, .shape = 40.0, .pitchDepthSemitones = 12.0, .pitchTimeMs = 40.0, .attackMs = 35.0, .holdMs = 100.0, .decayMs = 1300.0, .curve = 40.0, .drive = 70.0, .lpfHz = 400.0, .hpfHz = 30.0, .level = 70.0, .offsetMs = 40.0 };
            k.lfoWaveform = Lfo::Waveform::Triangle;
            k.lfoMode = Lfo::Mode::BPM;
            k.lfoSyncDivision = 0.0625;
            k.lfoIntensity = -70.0;
            k.lfoTarget = Target::LevelB;
            k.drive = 30.0;
            k.driveMode = Mode::Tube;
        }),
        // Everything at once: a squared body, a knock with a drop on layer B, a fold for the drive, and
        // a free-running random LFO that drives every hit differently
        preset("Rave Knock", [](Kick & k) {
            k.gainDb = -0.3;
            k.a = { .tuneHz = 52.0, .shape = 35.0, .phaseDegrees = 20.0, .pitchDepthSemitones = 34.0, .pitchTimeMs = 70.0, .pitchCurve = 70.0, .holdMs = 40.0, .decayMs = 500.0, .curve = 45.0, .clickLevel = 35.0, .clickNoise = 50.0, .clickToneHz = 5000.0, .clickLengthMs = 3.0, .hpfHz = 28.0 };
            k.b = { .bodyLevel = 0.0, .beaterLevel = 75.0, .beaterTuneHz = 160.0, .beaterDecayMs = 150.0, .beaterSpread = 35.0, .beaterDropSemitones = 9.0, .clickLevel = 25.0, .clickNoise = 80.0, .clickToneHz = 2500.0, .clickLengthMs = 8.0, .drive = 40.0, .hpfHz = 80.0 };
            k.drive = 35.0;
            k.driveMode = Mode::Fold;
            k.lfoWaveform = Lfo::Waveform::Random;
            k.lfoRateHz = 2.0;
            k.lfoIntensity = 30.0;
            k.lfoTarget = Target::Drive;
            k.lfoFreeRun = true;
        }),
        // Pure sine sub on Layer A split cleanly from high-passed beater punch and click on Layer B
        preset("Sub + Top Split", [](Kick & k) {
            k.gainDb = -1.3;
            k.a = { .tuneHz = 50.0, .pitchDepthSemitones = 24.0, .pitchTimeMs = 45.0, .attackMs = 3.0, .decayMs = 340.0, .lpfHz = 220.0 };
            k.b = { .bodyLevel = 0.0, .beaterLevel = 65.0, .beaterTuneHz = 280.0, .beaterDecayMs = 35.0, .clickLevel = 55.0, .clickNoise = 45.0, .clickToneHz = 5500.0, .clickLengthMs = 5.0, .drive = 20.0, .hpfHz = 160.0 };
        }),
        // Tight uplifting trance kick with airy noise transient
        preset("Progressive Trance", [](Kick & k) {
            k.gainDb = -1.3;
            k.a = { .tuneHz = 52.0, .pitchDepthSemitones = 32.0, .pitchTimeMs = 42.0, .pitchCurve = 78.0, .attackMs = 1.0, .holdMs = 25.0, .decayMs = 290.0, .curve = 65.0, .clickLevel = 45.0, .clickNoise = 10.0, .clickToneHz = 5500.0, .clickLengthMs = 2.5 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 40.0, .clickNoise = 100.0, .clickToneHz = 7500.0, .clickLengthMs = 10.0, .hpfHz = 180.0 };
            k.drive = 18.0;
            k.driveMode = Mode::Tube;
        }),
        // Warm hypnotic club kick with woody low-mid beater
        preset("Melodic Techno", [](Kick & k) {
            k.gainDb = 0.5;
            k.a = { .tuneHz = 48.0, .pitchDepthSemitones = 22.0, .pitchTimeMs = 65.0, .pitchCurve = 65.0, .holdMs = 35.0, .decayMs = 460.0, .curve = 50.0, .lpfHz = 2800.0 };
            k.b = { .bodyLevel = 0.0, .beaterLevel = 45.0, .beaterTuneHz = 210.0, .beaterDecayMs = 55.0, .beaterSpread = 35.0, .beaterDropSemitones = 4.0, .clickLevel = 15.0, .clickToneHz = 3200.0, .clickLengthMs = 3.0, .hpfHz = 120.0 };
            k.drive = 22.0;
            k.driveMode = Mode::Tube;
        }),
        // High-tuned, ultra-tight DnB kick sitting cleanly above sub bass
        preset("DnB Punch", [](Kick & k) {
            k.gainDb = 0.1;
            k.a = { .tuneHz = 78.0, .shape = 15.0, .pitchDepthSemitones = 28.0, .pitchTimeMs = 28.0, .pitchCurve = 80.0, .holdMs = 10.0, .decayMs = 135.0, .curve = 75.0, .hpfHz = 55.0 };
            k.b = { .bodyLevel = 0.0, .beaterLevel = 55.0, .beaterTuneHz = 320.0, .beaterDecayMs = 22.0, .clickLevel = 45.0, .clickNoise = 35.0, .clickToneHz = 4800.0, .clickLengthMs = 3.5, .hpfHz = 200.0 };
            k.drive = 30.0;
        }),
        // Short, skipping 2-step UK Garage kick
        preset("UK Garage", [](Kick & k) {
            k.gainDb = 0.8;
            k.a = { .tuneHz = 64.0, .pitchDepthSemitones = 24.0, .pitchTimeMs = 32.0, .pitchCurve = 75.0, .attackMs = 1.0, .holdMs = 12.0, .decayMs = 165.0, .curve = 68.0, .beaterLevel = 30.0, .beaterTuneHz = 340.0, .beaterDecayMs = 20.0, .clickLevel = 45.0, .clickNoise = 20.0, .clickToneHz = 4200.0, .clickLengthMs = 2.5, .lpfHz = 6500.0, .hpfHz = 40.0 };
        }),
        // Deep thick chesty body paired with bright air sheen on top
        preset("Future Bass", [](Kick & k) {
            k.gainDb = -0.5;
            k.a = { .tuneHz = 46.0, .shape = 10.0, .pitchDepthSemitones = 28.0, .pitchTimeMs = 55.0, .pitchCurve = 75.0, .attackMs = 1.2, .holdMs = 35.0, .decayMs = 360.0, .curve = 55.0, .clickLevel = 45.0, .clickNoise = 0.0, .clickToneHz = 4500.0, .clickLengthMs = 2.5 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 55.0, .clickNoise = 100.0, .clickToneHz = 9500.0, .clickLengthMs = 18.0, .hpfHz = 1500.0 };
            k.drive = 20.0;
        }),
        // Saturated 909 kick with a 1-Shot closing low-pass filter sweep
        preset("Acid 909", [](Kick & k) {
            k.gainDb = -0.3;
            k.a = { .tuneHz = 52.0, .shape = 30.0, .pitchDepthSemitones = 27.0, .pitchTimeMs = 80.0, .pitchCurve = 52.0, .attackMs = 1.8, .holdMs = 15.0, .decayMs = 440.0, .curve = 50.0, .clickLevel = 80.0, .clickNoise = 0.0, .clickToneHz = 3000.0, .clickLengthMs = 3.0, .hpfHz = 32.0 };
            k.b = { .bodyLevel = 0.0, .clickLevel = 12.0, .clickNoise = 100.0, .clickToneHz = 1050.0, .clickLengthMs = 65.0 };
            k.drive = 48.0;
            k.driveMode = Mode::Tube;
            k.lpfHz = 3500.0;
            k.lfoWaveform = Lfo::Waveform::Saw;
            k.lfoMode = Lfo::Mode::OneShot;
            k.lfoRateHz = 2.5;
            k.lfoIntensity = -45.0;
            k.lfoTarget = Target::LpfCutoff;
        }),
        // Tight warehouse kick layered over a BPM-synced 1/16 sub rumble tail
        preset("Warehouse Rumble", [](Kick & k) {
            k.gainDb = -0.6;
            k.a = { .tuneHz = 52.0, .shape = 20.0, .pitchDepthSemitones = 30.0, .pitchTimeMs = 50.0, .pitchCurve = 78.0, .holdMs = 10.0, .decayMs = 240.0, .curve = 70.0, .beaterLevel = 45.0, .beaterTuneHz = 240.0, .beaterDecayMs = 35.0, .clickLevel = 35.0, .clickToneHz = 3800.0, .clickLengthMs = 3.0, .hpfHz = 35.0 };
            k.b = { .tuneHz = 52.0, .shape = 55.0, .pitchDepthSemitones = 10.0, .pitchTimeMs = 35.0, .attackMs = 40.0, .holdMs = 120.0, .decayMs = 1100.0, .curve = 45.0, .drive = 80.0, .lpfHz = 260.0, .hpfHz = 32.0, .level = 65.0, .offsetMs = 45.0 };
            k.lfoWaveform = Lfo::Waveform::Sine;
            k.lfoMode = Lfo::Mode::BPM;
            k.lfoSyncDivision = 0.0625;
            k.lfoIntensity = -65.0;
            k.lfoTarget = Target::LevelB;
            k.drive = 25.0;
        }),
        // Wavefolded industrial hard-techno kick with metallic high-passed knock
        preset("Hard Techno Fold", [](Kick & k) {
            k.gainDb = -0.2;
            k.a = { .tuneHz = 56.0, .shape = 45.0, .pitchDepthSemitones = 34.0, .pitchTimeMs = 65.0, .pitchCurve = 65.0, .holdMs = 50.0, .decayMs = 320.0, .curve = 50.0, .hpfHz = 38.0 };
            k.b = { .bodyLevel = 0.0, .beaterLevel = 80.0, .beaterTuneHz = 420.0, .beaterDecayMs = 70.0, .beaterSpread = 70.0, .beaterDropSemitones = 12.0, .clickLevel = 30.0, .clickNoise = 45.0, .clickToneHz = 4500.0, .clickLengthMs = 5.0, .drive = 45.0, .hpfHz = 200.0 };
            k.drive = 42.0;
            k.driveMode = Mode::Fold;
        }),
        // Concert-pitch chromatic melodic EDM/hip-hop sub bass
        preset("Chromatic Sub Bass", [](Kick & k) {
            k.gainDb = 0.6;
            k.a = { .tuneHz = 65.41, .shape = 15.0, .pitchDepthSemitones = 10.0, .pitchTimeMs = 40.0, .pitchCurve = 55.0, .holdMs = 150.0, .decayMs = 1600.0, .curve = 55.0, .clickLevel = 15.0, .clickNoise = 0.0, .clickToneHz = 2800.0, .clickLengthMs = 1.5, .lpfHz = 900.0 };
            k.drive = 22.0;
            k.driveMode = Mode::Tube;
            k.chromatic = true;
        }),
    };
    return presets;
}

} // namespace noteahead
