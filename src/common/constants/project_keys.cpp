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

#include "project_keys.hpp"

namespace noteahead::Constants {

namespace NahdXml {

QString xmlKeyFileFormatVersion()
{
    return "fileFormatVersion";
}

QString xmlKeyApplicationName()
{
    return "applicationName";
}

QString xmlKeyApplicationVersion()
{
    return "applicationVersion";
}

QString xmlKeyApplicationCommit()
{
    return "applicationCommit";
}

QString xmlKeyApplicationCommitDirty()
{
    return "applicationCommitDirty";
}

QString xmlKeyCreatedDate()
{
    return "createdDate";
}

QString xmlKeyTypeName()
{
    return "typeName";
}

QString xmlKeyBankEnabled()
{
    return "bankEnabled";
}

QString xmlKeyBankLsb()
{
    return "bankLsb";
}

QString xmlKeyBankMsb()
{
    return "bankMsb";
}

QString xmlKeyBankByteOrderSwapped()
{
    return "bankByteOrderSwapped";
}

QString xmlKeyBeatsPerMinute()
{
    return "beatsPerMinute";
}

QString xmlKeyChannel()
{
    return "channel";
}

QString xmlKeyGroup()
{
    return "group";
}

QString xmlKeyAudioClip()
{
    return "AudioClip";
}

QString xmlKeyAudioClips()
{
    return "AudioClips";
}

QString xmlKeyAudioClipFilePath()
{
    return "filePath";
}

QString xmlKeyAudioClipFadeInFrames()
{
    return "fadeInFrames";
}

QString xmlKeyAudioClipFadeOutFrames()
{
    return "fadeOutFrames";
}

QString xmlKeyAudioClipGainTenths()
{
    return "gainTenths";
}

QString xmlKeyAudioClipFrameCount()
{
    return "frameCount";
}

QString xmlKeyAudioClipStartFrame()
{
    return "startFrame";
}

QString xmlKeyColumn()
{
    return "Column";
}

QString xmlKeyColumns()
{
    return "Columns";
}

QString xmlKeyColumnCount()
{
    return "columnCount";
}

QString xmlKeyColumnIndices()
{
    return "columnIndices";
}

QString xmlKeyColumnSettings()
{
    return "ColumnSettings";
}

QString xmlKeyChordNote1Offset()
{
    return "chordNote1Offset";
}

QString xmlKeyChordNote1Velocity()
{
    return "chordNote1Velocity";
}

QString xmlKeyChordNote1Delay()
{
    return "chordNote1Delay";
}

QString xmlKeyChordNote2Offset()
{
    return "chordNote2Offset";
}

QString xmlKeyChordNote2Velocity()
{
    return "chordNote2Velocity";
}

QString xmlKeyChordNote2Delay()
{
    return "chordNote2Delay";
}

QString xmlKeyChordNote3Offset()
{
    return "chordNote3Offset";
}

QString xmlKeyChordNote3Velocity()
{
    return "chordNote3Velocity";
}

QString xmlKeyChordNote3Delay()
{
    return "chordNote3Delay";
}

QString xmlKeyArpeggiatorEnabled()
{
    return "arpeggiatorEnabled";
}

QString xmlKeyArpeggiatorPattern()
{
    return "arpeggiatorPattern";
}

QString xmlKeyArpeggiatorEventsPerBeat()
{
    return "arpeggiatorEventsPerBeat";
}

QString xmlKeyController()
{
    return "controller";
}

QString xmlKeyMidiDelayEnabled()
{
    return "midiDelayEnabled";
}

QString xmlKeyMidiDelayLines()
{
    return "midiDelayLines";
}

QString xmlKeyMidiDelayFeedback()
{
    return "midiDelayFeedback";
}

QString xmlKeyMidiDelayMaxRepetitions()
{
    return "midiDelayMaxRepetitions";
}

QString xmlKeyTranspose()
{
    return "transpose";
}

QString xmlKeyDrumTrack()
{
    return "drumTrack";
}

QString xmlKeyVelocityJitter()
{
    return "velocityJitter";
}

QString xmlKeyVelocityKeyTrack()
{
    return "velocityKeyTrack";
}

QString xmlKeyVelocityKeyTrackOffset()
{
    return "velocityKeyTrackOffset";
}

QString xmlKeyAutoNoteOffOffset()
{
    return "autoNoteOffOffset";
}

QString xmlKeyAutoNoteOffSyncEnabled()
{
    return "autoNoteOffSyncEnabled";
}

QString xmlKeyAutoNoteOffSyncDenominator()
{
    return "autoNoteOffSyncDenominator";
}

QString xmlKeyAudioPortName()
{
    return "audioPortName";
}

QString xmlKeyInstrument()
{
    return "Instrument";
}

QString xmlKeyInstrumentSettings()
{
    return "InstrumentSettings";
}

QString xmlKeySendMidiClock()
{
    return "sendMidiClock";
}

QString xmlKeySendTransport()
{
    return "sendTransport";
}

QString xmlKeyPlayOrder()
{
    return "PlayOrder";
}

QString xmlKeyPatternAttr()
{
    return "pattern";
}

QString xmlKeySkipped()
{
    return "skipped";
}

QString xmlKeyMutedTrack()
{
    return "MutedTrack";
}

QString xmlKeyMutedColumn()
{
    return "MutedColumn";
}

QString xmlKeyTimeSpent()
{
    return "timeSpent";
}

QString xmlKeyLine()
{
    return "Line";
}

QString xmlKeyLineEvent()
{
    return "LineEvent";
}

QString xmlKeyLines()
{
    return "Lines";
}

QString xmlKeyLineCount()
{
    return "lineCount";
}

QString xmlKeyLinesPerBeat()
{
    return "linesPerBeat";
}

QString xmlKeyMidiCcSetting()
{
    return "MidiCcSetting";
}

QString xmlKeyMixer()
{
    return "Mixer";
}

QString xmlKeyMasterEffects()
{
    return "MasterEffects";
}

QString xmlKeyMasterCalibration()
{
    return "MasterCalibration";
}

QString xmlKeySourceTrackCount()
{
    return "sourceTrackCount";
}

QString xmlKeyContour()
{
    return "contour";
}

QString xmlKeyMbVoicing()
{
    return "mbVoicing";
}

QString xmlKeyStereoVoicing()
{
    return "stereoVoicing";
}

QString xmlKeyClipperVoicing()
{
    return "clipperVoicing";
}

QString xmlKeyTargetLufs()
{
    return "targetLufs";
}

QString xmlKeyTargetLra()
{
    return "targetLra";
}

QString xmlKeyHasMeasuredSpectrum()
{
    return "hasMeasuredSpectrum";
}

QString xmlKeyMeasuredSpectrum()
{
    return "measuredSpectrum";
}

QString xmlKeyAutoEq()
{
    return "autoEq";
}

QString xmlKeyPeakNotches()
{
    return "peakNotches";
}

QString xmlKeyMultibandRefRms()
{
    return "multibandRefRms";
}

QString xmlKeyMeasuredInputLufs()
{
    return "measuredInputLufs";
}

QString xmlKeySendEffects()
{
    return "SendEffects";
}

QString xmlKeySendChains()
{
    return "SendChains";
}

QString xmlKeySendChain()
{
    return "SendChain";
}

QString xmlKeyEffect()
{
    return "Effect";
}

QString xmlKeySend()
{
    return "Send";
}

QString xmlKeyDeviceSlot()
{
    return "deviceSlot";
}

QString xmlKeyEffectSlot()
{
    return "effectSlot";
}

QString xmlKeySubIndex()
{
    return "subIndex";
}

QString xmlKeyAudioRecorder()
{
    return "AudioRecorder";
}

QString xmlKeyLatestRecordingFilePath()
{
    return "latestRecordingFilePath";
}

QString xmlKeyLatestRecordingStartTick()
{
    return "latestRecordingStartTick";
}

QString xmlKeyLatestRecordingEndTick()
{
    return "latestRecordingEndTick";
}

QString xmlKeyAutomation()
{
    return "Automation";
}

QString xmlKeyMidiCcAutomation()
{
    return "MidiCcAutomation";
}

QString xmlKeyPitchBendAutomation()
{
    return "PitchBendAutomation";
}

QString xmlKeyParameterAutomation()
{
    return "ParameterAutomation";
}

QString xmlKeyAutomationTarget()
{
    return "Target";
}

QString xmlKeyInterpolation()
{
    return "Interpolation";
}

QString xmlKeyLocation()
{
    return "Location";
}

QString xmlKeyId()
{
    return "id";
}

QString xmlKeyUuid()
{
    return "uuid";
}

QString xmlKeyLine0()
{
    return "line0";
}

QString xmlKeyLine1()
{
    return "line1";
}

QString xmlKeyValue0()
{
    return "value0";
}

QString xmlKeyValue1()
{
    return "value1";
}

QString xmlKeyNode()
{
    return "Node";
}

QString xmlKeyLineAttribute()
{
    return "line";
}

QString xmlKeyComment()
{
    return "comment";
}

QString xmlKeyComposer()
{
    return "Composer";
}

QString xmlKeyExportTags()
{
    return "ExportTags";
}

QString xmlKeyMetadata()
{
    return "Metadata";
}

QString xmlKeyNotes()
{
    return "Notes";
}

QString xmlKeyRenderSettings()
{
    return "RenderSettings";
}

QString xmlKeySongSettings()
{
    // Not plain "Settings": that name is already taken by the element inside Devices and EffectRack,
    // and Song's deserialization dispatches on element names alone.
    return "SongSettings";
}

QString xmlKeyFormat()
{
    return "format";
}

QString xmlKeyDitherMode()
{
    return "ditherMode";
}

QString xmlKeyOversampleFactor()
{
    return "oversampleFactor";
}

QString xmlKeyNormalizeEnabled()
{
    return "normalizeEnabled";
}

QString xmlKeyNormalizeLevelTenthsDb()
{
    return "normalizeLevelTenthsDb";
}

QString xmlKeyTrimEnabled()
{
    return "trimEnabled";
}

QString xmlKeyTrimMinutes()
{
    return "trimMinutes";
}

QString xmlKeyTrimSeconds()
{
    return "trimSeconds";
}

QString xmlKeyLeadInEnabled()
{
    return "leadInEnabled";
}

QString xmlKeyLeadInSeconds()
{
    return "leadInSeconds";
}

QString xmlKeyLeadInTenths()
{
    return "leadInTenths";
}

QString xmlKeyFadeInEnabled()
{
    return "fadeInEnabled";
}

QString xmlKeyFadeInSeconds()
{
    return "fadeInSeconds";
}

QString xmlKeyFadeInTenths()
{
    return "fadeInTenths";
}

QString xmlKeyFadeOutEnabled()
{
    return "fadeOutEnabled";
}

QString xmlKeyFadeOutSeconds()
{
    return "fadeOutSeconds";
}

QString xmlKeyFadeOutTenths()
{
    return "fadeOutTenths";
}

QString xmlKeySilenceEnabled()
{
    return "silenceEnabled";
}

QString xmlKeySilenceSeconds()
{
    return "silenceSeconds";
}

QString xmlKeySilenceTenths()
{
    return "silenceTenths";
}

QString xmlKeyAnalyzeEnabled()
{
    return "analyzeEnabled";
}

QString xmlKeyFastRender()
{
    return "fastRender";
}

QString xmlKeyTags()
{
    return "Tags";
}

QString xmlKeyTag()
{
    return "Tag";
}

QString xmlKeyTitle()
{
    return "Title";
}

QString xmlKeyArtist()
{
    return "Artist";
}

QString xmlKeyAlbum()
{
    return "Album";
}

QString xmlKeyDate()
{
    return "Date";
}

QString xmlKeyGenre()
{
    return "Genre";
}

QString xmlKeyTrackNumber()
{
    return "TrackNumber";
}

QString xmlKeyCycles()
{
    return "cycles";
}

QString xmlKeyAmplitude()
{
    return "amplitude";
}

QString xmlKeyInverted()
{
    return "inverted";
}

QString xmlKeyColumnAttr()
{
    return "column";
}

QString xmlKeyColumnMuted()
{
    return "ColumMuted";
}

QString xmlKeyColumnSoloed()
{
    return "ColumSoloed";
}

QString xmlKeyColumnVelocityScale()
{
    return "ColumnVelocityScale";
}

QString xmlKeyTrackAttr()
{
    return "track";
}

QString xmlKeyTrackMuted()
{
    return "TrackMuted";
}

QString xmlKeyTrackSoloed()
{
    return "TrackSoloed";
}

QString xmlKeyTrackVelocityScale()
{
    return "TrackVelocityScale";
}

QString xmlKeyNone()
{
    return "none";
}

QString xmlKeyNoteOn()
{
    return "noteOn";
}

QString xmlKeyNoteOff()
{
    return "noteOff";
}

QString xmlKeyNoteData()
{
    return "NoteData";
}

QString xmlKeySlotOrder()
{
    return "slotOrder";
}

QString xmlKeyMidiMapping()
{
    return "MidiMapping";
}

QString xmlKeyKind()
{
    return "kind";
}

QString xmlKeyPatch()
{
    return "patch";
}

QString xmlKeyPattern()
{
    return "Pattern";
}

QString xmlKeyPatterns()
{
    return "Patterns";
}

QString xmlKeyPerformancePanel()
{
    return "PerformancePanel";
}

QString xmlKeyPanelElement()
{
    return "Element";
}

QString xmlKeySourceId()
{
    return "sourceId";
}

QString xmlKeyPortName()
{
    return "portName";
}

QString xmlKeyReleaseValue()
{
    return "releaseValue";
}

QString xmlKeyEventsPerBeat()
{
    return "eventsPerBeat";
}

QString xmlKeyLineOffset()
{
    return "lineOffset";
}

QString xmlKeyTrack()
{
    return "Track";
}

QString xmlKeyTracks()
{
    return "Tracks";
}

QString xmlKeyTrackCount()
{
    return "trackCount";
}

QString xmlKeyTargetValue()
{
    return "targetValue";
}

QString xmlKeyType()
{
    return "type";
}

QString xmlKeyValue()
{
    return "value";
}

QString xmlKeyVelocity()
{
    return "velocity";
}

QString xmlKeyVolume()
{
    return "volume";
}

QString xmlKeyExpression()
{
    return "expression";
}

QString xmlKeyProject()
{
    return "Project";
}

QString xmlKeySettings()
{
    return "Settings";
}

QString xmlKeySong()
{
    return "Song";
}

QString xmlKeySourceColumn()
{
    return "sourceColumn";
}

QString xmlKeySourceTrack()
{
    return "sourceTrack";
}

QString xmlKeySideChain()
{
    return "SideChain";
}

QString xmlKeySideChainTarget()
{
    return "Target";
}

QString xmlKeySideChainSettings()
{
    return "SideChainSettings";
}

QString xmlKeyDevices()
{
    return "Devices";
}

QString xmlKeyCategory()
{
    return "category";
}

QString xmlKeyParameterValueType()
{
    return "valueType";
}

QString xmlKeyDefault()
{
    return "default";
}

QString xmlKeyScale()
{
    return "scale";
}

QString xmlKeySynth()
{
    return "Synth";
}

QString xmlKeyOctave()
{
    return "octave";
}

QString xmlKeyMuted()
{
    return "muted";
}

QString xmlKeySoloed()
{
    return "soloed";
}

QString xmlKeyStereoWidth()
{
    return "stereoWidth";
}

QString xmlKeyPreset()
{
    return "Preset";
}

QString xmlKeyTypeId()
{
    return "typeId";
}

QString xmlKeyData()
{
    return "Data";
}

QString xmlValueFalse()
{
    return "false";
}

QString xmlValueTrue()
{
    return "true";
}

QString xmlValueInt()
{
    return "int";
}

QString xmlValueBool()
{
    return "bool";
}

QString xmlValueFloat()
{
    return "float";
}

QString xmlValueSineWave()
{
    return "SineWave";
}

QString xmlValueHalfSine()
{
    return "HalfSine";
}

QString xmlValueDevice()
{
    return "device";
}

QString xmlValueMidi()
{
    return "midi";
}

QString xmlValuePitchBendKey()
{
    return "pb";
}

QString xmlValueEffect()
{
    return "effect";
}

QString xmlValueRelative()
{
    return "relative";
}

QString xmlValueRandom()
{
    return "Random";
}

QString xmlValueLinear()
{
    return "Linear";
}

QString xmlValueExponential()
{
    return "Exponential";
}

QString xmlValueLogarithmic()
{
    return "Logarithmic";
}

QString xmlValueEaseIn()
{
    return "EaseIn";
}

QString xmlValueEaseOut()
{
    return "EaseOut";
}

QString xmlValueEaseInOut()
{
    return "EaseInOut";
}

QString xmlValueDrawn()
{
    return "Drawn";
}

QString xmlKeyFaderPosition()
{
    return "faderPosition";
}

QString xmlKeySendTap()
{
    return "sendTap";
}

QString xmlKeyGainStagingTrim()
{
    return "gainStagingTrim";
}

QString xmlKeyGainStagingMode()
{
    return "gainStagingMode";
}

} // namespace NahdXml

} // namespace noteahead::Constants
