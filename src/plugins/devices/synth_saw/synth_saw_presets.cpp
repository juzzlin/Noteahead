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

#include "synth_saw_presets.hpp"

#include "../../../common/constants.hpp"

namespace noteahead {

namespace {
namespace Xml = Constants::NahdXml;
} // namespace

const std::vector<SynthPreset> & SynthSawPresets::presets()
{
    static const std::vector<SynthPreset> presets {
        {
          .name = "Init Saw",
          .parameters = {},
        },
        {
          .name = "Strobe Pluck",
          .parameters = {
            { "model_morph", 0.3333f }, // Lanczos
            { "character", 0.45f },
            { "unison_voices", 5.0f },
            { "unison_detune", 0.22f },
            { "unison_width", 0.72f },
            { "unison_blend", 0.80f },
            { "filter_model", 0.0f }, // Ladder
            { Xml::xmlKeyCutoff().toStdString(), 0.22f },
            { Xml::xmlKeyResonance().toStdString(), 0.14f },
            { "filter_env_amount", 0.76f },
            { "filter_decay", 0.30f },
            { "filter_sustain", 0.0f },
            { "filter_curve", 0.72f },
            { "amp_decay", 0.36f },
            { "amp_sustain", 0.0f },
            { "amp_release", 0.28f },
            { "amp_curve", 0.68f },
          },
        },
        {
          .name = "Prog Saw Stack",
          .parameters = {
            { "model_morph", 0.0f }, // Fourier / Gibbs
            { "character", 0.35f },
            { "spectral_tilt", 0.56f },
            { "unison_voices", 7.0f },
            { "unison_detune", 0.28f },
            { "unison_width", 0.88f },
            { "unison_blend", 0.90f },
            { "filter_model", 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.42f },
            { Xml::xmlKeyResonance().toStdString(), 0.12f },
            { "filter_width", 0.18f },
            { "filter_env_amount", 0.70f },
            { "filter_decay", 0.38f },
            { "filter_sustain", 0.18f },
            { "filter_curve", 0.65f },
            { "amp_decay", 0.42f },
            { "amp_sustain", 0.40f },
            { "amp_release", 0.34f },
          },
        },
        {
          .name = "Faxing Saw",
          .parameters = {
            { "model_morph", 0.6667f }, // PolyBLEP
            { "curve", 0.60f },
            { "character", 0.22f },
            { "unison_voices", 4.0f },
            { "unison_detune", 0.18f },
            { "unison_width", 0.65f },
            { "filter_model", 2.0f }, // SVF
            { Xml::xmlKeyCutoff().toStdString(), 0.36f },
            { Xml::xmlKeyResonance().toStdString(), 0.22f },
            { "filter_drive", 0.25f },
            { "filter_env_amount", 0.72f },
            { "filter_decay", 0.34f },
            { "filter_sustain", 0.12f },
            { "amp_sustain", 0.55f },
            { "amp_release", 0.30f },
          },
        },
        {
          .name = "Gibbs Acid Bass",
          .parameters = {
            { "voice_mode", 2.0f }, // Legato
            { "osc_octave", 1.0f }, // -1 oct
            { "glide", 0.22f },
            { "model_morph", 0.0f },
            { "character", 0.90f },
            { "harmonic_limit", 0.68f },
            { "sub_level", 0.45f },
            { "unison_voices", 1.0f },
            { "filter_model", 1.0f }, // MS
            { Xml::xmlKeyCutoff().toStdString(), 0.28f },
            { Xml::xmlKeyResonance().toStdString(), 0.68f },
            { "filter_drive", 0.55f },
            { "filter_env_amount", 0.82f },
            { "filter_decay", 0.28f },
            { "filter_sustain", 0.08f },
            { "amp_sustain", 0.85f },
            { "amp_release", 0.14f },
          },
        },
        {
          .name = "Lanczos Warm Pad",
          .parameters = {
            { "model_morph", 0.3333f }, // Lanczos
            { "character", 0.75f },
            { "spectral_tilt", 0.38f },
            { "unison_voices", 8.0f },
            { "unison_detune", 0.34f },
            { "unison_width", 0.95f },
            { "analog_drift", 0.35f },
            { "filter_model", 2.0f }, // SVF
            { Xml::xmlKeyCutoff().toStdString(), 0.52f },
            { Xml::xmlKeyResonance().toStdString(), 0.10f },
            { "filter_width", 0.28f },
            { "amp_attack", 0.42f },
            { "amp_sustain", 0.92f },
            { "amp_release", 0.58f },
            { "filter_attack", 0.45f },
            { "filter_sustain", 0.70f },
            { "filter_release", 0.55f },
            { "mod1_source", 0.0f },
            { "mod1_rate", 0.22f },
            { "mod1_dest", 3.0f }, // ModelMorph
            { "mod1_amount", 0.64f },
          },
        },
        {
          .name = "PolyBLEP Supersaw Lead",
          .parameters = {
            { "model_morph", 0.6667f }, // PolyBLEP
            { "character", 0.35f },
            { "unison_voices", 8.0f },
            { "unison_detune", 0.40f },
            { "unison_width", 0.92f },
            { "unison_blend", 0.95f },
            { "sub_level", 0.25f },
            { "filter_model", 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.88f },
            { Xml::xmlKeyResonance().toStdString(), 0.10f },
            { "filter_drive", 0.20f },
            { "amp_sustain", 0.95f },
            { "amp_release", 0.30f },
          },
        },
        {
          .name = "MS Screamer",
          .parameters = {
            { "voice_mode", 1.0f }, // Mono
            { "osc_octave", 1.0f },
            { "model_morph", 0.80f },
            { "curve", 0.72f },
            { "unison_voices", 3.0f },
            { "unison_detune", 0.20f },
            { "sub_level", 0.55f },
            { "sub_waveform", 2.0f }, // Saw sub
            { "filter_model", 1.0f }, // MS Sallen-Key
            { Xml::xmlKeyCutoff().toStdString(), 0.38f },
            { Xml::xmlKeyResonance().toStdString(), 0.82f },
            { "filter_drive", 0.75f },
            { "filter_env_amount", 0.78f },
            { "filter_decay", 0.34f },
            { "mod1_source", 1.0f }, // BPM Sync
            { "mod1_rate", 0.66f },
            { "mod1_dest", 1.0f }, // Cutoff
            { "mod1_amount", 0.68f },
          },
        },
        {
          .name = "Sub Reese",
          .parameters = {
            { "voice_mode", 2.0f },
            { "osc_octave", 0.0f }, // -2 oct
            { "glide", 0.30f },
            { "model_morph", 1.0f }, // Curved RC
            { "curve", 0.35f },
            { "character", 0.30f },
            { "unison_voices", 6.0f },
            { "unison_detune", 0.45f },
            { "unison_width", 0.60f },
            { "phase_mode", 0.0f }, // Free
            { "filter_model", 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.32f },
            { Xml::xmlKeyResonance().toStdString(), 0.25f },
            { "filter_drive", 0.45f },
            { "filter_env_amount", 0.58f },
            { "amp_sustain", 1.0f },
            { "amp_release", 0.22f },
          },
        },
        {
          .name = "Analog RC Brass",
          .parameters = {
            { "model_morph", 1.0f },
            { "curve", 0.62f },
            { "character", 0.50f },
            { "unison_voices", 4.0f },
            { "unison_detune", 0.16f },
            { "unison_width", 0.70f },
            { "analog_drift", 0.30f },
            { "filter_model", 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.34f },
            { Xml::xmlKeyResonance().toStdString(), 0.16f },
            { "filter_attack", 0.18f },
            { "filter_decay", 0.45f },
            { "filter_sustain", 0.42f },
            { "filter_env_amount", 0.75f },
            { "amp_attack", 0.14f },
            { "amp_sustain", 0.88f },
            { "amp_release", 0.28f },
          },
        },
        {
          .name = "Hollow Octave Saw",
          .parameters = {
            { "model_morph", 0.15f },
            { "odd_even", 0.18f }, // Strong odd harmonic tilt
            { "unison_voices", 5.0f },
            { "unison_detune", 0.24f },
            { "unison_width", 0.80f },
            { "filter_model", 2.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.56f },
            { Xml::xmlKeyResonance().toStdString(), 0.24f },
            { "filter_env_amount", 0.65f },
            { "amp_sustain", 0.75f },
            { "amp_release", 0.36f },
          },
        },
        {
          .name = "Morphing Arp",
          .parameters = {
            { "model_morph", 0.50f },
            { "character", 0.55f },
            { "unison_voices", 3.0f },
            { "unison_detune", 0.18f },
            { "unison_width", 0.78f },
            { "filter_model", 2.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.38f },
            { Xml::xmlKeyResonance().toStdString(), 0.30f },
            { "filter_env_amount", 0.74f },
            { "filter_decay", 0.26f },
            { "filter_sustain", 0.05f },
            { "amp_decay", 0.30f },
            { "amp_sustain", 0.08f },
            { "amp_release", 0.20f },
            { "mod1_source", 2.0f }, // Envelope
            { "mod1_rate", 0.40f },
            { "mod1_dest", 3.0f }, // ModelMorph
            { "mod1_amount", 0.82f },
            { "mod2_source", 1.0f }, // LFO Sync
            { "mod2_rate", 0.50f },
            { "mod2_dest", 4.0f }, // Curve
            { "mod2_amount", 0.68f },
          },
        },
    };
    return presets;
}

} // namespace noteahead
