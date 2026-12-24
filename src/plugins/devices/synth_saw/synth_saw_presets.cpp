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

#include "../../../common/constants/parameter_keys.hpp"
#include "synth_saw_keys.hpp"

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
            { Xml::xmlKeyModelMorph().toStdString(), 0.3333f }, // Lanczos
            { Xml::xmlKeyCharacter().toStdString(), 0.45f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 5.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.22f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.72f },
            { Xml::xmlKeyUnisonBlend().toStdString(), 0.80f },
            { Xml::xmlKeyFilterModel().toStdString(), 0.0f }, // Ladder
            { Xml::xmlKeyCutoff().toStdString(), 0.22f },
            { Xml::xmlKeyResonance().toStdString(), 0.14f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.76f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.30f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.0f },
            { Xml::xmlKeyFilterCurve().toStdString(), 0.72f },
            { Xml::xmlKeyAmpDecay().toStdString(), 0.36f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.0f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.28f },
            { Xml::xmlKeyAmpCurve().toStdString(), 0.68f },
          },
        },
        {
          .name = "Prog Saw Stack",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 0.0f }, // Fourier / Gibbs
            { Xml::xmlKeyCharacter().toStdString(), 0.35f },
            { Xml::xmlKeySpectralTilt().toStdString(), 0.56f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 7.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.28f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.88f },
            { Xml::xmlKeyUnisonBlend().toStdString(), 0.90f },
            { Xml::xmlKeyFilterModel().toStdString(), 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.42f },
            { Xml::xmlKeyResonance().toStdString(), 0.12f },
            { Xml::xmlKeyFilterWidth().toStdString(), 0.18f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.70f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.38f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.18f },
            { Xml::xmlKeyFilterCurve().toStdString(), 0.65f },
            { Xml::xmlKeyAmpDecay().toStdString(), 0.42f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.40f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.34f },
          },
        },
        {
          .name = "Faxing Saw",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 0.6667f }, // PolyBLEP
            { Xml::xmlKeyCurve().toStdString(), 0.60f },
            { Xml::xmlKeyCharacter().toStdString(), 0.22f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 4.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.18f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.65f },
            { Xml::xmlKeyFilterModel().toStdString(), 2.0f }, // SVF
            { Xml::xmlKeyCutoff().toStdString(), 0.36f },
            { Xml::xmlKeyResonance().toStdString(), 0.22f },
            { Xml::xmlKeyFilterDrive().toStdString(), 0.25f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.72f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.34f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.12f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.55f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.30f },
          },
        },
        {
          .name = "Gibbs Acid Bass",
          .parameters = {
            { Xml::xmlKeyVoiceMode().toStdString(), 2.0f }, // Legato
            { Xml::xmlKeyOscOctave().toStdString(), 1.0f }, // -1 oct
            { Xml::xmlKeyGlide().toStdString(), 0.22f },
            { Xml::xmlKeyModelMorph().toStdString(), 0.0f },
            { Xml::xmlKeyCharacter().toStdString(), 0.90f },
            { Xml::xmlKeyHarmonicLimit().toStdString(), 0.68f },
            { Xml::xmlKeySubLevel().toStdString(), 0.45f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 1.0f },
            { Xml::xmlKeyFilterModel().toStdString(), 1.0f }, // MS
            { Xml::xmlKeyCutoff().toStdString(), 0.28f },
            { Xml::xmlKeyResonance().toStdString(), 0.68f },
            { Xml::xmlKeyFilterDrive().toStdString(), 0.55f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.82f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.28f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.08f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.85f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.14f },
          },
        },
        {
          .name = "Lanczos Warm Pad",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 0.3333f }, // Lanczos
            { Xml::xmlKeyCharacter().toStdString(), 0.75f },
            { Xml::xmlKeySpectralTilt().toStdString(), 0.38f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 8.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.34f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.95f },
            { Xml::xmlKeyOscillatorDrift().toStdString(), 0.35f },
            { Xml::xmlKeyFilterModel().toStdString(), 2.0f }, // SVF
            { Xml::xmlKeyCutoff().toStdString(), 0.52f },
            { Xml::xmlKeyResonance().toStdString(), 0.10f },
            { Xml::xmlKeyFilterWidth().toStdString(), 0.28f },
            { Xml::xmlKeyAmpAttack().toStdString(), 0.42f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.92f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.58f },
            { Xml::xmlKeyFilterAttack().toStdString(), 0.45f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.70f },
            { Xml::xmlKeyFilterRelease().toStdString(), 0.55f },
            { Xml::xmlKeyMod1Source().toStdString(), 0.0f },
            { Xml::xmlKeyMod1Rate().toStdString(), 0.22f },
            { Xml::xmlKeyMod1Dest().toStdString(), 3.0f }, // ModelMorph
            { Xml::xmlKeyMod1Amount().toStdString(), 0.64f },
          },
        },
        {
          .name = "PolyBLEP Supersaw Lead",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 0.6667f }, // PolyBLEP
            { Xml::xmlKeyCharacter().toStdString(), 0.35f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 8.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.40f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.92f },
            { Xml::xmlKeyUnisonBlend().toStdString(), 0.95f },
            { Xml::xmlKeySubLevel().toStdString(), 0.25f },
            { Xml::xmlKeyFilterModel().toStdString(), 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.88f },
            { Xml::xmlKeyResonance().toStdString(), 0.10f },
            { Xml::xmlKeyFilterDrive().toStdString(), 0.20f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.95f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.30f },
          },
        },
        {
          .name = "MS Screamer",
          .parameters = {
            { Xml::xmlKeyVoiceMode().toStdString(), 1.0f }, // Mono
            { Xml::xmlKeyOscOctave().toStdString(), 1.0f },
            { Xml::xmlKeyModelMorph().toStdString(), 0.80f },
            { Xml::xmlKeyCurve().toStdString(), 0.72f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 3.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.20f },
            { Xml::xmlKeySubLevel().toStdString(), 0.55f },
            { Xml::xmlKeySubWaveform().toStdString(), 2.0f }, // Saw sub
            { Xml::xmlKeyFilterModel().toStdString(), 1.0f }, // MS Sallen-Key
            { Xml::xmlKeyCutoff().toStdString(), 0.38f },
            { Xml::xmlKeyResonance().toStdString(), 0.82f },
            { Xml::xmlKeyFilterDrive().toStdString(), 0.75f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.78f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.34f },
            { Xml::xmlKeyMod1Source().toStdString(), 1.0f }, // BPM Sync
            { Xml::xmlKeyMod1Rate().toStdString(), 0.25f }, // 1/4
            { Xml::xmlKeyMod1Dest().toStdString(), 1.0f }, // Cutoff
            { Xml::xmlKeyMod1Amount().toStdString(), 0.68f },
          },
        },
        {
          .name = "Sub Reese",
          .parameters = {
            { Xml::xmlKeyVoiceMode().toStdString(), 2.0f },
            { Xml::xmlKeyOscOctave().toStdString(), 0.0f }, // -2 oct
            { Xml::xmlKeyGlide().toStdString(), 0.30f },
            { Xml::xmlKeyModelMorph().toStdString(), 1.0f }, // Curved RC
            { Xml::xmlKeyCurve().toStdString(), 0.35f },
            { Xml::xmlKeyCharacter().toStdString(), 0.30f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 6.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.45f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.60f },
            { Xml::xmlKeyPhaseMode().toStdString(), 0.0f }, // Free
            { Xml::xmlKeyFilterModel().toStdString(), 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.32f },
            { Xml::xmlKeyResonance().toStdString(), 0.25f },
            { Xml::xmlKeyFilterDrive().toStdString(), 0.45f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.58f },
            { Xml::xmlKeyAmpSustain().toStdString(), 1.0f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.22f },
          },
        },
        {
          .name = "Analog RC Brass",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 1.0f },
            { Xml::xmlKeyCurve().toStdString(), 0.62f },
            { Xml::xmlKeyCharacter().toStdString(), 0.50f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 4.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.16f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.70f },
            { Xml::xmlKeyOscillatorDrift().toStdString(), 0.30f },
            { Xml::xmlKeyFilterModel().toStdString(), 0.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.34f },
            { Xml::xmlKeyResonance().toStdString(), 0.16f },
            { Xml::xmlKeyFilterAttack().toStdString(), 0.18f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.45f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.42f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.75f },
            { Xml::xmlKeyAmpAttack().toStdString(), 0.14f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.88f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.28f },
          },
        },
        {
          .name = "Hollow Octave Saw",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 0.15f },
            { Xml::xmlKeyOddEven().toStdString(), 0.18f }, // Strong odd harmonic tilt
            { Xml::xmlKeyUnisonVoices().toStdString(), 5.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.24f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.80f },
            { Xml::xmlKeyFilterModel().toStdString(), 2.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.56f },
            { Xml::xmlKeyResonance().toStdString(), 0.24f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.65f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.75f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.36f },
          },
        },
        {
          .name = "Morphing Arp",
          .parameters = {
            { Xml::xmlKeyModelMorph().toStdString(), 0.50f },
            { Xml::xmlKeyCharacter().toStdString(), 0.55f },
            { Xml::xmlKeyUnisonVoices().toStdString(), 3.0f },
            { Xml::xmlKeyUnisonDetune().toStdString(), 0.18f },
            { Xml::xmlKeyUnisonWidth().toStdString(), 0.78f },
            { Xml::xmlKeyFilterModel().toStdString(), 2.0f },
            { Xml::xmlKeyCutoff().toStdString(), 0.38f },
            { Xml::xmlKeyResonance().toStdString(), 0.30f },
            { Xml::xmlKeyFilterEnvAmount().toStdString(), 0.74f },
            { Xml::xmlKeyFilterDecay().toStdString(), 0.26f },
            { Xml::xmlKeyFilterSustain().toStdString(), 0.05f },
            { Xml::xmlKeyAmpDecay().toStdString(), 0.30f },
            { Xml::xmlKeyAmpSustain().toStdString(), 0.08f },
            { Xml::xmlKeyAmpRelease().toStdString(), 0.20f },
            { Xml::xmlKeyMod1Source().toStdString(), 2.0f }, // Envelope
            { Xml::xmlKeyMod1Rate().toStdString(), 0.40f },
            { Xml::xmlKeyMod1Dest().toStdString(), 3.0f }, // ModelMorph
            { Xml::xmlKeyMod1Amount().toStdString(), 0.82f },
            { Xml::xmlKeyMod2Source().toStdString(), 1.0f }, // LFO Sync
            { Xml::xmlKeyMod2Rate().toStdString(), 0.50f },
            { Xml::xmlKeyMod2Dest().toStdString(), 4.0f }, // Curve
            { Xml::xmlKeyMod2Amount().toStdString(), 0.68f },
          },
        },
    };
    return presets;
}

} // namespace noteahead
