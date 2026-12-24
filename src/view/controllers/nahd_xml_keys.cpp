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

#include "nahd_xml_keys.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../plugins/devices/kick_synth_edm/kick_synth_edm_keys.hpp"
#include "../../plugins/effects/air_band_eq/air_band_eq_keys.hpp"
#include "../../plugins/effects/ambience/ambience_keys.hpp"
#include "../../plugins/effects/analog_bus/analog_bus_keys.hpp"
#include "../../plugins/effects/analog_fuzz/analog_fuzz_keys.hpp"
#include "../../plugins/effects/bass_grinder/bass_grinder_keys.hpp"
#include "../../plugins/effects/compressor/compressor_keys.hpp"
#include "../../plugins/effects/compressor_2a/compressor_2a_keys.hpp"
#include "../../plugins/effects/dynamic_eq/dynamic_eq_keys.hpp"
#include "../../plugins/effects/eq_32_band_graphical/eq_32_band_graphical_keys.hpp"
#include "../../plugins/effects/eq_8_band_parametric/eq_8_band_parametric_keys.hpp"
#include "../../plugins/effects/magic_master/magic_master_keys.hpp"
#include "../../plugins/effects/multiband_compressor/multiband_compressor_keys.hpp"
#include "../../plugins/effects/phase_scope/phase_scope_keys.hpp"
#include "../../plugins/effects/reference/reference_keys.hpp"
#include "../../plugins/effects/resonance_tamer/resonance_tamer_keys.hpp"
#include "../../plugins/effects/reverb/reverb_keys.hpp"
#include "../../plugins/effects/reverb_224/reverb_224_keys.hpp"
#include "../../plugins/effects/reverb_random_hall/reverb_random_hall_keys.hpp"
#include "../../plugins/effects/room_mics/room_mics_keys.hpp"
#include "../../plugins/effects/stereo_enhancer/stereo_enhancer_keys.hpp"
#include "../../plugins/effects/stereo_exciter/stereo_exciter_keys.hpp"
#include "../../plugins/effects/stereo_widener/stereo_widener_keys.hpp"
#include "../../plugins/effects/vintage_passive_eq/vintage_passive_eq_keys.hpp"

namespace noteahead {

NahdXmlKeys::NahdXmlKeys(QObject * parent)
  : QObject { parent }
  , m_airFreq { Constants::NahdXml::xmlKeyAirFreq() }
  , m_airGain { Constants::NahdXml::xmlKeyAirGain() }
  , m_amount { Constants::NahdXml::xmlKeyAmount() }
  , m_analog { Constants::NahdXml::xmlKeyAnalog() }
  , m_aspect { Constants::NahdXml::xmlKeyAspect() }
  , m_attack { Constants::NahdXml::xmlKeyAttack() }
  , m_autoGain { Constants::NahdXml::xmlKeyAutoGain() }
  , m_autoRelease { Constants::NahdXml::xmlKeyAutoRelease() }
  , m_bandCount { Constants::NahdXml::xmlKeyBandCount() }
  , m_bandwidth { Constants::NahdXml::xmlKeyBandwidth() }
  , m_bassDecay { Constants::NahdXml::xmlKeyBassDecay() }
  , m_bassFreq { Constants::NahdXml::xmlKeyBassFreq() }
  , m_bassGain { Constants::NahdXml::xmlKeyBassGain() }
  , m_bassMultiply { Constants::NahdXml::xmlKeyBassMultiply() }
  , m_beaterEnabled { Constants::NahdXml::xmlKeyBeaterEnabled() }
  , m_bias { Constants::NahdXml::xmlKeyBias() }
  , m_bitDepth { Constants::NahdXml::xmlKeyBitDepth() }
  , m_blend { Constants::NahdXml::xmlKeyBlend() }
  , m_bodyEnabled { Constants::NahdXml::xmlKeyBodyEnabled() }
  , m_boost { Constants::NahdXml::xmlKeyBoost() }
  , m_ceiling { Constants::NahdXml::xmlKeyCeiling() }
  , m_ceilingMaterial { Constants::NahdXml::xmlKeyCeilingMaterial() }
  , m_channelMode { Constants::NahdXml::xmlKeyChannelMode() }
  , m_chromaticMode { Constants::NahdXml::xmlKeyChromaticMode() }
  , m_clickEnabled { Constants::NahdXml::xmlKeyClickEnabled() }
  , m_clipperEnabled { Constants::NahdXml::xmlKeyClipperEnabled() }
  , m_color { Constants::NahdXml::xmlKeyColor() }
  , m_colorDrive { Constants::NahdXml::xmlKeyColorDrive() }
  , m_colorMix { Constants::NahdXml::xmlKeyColorMix() }
  , m_colorMode { Constants::NahdXml::xmlKeyColorMode() }
  , m_converters { Constants::NahdXml::xmlKeyConverters() }
  , m_cutoff { Constants::NahdXml::xmlKeyCutoff() }
  , m_damping { Constants::NahdXml::xmlKeyDamping() }
  , m_dbRange { Constants::NahdXml::xmlKeyDbRange() }
  , m_dcBlock { Constants::NahdXml::xmlKeyDcBlock() }
  , m_decay { Constants::NahdXml::xmlKeyDecay() }
  , m_delay { Constants::NahdXml::xmlKeyDelay() }
  , m_delaySyncDivision { Constants::NahdXml::xmlKeyDelaySyncDivision() }
  , m_delayTime { Constants::NahdXml::xmlKeyDelayTime() }
  , m_depth { Constants::NahdXml::xmlKeyDepth() }
  , m_detectorFilter { Constants::NahdXml::xmlKeyDetectorFilter() }
  , m_detectorSource { Constants::NahdXml::xmlKeyDetectorSource() }
  , m_detune { Constants::NahdXml::xmlKeyDetune() }
  , m_diffusion { Constants::NahdXml::xmlKeyDiffusion() }
  , m_drive { Constants::NahdXml::xmlKeyDrive() }
  , m_driveA { Constants::NahdXml::xmlKeyDriveA() }
  , m_driveDb { Constants::NahdXml::xmlKeyDriveDb() }
  , m_driveMode { Constants::NahdXml::xmlKeyDriveMode() }
  , m_driveN { Constants::NahdXml::xmlKeyDriveN() }
  , m_dynamics { Constants::NahdXml::xmlKeyDynamics() }
  , m_earlyLate { Constants::NahdXml::xmlKeyEarlyLate() }
  , m_enabled { Constants::NahdXml::xmlKeyEnabled() }
  , m_enhance { Constants::NahdXml::xmlKeyEnhance() }
  , m_envMod { Constants::NahdXml::xmlKeyEnvMod() }
  , m_eqEnabled { Constants::NahdXml::xmlKeyEqEnabled() }
  , m_eqGentle { Constants::NahdXml::xmlKeyEqGentle() }
  , m_eqPre { Constants::NahdXml::xmlKeyEqPre() }
  , m_eqProfile { Constants::NahdXml::xmlKeyEqProfile() }
  , m_environment { Constants::NahdXml::xmlKeyEnvironment() }
  , m_feedback { Constants::NahdXml::xmlKeyFeedback() }
  , m_fftRate { Constants::NahdXml::xmlKeyFftRate() }
  , m_filterSlope { Constants::NahdXml::xmlKeyFilterSlope() }
  , m_filterType { Constants::NahdXml::xmlKeyFilterType() }
  , m_floorMaterial { Constants::NahdXml::xmlKeyFloorMaterial() }
  , m_freeze { Constants::NahdXml::xmlKeyFreeze() }
  , m_frequency { Constants::NahdXml::xmlKeyFrequency() }
  , m_fuzz { Constants::NahdXml::xmlKeyFuzz() }
  , m_gain { Constants::NahdXml::xmlKeyGain() }
  , m_gated { Constants::NahdXml::xmlKeyGated() }
  , m_graphStyle { Constants::NahdXml::xmlKeyGraphStyle() }
  , m_harmonics { Constants::NahdXml::xmlKeyHarmonics() }
  , m_highAtten { Constants::NahdXml::xmlKeyHighAtten() }
  , m_highAttenFreq { Constants::NahdXml::xmlKeyHighAttenFreq() }
  , m_highBoost { Constants::NahdXml::xmlKeyHighBoost() }
  , m_highBoostFreq { Constants::NahdXml::xmlKeyHighBoostFreq() }
  , m_highFreq { Constants::NahdXml::xmlKeyHighFreq() }
  , m_highGain { Constants::NahdXml::xmlKeyHighGain() }
  , m_hold { Constants::NahdXml::xmlKeyHold() }
  , m_hpfCutoff { Constants::NahdXml::xmlKeyHpfCutoff() }
  , m_inputGain { Constants::NahdXml::xmlKeyInputGain() }
  , m_intensity { Constants::NahdXml::xmlKeyIntensity() }
  , m_invertLeft { Constants::NahdXml::xmlKeyInvertLeft() }
  , m_invertRight { Constants::NahdXml::xmlKeyInvertRight() }
  , m_knee { Constants::NahdXml::xmlKeyKnee() }
  , m_lfo2Intensity { Constants::NahdXml::xmlKeyLfo2Intensity() }
  , m_lfo2Mode { Constants::NahdXml::xmlKeyLfo2Mode() }
  , m_lfo2Rate { Constants::NahdXml::xmlKeyLfo2Rate() }
  , m_lfo2Waveform { Constants::NahdXml::xmlKeyLfo2Waveform() }
  , m_lfoFreeRun { Constants::NahdXml::xmlKeyLfoFreeRun() }
  , m_lfoIntensity { Constants::NahdXml::xmlKeyLfoIntensity() }
  , m_lfoMode { Constants::NahdXml::xmlKeyLfoMode() }
  , m_lfoRate { Constants::NahdXml::xmlKeyLfoRate() }
  , m_lfoRateDivider { Constants::NahdXml::xmlKeyLfoRateDivider() }
  , m_lfoTarget { Constants::NahdXml::xmlKeyLfoTarget() }
  , m_lfoWaveform { Constants::NahdXml::xmlKeyLfoWaveform() }
  , m_limiterEnabled { Constants::NahdXml::xmlKeyLimiterEnabled() }
  , m_linearPhase { Constants::NahdXml::xmlKeyLinearPhase() }
  , m_listen { Constants::NahdXml::xmlKeyListen() }
  , m_lookahead { Constants::NahdXml::xmlKeyLookahead() }
  , m_lowAtten { Constants::NahdXml::xmlKeyLowAtten() }
  , m_lowBoost { Constants::NahdXml::xmlKeyLowBoost() }
  , m_lowCutMode { Constants::NahdXml::xmlKeyLowCutMode() }
  , m_lowFreq { Constants::NahdXml::xmlKeyLowFreq() }
  , m_lowGain { Constants::NahdXml::xmlKeyLowGain() }
  , m_lpfCutoff { Constants::NahdXml::xmlKeyLpfCutoff() }
  , m_makeup { Constants::NahdXml::xmlKeyMakeup() }
  , m_midDecay { Constants::NahdXml::xmlKeyMidDecay() }
  , m_midFreq { Constants::NahdXml::xmlKeyMidFreq() }
  , m_midGain { Constants::NahdXml::xmlKeyMidGain() }
  , m_midQ { Constants::NahdXml::xmlKeyMidQ() }
  , m_mix { Constants::NahdXml::xmlKeyMix() }
  , m_mode { Constants::NahdXml::xmlKeyMode() }
  , m_monoBass { Constants::NahdXml::xmlKeyMonoBass() }
  , m_monoBassFrequency { Constants::NahdXml::xmlKeyMonoBassFrequency() }
  , m_monoFreq { Constants::NahdXml::xmlKeyMonoFreq() }
  , m_multibandEnabled { Constants::NahdXml::xmlKeyMultibandEnabled() }
  , m_peak { Constants::NahdXml::xmlKeyPeak() }
  , m_peakReduction { Constants::NahdXml::xmlKeyPeakReduction() }
  , m_pinkNoiseLevel { Constants::NahdXml::xmlKeyPinkNoiseLevel() }
  , m_polarity { Constants::NahdXml::xmlKeyPolarity() }
  , m_preDelay { Constants::NahdXml::xmlKeyPreDelay() }
  , m_program { Constants::NahdXml::xmlKeyProgram() }
  , m_q { Constants::NahdXml::xmlKeyQ() }
  , m_range { Constants::NahdXml::xmlKeyRange() }
  , m_rate { Constants::NahdXml::xmlKeyRate() }
  , m_rateDivider { Constants::NahdXml::xmlKeyRateDivider() }
  , m_ratio { Constants::NahdXml::xmlKeyRatio() }
  , m_release { Constants::NahdXml::xmlKeyRelease() }
  , m_resonance { Constants::NahdXml::xmlKeyResonance() }
  , m_resonanceEnabled { Constants::NahdXml::xmlKeyResonanceEnabled() }
  , m_room { Constants::NahdXml::xmlKeyRoom() }
  , m_roomDepth { Constants::NahdXml::xmlKeyRoomDepth() }
  , m_roomHeight { Constants::NahdXml::xmlKeyRoomHeight() }
  , m_roomWidth { Constants::NahdXml::xmlKeyRoomWidth() }
  , m_routing { Constants::NahdXml::xmlKeyRouting() }
  , m_sampleRate { Constants::NahdXml::xmlKeySampleRate() }
  , m_shape { Constants::NahdXml::xmlKeyShape() }
  , m_showGuides { Constants::NahdXml::xmlKeyShowGuides() }
  , m_showPinkNoise { Constants::NahdXml::xmlKeyShowPinkNoise() }
  , m_sideChainHpf { Constants::NahdXml::xmlKeySideChainHpf() }
  , m_sideChainLpf { Constants::NahdXml::xmlKeySideChainLpf() }
  , m_sideChainSourceDevice { Constants::NahdXml::xmlKeySideChainSourceDevice() }
  , m_size { Constants::NahdXml::xmlKeySize() }
  , m_solo { Constants::NahdXml::xmlKeySolo() }
  , m_selectivity { Constants::NahdXml::xmlKeySelectivity() }
  , m_sharpness { Constants::NahdXml::xmlKeySharpness() }
  , m_shimmer { Constants::NahdXml::xmlKeyShimmer() }
  , m_focus { Constants::NahdXml::xmlKeyFocus() }
  , m_sourceX { Constants::NahdXml::xmlKeySourceX() }
  , m_sourceY { Constants::NahdXml::xmlKeySourceY() }
  , m_speed { Constants::NahdXml::xmlKeySpeed() }
  , m_splitFreq { Constants::NahdXml::xmlKeySplitFreq() }
  , m_spin { Constants::NahdXml::xmlKeySpin() }
  , m_spread { Constants::NahdXml::xmlKeySpread() }
  , m_stages { Constants::NahdXml::xmlKeyStages() }
  , m_stereoMode { Constants::NahdXml::xmlKeyStereoMode() }
  , m_stereoEnabled { Constants::NahdXml::xmlKeyStereoEnabled() }
  , m_stereoLink { Constants::NahdXml::xmlKeyStereoLink() }
  , m_stereoPhase { Constants::NahdXml::xmlKeyStereoPhase() }
  , m_subCleanEnabled { Constants::NahdXml::xmlKeySubCleanEnabled() }
  , m_sustain { Constants::NahdXml::xmlKeySustain() }
  , m_sync { Constants::NahdXml::xmlKeySync() }
  , m_threshold { Constants::NahdXml::xmlKeyThreshold() }
  , m_timbre { Constants::NahdXml::xmlKeyTimbre() }
  , m_tone { Constants::NahdXml::xmlKeyTone() }
  , m_trebleDecay { Constants::NahdXml::xmlKeyTrebleDecay() }
  , m_truePeak { Constants::NahdXml::xmlKeyTruePeak() }
  , m_tune { Constants::NahdXml::xmlKeyTune() }
  , m_velocitySensitivity { Constants::NahdXml::xmlKeyVelocitySensitivity() }
  , m_vintage { Constants::NahdXml::xmlKeyVintage() }
  , m_wallMaterial { Constants::NahdXml::xmlKeyWallMaterial() }
  , m_wander { Constants::NahdXml::xmlKeyWander() }
  , m_waveform { Constants::NahdXml::xmlKeyWaveform() }
  , m_width { Constants::NahdXml::xmlKeyWidth() }
  , m_zeroFill { Constants::NahdXml::xmlKeyZeroFill() }
  , m_zoom { Constants::NahdXml::xmlKeyZoom() }
{
}

QString NahdXmlKeys::bandAttack(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandAttack(index);
}

QString NahdXmlKeys::bandBypass(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandBypass(index);
}

QString NahdXmlKeys::bandFreq(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandFreq(index);
}

QString NahdXmlKeys::bandGain(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandGain(index);
}

QString NahdXmlKeys::bandKnee(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandKnee(index);
}

QString NahdXmlKeys::bandMakeup(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandMakeup(index);
}

QString NahdXmlKeys::bandQ(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandQ(index);
}

QString NahdXmlKeys::bandRatio(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandRatio(index);
}

QString NahdXmlKeys::bandRelease(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandRelease(index);
}

QString NahdXmlKeys::bandSlope(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandSlope(index);
}

QString NahdXmlKeys::bandSolo(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandSolo(index);
}

QString NahdXmlKeys::bandThreshold(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandThreshold(index);
}

QString NahdXmlKeys::bandType(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandType(index);
}

QString NahdXmlKeys::bandWidth(quint32 index) const
{
    return Constants::NahdXml::xmlKeyBandWidth(index);
}

QString NahdXmlKeys::crossoverFreq(quint32 index) const
{
    return Constants::NahdXml::xmlKeyCrossoverFreq(index);
}

QString NahdXmlKeys::micAngle(quint32 index) const
{
    return Constants::NahdXml::xmlKeyMicAngle(index);
}

QString NahdXmlKeys::micLevel(quint32 index) const
{
    return Constants::NahdXml::xmlKeyMicLevel(index);
}

QString NahdXmlKeys::micPattern(quint32 index) const
{
    return Constants::NahdXml::xmlKeyMicPattern(index);
}

QString NahdXmlKeys::micSpacing(quint32 index) const
{
    return Constants::NahdXml::xmlKeyMicSpacing(index);
}

QString NahdXmlKeys::micX(quint32 index) const
{
    return Constants::NahdXml::xmlKeyMicX(index);
}

QString NahdXmlKeys::micY(quint32 index) const
{
    return Constants::NahdXml::xmlKeyMicY(index);
}

} // namespace noteahead
