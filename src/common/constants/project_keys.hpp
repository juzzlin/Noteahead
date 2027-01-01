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

#ifndef PROJECT_KEYS_HPP
#define PROJECT_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyFileFormatVersion();

QString xmlKeyApplicationName();
QString xmlKeyApplicationVersion();
QString xmlKeyApplicationCommit();
QString xmlKeyApplicationCommitDirty();

QString xmlKeyCreatedDate();

QString xmlKeyTypeName();

QString xmlKeyBankEnabled();
QString xmlKeyBankLsb();
QString xmlKeyBankMsb();
QString xmlKeyBankByteOrderSwapped();

QString xmlKeyBeatsPerMinute();

QString xmlKeyChannel();
QString xmlKeyGroup();

//! Audio placed on a column, inside the Column it belongs to
QString xmlKeyAudioClip();
QString xmlKeyAudioClips();
QString xmlKeyAudioClipFilePath();
QString xmlKeyAudioClipFadeInFrames();
QString xmlKeyAudioClipFadeOutFrames();
QString xmlKeyAudioClipFrameCount();
QString xmlKeyAudioClipGainTenths();
QString xmlKeyAudioClipStartFrame();

QString xmlKeyColumn();
QString xmlKeyColumns();
QString xmlKeyColumnCount();
//! Live column indices in order. Written only when they are not the plain 0..columnCount-1.
QString xmlKeyColumnIndices();
QString xmlKeyColumnSettings();

QString xmlKeyChordNote1Offset();
QString xmlKeyChordNote1Velocity();
QString xmlKeyChordNote1Delay();
QString xmlKeyChordNote2Offset();
QString xmlKeyChordNote2Velocity();
QString xmlKeyChordNote2Delay();
QString xmlKeyChordNote3Offset();
QString xmlKeyChordNote3Velocity();
QString xmlKeyChordNote3Delay();
QString xmlKeyArpeggiatorEnabled();
QString xmlKeyArpeggiatorPattern();
QString xmlKeyArpeggiatorEventsPerBeat();

QString xmlKeyController();
QString xmlKeyMidiDelayEnabled();
QString xmlKeyMidiDelayLines();
QString xmlKeyMidiDelayFeedback();
QString xmlKeyMidiDelayMaxRepetitions();
QString xmlKeyTranspose();
QString xmlKeyDrumTrack();

QString xmlKeyVelocityJitter();
QString xmlKeyVelocityKeyTrack();
QString xmlKeyVelocityKeyTrackOffset();
QString xmlKeyAutoNoteOffOffset();
QString xmlKeyAutoNoteOffSyncEnabled();
QString xmlKeyAutoNoteOffSyncDenominator();

//! The device that plays the audio clips of a track whose instrument cannot
QString xmlKeyAudioPortName();

QString xmlKeyInstrument();
QString xmlKeyInstrumentSettings();

QString xmlKeySendMidiClock();
QString xmlKeySendTransport();

QString xmlKeyPlayOrder();
QString xmlKeyPatternAttr();
QString xmlKeySkipped();
//! A track or a column muted at one play order position, as a child of its Position
QString xmlKeyMutedTrack();
QString xmlKeyMutedColumn();
QString xmlKeyTimeSpent();

QString xmlKeyLine();
QString xmlKeyLineEvent();
QString xmlKeyLines();
QString xmlKeyLineCount();
QString xmlKeyLinesPerBeat();
QString xmlKeyMidiCcSetting();

QString xmlKeyMixer();
QString xmlKeyMasterEffects();
QString xmlKeyMasterCalibration();
QString xmlKeySourceTrackCount();
QString xmlKeyContour();
QString xmlKeyMbVoicing();
QString xmlKeyStereoVoicing();
QString xmlKeyClipperVoicing();
QString xmlKeyTargetLufs();
QString xmlKeyTargetLra();
QString xmlKeyHasMeasuredSpectrum();
QString xmlKeyMeasuredSpectrum();
QString xmlKeyAutoEq();
QString xmlKeyPeakNotches();
QString xmlKeyMultibandRefRms();
QString xmlKeyMeasuredInputLufs();
QString xmlKeySendEffects();
QString xmlKeySendChains();
QString xmlKeySendChain();
QString xmlKeyEffect();
QString xmlKeySend();
QString xmlKeyDeviceSlot();
QString xmlKeyEffectSlot();
QString xmlKeySubIndex();

QString xmlKeyAudioRecorder();
QString xmlKeyLatestRecordingFilePath();
QString xmlKeyLatestRecordingStartTick();
QString xmlKeyLatestRecordingEndTick();

QString xmlKeyAutomation();

QString xmlKeyMidiCcAutomation();
QString xmlKeyPitchBendAutomation();
QString xmlKeyParameterAutomation();
QString xmlKeyAutomationTarget();
QString xmlKeyInterpolation();
QString xmlKeyLocation();
QString xmlKeyId();
QString xmlKeyUuid();
QString xmlKeyLine0();
QString xmlKeyLine1();
QString xmlKeyValue0();
QString xmlKeyValue1();
//! A drawn automation's node, inside its Interpolation
QString xmlKeyNode();
QString xmlKeyLineAttribute();
QString xmlKeyComment();
QString xmlKeyComposer();
QString xmlKeyExportTags();
QString xmlKeyMetadata();
QString xmlKeyNotes();
QString xmlKeyRenderSettings();
QString xmlKeySongSettings();
QString xmlKeyFormat();
QString xmlKeyDitherMode();
QString xmlKeyOversampleFactor();
QString xmlKeyNormalizeEnabled();
QString xmlKeyNormalizeLevelTenthsDb();
QString xmlKeyTrimEnabled();
QString xmlKeyTrimMinutes();
QString xmlKeyTrimSeconds();
QString xmlKeyLeadInEnabled();
QString xmlKeyLeadInSeconds();
QString xmlKeyLeadInTenths();
QString xmlKeyFadeInEnabled();
QString xmlKeyFadeInSeconds();
QString xmlKeyFadeInTenths();
QString xmlKeyFadeOutEnabled();
QString xmlKeyFadeOutSeconds();
QString xmlKeyFadeOutTenths();
QString xmlKeySilenceEnabled();
QString xmlKeySilenceSeconds();
QString xmlKeySilenceTenths();
QString xmlKeyAnalyzeEnabled();
QString xmlKeyFastRender();
QString xmlKeyTags();
QString xmlKeyTag();
QString xmlKeyTitle();
QString xmlKeyArtist();
QString xmlKeyAlbum();
QString xmlKeyDate();
QString xmlKeyGenre();
QString xmlKeyTrackNumber();
QString xmlKeyCycles();
QString xmlKeyAmplitude();

QString xmlKeyInverted();

QString xmlKeyColumnAttr();
QString xmlKeyColumnMuted();
QString xmlKeyColumnSoloed();
QString xmlKeyColumnVelocityScale();
QString xmlKeyTrackAttr();
QString xmlKeyTrackMuted();
QString xmlKeyTrackSoloed();
QString xmlKeyTrackVelocityScale();

QString xmlKeyNone();
QString xmlKeyNoteOn();
QString xmlKeyNoteOff();
QString xmlKeyNoteData();
//! Device slots in the order the rack draws them. Written only when they are not the plain 0..rackSize-1.
QString xmlKeySlotOrder();
QString xmlKeyMidiMapping();
QString xmlKeyKind();

QString xmlKeyPatch();

QString xmlKeyPattern();
QString xmlKeyPatterns();
QString xmlKeyPerformancePanel();
QString xmlKeyPanelElement();
QString xmlKeySourceId();

QString xmlKeyPortName();
QString xmlKeyReleaseValue();
QString xmlKeyEventsPerBeat();
QString xmlKeyLineOffset();

QString xmlKeyTrack();
QString xmlKeyTracks();

QString xmlKeyTrackCount();

QString xmlKeyTargetValue();

QString xmlKeyType();
QString xmlKeyValue();

QString xmlKeyVelocity();
QString xmlKeyVolume();
QString xmlKeyExpression();

QString xmlKeyProject();
QString xmlKeySettings();
QString xmlKeySong();

QString xmlKeySourceColumn();
QString xmlKeySourceTrack();
QString xmlKeySideChain();
QString xmlKeySideChainTarget();
QString xmlKeySideChainSettings();

QString xmlKeyDevices();
QString xmlKeyCategory();
QString xmlKeyParameterValueType();
QString xmlKeyDefault();
QString xmlKeyScale();
QString xmlKeySynth();
QString xmlKeyOctave();
//! A device muted from its Mixer row, as an attribute of its Device
QString xmlKeyMuted();
//! A device soloed from its Mixer row, as an attribute of its Device
QString xmlKeySoloed();
//! Every device's stereo width. Not "width", which Noise FX already uses for a parameter of its own.
QString xmlKeyStereoWidth();

QString xmlKeyPreset();
QString xmlKeyTypeId();

QString xmlKeyData();

QString xmlValueFalse();
QString xmlValueTrue();
QString xmlValueInt();
QString xmlValueBool();
QString xmlValueFloat();
QString xmlValueSineWave();
QString xmlValueHalfSine();
QString xmlValueDevice();
QString xmlValueMidi();
//! The message part of a MIDI pitch bend target's key, as in "2:pb".
QString xmlValuePitchBendKey();
QString xmlValueEffect();
QString xmlValueRelative();
QString xmlValueRandom();
QString xmlValueLinear();
QString xmlValueExponential();
QString xmlValueLogarithmic();
QString xmlValueEaseIn();
QString xmlValueEaseOut();
QString xmlValueEaseInOut();
QString xmlValueDrawn();
QString xmlKeyFaderPosition();
QString xmlKeySendTap();
QString xmlKeyGainStagingTrim();
QString xmlKeyGainStagingMode();

} // namespace NahdXml

} // namespace noteahead::Constants

#endif // PROJECT_KEYS_HPP
