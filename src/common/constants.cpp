// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
//
// Noteahead is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// Noteahead is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY;} without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Noteahead. If not, see <http://www.gnu.org/licenses/>.

#include "constants.hpp"

#include "git_revision.hpp"

#include <map>

namespace noteahead::Constants {

QString applicationName()
{
    return "Noteahead";
}

QString exampleSongPath()
{
    return ":/examples/Example.nahd";
}

QString templatePath(QString name)
{
    return ":/templates/" + name + ".nahd";
}

QString applicationVersion()
{
    return VERSION;
}

std::optional<QString> applicationCommit()
{
    if (const QString commit = GitRevision::commit(); !commit.isEmpty()) {
        return commit;
    }
    return {};
}

bool applicationCommitDirty()
{
    return applicationCommit().has_value() && GitRevision::isDirty();
}

QString applicationVersionWithCommit()
{
    return versionWithCommit(applicationVersion(), applicationCommit(), applicationCommitDirty());
}

QString versionWithCommit(const QString & version, const std::optional<QString> & commit, bool dirty)
{
    // The length git log --oneline shows, and enough to find the commit again
    constexpr qsizetype shortHashLength = 8;
    if (!commit.has_value() || commit->isEmpty()) {
        return version;
    }
    return version + "-" + commit->left(shortHashLength) + (dirty ? "-dirty" : "");
}

QString copyright()
{
    return "Copyright (c) 2020-2026 Jussi Lind <jussi.lind@iki.fi>";
}

QString license()
{
    return "The GNU General Public License v3.0";
}

QString fileFormatVersion()
{
    return "1.0";
}

QString fileFormatExtension()
{
    return ".nahd";
}

QString deviceSettingsExtension()
{
    return ".nahddev";
}

QString effectSettingsExtension()
{
    return ".nahdeff";
}

QString effectRackSettingsExtension()
{
    return ".nahdrack";
}

QString presetFileExtension()
{
    return ".nahdpre";
}

QString midiFileExtension()
{
    return ".mid";
}

QString qSettingsCompanyName()
{
    return applicationName();
}

QString webSiteUrl()
{
    return "https://juzzlin.github.io/Noteahead";
}

QString latestReleaseApiUrl()
{
    return "https://api.github.com/repos/juzzlin/Noteahead/releases/latest";
}

QString releasePageUrl(QString version)
{
    return "https://github.com/juzzlin/Noteahead/releases/tag/" + version;
}

QString qSettingSoftwareName()
{
    return applicationName();
}

QString userPresetDirectoryName()
{
    return "presets";
}

QString magicMasterProfileDirectoryName()
{
    return "magic_master_profiles";
}

QString userPresetMarker()
{
    return " *";
}

size_t defaultPatternLineCount()
{
    return 64;
}

size_t defaultTrackCount()
{
    return 8;
}

quint64 defaultVisibleUnitCount()
{
    return 6;
}

quint64 minVisibleUnitCount()
{
    return 2;
}

quint64 minTrackCount()
{
    return 6;
}

size_t deviceRackSize()
{
    return 32;
}

int defaultPerformancePanelHeight()
{
    return 180;
}

size_t effectRackSize()
{
    return 16;
}

QString defaultMixerOutputMeterView()
{
    return "level";
}

QString samplerDeviceName()
{
    return "Noteahead Sampler";
}

QString synthDeviceName()
{
    return "Noteahead Synth";
}

QString wavetableSynthDeviceName()
{
    return "Noteahead WavetableSynth";
}

QString fmSynthDeviceName()
{
    return "Noteahead FmSynth";
}

QString fmDrumsDeviceName()
{
    return "Noteahead FmDrums";
}

QString drumSynth808DeviceName()
{
    return "Noteahead DrumSynth808";
}

QString drumSynth909DeviceName()
{
    return "Noteahead DrumSynth909";
}

QString lfoDeviceName()
{
    return "Noteahead LFO";
}

QString xyPadDeviceName()
{
    return "Noteahead XY Pad";
}

QString noiseFxDeviceName()
{
    return "Noteahead Noise FX";
}

QString spaceFxDeviceName()
{
    return "Noteahead Space FX";
}

QString bassSynthDeviceName()
{
    return "Noteahead BassSynth";
}

QString bassSynthTdDeviceName()
{
    return "Noteahead BassSynthTD";
}

QString bassSynthTdV2DeviceName()
{
    return "Noteahead BassSynthTD V2";
}

QString drumSynthDeviceName()
{
    return "Noteahead DrumSynth";
}

QString drumSynthV2DeviceName()
{
    return "Noteahead DrumSynth V2";
}

QString juSynthDeviceName()
{
    return "Noteahead JuSynth";
}

QString juSynth08DeviceName()
{
    return "Noteahead JU Synth 08";
}

QString pianoSynthDeviceName()
{
    return "Noteahead PianoSynth";
}

QString pianoSynthV2DeviceName()
{
    return "Noteahead PianoSynth V2";
}

QString pianoSynthV3DeviceName()
{
    return "Noteahead PianoSynth V3";
}

QString kick808DeviceName()
{
    return "Noteahead Kick808";
}

QString kickSynthDeviceName()
{
    return "Noteahead KickSynth";
}

QString kickSynthEdmDeviceName()
{
    return "Noteahead KickSynthEDM";
}

QString kickSynthFmDeviceName()
{
    return "Noteahead KickSynthFM";
}

QString kick909DeviceName()
{
    return "Noteahead Kick909";
}

QString electricBassDeviceName()
{
    return "Noteahead ElectricBass";
}

QString pianoSynthAcousticDeviceName()
{
    return "Noteahead PianoSynthAcoustic";
}

QString synth5DeviceName()
{
    return "Noteahead Synth5";
}

QString stereoPercussionsDeviceName()
{
    return "Noteahead StereoPercussions";
}

QString synthDDeviceName()
{
    return "Noteahead SynthD";
}

QString synthSawDeviceName()
{
    return "Noteahead SynthSaw";
}

QString snareSynthDeviceName()
{
    return "Noteahead SnareSynth";
}

QString subMixerDeviceName()
{
    return "Noteahead SubMixer";
}

QString stringVoiceDeviceName()
{
    return "Noteahead String & Voice";
}

QString stringVoiceV2DeviceName()
{
    return "Noteahead String & Voice V2";
}

QString stringVoiceV3DeviceName()
{
    return "Noteahead String & Voice V3";
}

QString stringVoiceV4DeviceName()
{
    return "Noteahead String & Voice V4";
}

QString stringEnsembleDeviceName()
{
    return "Noteahead String Ensemble";
}

QString speechDeviceName()
{
    return "Noteahead Speech";
}

QString speechV2DeviceName()
{
    return "Noteahead Speech V2";
}

QString internalDevicePortPrefix()
{
    return "Noteahead Internal Device";
}

int audioCallbackRealTimePriority()
{
    // Modest on purpose: high enough to beat ordinary threads, low enough not to fight the rest of
    // the system. RtAudio otherwise defaults this to 1, the lowest real-time priority there is,
    // which leaves no room for the workers to sit below it.
    return 10;
}

int playbackScheduleMarginMs()
{
    // Enough to absorb an ordinary thread being late to its own wake-up, without adding latency
    // worth noticing to a song that has to hold its MIDI back by the same span.
    return 10;
}

QString pulseLatencyEnvironmentVariable()
{
    return "PULSE_LATENCY_MSEC";
}

int pulseLatencyBufferCount()
{
    return 2;
}

double defaultSampleRate()
{
    return 48000.0;
}

namespace Language {

QStringList supportedLanguages()
{
    return { "fi", "de", "es", "fr", "it", "nl", "pl", "pt_BR", "zh_CN" };
}

QString nativeLanguageName(const QString & language)
{
    static const std::map<QString, QString> nativeNames {
        { "de", QString::fromUtf8("Deutsch") },
        { "en", QString::fromUtf8("English") },
        { "es", QString::fromUtf8("Espa\u00f1ol") },
        { "fi", QString::fromUtf8("Suomi") },
        { "fr", QString::fromUtf8("Fran\u00e7ais") },
        { "it", QString::fromUtf8("Italiano") },
        { "nl", QString::fromUtf8("Nederlands") },
        { "pl", QString::fromUtf8("Polski") },
        { "pt_BR", QString::fromUtf8("Portugu\u00eas (Brasil)") },
        { "zh_CN", QString::fromUtf8("\u7b80\u4f53\u4e2d\u6587") }
    };
    if (const auto it = nativeNames.find(language); it != nativeNames.end()) {
        return it->second;
    }
    return language;
}

QString translationsResourceBase()
{
    return ":/translations/noteahead_";
}

QString sourceLanguage()
{
    return "en";
}

} // namespace Language

namespace RackEffectType {
QString reverb()
{
    return "reverb";
}

QString compressor()
{
    return "compressor";
}

QString compressor2A()
{
    return "compressor2A";
}

QString compressor76()
{
    return "compressor76";
}

QString compressorVca()
{
    return "compressorVca";
}

QString multibandCompressor()
{
    return "multibandcompressor";
}

QString delay()
{
    return "delay";
}

QString monitor()
{
    return "monitor";
}

QString phaseScope()
{
    return "phasescope";
}

QString dynamicEq()
{
    return "dynamiceq";
}

QString ambience()
{
    return "ambience";
}

QString reverb224()
{
    return "reverb224";
}

QString crossfeed()
{
    return "crossfeed";
}

QString reference()
{
    return "reference";
}

QString gain()
{
    return "gain";
}

QString gate()
{
    return "gate";
}

QString bitCrusher()
{
    return "bitCrusher";
}

QString flanger()
{
    return "flanger";
}

QString tremolo()
{
    return "tremolo";
}

QString roomMics()
{
    return "roommics";
}

QString resonanceTamer()
{
    return "resonancetamer";
}

QString analogBus()
{
    return "analogbus";
}

QString truePeakLimiter()
{
    return "TruePeakLimiter";
}

QString magicMaster()
{
    return "MagicMaster";
}

QString dimension()
{
    return "dimension";
}

QString doubler()
{
    return "doubler";
}

QString earlyReflections()
{
    return "earlyReflections";
}

QString chorus()
{
    return "chorus";
}

QString clipper()
{
    return "clipper";
}

QString drive()
{
    return "drive";
}

QString analogFuzz()
{
    return "analogFuzz";
}

QString bassGrinder()
{
    return "bassGrinder";
}

QString saturator()
{
    return "saturator";
}

QString tubeStage()
{
    return "tubeStage";
}

QString waveDesigner()
{
    return "waveDesigner";
}

QString stereoEnhancer()
{
    return "stereoEnhancer";
}

QString stereoExciter()
{
    return "stereoExciter";
}

QString stereoWidener()
{
    return "stereoWidener";
}

QString stereoFieldMeter()
{
    return "stereoFieldMeter";
}

QString limiter()
{
    return "limiter";
}

QString endless()
{
    return "endless";
}

QString panner()
{
    return "panner";
}

QString autoPanner()
{
    return "autopanner";
}

QString autoDucker()
{
    return "autoducker";
}

QString autoFilter()
{
    return "autofilter";
}

QString phaser()
{
    return "phaser";
}

QString eq8BandParametric()
{
    return "eq8bandparametric";
}

QString eq32BandGraphical()
{
    return "eq32bandgraphical";
}

QString vintagePassiveEq()
{
    return "vintagepassiveeq";
}

QString airBandEq()
{
    return "airbandeq";
}

QString simpleEq()
{
    return "simpleeq";
}

QString allPassFilter()
{
    return "allpassfilter";
}

QString lufsMeter()
{
    return "lufsmeter";
}

QString dbtpMeter()
{
    return "dbtpmeter";
}

QString rta()
{
    return "rta";
}

QString shimmerReverb()
{
    return "ShimmerReverb";
}

QString deEsser()
{
    return "DeEsser";
}
} // namespace RackEffectType

namespace PanelElementType {
QString xyPad()
{
    return "xyPad";
}

QString rta()
{
    return "rta";
}

QString lufsMeter()
{
    return "lufsMeter";
}

QString dbtpMeter()
{
    return "dbtpMeter";
}

QString stereoFieldMeter()
{
    return "stereoFieldMeter";
}

QString magicMaster()
{
    return "magicMaster";
}
} // namespace PanelElementType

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

QString xmlKeyBeatsPerMinute()
{
    return "beatsPerMinute";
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

QString xmlKeyChannel()
{
    return "channel";
}

QString xmlKeyGroup()
{
    return "group";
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

QString xmlKeyEnabled()
{
    return "enabled";
}

QString xmlKeyCutoff()
{
    return "cutoff";
}

QString xmlKeyDelay()
{
    return "delay";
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

QString xmlKeyIndex()
{
    return "index";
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

QString xmlKeyPatternAttr()
{
    return "pattern";
}

QString xmlKeyPlayOrder()
{
    return "PlayOrder";
}

QString xmlKeyPosition()
{
    return "Position";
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

QString xmlKeyLength()
{
    return "length";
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

QString xmlKeyLookahead()
{
    return "lookahead";
}

QString xmlKeyParameters()
{
    return "Parameters";
}

QString xmlKeyMidiCcSetting()

{
    return "MidiCcSetting";
}

QString xmlKeyMidiSideChain()
{
    return "MidiSideChain";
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

QString xmlKeyMasterProfile()
{
    return "MasterProfile";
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

QString xmlKeyInsertEffects()
{
    return "InsertEffects";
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

QString xmlKeyOwner()
{
    return "owner";
}

QString xmlKeyOwnerId()
{
    return "ownerId";
}

QString xmlKeyParameterName()
{
    return "parameter";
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

QString xmlKeyCurve()
{
    return "curve";
}

QString xmlKeyNode()
{
    return "Node";
}

QString xmlKeyNodeLine()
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

QString xmlKeyNotes()
{
    return "Notes";
}

QString xmlKeyMetadata()
{
    return "Metadata";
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

QString xmlKeySampleRate()
{
    return "sampleRate";
}

QString xmlKeyBitDepth()
{
    return "bitDepth";
}

QString xmlKeyDitherMode()
{
    return "ditherMode";
}

QString xmlKeyOversampleFactor()
{
    return "oversampleFactor";
}

QString xmlKeyNormalize()
{
    return "normalize";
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

QString xmlKeyFastRender()
{
    return "fastRender";
}

QString xmlKeyAnalyzeEnabled()
{
    return "analyzeEnabled";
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

QString xmlKeyModulation()
{
    return "Modulation";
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

QString xmlKeyOffset()
{
    return "offset";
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

QString xmlKeyName()
{
    return "name";
}

QString xmlKeyNote()
{
    return "note";
}

QString xmlKeyPads()
{
    return "Pads";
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

QString xmlKeySlot()
{
    return "slot";
}

QString xmlKeySlotOrder()
{
    return "slotOrder";
}

QString xmlKeyMembers()
{
    return "Members";
}

QString xmlKeyMidiMappings()
{
    return "MidiMappings";
}

QString xmlKeyMidiMapping()
{
    return "MidiMapping";
}

QString xmlKeyKind()
{
    return "kind";
}

QString xmlKeyMember()
{
    return "Member";
}

QString xmlKeyPan()
{
    return "pan";
}

QString xmlKeyReverbSend()
{
    return "reverbSend";
}

QString xmlKeyReverbSend1()
{
    return "reverbSend1";
}

QString xmlKeyReverbSend2()
{
    return "reverbSend2";
}

QString xmlKeyReverbSend3()
{
    return "reverbSend3";
}

QString xmlKeyReverbSend4()
{
    return "reverbSend4";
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

QString xmlKeyRelease()
{
    return "release";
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

QString xmlKeyFader()
{
    return "fader";
}

QString xmlKeyExpression()
{
    return "expression";
}

QString xmlKeyGain()
{
    return "gain";
}

QString xmlKeyInputGain()
{
    return "inputGain";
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

QString xmlKeyDevice()
{
    return "Device";
}

QString xmlKeyCategory()
{
    return "category";
}

QString xmlKeyParameter()
{
    return "Parameter";
}

QString xmlKeyParameterValueType()
{
    return "valueType";
}

QString xmlKeyMin()
{
    return "min";
}

QString xmlKeyMax()
{
    return "max";
}

QString xmlKeyDefault()
{
    return "default";
}

QString xmlKeyScale()
{
    return "scale";
}

QString xmlKeySampler()
{
    return "Sampler";
}

QString xmlKeySynth()
{
    return "Synth";
}

QString xmlKeyOscillator()
{
    return "Oscillator";
}

QString xmlKeyWaveform()
{
    return "waveform";
}

QString xmlKeyLevel()
{
    return "level";
}

QString xmlKeyShape()
{
    return "shape";
}

QString xmlKeyPitch()
{
    return "pitch";
}

QString xmlKeySync()
{
    return "sync";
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

QString xmlKeyMultiType()
{
    return "multiType";
}

QString xmlKeyMultiKeyTrack()
{
    return "multiKeyTrack";
}

QString xmlKeyMultiLpfCutoff()
{
    return "multiLpfCutoff";
}

QString xmlKeyMultiLpfResonance()
{
    return "multiLpfResonance";
}

QString xmlKeyMultiLpfSlope()
{
    return "multiLpfSlope";
}

QString xmlKeyMultiHpfCutoff()
{
    return "multiHpfCutoff";
}

QString xmlKeyMultiHpfSlope()
{
    return "multiHpfSlope";
}

QString xmlKeyMultiEngine()
{
    return "multiEngine";
}

QString xmlKeyMultiOctave()
{
    return "multiOctave";
}

QString xmlKeyVpmType()
{
    return "vpmType";
}

QString xmlKeyVpmRatioOffset()
{
    return "vpmRatioOffset";
}

QString xmlKeyVpmFeedback()
{
    return "vpmFeedback";
}

QString xmlKeyVpmNoiseDepth()
{
    return "vpmNoiseDepth";
}

QString xmlKeyVpmShapeModInt()
{
    return "vpmShapeModInt";
}

QString xmlKeyVpmModAttack()
{
    return "vpmModAttack";
}

QString xmlKeyVpmModDecay()
{
    return "vpmModDecay";
}

QString xmlKeyVpmModKeyTrack()
{
    return "vpmModKeyTrack";
}

QString xmlKeyMode()
{
    return "mode";
}

QString xmlKeyStereoMode()
{
    return "stereoMode";
}

QString xmlKeyStereoLink()
{
    return "stereoLink";
}

QString xmlKeyLinearPhase()
{
    return "linearPhase";
}

QString xmlKeyAutoGain()
{
    return "autoGain";
}

QString xmlKeyStereoPhase()
{
    return "stereoPhase";
}

QString xmlKeyStereoWidth()
{
    return "stereoWidth";
}

QString xmlKeyPhrase()
{
    return "phrase";
}

QString xmlKeyGlide()
{
    return "glide";
}

QString xmlKeyFormantShift()
{
    return "formantShift";
}

QString xmlKeyBreathiness()
{
    return "breathiness";
}

QString xmlKeyConsonantLevel()
{
    return "consonantLevel";
}

QString xmlKeySibilance()
{
    return "sibilance";
}

QString xmlKeyVoiceType()
{
    return "voiceType";
}

QString xmlKeyVoiceEngine()
{
    return "voiceEngine";
}

QString xmlKeyOpenQuotient()
{
    return "openQuotient";
}

QString xmlKeyVoicePerturbation()
{
    return "voicePerturbation";
}

QString xmlKeyIntonation()
{
    return "intonation";
}

QString xmlKeyTriggerMode()
{
    return "triggerMode";
}

QString xmlKeySyncMode()
{
    return "syncMode";
}

QString xmlKeySyncLength()
{
    return "syncLength";
}

QString xmlKeySyncDivision()
{
    return "syncDivision";
}

QString xmlKeyRate()
{
    return "rate";
}

QString xmlKeyDepth()
{
    return "depth";
}

QString xmlKeyDynamics()
{
    return "dynamics";
}

QString xmlKeyEnvironment()
{
    return "environment";
}

QString xmlKeyRoom()
{
    return "room";
}

QString xmlKeyDetune()
{
    return "detune";
}

QString xmlKeyFeedback()
{
    return "feedback";
}

QString xmlKeyWidth()
{
    return "width";
}

QString xmlKeyMix()
{
    return "mix";
}

QString xmlKeyThreshold()
{
    return "threshold";
}

QString xmlKeyRatio()
{
    return "ratio";
}

QString xmlKeyRange()
{
    return "range";
}

QString xmlKeyRateDivider()
{
    return "rateDivider";
}

QString xmlKeyKnee()
{
    return "knee";
}

QString xmlKeyMakeup()
{
    return "makeup";
}

QString xmlKeyPeakReduction()
{
    return "peakReduction";
}

QString xmlKeyCeiling()
{
    return "ceiling";
}

QString xmlKeyBoost()
{
    return "boost";
}

QString xmlKeyFreeze()
{
    return "freeze";
}

QString xmlKeyGated()
{
    return "gated";
}

QString xmlKeyHold()
{
    return "hold";
}

QString xmlKeyHoldTime()
{
    return "holdTime";
}

QString xmlKeyInvertLeft()
{
    return "invertLeft";
}

QString xmlKeyInvertRight()
{
    return "invertRight";
}

QString xmlKeyMonoBassFrequency()
{
    return "monoBassFrequency";
}

QString xmlKeyDcBlock()
{
    return "dcBlock";
}

QString xmlKeyDetectorSource()
{
    return "detectorSource";
}

QString xmlKeyDetectorFilter()
{
    return "detectorFilter";
}

QString xmlKeyListen()
{
    return "listen";
}

QString xmlKeyPadParameterPrefix()
{
    return "pad";
}

QString xmlKeyDrive()
{
    return "drive";
}

QString xmlKeyDriveDb()
{
    return "driveDb";
}

QString xmlKeyFuzz()
{
    return "fuzz";
}

QString xmlKeyBias()
{
    return "bias";
}

QString xmlKeyBlend()
{
    return "blend";
}

QString xmlKeySplitFreq()
{
    return "splitFreq";
}

QString xmlKeyColor()
{
    return "color";
}

QString xmlKeySideChainSourceDevice()
{
    return "sidechainSourceDevice";
}

QString xmlKeySideChainHpf()
{
    return "sideChainHpf";
}

QString xmlKeySideChainLpf()
{
    return "sideChainLpf";
}

QString xmlKeySize()
{
    return "size";
}

QString xmlKeyDamping()
{
    return "damping";
}

QString xmlKeyDiffusion()
{
    return "diffusion";
}

QString xmlKeyEarlyLate()
{
    return "earlyLate";
}

QString xmlKeyProgram()
{
    return "program";
}

QString xmlKeyBassDecay()
{
    return "bassDecay";
}

QString xmlKeyMidDecay()
{
    return "midDecay";
}

QString xmlKeyTrebleDecay()
{
    return "trebleDecay";
}

QString xmlKeyEnhance()
{
    return "enhance";
}

QString xmlKeyConverters()
{
    return "converters";
}

QString xmlKeyPreDelay()
{
    return "preDelay";
}

QString xmlKeyPitchBendRange()
{
    return "pitchBendRange";
}

QString xmlKeyResonance()
{
    return "resonance";
}

QString xmlKeyResonanceEnabled()
{
    return "resonanceEnabled";
}

QString xmlKeyFilterType()
{
    return "filterType";
}

QString xmlKeyFilterSlope()
{
    return "filterSlope";
}

QString xmlKeyLpfSlope()
{
    return "lpfSlope";
}

QString xmlKeyHpfSlope()
{
    return "hpfSlope";
}

QString xmlKeyKeyTrack()
{
    return "keyTrack";
}

QString xmlKeyAttack()
{
    return "attack";
}

QString xmlKeyAttackTime()
{
    return "attackTime";
}

QString xmlKeyDecay()
{
    return "decay";
}

QString xmlKeySustain()
{
    return "sustain";
}

QString xmlKeyReleaseTime()
{
    return "release";
}

QString xmlKeyIntensity()
{
    return "intensity";
}

QString xmlKeyPadPosition()
{
    return "position";
}

QString xmlKeyTarget()
{
    return "target";
}

QString xmlKeyDelayType()
{
    return "delayType";
}

QString xmlKeyDelayTime()
{
    return "delayTime";
}

QString xmlKeyDelayFeedback()
{
    return "delayFeedback";
}

QString xmlKeyDelayDepth()
{
    return "delayDepth";
}

QString xmlKeyDelayMix()
{
    return "delayMix";
}

QString xmlKeyChorusRate()
{
    return "chorusRate";
}

QString xmlKeyChorusDepth()
{
    return "chorusDepth";
}

QString xmlKeyChorusDelay()
{
    return "chorusDelay";
}

QString xmlKeyChorusWidth()
{
    return "chorusWidth";
}

QString xmlKeyChorusMix()
{
    return "chorusMix";
}

QString xmlKeyPitchLfoDepth()
{
    return "pitchLfoDepth";
}

QString xmlKeyFilterLfoDepth()
{
    return "filterLfoDepth";
}

QString xmlKeyEnvPolarity()
{
    return "envPolarity";
}

QString xmlKeyPulseWidth()
{
    return "pulseWidth";
}

QString xmlKeyPwmSource()
{
    return "pwmSource";
}

QString xmlKeySawEnabled()
{
    return "sawEnabled";
}

QString xmlKeyPulseEnabled()
{
    return "pulseEnabled";
}

QString xmlKeyVcaMode()
{
    return "vcaMode";
}

QString xmlKeyChorusMode()
{
    return "chorusMode";
}

QString xmlKeyDelaySync()
{
    return "delaySync";
}

QString xmlKeyDelaySyncDivision()
{
    return "delaySyncDivision";
}

QString xmlKeyDelayFeedbackLpf()
{
    return "delayFeedbackLpf";
}

QString xmlKeyDelayFeedbackHpf()
{
    return "delayFeedbackHpf";
}

QString xmlKeyOscillatorDrift()
{
    return "oscillatorDrift";
}

QString xmlKeyOscillatorInstability()
{
    return "oscillatorInstability";
}

QString xmlKeyVoiceTolerance()
{
    return "voiceTolerance";
}

QString xmlKeyFilterDrive()
{
    return "filterDrive";
}

QString xmlKeyCrossModDepth()
{
    return "crossModDepth";
}

QString xmlKeyBandType(size_t bandIndex)
{
    return QString { "band%1Type" }.arg(bandIndex + 1);
}

QString xmlKeyBandFreq(size_t bandIndex)
{
    return QString { "band%1Freq" }.arg(bandIndex + 1);
}

QString xmlKeyBandGain(size_t bandIndex)
{
    return QString { "band%1Gain" }.arg(bandIndex + 1);
}

QString xmlKeyBandQ(size_t bandIndex)
{
    return QString { "band%1Q" }.arg(bandIndex + 1);
}

QString xmlKeyBandSlope(size_t bandIndex)
{
    return QString { "band%1Slope" }.arg(bandIndex + 1);
}

QString xmlKeyBandThreshold(size_t bandIndex)
{
    return QString { "band%1Threshold" }.arg(bandIndex + 1);
}

QString xmlKeyBandRatio(size_t bandIndex)
{
    return QString { "band%1Ratio" }.arg(bandIndex + 1);
}

QString xmlKeyBandKnee(size_t bandIndex)
{
    return QString { "band%1Knee" }.arg(bandIndex + 1);
}

QString xmlKeyBandAttack(size_t bandIndex)
{
    return QString { "band%1Attack" }.arg(bandIndex + 1);
}

QString xmlKeyBandRelease(size_t bandIndex)
{
    return QString { "band%1Release" }.arg(bandIndex + 1);
}

QString xmlKeyBandMakeup(size_t bandIndex)
{
    return QString { "band%1Makeup" }.arg(bandIndex + 1);
}

QString xmlKeyBandBypass(size_t bandIndex)
{
    return QString { "band%1Bypass" }.arg(bandIndex + 1);
}

QString xmlKeyBandSolo(size_t bandIndex)
{
    return QString { "band%1Solo" }.arg(bandIndex + 1);
}

QString xmlKeyBandWidth(size_t bandIndex)
{
    return QString { "band%1Width" }.arg(bandIndex + 1);
}

QString xmlKeyCrossoverFreq(size_t crossoverIndex)
{
    return QString { "crossover%1Freq" }.arg(crossoverIndex + 1);
}

QString xmlKeyAmount()
{
    return "amount";
}

QString xmlKeyBassGain()
{
    return "bassGain";
}

QString xmlKeyBassFreq()
{
    return "bassFreq";
}

QString xmlKeyMidGain()
{
    return "midGain";
}

QString xmlKeyMidFreq()
{
    return "midFreq";
}

QString xmlKeyMidQ()
{
    return "midQ";
}

QString xmlKeyHighGain()
{
    return "highGain";
}

QString xmlKeyHighFreq()
{
    return "highFreq";
}

QString xmlKeyPeak()
{
    return "peak";
}

QString xmlKeyZeroFill()
{
    return "zeroFill";
}

QString xmlKeyTimbre()
{
    return "timbre";
}

QString xmlKeyHarmonics()
{
    return "harmonics";
}

QString xmlKeySolo()
{
    return "solo";
}

QString xmlKeySelectivity()
{
    return "selectivity";
}

QString xmlKeySharpness()
{
    return "sharpness";
}

QString xmlKeyFocus()
{
    return "focus";
}

QString xmlKeySpread()
{
    return "spread";
}

QString xmlKeyMonoBass()
{
    return "monoBass";
}

QString xmlKeyMonoFreq()
{
    return "monoFreq";
}

QString xmlKeyLowFreq()
{
    return "lowFreq";
}

QString xmlKeyLowBoost()
{
    return "lowBoost";
}

QString xmlKeyLowAtten()
{
    return "lowAtten";
}

QString xmlKeyHighBoostFreq()
{
    return "highBoostFreq";
}

QString xmlKeyHighBoost()
{
    return "highBoost";
}

QString xmlKeyBandwidth()
{
    return "bandwidth";
}

QString xmlKeyHighAttenFreq()
{
    return "highAttenFreq";
}

QString xmlKeyHighAtten()
{
    return "highAtten";
}

QString xmlKeyAirFreq()
{
    return "airFreq";
}

QString xmlKeyAirGain()
{
    return "airGain";
}

QString xmlKeyVco1Waveform()
{
    return "vco1Waveform";
}

QString xmlKeyVco1Octave()
{
    return "vco1Octave";
}

QString xmlKeyVco1Pitch()
{
    return "vco1Pitch";
}

QString xmlKeyVco1Shape()
{
    return "vco1Shape";
}

QString xmlKeyVco1Roundness()
{
    return "vco1Roundness";
}

QString xmlKeyVco1Sync()
{
    return "vco1Sync";
}

QString xmlKeyPhaseRandomness()
{
    return "phaseRandomness";
}

QString xmlKeyVco2Waveform()
{
    return "vco2Waveform";
}

QString xmlKeyVco2Octave()
{
    return "vco2Octave";
}

QString xmlKeyVco2Pitch()
{
    return "vco2Pitch";
}

QString xmlKeyVco2Shape()
{
    return "vco2Shape";
}

QString xmlKeyVco2Roundness()
{
    return "vco2Roundness";
}

QString xmlKeyVco2Sync()
{
    return "vco2Sync";
}

QString xmlKeyVco2Ring()
{
    return "vco2Ring";
}

QString xmlKeyVco3Waveform()
{
    return "vco3Waveform";
}

QString xmlKeyVco3Octave()
{
    return "vco3Octave";
}

QString xmlKeyVco3Pitch()
{
    return "vco3Pitch";
}

QString xmlKeyVco3Shape()
{
    return "vco3Shape";
}

QString xmlKeyVco3Roundness()
{
    return "vco3Roundness";
}

QString xmlKeyVco3Sync()
{
    return "vco3Sync";
}

QString xmlKeyVco4Waveform()
{
    return "vco4Waveform";
}

QString xmlKeyVco4Octave()
{
    return "vco4Octave";
}

QString xmlKeyVco4Pitch()
{
    return "vco4Pitch";
}

QString xmlKeyVco4Shape()
{
    return "vco4Shape";
}

QString xmlKeyVco4Roundness()
{
    return "vco4Roundness";
}

QString xmlKeyVco4Sync()
{
    return "vco4Sync";
}

QString xmlKeyOsc1Pos()
{
    return "osc1Pos";
}

QString xmlKeyOsc1Octave()
{
    return "osc1Octave";
}

QString xmlKeyOsc1Pitch()
{
    return "osc1Pitch";
}

QString xmlKeyOsc1Level()
{
    return "osc1Level";
}

QString xmlKeyOsc2Pos()
{
    return "osc2Pos";
}

QString xmlKeyOsc2Octave()
{
    return "osc2Octave";
}

QString xmlKeyOsc2Pitch()
{
    return "osc2Pitch";
}

QString xmlKeyOsc2Level()
{
    return "osc2Level";
}

QString xmlKeyOsc2Sync()
{
    return "osc2Sync";
}

QString xmlKeyOsc2Ring()
{
    return "osc2Ring";
}

QString xmlKeyOsc3Pos()
{
    return "osc3Pos";
}

QString xmlKeyOsc3Octave()
{
    return "osc3Octave";
}

QString xmlKeyOsc3Pitch()
{
    return "osc3Pitch";
}

QString xmlKeyOsc3Level()
{
    return "osc3Level";
}

QString xmlKeyOsc3Sync()
{
    return "osc3Sync";
}

QString xmlKeyOsc3Ring()
{
    return "osc3Ring";
}

QString xmlKeyNoiseLevel()
{
    return "noiseLevel";
}

QString xmlKeyNoiseEnabled()
{
    return "noiseEnabled";
}

QString xmlKeyNoiseModulation()
{
    return "noiseModulation";
}

QString xmlKeyNoiseTarget()
{
    return "noiseTarget";
}

QString xmlKeyNoiseAttack()
{
    return "noiseAttack";
}

QString xmlKeyNoiseDecay()
{
    return "noiseDecay";
}

QString xmlKeyNoiseCurve()
{
    return "noiseCurve";
}

QString xmlKeyNoiseFilterMode()
{
    return "noiseFilterMode";
}

QString xmlKeyNoiseCutoff()
{
    return "noiseCutoff";
}

QString xmlKeyNoiseResonance()
{
    return "noiseResonance";
}

QString xmlKeyLpfCutoff()
{
    return "lpfCutoff";
}

QString xmlKeyLpfResonance()
{
    return "lpfResonance";
}

QString xmlKeyVcoLpfCutoff(size_t vcoIndex)
{
    return QString { "vco%1LpfCutoff" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoHpfCutoff(size_t vcoIndex)
{
    return QString { "vco%1HpfCutoff" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoLpfResonance(size_t vcoIndex)
{
    return QString { "vco%1LpfResonance" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoLpfSlope(size_t vcoIndex)
{
    return QString { "vco%1LpfSlope" }.arg(vcoIndex + 1);
}

QString xmlKeyVcoHpfSlope(size_t vcoIndex)
{
    return QString { "vco%1HpfSlope" }.arg(vcoIndex + 1);
}

QString xmlKeyHpfCutoff()
{
    return "hpfCutoff";
}

QString xmlKeyAmpAttack()
{
    return "ampAttack";
}

QString xmlKeyAmpDecay()
{
    return "ampDecay";
}

QString xmlKeyAmpHold()
{
    return "ampHold";
}

QString xmlKeyAmpSustain()
{
    return "ampSustain";
}

QString xmlKeyAmpRelease()
{
    return "ampRelease";
}

QString xmlKeyAmpVelocitySensitivity()
{
    return "ampVelocitySensitivity";
}

QString xmlKeyAmpCurve()
{
    return "ampCurve";
}

QString xmlKeyModelMorph()
{
    return "modelMorph";
}

QString xmlKeyCharacter()
{
    return "character";
}

QString xmlKeySpectralTilt()
{
    return "spectralTilt";
}

QString xmlKeyHarmonicLimit()
{
    return "harmonicLimit";
}

QString xmlKeyOddEven()
{
    return "oddEven";
}

QString xmlKeyUnisonWidth()
{
    return "unisonWidth";
}

QString xmlKeyUnisonBlend()
{
    return "unisonBlend";
}

QString xmlKeyFilterWidth()
{
    return "filterWidth";
}

QString xmlKeyFilterEnvAmount()
{
    return "filterEnvAmount";
}

QString xmlKeyVelocityToFilter()
{
    return "velocityToFilter";
}

QString xmlKeyFilterAttack()
{
    return "filterAttack";
}

QString xmlKeyFilterDecay()
{
    return "filterDecay";
}

QString xmlKeyFilterSustain()
{
    return "filterSustain";
}

QString xmlKeyFilterRelease()
{
    return "filterRelease";
}

QString xmlKeyFilterCurve()
{
    return "filterCurve";
}

QString xmlKeyMod1Rate()
{
    return "mod1Rate";
}

QString xmlKeyMod1Amount()
{
    return "mod1Amount";
}

QString xmlKeyMod2Rate()
{
    return "mod2Rate";
}

QString xmlKeyMod2Amount()
{
    return "mod2Amount";
}

QString xmlKeySubWaveform()
{
    return "subWaveform";
}

QString xmlKeyPhaseMode()
{
    return "phaseMode";
}

QString xmlKeyUnisonVoices()
{
    return "unisonVoices";
}

QString xmlKeyFilterModel()
{
    return "filterModel";
}

QString xmlKeyMod1Source()
{
    return "mod1Source";
}

QString xmlKeyMod1Waveform()
{
    return "mod1Waveform";
}

QString xmlKeyMod1Dest()
{
    return "mod1Dest";
}

QString xmlKeyMod2Source()
{
    return "mod2Source";
}

QString xmlKeyMod2Waveform()
{
    return "mod2Waveform";
}

QString xmlKeyMod2Dest()
{
    return "mod2Dest";
}

QString xmlKeyOscOctave()
{
    return "oscOctave";
}

QString xmlKeyModAttack()
{
    return "modAttack";
}

QString xmlKeyModDecay()
{
    return "modDecay";
}

QString xmlKeyModSustain()
{
    return "modSustain";
}

QString xmlKeyModIntensity()
{
    return "modIntensity";
}

QString xmlKeyModTarget()
{
    return "modTarget";
}

QString xmlKeyModCurve()
{
    return "modCurve";
}

QString xmlKeyLfoWaveform()
{
    return "lfoWaveform";
}

QString xmlKeyLfoMode()
{
    return "lfoMode";
}

QString xmlKeyLfoRate()
{
    return "lfoRate";
}

QString xmlKeyLfoIntensity()
{
    return "lfoIntensity";
}

QString xmlKeyLfoTarget()
{
    return "lfoTarget";
}

QString xmlKeyLfoDelay()
{
    return "lfoDelay";
}

QString xmlKeyLfoFade()
{
    return "lfoFade";
}

QString xmlKeyLfo2Waveform()
{
    return "lfo2Waveform";
}

QString xmlKeyLfo2Mode()
{
    return "lfo2Mode";
}

QString xmlKeyLfo2Rate()
{
    return "lfo2Rate";
}

QString xmlKeyLfo2Intensity()
{
    return "lfo2Intensity";
}

QString xmlKeyLfo2Target()
{
    return "lfo2Target";
}

QString xmlKeyLfo2Delay()
{
    return "lfo2Delay";
}

QString xmlKeyLfo2Fade()
{
    return "lfo2Fade";
}

QString xmlKeyLfoRateDivider()
{
    return "lfoRateDivider";
}

QString xmlKeyLfo2RateDivider()
{
    return "lfo2RateDivider";
}

QString xmlKeyLfoFreeRun()
{
    return "lfoFreeRun";
}

QString xmlKeyLfo2FreeRun()
{
    return "lfo2FreeRun";
}

QString xmlKeyWavetableIndex()
{
    return "wavetableIndex";
}

QString xmlKeyOperatorWaveform(size_t operatorIndex)
{
    return QString { "op%1Waveform" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorEnabled(size_t operatorIndex)
{
    return QString { "op%1Enabled" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorRatio(size_t operatorIndex)
{
    return QString { "op%1Ratio" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorDetune(size_t operatorIndex)
{
    return QString { "op%1Detune" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorLevel(size_t operatorIndex)
{
    return QString { "op%1Level" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorVelocitySensitivity(size_t operatorIndex)
{
    return QString { "op%1VelocitySensitivity" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorKeyScale(size_t operatorIndex)
{
    return QString { "op%1KeyScale" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorAttack(size_t operatorIndex)
{
    return QString { "op%1Attack" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorDecay(size_t operatorIndex)
{
    return QString { "op%1Decay" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorSustain(size_t operatorIndex)
{
    return QString { "op%1Sustain" }.arg(operatorIndex + 1);
}

QString xmlKeyOperatorCurve(size_t operatorIndex)
{
    return QString { "op%1Curve" }.arg(operatorIndex + 1);
}

QString xmlKeyAlgorithm()
{
    return "algorithm";
}

QString xmlKeyVoiceMode()
{
    return "voiceMode";
}

QString xmlKeyVoiceDepth()
{
    return "voiceDepth";
}

QString xmlKeyPortamento()
{
    return "portamento";
}

QString xmlKeyPanSpread()
{
    return "panSpread";
}

QString xmlKeyPanSpreadMode()
{
    return "panSpreadMode";
}

QString xmlKeyMultiMode()
{
    return "multiMode";
}

QString xmlKeyMultiShape()
{
    return "multiShape";
}

QString xmlKeyMultiLevel()
{
    return "multiLevel";
}

QString xmlKeyMixLevel1()
{
    return "mixLevel1";
}

QString xmlKeyMixLevel2()
{
    return "mixLevel2";
}

QString xmlKeyMixLevel3()
{
    return "mixLevel3";
}

QString xmlKeyMixLevel4()
{
    return "mixLevel4";
}

QString xmlKeyPreset()
{
    return "Preset";
}

QString xmlKeyTypeId()
{
    return "typeId";
}

QString xmlKeyBassSynth()
{
    return "BassSynth";
}

QString xmlKeySubLevel()
{
    return "subLevel";
}

QString xmlKeySubOctave()
{
    return "subOctave";
}

QString xmlKeyEnvMod()
{
    return "envMod";
}

QString xmlKeyAccent()
{
    return "accent";
}

QString xmlKeySlide()
{
    return "slide";
}

QString xmlKeyDistDrive()
{
    return "distDrive";
}

QString xmlKeyDistTone()
{
    return "distTone";
}

QString xmlKeyDistLevel()
{
    return "distLevel";
}

QString xmlKeySample()
{
    return "Sample";
}

QString xmlKeySamples()
{
    return "Samples";
}

QString xmlKeyVoice()
{
    return "Voice";
}

QString xmlKeyVoices()
{
    return "Voices";
}

QString xmlKeySamplePath()
{
    return "path";
}

QString xmlKeyChannelMode()
{
    return "channelMode";
}

QString xmlKeyChromaticMode()
{
    return "chromaticMode";
}

QString xmlKeyEmbedWaveData()
{
    return "embedWaveData";
}

QString xmlKeyStartOffset()
{
    return "startOffset";
}

QString xmlKeyEndOffset()
{
    return "endOffset";
}

QString xmlKeyReverse()
{
    return "reverse";
}

QString xmlKeyLoop()
{
    return "loop";
}

QString xmlKeyLoopStart()
{
    return "loopStart";
}

QString xmlKeyChokeGroup()
{
    return "chokeGroup";
}

QString xmlKeyMono()
{
    return "mono";
}

QString xmlKeyData()
{
    return "Data";
}

QString xmlKeyDrumSynth()
{
    return "DrumSynth";
}

QString xmlKeyPad()
{
    return "Pad";
}

QString xmlKeyTune()
{
    return "tune";
}

QString xmlKeyClick()
{
    return "click";
}

QString xmlKeyClickTune()
{
    return "clickTune";
}

QString xmlKeySnappy()
{
    return "snappy";
}

QString xmlKeyVoiceSwitch()
{
    return "voiceSwitch";
}

QString xmlKeyEnhancedDecay()
{
    return "enhancedDecay";
}

QString xmlKeySnareDecay()
{
    return "snareDecay";
}

QString xmlKeySnareTension()
{
    return "snareTension";
}

QString xmlKeySnareBuzz()
{
    return "snareBuzz";
}

QString xmlKeyHeadTension()
{
    return "headTension";
}

QString xmlKeyBody()
{
    return "body";
}

QString xmlKeyCrack()
{
    return "crack";
}

QString xmlKeyPunch()
{
    return "punch";
}

QString xmlKeyWireWidth()
{
    return "wireWidth";
}

QString xmlKeyPitchDrop()
{
    return "pitchDrop";
}

QString xmlKeyFrontHead()
{
    return "frontHead";
}

QString xmlKeyFrontTune()
{
    return "frontTune";
}

QString xmlKeyShell()
{
    return "shell";
}

QString xmlKeyMicPosition()
{
    return "micPosition";
}

QString xmlKeyRing()
{
    return "ring";
}

QString xmlKeyRingDecay()
{
    return "ringDecay";
}

QString xmlKeyBeaterLevel()
{
    return "beaterLevel";
}

QString xmlKeyBeaterTune()
{
    return "beaterTune";
}

QString xmlKeyBeaterDecay()
{
    return "beaterDecay";
}

QString xmlKeyBeaterSpread()
{
    return "beaterSpread";
}

QString xmlKeyBeaterDrop()
{
    return "beaterDrop";
}

QString xmlKeyBeaterEnabled()
{
    return "beaterEnabled";
}

QString xmlKeyBodyLevel()
{
    return "bodyLevel";
}

QString xmlKeyBodyEnabled()
{
    return "bodyEnabled";
}

QString xmlKeyClickLevel()
{
    return "clickLevel";
}

QString xmlKeyClickEnabled()
{
    return "clickEnabled";
}

QString xmlKeyClickNoise()
{
    return "clickNoise";
}

QString xmlKeyClickTone()
{
    return "clickTone";
}

QString xmlKeyClickLength()
{
    return "clickLength";
}

QString xmlKeyDriveMode()
{
    return "driveMode";
}

QString xmlKeyPitchCurve()
{
    return "pitchCurve";
}

QString xmlKeyPolarity()
{
    return "polarity";
}

QString xmlKeyLayerPrefix(size_t layer)
{
    return QString { "layer%1_" }.arg(QChar { static_cast<char16_t>(u'A' + layer) });
}

QString xmlKeyNeckPickup()
{
    return "neckPickup";
}

QString xmlKeyBridgePickup()
{
    return "bridgePickup";
}

QString xmlKeyTone()
{
    return "tone";
}

QString xmlKeyPitchDepth()
{
    return "pitchDepth";
}

QString xmlKeyPitchDecay()
{
    return "pitchDecay";
}

QString xmlKeyFrequency()
{
    return "frequency";
}

QString xmlKeyQ()
{
    return "q";
}

QString xmlKeyStages()
{
    return "stages";
}

QString xmlKeyLufsMeter()
{
    return "lufsMeter";
}

QString xmlKeyDbTpMeter()
{
    return "dbtpMeter";
}

QString embeddedDataPathPrefix()
{
    return "nahd://";
}

QString embeddedDataFileSuffix()
{
    // Embedded audio is always stored as FLAC, whatever the file it came from was: it is lossless
    // either way and roughly half the size. The name it is embedded under has to say so, because
    // the file extracted out of a project is named after it, and so is the copy written beside the
    // project when embedding is turned off.
    return ".flac";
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

QString xmlValueSineWave()
{
    return "SineWave";
}

QString xmlValueHalfSine()
{
    return "HalfSine";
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

QString xmlValueSamplers()
{
    return "Samplers";
}

QString xmlValueMixers()
{
    return "Mixers";
}

QString xmlValueModulators()
{
    return "Modulators";
}

QString xmlValueSynths()
{
    return "Synths";
}

QString xmlValueDrums()
{
    return "Drums";
}

QString xmlKeyBrightness()
{
    return "brightness";
}

QString xmlKeyInharmonicity()
{
    return "inharmonicity";
}

QString xmlKeyHardness()
{
    return "hardness";
}

QString xmlKeyStringDetune()
{
    return "stringDetune";
}

QString xmlKeyStretch()
{
    return "stretch";
}

QString xmlKeyRichness()
{
    return "richness";
}

QString xmlKeyDoubleDecay()
{
    return "doubleDecay";
}

QString xmlKeyBandCount()
{
    return "bandCount";
}

QString xmlKeyDbRange()
{
    return "dbRange";
}

QString xmlKeyShowPinkNoise()
{
    return "showPinkNoise";
}

QString xmlKeyPinkNoiseLevel()
{
    return "pinkNoiseLevel";
}

QString xmlKeySpeed()
{
    return "speed";
}

QString xmlKeyZoom()
{
    return "zoom";
}

QString xmlKeyShowGuides()
{
    return "showGuides";
}

QString xmlKeyFftRate()
{
    return "fftRate";
}

QString xmlKeyGraphStyle()
{
    return "graphStyle";
}

QString xmlKeyStringsBalance()
{
    return "stringsBalance";
}

QString xmlKeyStringsLevel8()
{
    return "stringsLevel8";
}

QString xmlKeyVoiceBalance()
{
    return "voiceBalance";
}

QString xmlKeyVoiceUpperMale8()
{
    return "voiceUpperMale8";
}

QString xmlKeyStringsLevel4()
{
    return "stringsLevel4";
}

QString xmlKeyStringsUpper()
{
    return "stringsUpper";
}

QString xmlKeyStringsLower()
{
    return "stringsLower";
}

QString xmlKeyStringsTone()
{
    return "stringsTone";
}

QString xmlKeyStringsAttack()
{
    return "stringsAttack";
}

QString xmlKeyStringsRelease()
{
    return "stringsRelease";
}

QString xmlKeyVoiceMale8()
{
    return "voiceMale8";
}

QString xmlKeyVoiceMale4()
{
    return "voiceMale4";
}

QString xmlKeyVoiceFemale8()
{
    return "voiceFemale8";
}

QString xmlKeyVoiceFemale4()
{
    return "voiceFemale4";
}

QString xmlKeyVoiceAttack()
{
    return "voiceAttack";
}

QString xmlKeyVoiceRelease()
{
    return "voiceRelease";
}

QString xmlKeyVibratoRate()
{
    return "vibratoRate";
}

QString xmlKeyVibratoDepth()
{
    return "vibratoDepth";
}

QString xmlKeyVibratoDelay()
{
    return "vibratoDelay";
}

QString xmlKeyEnsembleEnabled()
{
    return "ensembleEnabled";
}

QString xmlKeyEnsembleMode()
{
    return "ensembleMode";
}

QString xmlKeyVocoderEnabled()
{
    return "vocoderEnabled";
}

QString xmlKeyVocoderSidechain()
{
    return "vocoderSidechain";
}

QString xmlKeyContrabass()
{
    return "contrabass";
}

QString xmlKeyCello()
{
    return "cello";
}

QString xmlKeyViola()
{
    return "viola";
}

QString xmlKeyViolin()
{
    return "violin";
}

QString xmlKeyTrumpet()
{
    return "trumpet";
}

QString xmlKeyHorn()
{
    return "horn";
}

QString xmlKeyVolumeBass()
{
    return "volumeBass";
}

QString xmlKeyPhaserEnabled()
{
    return "phaserEnabled";
}

QString xmlKeyPhaserColor()
{
    return "phaserColor";
}

QString xmlKeyPhaserRate()
{
    return "phaserRate";
}

QString xmlKeyVelocitySensitivity()
{
    return "velocitySensitivity";
}

QString xmlKeyModVelocitySensitivity()
{
    return "modVelocitySensitivity";
}

QString xmlKeyFade()
{
    return "fade";
}

QString xmlKeyPhase()
{
    return "phase";
}

QString xmlKeySmoothing()
{
    return "smoothing";
}

QString xmlKeyRetrigger()
{
    return "retrigger";
}

QString xmlKeyModulationMode()
{
    return "modulationMode";
}

QString xmlKeyLfo()
{
    return "Lfo";
}

QString xmlKeyLfos()
{
    return "Lfos";
}

QString xmlKeyAxis()
{
    return "axis";
}

QString xmlKeyReturnTime()
{
    return "returnTime";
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

QString xmlKeyCrossMod()
{
    return "crossMod";
}

QString xmlKeyVco1Range()
{
    return "vco1Range";
}

QString xmlKeyVco1Level()
{
    return "vco1Level";
}

QString xmlKeyVco2Range()
{
    return "vco2Range";
}

QString xmlKeyVco2CoarseTune()
{
    return "vco2CoarseTune";
}

QString xmlKeyVco2FineTune()
{
    return "vco2FineTune";
}

QString xmlKeyVco2Level()
{
    return "vco2Level";
}

QString xmlKeyPitchEnvDepth()
{
    return "pitchEnvDepth";
}

QString xmlKeyPitchEnvTarget()
{
    return "pitchEnvTarget";
}

QString xmlKeyVcfEnvSource()
{
    return "vcfEnvSource";
}

QString xmlKeyVcfSlope()
{
    return "vcfSlope";
}

QString xmlKeyVcaLfoDepth()
{
    return "vcaLfoDepth";
}

QString xmlKeyEnv1Attack()
{
    return "env1Attack";
}

QString xmlKeyEnv1Decay()
{
    return "env1Decay";
}

QString xmlKeyEnv1Sustain()
{
    return "env1Sustain";
}

QString xmlKeyEnv1Release()
{
    return "env1Release";
}

QString xmlKeyEnv1KeyFollow()
{
    return "env1KeyFollow";
}

QString xmlKeyEnv2Attack()
{
    return "env2Attack";
}

QString xmlKeyEnv2Decay()
{
    return "env2Decay";
}

QString xmlKeyEnv2Sustain()
{
    return "env2Sustain";
}

QString xmlKeyEnv2Release()
{
    return "env2Release";
}

QString xmlKeyEnv2KeyFollow()
{
    return "env2KeyFollow";
}

QString xmlKeyUnisonDetune()
{
    return "unisonDetune";
}

QString xmlKeyDelayLevel()
{
    return "delayLevel";
}

QString xmlKeyStart()
{
    return "start";
}

QString xmlKeyEnd()
{
    return "end";
}

QString xmlKeySampleHoldRate()
{
    return "sampleHoldRate";
}

QString xmlKeyCrackle()
{
    return "crackle";
}

QString xmlKeyPlayToEnd()
{
    return "playToEnd";
}

QString xmlKeyRingMod()
{
    return "ringMod";
}

QString xmlKeyWobble()
{
    return "wobble";
}

QString xmlKeyModMix()
{
    return "modMix";
}

QString xmlKeyModDepth()
{
    return "modDepth";
}

QString xmlKeyModSource1()
{
    return "modSource1";
}

QString xmlKeyModSource2()
{
    return "modSource2";
}

QString xmlKeyOscillatorModulation()
{
    return "oscillatorModulation";
}

QString xmlKeyFilterModulation()
{
    return "filterModulation";
}

QString xmlKeyVco3Range()
{
    return "vco3Range";
}

QString xmlKeyVco3Level()
{
    return "vco3Level";
}

QString xmlKeyVco3KeyboardControl()
{
    return "vco3KeyboardControl";
}

QString xmlKeyVco1On()
{
    return "vco1On";
}

QString xmlKeyVco2On()
{
    return "vco2On";
}

QString xmlKeyVco3On()
{
    return "vco3On";
}

QString xmlKeyNoiseOn()
{
    return "noiseOn";
}

QString xmlKeyFeedbackOn()
{
    return "feedbackOn";
}

QString xmlKeyKeyboardControl1()
{
    return "keyboardControl1";
}

QString xmlKeyKeyboardControl2()
{
    return "keyboardControl2";
}

QString xmlKeyEnv1DecaySwitch()
{
    return "env1DecaySwitch";
}

QString xmlKeyEnv2DecaySwitch()
{
    return "env2DecaySwitch";
}

QString xmlKeyNotePriority()
{
    return "notePriority";
}

QString xmlKeyRoomWidth()
{
    return "roomWidth";
}

QString xmlKeyRoomDepth()
{
    return "roomDepth";
}

QString xmlKeyRoomHeight()
{
    return "roomHeight";
}

QString xmlKeyWallMaterial()
{
    return "wallMaterial";
}

QString xmlKeyFloorMaterial()
{
    return "floorMaterial";
}

QString xmlKeyCeilingMaterial()
{
    return "ceilingMaterial";
}

QString xmlKeySourceX()
{
    return "sourceX";
}

QString xmlKeySourceY()
{
    return "sourceY";
}

QString xmlKeyMicX(size_t micIndex)
{
    return QString { "mic%1X" }.arg(micIndex + 1);
}

QString xmlKeyMicY(size_t micIndex)
{
    return QString { "mic%1Y" }.arg(micIndex + 1);
}

QString xmlKeyMicSpacing(size_t micIndex)
{
    return QString { "mic%1Spacing" }.arg(micIndex + 1);
}

QString xmlKeyMicAngle(size_t micIndex)
{
    return QString { "mic%1Angle" }.arg(micIndex + 1);
}

QString xmlKeyMicPattern(size_t micIndex)
{
    return QString { "mic%1Pattern" }.arg(micIndex + 1);
}

QString xmlKeyMicLevel(size_t micIndex)
{
    return QString { "mic%1Level" }.arg(micIndex + 1);
}

QString xmlKeyAnalog()
{
    return "analog";
}

QString xmlKeyAspect()
{
    return "aspect";
}

QString xmlKeyColorDrive()
{
    return "colorDrive";
}

QString xmlKeyColorMix()
{
    return "colorMix";
}

QString xmlKeyColorMode()
{
    return "colorMode";
}

QString xmlKeyDriveA()
{
    return "driveA";
}

QString xmlKeyDriveN()
{
    return "driveN";
}

QString xmlKeyEqEnabled()
{
    return "eqEnabled";
}

QString xmlKeyEqGentle()
{
    return "eqGentle";
}

QString xmlKeyEqPre()
{
    return "eqPre";
}

QString xmlKeyEqProfile()
{
    return "eqProfile";
}

QString xmlKeyLowCutMode()
{
    return "lowCutMode";
}

QString xmlKeyLowGain()
{
    return "lowGain";
}

QString xmlKeyRouting()
{
    return "routing";
}

QString xmlKeyVintage()
{
    return "vintage";
}

QString xmlKeyAutoRelease()
{
    return "autoRelease";
}

QString xmlKeySubCleanEnabled()
{
    return "subCleanEnabled";
}

QString xmlKeyMultibandEnabled()
{
    return "multibandEnabled";
}

QString xmlKeyStereoEnabled()
{
    return "stereoEnabled";
}

QString xmlKeyClipperEnabled()
{
    return "clipperEnabled";
}

QString xmlKeyLimiterEnabled()
{
    return "limiterEnabled";
}

QString xmlKeyTruePeak()
{
    return "truePeak";
}

QString xmlKeyEngine()
{
    return "engine";
}

QString xmlKeyStereoOffset()
{
    return "stereoOffset";
}

QString xmlKeyShimmer()
{
    return "shimmer";
}

QString xmlKeyPitchRandom()
{
    return "pitchRandom";
}

QString xmlKeyDecayRandom()
{
    return "decayRandom";
}

QString xmlKeyColorRandom()
{
    return "colorRandom";
}

QString xmlKeyLevelRandom()
{
    return "levelRandom";
}

QString xmlKeyTimingRandom()
{
    return "timingRandom";
}

QString xmlKeySteps()
{
    return "steps";
}

QString xmlKeyPulses()
{
    return "pulses";
}

QString xmlKeyRotate()
{
    return "rotate";
}

QString xmlKeyStepMaskLow()
{
    return "stepMaskLow";
}

QString xmlKeyStepMaskHigh()
{
    return "stepMaskHigh";
}

QString xmlKeyProbability()
{
    return "probability";
}

QString xmlKeyRatchet()
{
    return "ratchet";
}

QString xmlKeyVco2SawEnabled()
{
    return "vco2SawEnabled";
}

QString xmlKeyVco2TriangleEnabled()
{
    return "vco2TriangleEnabled";
}

QString xmlKeyVco2PulseEnabled()
{
    return "vco2PulseEnabled";
}

QString xmlKeyVco2PulseWidth()
{
    return "vco2PulseWidth";
}

QString xmlKeyVco2KeyboardControl()
{
    return "vco2KeyboardControl";
}

QString xmlKeyPolyModFilterEnv()
{
    return "polyModFilterEnv";
}

QString xmlKeyPolyModOscB()
{
    return "polyModOscB";
}

QString xmlKeyPolyModFreqA()
{
    return "polyModFreqA";
}

QString xmlKeyPolyModPwA()
{
    return "polyModPwA";
}

QString xmlKeyPolyModFilter()
{
    return "polyModFilter";
}

QString xmlKeyLfoSawEnabled()
{
    return "lfoSawEnabled";
}

QString xmlKeyLfoTriangleEnabled()
{
    return "lfoTriangleEnabled";
}

QString xmlKeyLfoSquareEnabled()
{
    return "lfoSquareEnabled";
}

QString xmlKeyWheelModFreqA()
{
    return "wheelModFreqA";
}

QString xmlKeyWheelModFreqB()
{
    return "wheelModFreqB";
}

QString xmlKeyWheelModPwA()
{
    return "wheelModPwA";
}

QString xmlKeyWheelModPwB()
{
    return "wheelModPwB";
}

QString xmlKeyUnison()
{
    return "unison";
}

} // namespace NahdXml

} // namespace noteahead::Constants
