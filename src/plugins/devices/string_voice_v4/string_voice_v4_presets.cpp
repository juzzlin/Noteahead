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

#include "string_voice_v4_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"

#include <cmath>

namespace noteahead {

namespace {

namespace C = Constants::NahdXml;

float attack(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, 0.001, 5.0));
}

float release(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, 0.005, 10.0));
}

float cutoff(double hz)
{
    return static_cast<float>(std::log2(hz / 20.0) / std::log2(1000.0));
}

float vibRate(double hz)
{
    return static_cast<float>((hz - 0.1) / 9.9);
}

std::string key(const QString & name)
{
    return name.toStdString();
}

constexpr float Off { 0.0f };
constexpr float On { 1.0f };

} // namespace

const std::vector<StringVoiceV4Preset> & StringVoiceV4Presets::presets()
{
    static const std::vector<StringVoiceV4Preset> presetList {
        { "Init", {} },

        { "Analog Strings", {
                              { key(C::xmlKeyStringsBalance()), 1.0f },
                              { key(C::xmlKeyVoiceBalance()), 0.0f },
                              { key(C::xmlKeyStringsTone()), 0.55f },
                              { key(C::xmlKeyStringsAttack()), attack(0.25) },
                              { key(C::xmlKeyStringsRelease()), release(1.2) },
                              { key(C::xmlKeyPanSpread()), 0.45f },
                            } },

        { "Cathedral Choir", {
                               { key(C::xmlKeyStringsBalance()), 0.25f },
                               { key(C::xmlKeyVoiceBalance()), 1.0f },
                               { key(C::xmlKeyVoiceMale8()), 0.85f },
                               { key(C::xmlKeyVoiceMale4()), 0.4f },
                               { key(C::xmlKeyVoiceUpperMale8()), 0.75f },
                               { key(C::xmlKeyVoiceFemale4()), 0.7f },
                               { key(C::xmlKeyVoiceAttack()), attack(0.45) },
                               { key(C::xmlKeyVoiceRelease()), release(2.5) },
                               { key(C::xmlKeyEnsembleEnabled()), On },
                               { key(C::xmlKeyPanSpread()), 0.7f },
                             } },

        { "Dark Cello Pad", {
                              { key(C::xmlKeyStringsBalance()), 0.9f },
                              { key(C::xmlKeyVoiceBalance()), 0.55f },
                              { key(C::xmlKeyStringsUpper()), Off },
                              { key(C::xmlKeyStringsLower()), On },
                              { key(C::xmlKeyStringsTone()), 0.28f },
                              { key(C::xmlKeyStringsAttack()), attack(0.18) },
                              { key(C::xmlKeyStringsRelease()), release(1.4) },
                              { key(C::xmlKeyVoiceMale8()), 0.7f },
                              { key(C::xmlKeyVoiceUpperMale8()), 0.25f },
                              { key(C::xmlKeyVoiceAttack()), attack(0.25) },
                              { key(C::xmlKeyVoiceRelease()), release(1.5) },
                              { key(C::xmlKeyLpfCutoff()), cutoff(3500.0) },
                            } },

        { "Ensemble Choir", {
                              { key(C::xmlKeyStringsBalance()), 0.0f },
                              { key(C::xmlKeyVoiceBalance()), 1.0f },
                              { key(C::xmlKeyVoiceMale8()), 0.85f },
                              { key(C::xmlKeyVoiceUpperMale8()), 0.75f },
                              { key(C::xmlKeyVoiceFemale4()), 0.65f },
                              { key(C::xmlKeyVoiceAttack()), attack(0.15) },
                              { key(C::xmlKeyVoiceRelease()), release(1.1) },
                              { key(C::xmlKeyEnsembleEnabled()), On },
                            } },

        { "Female Angels", {
                             { key(C::xmlKeyStringsBalance()), 0.2f },
                             { key(C::xmlKeyVoiceBalance()), 1.0f },
                             { key(C::xmlKeyVoiceMale8()), 0.0f },
                             { key(C::xmlKeyVoiceUpperMale8()), 0.35f },
                             { key(C::xmlKeyVoiceFemale4()), 0.95f },
                             { key(C::xmlKeyVoiceAttack()), attack(0.22) },
                             { key(C::xmlKeyVoiceRelease()), release(1.8) },
                             { key(C::xmlKeyVibratoRate()), vibRate(5.6) },
                             { key(C::xmlKeyVibratoDepth()), 0.14f },
                             { key(C::xmlKeyVibratoDelay()), 0.25f },
                             { key(C::xmlKeyEnsembleEnabled()), On },
                             { key(C::xmlKeyPanSpread()), 0.5f },
                           } },

        { "Oxygene Strings", {
                               { key(C::xmlKeyStringsBalance()), 0.95f },
                               { key(C::xmlKeyVoiceBalance()), 0.35f },
                               { key(C::xmlKeyStringsTone()), 0.68f },
                               { key(C::xmlKeyStringsAttack()), attack(0.12) },
                               { key(C::xmlKeyStringsRelease()), release(1.6) },
                               { key(C::xmlKeyVoiceMale8()), 0.6f },
                               { key(C::xmlKeyVoiceFemale4()), 0.45f },
                               { key(C::xmlKeyVibratoRate()), vibRate(5.2) },
                               { key(C::xmlKeyVibratoDepth()), 0.10f },
                               { key(C::xmlKeyVibratoDelay()), 0.2f },
                               { key(C::xmlKeyEnsembleEnabled()), On },
                               { key(C::xmlKeyPanSpread()), 0.6f },
                             } },

        { "Retro Vocoder", {
                             { key(C::xmlKeyStringsBalance()), 0.85f },
                             { key(C::xmlKeyVoiceBalance()), 0.85f },
                             { key(C::xmlKeyStringsTone()), 0.72f },
                             { key(C::xmlKeyStringsAttack()), attack(0.015) },
                             { key(C::xmlKeyStringsRelease()), release(0.25) },
                             { key(C::xmlKeyVoiceMale8()), 0.8f },
                             { key(C::xmlKeyVoiceMale4()), 0.5f },
                             { key(C::xmlKeyVoiceUpperMale8()), 0.8f },
                             { key(C::xmlKeyVoiceFemale4()), 0.6f },
                             { key(C::xmlKeyVoiceAttack()), attack(0.015) },
                             { key(C::xmlKeyVoiceRelease()), release(0.25) },
                             { key(C::xmlKeyEnsembleEnabled()), On },
                             { key(C::xmlKeyVocoderEnabled()), On },
                             { key(C::xmlKeySibilance()), 0.35f },
                           } },

        { "Velvet Brass Choir", {
                                  { key(C::xmlKeyStringsBalance()), 0.75f },
                                  { key(C::xmlKeyVoiceBalance()), 0.75f },
                                  { key(C::xmlKeyStringsTone()), 0.45f },
                                  { key(C::xmlKeyStringsAttack()), attack(0.05) },
                                  { key(C::xmlKeyStringsRelease()), release(0.65) },
                                  { key(C::xmlKeyVoiceMale8()), 0.85f },
                                  { key(C::xmlKeyVoiceMale4()), 0.55f },
                                  { key(C::xmlKeyVoiceUpperMale8()), 0.7f },
                                  { key(C::xmlKeyVoiceFemale4()), 0.3f },
                                  { key(C::xmlKeyVoiceAttack()), attack(0.08) },
                                  { key(C::xmlKeyVoiceRelease()), release(0.75) },
                                  { key(C::xmlKeyLpfCutoff()), cutoff(6500.0) },
                                } },

        { "Warm Split", {
                          { key(C::xmlKeyStringsBalance()), 0.7f },
                          { key(C::xmlKeyVoiceBalance()), 0.85f },
                          { key(C::xmlKeyStringsUpper()), On },
                          { key(C::xmlKeyStringsLower()), On },
                          { key(C::xmlKeyStringsTone()), 0.48f },
                          { key(C::xmlKeyVoiceMale8()), 0.9f },
                          { key(C::xmlKeyVoiceUpperMale8()), 0.25f },
                          { key(C::xmlKeyVoiceFemale4()), 0.85f },
                          { key(C::xmlKeyPanSpread()), 0.4f },
                        } },
    };
    return presetList;
}

} // namespace noteahead
