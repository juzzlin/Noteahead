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

#ifndef PARAMETER_KEYS_HPP
#define PARAMETER_KEYS_HPP

#include <cstddef>

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyEnabled();

QString xmlKeyCutoff();
QString xmlKeyHpfCutoff();

QString xmlKeyDelay();
QString xmlKeyIndex();
QString xmlKeyPosition();
QString xmlKeyLength();

QString xmlKeyLookahead();
QString xmlKeyParameters();
QString xmlKeyMasterProfile();
QString xmlKeyInsertEffects();
QString xmlKeyOwner();
QString xmlKeyOwnerId();
QString xmlKeyParameterName();
QString xmlKeyCurve();
QString xmlKeySampleRate();
QString xmlKeyBitDepth();

QString xmlKeyModulation();
QString xmlKeyOffset();

QString xmlKeyName();
QString xmlKeyNote();
QString xmlKeyPads();

QString xmlKeySlot();
QString xmlKeyMidiMappings();
QString xmlKeyPan();

QString xmlKeyRelease();
QString xmlKeyFader();
QString xmlKeyGain();
QString xmlKeyInputGain();
QString xmlKeyDevice();
QString xmlKeyParameter();
QString xmlKeyMin();
QString xmlKeyMax();
QString xmlKeyWaveform();
QString xmlKeyLevel();
QString xmlKeyShape();
QString xmlKeyPitch();
QString xmlKeySync();
QString xmlKeyVoiceMode();
QString xmlKeyMode();
QString xmlKeyStereoMode();
QString xmlKeyStereoLink();
QString xmlKeyEnvLink();
QString xmlKeyAutoGain();
QString xmlKeyStereoPhase();
QString xmlKeyRate();
QString xmlKeyPhrase();
QString xmlKeyGlide();
QString xmlKeyFormantShift();
QString xmlKeyBreathiness();
QString xmlKeyConsonantLevel();
QString xmlKeySibilance();
QString xmlKeyVoiceType();
QString xmlKeyOpenQuotient();
QString xmlKeyVoicePerturbation();
QString xmlKeyIntonation();
QString xmlKeyTriggerMode();
QString xmlKeySyncMode();
QString xmlKeySyncLength();
QString xmlKeySyncDivision();
QString xmlKeyDepth();
QString xmlKeyDetune();
QString xmlKeyFeedback();
QString xmlKeyRateDivider();
QString xmlKeyWidth();
QString xmlKeyMix();
QString xmlKeyThreshold();
QString xmlKeyRatio();
QString xmlKeyRange();
QString xmlKeyKnee();
QString xmlKeyMakeup();
QString xmlKeyCeiling();
QString xmlKeyBoost();
QString xmlKeyFreeze();
QString xmlKeyHold();
QString xmlKeyListen();
QString xmlKeyDrive();
QString xmlKeyDriveDb();
QString xmlKeyBias();
QString xmlKeyBlend();
QString xmlKeyColor();
QString xmlKeySize();
QString xmlKeyDamping();
QString xmlKeyDiffusion();
QString xmlKeyPreDelay();
QString xmlKeyVoiceDepth();
QString xmlKeyPortamento();
QString xmlKeyPanSpread();
QString xmlKeyPanSpreadMode();
QString xmlKeyVoiceBalance();
QString xmlKeyVoiceUpperMale8();
QString xmlKeyPitchBendRange();
QString xmlKeyResonance();
QString xmlKeyFilterType();
QString xmlKeyFilterSlope();
QString xmlKeyLpfSlope();
QString xmlKeyHpfSlope();
QString xmlKeyKeyTrack();
QString xmlKeyAttack();
QString xmlKeyDecay();
QString xmlKeySustain();
QString xmlKeyReleaseTime();
QString xmlKeyIntensity();
QString xmlKeyTarget();
QString xmlKeyDelayType();
QString xmlKeyDelayTime();
QString xmlKeyDelayFeedback();
QString xmlKeyDelayDepth();
QString xmlKeyDelayMix();
QString xmlKeyPitchLfoDepth();
QString xmlKeyFilterLfoDepth();
QString xmlKeyEnvPolarity();
QString xmlKeyPulseWidth();
QString xmlKeyPwmSource();
QString xmlKeySawEnabled();
QString xmlKeyPulseEnabled();
QString xmlKeyVcaMode();
QString xmlKeyDelaySync();
QString xmlKeyDelaySyncDivision();
QString xmlKeyDelayFeedbackLpf();
QString xmlKeyDelayFeedbackHpf();
QString xmlKeyOscillatorDrift();
QString xmlKeyOscillatorInstability();
QString xmlKeyVoiceTolerance();
QString xmlKeyFilterDrive();

QString xmlKeyBandType(size_t bandIndex);
QString xmlKeyBandFreq(size_t bandIndex);
QString xmlKeyBandGain(size_t bandIndex);
QString xmlKeyBandQ(size_t bandIndex);
QString xmlKeyBandSolo(size_t bandIndex);
QString xmlKeyCrossoverFreq(size_t crossoverIndex);

QString xmlKeyAmount();
QString xmlKeyBassGain();
QString xmlKeyMidGain();
QString xmlKeyHighGain();
QString xmlKeyHighFreq();
QString xmlKeySolo();
QString xmlKeySpread();
QString xmlKeyMonoBass();
QString xmlKeyLowFreq();
QString xmlKeyLowBoost();
QString xmlKeyAirGain();

QString xmlKeyVco1Waveform();
QString xmlKeyVco1Pitch();
QString xmlKeyVco1Sync();
QString xmlKeyPhaseRandomness();
QString xmlKeySideChainSourceDevice();
QString xmlKeySideChainLpf();

QString xmlKeyVco2Waveform();
QString xmlKeyVco2Pitch();
QString xmlKeyVco2Sync();

QString xmlKeyVco3Waveform();
QString xmlKeyVco3Pitch();

QString xmlKeyNoiseLevel();
QString xmlKeyNoiseModulation();
QString xmlKeyNoiseTarget();
QString xmlKeyNoiseAttack();
QString xmlKeyNoiseDecay();
QString xmlKeyNoiseCurve();
QString xmlKeyNoiseFilterMode();
QString xmlKeyNoiseCutoff();
QString xmlKeyNoiseResonance();

QString xmlKeyLpfCutoff();
QString xmlKeyLpfResonance();

QString xmlKeyAmpAttack();
QString xmlKeyAmpDecay();
QString xmlKeyAmpHold();
QString xmlKeyAmpSustain();
QString xmlKeyAmpRelease();
QString xmlKeyAmpVelocitySensitivity();
QString xmlKeyAmpCurve();

QString xmlKeyModAttack();
QString xmlKeyModDecay();
QString xmlKeyModIntensity();
QString xmlKeyModSustain();
QString xmlKeyModTarget();
QString xmlKeyModCurve();

QString xmlKeyLfoWaveform();
QString xmlKeyLfoMode();
QString xmlKeyLfoRate();
QString xmlKeyLfoIntensity();
QString xmlKeyLfoTarget();
QString xmlKeyLfoDelay();
QString xmlKeyLfoFade();
QString xmlKeyLfo2Waveform();
QString xmlKeyLfo2Mode();
QString xmlKeyLfo2Rate();
QString xmlKeyLfo2Intensity();
QString xmlKeyLfo2Target();
QString xmlKeyLfo2Delay();
QString xmlKeyLfo2Fade();
QString xmlKeyLfoRateDivider();
QString xmlKeyLfo2RateDivider();
QString xmlKeyLfoFreeRun();
QString xmlKeyLfo2FreeRun();

//! FM operator parameters. @p operatorIndex is zero based; the keys count from one, the way the
//! operators are numbered everywhere a user sees them.
QString xmlKeyOperatorWaveform(size_t operatorIndex);
QString xmlKeyOperatorRatio(size_t operatorIndex);
QString xmlKeyOperatorLevel(size_t operatorIndex);
QString xmlKeyOperatorAttack(size_t operatorIndex);
QString xmlKeyOperatorDecay(size_t operatorIndex);
QString xmlKeyOperatorCurve(size_t operatorIndex);

QString xmlKeyAlgorithm();

QString xmlKeySubLevel();
QString xmlKeySubOctave();
QString xmlKeyEnvMod();
QString xmlKeyAccent();
QString xmlKeySlide();
QString xmlKeyDistDrive();
QString xmlKeyDistTone();
QString xmlKeyDistLevel();
QString xmlKeyVoice();
QString xmlKeyVoices();
QString xmlKeySamplePath();
QString xmlKeyChannelMode();
QString xmlKeyChromaticMode();

QString xmlKeyPad();
QString xmlKeyTune();
QString xmlKeyClick();
QString xmlKeyClickTune();
QString xmlKeySnappy();
//! RD-9 bass drum decay range switch: true for Enhanced (RD-9), false for Authentic (TR-909)
QString xmlKeyEnhancedDecay();
QString xmlKeyBody();
QString xmlKeyDriveMode();
QString xmlKeyTone();
QString xmlKeyPitchDepth();
QString xmlKeyPitchDecay();

QString xmlKeyFrequency();
QString xmlKeyQ();
QString xmlKeyStages();

QString xmlKeyBrightness();
QString xmlKeyInharmonicity();
QString xmlKeyHardness();
QString xmlKeyStringDetune();
QString xmlKeyStretch();
QString xmlKeyRichness();
QString xmlKeyDoubleDecay();

QString xmlKeyBandCount();
QString xmlKeyDbRange();
QString xmlKeyShowPinkNoise();
QString xmlKeyPinkNoiseLevel();
QString xmlKeySpeed();
QString xmlKeyZoom();
QString xmlKeyShowGuides();
QString xmlKeyFftRate();
QString xmlKeyGraphStyle();
QString embeddedDataFileSuffix();
//! What the paths of the audio inside the project start with
QString embeddedDataPathPrefix();
QString xmlValueSamplers();
QString xmlValueSynths();
QString xmlValueModulators();
QString xmlValueDrums();

QString xmlKeyStringsBalance();
QString xmlKeyStringsUpper();
QString xmlKeyStringsLower();
QString xmlKeyStringsTone();
QString xmlKeyStringsAttack();
QString xmlKeyStringsRelease();
QString xmlKeyVoiceMale8();
QString xmlKeyVoiceMale4();
QString xmlKeyVoiceFemale8();
QString xmlKeyVoiceFemale4();
QString xmlKeyVoiceAttack();
QString xmlKeyVoiceRelease();
QString xmlKeyVibratoRate();
QString xmlKeyVibratoDepth();
QString xmlKeyVibratoDelay();
QString xmlKeyEnsembleEnabled();
QString xmlKeyEnsembleMode();
QString xmlKeyVocoderEnabled();
QString xmlKeyVocoderSidechain();
QString xmlKeyVelocitySensitivity();
QString xmlKeyModVelocitySensitivity();
QString xmlKeyPhase();
QString xmlKeySmoothing();
QString xmlKeyRetrigger();
QString xmlKeyVco1Range();
QString xmlKeyVco1Level();
QString xmlKeyVco2Range();
QString xmlKeyVco2CoarseTune();
QString xmlKeyVco2FineTune();
QString xmlKeyVco2Level();
QString xmlKeyEnv1Attack();
QString xmlKeyEnv1Decay();
QString xmlKeyEnv1Sustain();
QString xmlKeyEnv1Release();
QString xmlKeyEnv2Attack();
QString xmlKeyEnv2Decay();
QString xmlKeyEnv2Sustain();
QString xmlKeyEnv2Release();
QString xmlKeyUnisonDetune();
QString xmlKeyStart();
QString xmlKeyEnd();
QString xmlKeyPlayToEnd();
QString xmlKeyModMix();
QString xmlKeyModDepth();
QString xmlKeyFilterModulation();
QString xmlKeyVco3Level();
QString xmlKeyVco1On();
QString xmlKeyVco2On();
QString xmlKeyVco3On();
QString xmlKeyNoiseOn();
QString xmlKeyNotePriority();
QString xmlKeyEqEnabled();
QString xmlKeyEqProfile();
QString xmlKeyLowCutMode();
QString xmlKeyLowGain();
QString xmlKeyVintage();
QString xmlKeyAutoRelease();
QString xmlKeyLimiterEnabled();
QString xmlKeyTruePeak();
QString xmlKeyEngine();
QString xmlKeyShimmer();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // PARAMETER_KEYS_HPP
