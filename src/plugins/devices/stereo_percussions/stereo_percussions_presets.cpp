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

#include "stereo_percussions_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "stereo_percussions_device.hpp"
#include "stereo_percussions_keys.hpp"

#include <algorithm>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;
using Device = StereoPercussionsDevice;
using Engine = Device::Engine;
using Mode = Device::Mode;
using Rate = Device::Rate;

//! A patch in the units its knobs read out in. Every field starts at the device's own default, so a
//! preset names only what it changes.
struct Patch
{
    std::string name;
    Engine engine { Engine::Tick };
    double tuneHz { 2000.0 };
    double color { 50.0 };
    double attackMs { 0.0 };
    double decayMs { 80.0 };

    double panRandom { 80.0 };
    double pitchRandomSemitones { 0.3 };
    double decayRandom { 20.0 };
    double colorRandom { 20.0 };
    double levelRandomDb { 3.0 };
    double timingRandomMs { 0.0 };

    Mode mode { Mode::Manual };
    int steps { 16 };
    int pulses { 7 };
    int rotate { 0 };
    Rate rate { Rate::Sixteenth };
    double probability { 100.0 };
    double ratchet { 0.0 };
    double accent { 50.0 };

    double width { 100.0 };
    double hpfHz { 150.0 };
    double lpfHz { 20000.0 };
    double level { 100.0 };
};

float knob(const QString & key, double units)
{
    const auto & parameters = Device::knobParameters();
    const auto it = std::ranges::find(parameters, key, &Device::KnobParameter::key);
    return it != parameters.end() ? static_cast<float>(it->display.toPosition(units)) : 0.0f;
}

SynthPreset preset(const Patch & patch)
{
    std::map<std::string, float> parameters;
    const auto add = [&](const QString & key, float value) {
        parameters[key.toStdString()] = value;
    };
    add(Xml::xmlKeyEngine(), static_cast<float>(patch.engine));
    add(Xml::xmlKeyTune(), knob(Xml::xmlKeyTune(), patch.tuneHz));
    add(Xml::xmlKeyColor(), knob(Xml::xmlKeyColor(), patch.color));
    add(Xml::xmlKeyAttack(), knob(Xml::xmlKeyAttack(), patch.attackMs));
    add(Xml::xmlKeyDecay(), knob(Xml::xmlKeyDecay(), patch.decayMs));

    add(Xml::xmlKeyPanSpread(), knob(Xml::xmlKeyPanSpread(), patch.panRandom));
    add(Xml::xmlKeyPitchRandom(), knob(Xml::xmlKeyPitchRandom(), patch.pitchRandomSemitones));
    add(Xml::xmlKeyDecayRandom(), knob(Xml::xmlKeyDecayRandom(), patch.decayRandom));
    add(Xml::xmlKeyColorRandom(), knob(Xml::xmlKeyColorRandom(), patch.colorRandom));
    add(Xml::xmlKeyLevelRandom(), knob(Xml::xmlKeyLevelRandom(), patch.levelRandomDb));
    add(Xml::xmlKeyTimingRandom(), knob(Xml::xmlKeyTimingRandom(), patch.timingRandomMs));

    add(Xml::xmlKeyMode(), static_cast<float>(patch.mode));
    add(Xml::xmlKeySteps(), static_cast<float>(patch.steps));
    add(Xml::xmlKeyPulses(), static_cast<float>(patch.pulses));
    add(Xml::xmlKeyRotate(), static_cast<float>(patch.rotate));
    add(Xml::xmlKeyRate(), static_cast<float>(patch.rate));
    add(Xml::xmlKeyProbability(), knob(Xml::xmlKeyProbability(), patch.probability));
    add(Xml::xmlKeyRatchet(), knob(Xml::xmlKeyRatchet(), patch.ratchet));
    add(Xml::xmlKeyAccent(), knob(Xml::xmlKeyAccent(), patch.accent));

    add(Xml::xmlKeyWidth(), knob(Xml::xmlKeyWidth(), patch.width));
    add(Xml::xmlKeyHpfCutoff(), knob(Xml::xmlKeyHpfCutoff(), patch.hpfHz));
    add(Xml::xmlKeyLpfCutoff(), knob(Xml::xmlKeyLpfCutoff(), patch.lpfHz));
    add(Xml::xmlKeyLevel(), knob(Xml::xmlKeyLevel(), patch.level));
    return { patch.name, parameters };
}

std::vector<SynthPreset> createPresets()
{
    const std::vector<Patch> patches {
        { .name = "Init" },

        // Single hits, for Manual mode: every note one hit
        { .name = "Tick Scatter", .engine = Engine::Tick, .tuneHz = 3500.0, .color = 30.0, .decayMs = 40.0 },
        { .name = "Rim Wood", .engine = Engine::Wood, .tuneHz = 1200.0, .color = 30.0, .decayMs = 50.0 },
        { .name = "Glass Ping", .engine = Engine::Metal, .tuneHz = 3000.0, .color = 80.0, .decayMs = 300.0, .pitchRandomSemitones = 0.1 },
        { .name = "Bubble Blip", .engine = Engine::Blip, .tuneHz = 900.0, .color = 70.0, .decayMs = 80.0, .pitchRandomSemitones = 1.0 },
        { .name = "Shaker Hit", .engine = Engine::Shaker, .tuneHz = 6000.0, .color = 60.0, .decayMs = 70.0 },
        { .name = "Paper Rustle", .engine = Engine::Foley, .tuneHz = 4000.0, .color = 60.0, .decayMs = 120.0 },

        // Patterns: a note plays them for as long as it is held
        { .name = "Shaker 16ths", .engine = Engine::Shaker, .tuneHz = 6000.0, .color = 60.0, .decayMs = 70.0, .mode = Mode::Pattern, .pulses = 11, .probability = 85.0, .accent = 60.0 },
        { .name = "Ghost Hats", .engine = Engine::Shaker, .tuneHz = 9000.0, .color = 20.0, .decayMs = 35.0, .timingRandomMs = 5.0, .mode = Mode::Pattern, .pulses = 16, .probability = 60.0, .accent = 80.0 },
        { .name = "Ratchet Ticks", .engine = Engine::Tick, .tuneHz = 3500.0, .color = 30.0, .decayMs = 40.0, .mode = Mode::Pattern, .pulses = 5, .rotate = 2, .ratchet = 25.0 },
        { .name = "Tresillo Wood", .engine = Engine::Wood, .tuneHz = 900.0, .decayMs = 60.0, .mode = Mode::Pattern, .steps = 8, .pulses = 3, .accent = 30.0 },
        { .name = "Clave Fives", .engine = Engine::Wood, .tuneHz = 1600.0, .color = 10.0, .decayMs = 40.0, .mode = Mode::Pattern, .steps = 8, .pulses = 5 },
        { .name = "Wood Tumble", .engine = Engine::Wood, .tuneHz = 600.0, .color = 80.0, .decayMs = 90.0, .mode = Mode::Pattern, .steps = 12, .pulses = 7, .rate = Rate::SixteenthTriplet, .probability = 80.0, .ratchet = 20.0 },
        { .name = "Triplet Bells", .engine = Engine::Metal, .tuneHz = 1800.0, .color = 70.0, .decayMs = 150.0, .mode = Mode::Pattern, .steps = 12, .pulses = 5, .rate = Rate::EighthTriplet, .accent = 40.0 },
        { .name = "Sparse Pings", .engine = Engine::Metal, .tuneHz = 4000.0, .color = 90.0, .decayMs = 600.0, .pitchRandomSemitones = 2.0, .mode = Mode::Pattern, .pulses = 3, .probability = 60.0 },
        { .name = "Drip Blips", .engine = Engine::Blip, .tuneHz = 1200.0, .decayMs = 60.0, .mode = Mode::Pattern, .pulses = 9, .rotate = 1, .probability = 70.0, .ratchet = 15.0 },
        { .name = "Living Room", .engine = Engine::Foley, .tuneHz = 2500.0, .color = 40.0, .decayMs = 200.0, .pitchRandomSemitones = 1.0, .timingRandomMs = 12.0, .mode = Mode::Pattern, .probability = 75.0 },
        { .name = "Rustle 32nds", .engine = Engine::Foley, .tuneHz = 4000.0, .color = 60.0, .decayMs = 120.0, .mode = Mode::Pattern, .steps = 32, .pulses = 13, .rate = Rate::ThirtySecond, .probability = 60.0, .accent = 70.0 },
        { .name = "Crackle", .engine = Engine::Foley, .tuneHz = 6000.0, .color = 90.0, .decayMs = 30.0, .mode = Mode::Pattern, .steps = 32, .pulses = 32, .rate = Rate::ThirtySecond, .probability = 35.0 },

        // New sound types: single hits and patterns
        { .name = "Sidestick", .engine = Engine::Rim, .tuneHz = 1100.0, .color = 15.0, .decayMs = 45.0 },
        { .name = "Finger Snap", .engine = Engine::Clap, .tuneHz = 2200.0, .color = 5.0, .decayMs = 45.0 },
        { .name = "Cabasa Tap", .engine = Engine::Tambourine, .tuneHz = 4500.0, .color = 20.0, .decayMs = 55.0 },
        { .name = "Bongo Hit", .engine = Engine::Membrane, .tuneHz = 360.0, .color = 35.0, .decayMs = 140.0, .pitchRandomSemitones = 0.4 },
        { .name = "FM Knock", .engine = Engine::Fm, .tuneHz = 520.0, .color = 20.0, .decayMs = 95.0, .pitchRandomSemitones = 0.5 },
        { .name = "Guiro Stroke", .engine = Engine::Scrape, .tuneHz = 1600.0, .color = 30.0, .decayMs = 130.0 },

        { .name = "Rim Groove", .engine = Engine::Rim, .tuneHz = 1400.0, .color = 70.0, .decayMs = 55.0, .mode = Mode::Pattern, .steps = 16, .pulses = 7, .rotate = 1, .accent = 55.0 },
        { .name = "Micro Claps", .engine = Engine::Clap, .tuneHz = 2400.0, .color = 80.0, .decayMs = 85.0, .timingRandomMs = 4.0, .mode = Mode::Pattern, .steps = 16, .pulses = 5, .probability = 80.0, .ratchet = 15.0 },
        { .name = "Snap Offbeats", .engine = Engine::Clap, .tuneHz = 2600.0, .color = 10.0, .decayMs = 45.0, .mode = Mode::Pattern, .steps = 8, .pulses = 4, .rotate = 1, .rate = Rate::Eighth, .accent = 45.0 },
        { .name = "Tambourine 16ths", .engine = Engine::Tambourine, .tuneHz = 5500.0, .color = 85.0, .decayMs = 90.0, .mode = Mode::Pattern, .steps = 16, .pulses = 13, .probability = 90.0, .accent = 65.0 },
        { .name = "Bongo Trio", .engine = Engine::Membrane, .tuneHz = 320.0, .color = 45.0, .decayMs = 150.0, .pitchRandomSemitones = 2.0, .mode = Mode::Pattern, .steps = 8, .pulses = 5, .accent = 50.0 },
        { .name = "Darbuka Slap", .engine = Engine::Membrane, .tuneHz = 420.0, .color = 90.0, .decayMs = 110.0, .pitchRandomSemitones = 0.8, .mode = Mode::Pattern, .steps = 12, .pulses = 7, .rate = Rate::SixteenthTriplet, .ratchet = 20.0, .accent = 60.0 },
        { .name = "Glitch FM", .engine = Engine::Fm, .tuneHz = 1800.0, .color = 90.0, .decayMs = 120.0, .pitchRandomSemitones = 3.0, .mode = Mode::Pattern, .steps = 16, .pulses = 9, .probability = 70.0, .ratchet = 25.0 },
        { .name = "Rubbery FM", .engine = Engine::Fm, .tuneHz = 280.0, .color = 25.0, .decayMs = 130.0, .pitchRandomSemitones = 1.5, .mode = Mode::Pattern, .steps = 8, .pulses = 3, .accent = 40.0 },
        { .name = "Guiro 8ths", .engine = Engine::Scrape, .tuneHz = 1800.0, .color = 55.0, .decayMs = 110.0, .mode = Mode::Pattern, .steps = 16, .pulses = 6, .rate = Rate::Eighth, .accent = 50.0 },
    };
    std::vector<SynthPreset> presets;
    for (auto && patch : patches) {
        presets.push_back(preset(patch));
    }
    return presets;
}

} // namespace

const std::vector<SynthPreset> & StereoPercussionsPresets::presets()
{
    static const auto presets = createPresets();
    return presets;
}

} // namespace noteahead
